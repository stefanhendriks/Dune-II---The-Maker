/**
 * @file TcpNetworkServer.cpp
 *
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 *
 * Note: Dune 2 is a trademark of Westwood Studios/Electronic Arts.
 *
 * This is a non-commercial educational project.
 */

#include "network/TcpNetworkServer.hpp"

#include "network/LineBuffer.hpp"

#include <SDL3/SDL.h>
#include <SDL3_net/SDL_net.h>

#include <algorithm>
#include <vector>

namespace {
// everything we know about one connected client
struct Client {
    TcpNetworkServer::ClientId id;
    NET_StreamSocket *socket;
    LineBuffer buffer;
    Uint64 lastReceivedAt; // SDL_GetTicks() of the last bytes we got
};

constexpr Sint32 DRAIN_TIMEOUT_MS = 200; // how long a closing client may take to receive its last reply
constexpr Uint32 POLL_INTERVAL_MS = 5;
constexpr std::size_t MAX_CLIENTS = 8;
constexpr Uint64 IDLE_TIMEOUT_MS = 10000; // a client that sends nothing for this long is dropped
}

TcpNetworkServer::TcpNetworkServer(CommandTable commands, std::uint16_t port)
    : m_commands(std::move(commands)), m_port(port)
{
}

TcpNetworkServer::~TcpNetworkServer()
{
    stop();
}

bool TcpNetworkServer::start(std::string &error)
{
    if (m_thread.joinable()) {
        return true;
    }
    if (!NET_Init()) {
        error = SDL_GetError();
        return false;
    }
    m_server = NET_CreateServer(nullptr, m_port, 0);
    if (!m_server) {
        error = SDL_GetError();
        NET_Quit();
        return false;
    }
    m_stopRequested = false;
    m_thread = std::thread(&TcpNetworkServer::networkThread, this);
    return true;
}

void TcpNetworkServer::stop()
{
    if (!m_thread.joinable()) {
        return;
    }
    m_stopRequested = true;
    m_thread.join();
    NET_DestroyServer(static_cast<NET_Server *>(m_server));
    m_server = nullptr;
    NET_Quit();
}

void TcpNetworkServer::processCommands()
{
    for (const Received &received : m_inbox.drain()) {
        m_outbox.push({received.client, m_commands.execute(received.line)});
    }
}

void TcpNetworkServer::networkThread()
{
    auto *server = static_cast<NET_Server *>(m_server);
    std::vector<Client> clients;
    ClientId nextId = 1;

    const auto closeClient = [&clients](ClientId id) {
        const auto found = std::find_if(clients.begin(), clients.end(), [id](const Client &c) { return c.id == id; });
        if (found == clients.end()) return;
        // TODO(#1471) - drain/close behaviour needs a real fix when GET_LOG streaming arrives
        NET_WaitUntilStreamSocketDrained(found->socket, DRAIN_TIMEOUT_MS);
        NET_DestroyStreamSocket(found->socket);
        clients.erase(found);
    };
    const auto send = [](Client &client, const std::string &text) {
        const std::string line = text + "\n";
        NET_WriteToStreamSocket(client.socket, line.data(), static_cast<int>(line.size()));
    };

    while (!m_stopRequested) {
        NET_StreamSocket *accepted = nullptr;
        while (NET_AcceptClient(server, &accepted) && accepted) {
            if (clients.size() >= MAX_CLIENTS) {
                NET_DestroyStreamSocket(accepted); // too many clients: refuse
            } else {
                clients.push_back({nextId++, accepted, {}, SDL_GetTicks()});
            }
            accepted = nullptr;
        }

        std::vector<ClientId> gone;
        for (Client &client : clients) {
            char bytes[512];
            int count = 0;
            while ((count = NET_ReadFromStreamSocket(client.socket, bytes, sizeof(bytes))) > 0) {
                client.lastReceivedAt = SDL_GetTicks();
                for (std::string &line : client.buffer.append(std::string_view(bytes, static_cast<std::size_t>(count)))) {
                    m_inbox.push({client.id, std::move(line)});
                }
            }
            if (count < 0) {
                gone.push_back(client.id); // connection lost
            } else if (SDL_GetTicks() - client.lastReceivedAt > IDLE_TIMEOUT_MS) {
                gone.push_back(client.id); // sent nothing for too long
            } else if (client.buffer.overflowed()) {
                send(client, "ERROR line too long");
                gone.push_back(client.id);
            }
        }

        for (ToSend &toSend : m_outbox.drain()) {
            const auto found = std::find_if(clients.begin(), clients.end(), [&](const Client &c) { return c.id == toSend.client; });
            if (found == clients.end()) continue; // the client left before the answer was ready
            send(*found, toSend.reply.text);
            if (toSend.reply.closeConnection) {
                gone.push_back(toSend.client);
            }
        }

        for (const ClientId id : gone) {
            closeClient(id);
        }
        SDL_Delay(POLL_INTERVAL_MS);
    }

    for (const Client &client : clients) {
        NET_DestroyStreamSocket(client.socket);
    }
}
