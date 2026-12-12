/**
 * @file PositionsFeed.cpp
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

#include "network/PositionsFeed.hpp"

#include <utility>

BroadcastPositionsFeed::BroadcastPositionsFeed(std::shared_ptr<LogBroadcaster> broadcaster, Source source)
    : m_broadcaster(std::move(broadcaster)), m_source(std::move(source))
{
}

void BroadcastPositionsFeed::tick()
{
    if (!m_broadcaster->hasSubscribers()) return;
    if (const auto snapshot = m_source()) {
        m_broadcaster->publish(positionsToLine(*snapshot));
    }
}
