/**
 * @file TcpNetworkServer.hpp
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

#pragma once

#include "network/CommandTable.hpp"
#include "network/MessageQueue.hpp"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

// Listens on a TCP port (SDL3_net) for clients that send commands, one per line, plain text.
//
// Threads: a network thread accepts clients, cuts the received bytes into lines and puts them on the inbox.
// The game thread calls processCommands() (every tick), which runs the commands (so game state is only ever
// touched on the game thread) and puts the replies on the outbox, which the network thread writes to the clients.
class TcpNetworkServer {
public:
    static constexpr std::uint16_t DEFAULT_PORT = 5700;

    using ClientId = std::uint32_t;

    TcpNetworkServer(CommandTable commands, std::uint16_t port = DEFAULT_PORT);
    ~TcpNetworkServer();

    TcpNetworkServer(const TcpNetworkServer &) = delete;
    TcpNetworkServer &operator=(const TcpNetworkServer &) = delete;

    // Starts listening on all network interfaces and starts the network thread. Returns false (with the reason in error) when that fails.
    bool start(std::string &error);
    void stop();

    // Game thread only: runs the commands that were received since the last call.
    void processCommands();

private:
    struct Received {
        ClientId client;
        std::string line;
    };
    struct ToSend {
        ClientId client;
        CommandReply reply;
    };

    void networkThread();

    CommandTable m_commands;
    std::uint16_t m_port;
    void *m_server = nullptr; // NET_Server, kept out of this header so only TcpNetworkServer.cpp needs SDL3_net
    std::thread m_thread;
    std::atomic<bool> m_stopRequested{false};
    MessageQueue<Received> m_inbox;
    MessageQueue<ToSend> m_outbox;
};
