/**
 * @file MessageQueue.hpp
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

#include <mutex>
#include <utility>
#include <vector>

// A queue to hand messages from one thread to another. The network thread and the game thread only talk through these.
template <typename T>
class MessageQueue {
public:
    void push(T message)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_messages.push_back(std::move(message));
    }

    // takes all messages that are waiting, oldest first
    std::vector<T> drain()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return std::exchange(m_messages, {});
    }

private:
    std::mutex m_mutex;
    std::vector<T> m_messages;
};
