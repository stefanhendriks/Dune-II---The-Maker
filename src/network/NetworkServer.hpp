/**
 * @file NetworkServer.hpp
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

// What the game loop sees of the network: it calls processCommands() every tick, whether or not networking is on.
// TcpNetworkServer is the real one, NullNetworkServer does nothing (so the game never has to check for "no server").
class NetworkServer {
public:
    virtual ~NetworkServer() = default;

    // Game thread only: runs the commands that were received since the last call.
    virtual void processCommands() = 0;
};
