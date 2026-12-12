/**
 * @file LogStream.hpp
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

#include <cstddef>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// The lines one viewer (GET_LOG, SUBSCRIBE) still has to receive. Bounded: when the viewer is too slow the oldest lines
// are dropped, so the sender never waits for a viewer. Safe to use from several threads.
class LogViewerQueue {
public:
    static constexpr std::size_t DEFAULT_MAX_LINES = 10000;

    explicit LogViewerQueue(std::size_t maxLines = DEFAULT_MAX_LINES);

    void push(std::string line);

    // Takes up to maxLines waiting lines, oldest first. When lines were dropped since the last call, a "# N lines dropped" line comes first.
    std::vector<std::string> drain(std::size_t maxLines = std::numeric_limits<std::size_t>::max());

private:
    std::mutex m_mutex;
    std::deque<std::string> m_lines;
    std::size_t m_maxLines;
    std::size_t m_dropped = 0;
};

// Hands every new log line to all viewers that are subscribed. Safe to use from several threads.
// A viewer is forgotten as soon as nobody else holds its queue (the connection is gone).
class LogBroadcaster {
public:
    // The returned queue receives every line published from now on.
    std::shared_ptr<LogViewerQueue> subscribe(std::size_t maxLines = LogViewerQueue::DEFAULT_MAX_LINES);

    // Whether any viewer is still connected (publishing to nobody can then be skipped).
    bool hasSubscribers();

    void publish(const std::string &line);

private:
    std::mutex m_mutex;
    std::vector<std::weak_ptr<LogViewerQueue>> m_viewers;
};
