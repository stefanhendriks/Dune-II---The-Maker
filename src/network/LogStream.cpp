/**
 * @file LogStream.cpp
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

#include "network/LogStream.hpp"

#include <algorithm>
#include <format>
#include <utility>

LogViewerQueue::LogViewerQueue(std::size_t maxLines)
    : m_maxLines(maxLines)
{
}

void LogViewerQueue::push(std::string line)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_lines.size() >= m_maxLines) {
        m_lines.pop_front();
        ++m_dropped;
    }
    m_lines.push_back(std::move(line));
}

std::vector<std::string> LogViewerQueue::drain(std::size_t maxLines)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::string> lines;
    if (m_dropped > 0) {
        lines.push_back(std::format("# {} lines dropped, the viewer was too slow", m_dropped));
        m_dropped = 0;
    }
    while (!m_lines.empty() && lines.size() < maxLines) {
        lines.push_back(std::move(m_lines.front()));
        m_lines.pop_front();
    }
    return lines;
}

std::shared_ptr<LogViewerQueue> LogBroadcaster::subscribe(std::size_t maxLines)
{
    auto viewer = std::make_shared<LogViewerQueue>(maxLines);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_viewers.push_back(viewer);
    return viewer;
}

bool LogBroadcaster::hasSubscribers()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::erase_if(m_viewers, [](const std::weak_ptr<LogViewerQueue> &viewer) { return viewer.expired(); });
    return !m_viewers.empty();
}

void LogBroadcaster::publish(const std::string &line)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::erase_if(m_viewers, [](const std::weak_ptr<LogViewerQueue> &viewer) { return viewer.expired(); });
    for (const std::weak_ptr<LogViewerQueue> &weak : m_viewers) {
        if (const auto viewer = weak.lock()) {
            viewer->push(line);
        }
    }
}
