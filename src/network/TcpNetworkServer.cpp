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
#include <fstream>
#include <vector>

namespace {
// everything we know about one connected client
struct Client {
    TcpNetworkServer::ClientId id;
    NET_StreamSocket *socket;
    LineBuffer buffer;
    Uint64 lastReceivedAt; // SDL_GetTicks() of the last bytes we got

    // when the client asked for GET_LOG: first the backlog (bytes of the log file), then the lines of the viewer
    std::shared_ptr<LogViewerQueue> logViewer;
    std::ifstream backlog;
    std::uint64_t backlogLeft = 0;

    // what a command wants sent after its answer (GET_MAPS), and whether the connection closes when all of it is sent
    std::string payload;
    std::size_t payloadSent = 0;
    bool closeAfterPayload = false;
    Uint64 payloadProgressAt = 0; // SDL_GetTicks() when the client last took part of the payload

    bool sendingPayload() const { return payloadSent < payload.size(); }

    // set when the connection is to be closed: it stays until its last bytes are sent, or the deadline passed
    bool closing = false;
    Uint64 closeDeadline = 0;
};

constexpr Sint32 DRAIN_TIMEOUT_MS = 200; // how long a closing client may take to receive its last bytes
constexpr Uint32 POLL_INTERVAL_MS = 5;
constexpr std::size_t MAX_CLIENTS = 8;
constexpr Uint64 IDLE_TIMEOUT_MS = 10000; // a client that sends nothing for this long is dropped (not when it watches the log)
constexpr int MAX_PENDING_WRITE_BYTES = 256 * 1024; // a log viewer gets more data only when it has received most of what it was sent
constexpr std::size_t PAYLOAD_CHUNK_BYTES = 16 * 1024;
constexpr std::size_t BACKLOG_CHUNK_BYTES = 16 * 1024;
constexpr std::size_t MAX_LOG_LINES_PER_ROUND = 200; // keeps what a slow viewer buffers in its socket small

void send(Client &client, const std::string &text)
{
    const std::string line = text + "\n";
    NET_WriteToStreamSocket(client.socket, line.data(), static_cast<int>(line.size()));
}

void startLogStream(Client &client, LogStreamStart stream)
{
    client.logViewer = std::move(stream.viewer);
    client.backlogLeft = 0;
    if (stream.backlogBytes > 0) {
        client.backlog = std::ifstream(stream.backlogPath, std::ios::binary);
        if (client.backlog) {
            client.backlogLeft = stream.backlogBytes;
        } else {
            send(client, "# the log file could not be opened, no backlog");
        }
    }
}

// Sends the next part of a command's payload. Returns false when the connection is lost.
bool feedPayload(Client &client)
{
    int pending = NET_GetStreamSocketPendingWrites(client.socket);
    while (pending >= 0 && pending < MAX_PENDING_WRITE_BYTES && client.payloadSent < client.payload.size()) {
        const std::size_t size = std::min(PAYLOAD_CHUNK_BYTES, client.payload.size() - client.payloadSent);
        NET_WriteToStreamSocket(client.socket, client.payload.data() + client.payloadSent, static_cast<int>(size));
        client.payloadSent += size;
        client.payloadProgressAt = SDL_GetTicks();
        pending = NET_GetStreamSocketPendingWrites(client.socket);
    }
    return pending >= 0;
}

// Sends the next part of the log to a viewer. Returns false when the connection is lost.
bool feedLogViewer(Client &client)
{
    int pending = NET_GetStreamSocketPendingWrites(client.socket);
    while (pending >= 0 && pending < MAX_PENDING_WRITE_BYTES && client.backlogLeft > 0) {
        std::string chunk(static_cast<std::size_t>(std::min<std::uint64_t>(BACKLOG_CHUNK_BYTES, client.backlogLeft)), '\0');
        client.backlog.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        chunk.resize(static_cast<std::size_t>(client.backlog.gcount()));
        if (chunk.empty()) {
            client.backlogLeft = 0; // the file is shorter than expected
            break;
        }
        client.backlogLeft -= chunk.size();
        std::erase(chunk, '\r'); // the log file has Windows line endings there, the stream has plain newlines
        NET_WriteToStreamSocket(client.socket, chunk.data(), static_cast<int>(chunk.size()));
        pending = NET_GetStreamSocketPendingWrites(client.socket);
    }
    if (pending >= 0 && pending < MAX_PENDING_WRITE_BYTES && client.backlogLeft == 0) {
        for (const std::string &line : client.logViewer->drain(MAX_LOG_LINES_PER_ROUND)) {
            send(client, line);
        }
    }
    return pending >= 0;
}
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

    while (!m_stopRequested) {
        NET_StreamSocket *accepted = nullptr;
        while (NET_AcceptClient(server, &accepted) && accepted) {
            if (clients.size() >= MAX_CLIENTS) {
                NET_DestroyStreamSocket(accepted); // too many clients: refuse
            } else {
                clients.emplace_back(nextId++, accepted, LineBuffer{}, SDL_GetTicks());
            }
            accepted = nullptr;
        }

        const auto close = [](Client &client) {
            if (!client.closing) {
                client.closing = true;
                client.closeDeadline = SDL_GetTicks() + DRAIN_TIMEOUT_MS;
            }
        };

        for (Client &client : clients) {
            if (client.closing) continue;
            char bytes[512];
            int count = 0;
            while ((count = NET_ReadFromStreamSocket(client.socket, bytes, sizeof(bytes))) > 0) {
                client.lastReceivedAt = SDL_GetTicks();
                for (std::string &line : client.buffer.append(std::string_view(bytes, static_cast<std::size_t>(count)))) {
                    if (!client.logViewer && !client.sendingPayload()) { // what a log viewer (or a client that is being sent a payload) says is ignored
                        m_inbox.push({client.id, std::move(line)});
                    }
                }
            }
            if (count < 0) {
                close(client); // connection lost
            } else if (client.logViewer) {
                if (!feedLogViewer(client)) {
                    close(client);
                }
            } else if (client.sendingPayload()) { // receiving a payload is not being idle, but taking none of it for too long is
                if (!feedPayload(client) || SDL_GetTicks() - client.payloadProgressAt > IDLE_TIMEOUT_MS) {
                    close(client);
                } else if (!client.sendingPayload()) {
                    client.payload.clear();
                    client.payload.shrink_to_fit();
                    if (client.closeAfterPayload) {
                        close(client);
                    }
                }
            } else if (SDL_GetTicks() - client.lastReceivedAt > IDLE_TIMEOUT_MS) {
                close(client); // sent nothing for too long
            } else if (client.buffer.overflowed()) {
                send(client, "ERROR line too long");
                close(client);
            }
        }

        for (ToSend &toSend : m_outbox.drain()) {
            const auto found = std::find_if(clients.begin(), clients.end(), [&](const Client &c) { return c.id == toSend.client && !c.closing; });
            if (found == clients.end()) continue; // the client left before the answer was ready
            if (found->sendingPayload()) continue; // a second command that came in before the payload started: ignored
            if (!toSend.reply.text.empty()) {
                send(*found, toSend.reply.text);
            }
            if (toSend.reply.logStream) {
                startLogStream(*found, std::move(*toSend.reply.logStream));
            }
            if (!toSend.reply.payload.empty()) {
                found->payload = std::move(toSend.reply.payload);
                found->payloadSent = 0;
                found->payloadProgressAt = SDL_GetTicks();
                found->closeAfterPayload = toSend.reply.closeConnection;
            } else if (toSend.reply.closeConnection) {
                close(*found);
            }
        }

        // a closing client goes when everything was sent to it (or it took too long, or the connection broke)
        std::erase_if(clients, [](Client &client) {
            if (!client.closing) return false;
            const int pending = NET_GetStreamSocketPendingWrites(client.socket);
            if (pending > 0 && SDL_GetTicks() < client.closeDeadline) return false;
            NET_DestroyStreamSocket(client.socket);
            return true;
        });
        SDL_Delay(POLL_INTERVAL_MS);
    }

    for (const Client &client : clients) {
        NET_DestroyStreamSocket(client.socket);
    }
}
