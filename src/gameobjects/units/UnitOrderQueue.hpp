/**
 * @file UnitOrderQueue.hpp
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

#include "UnitOrder.hpp"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <initializer_list>
#include <optional>
#include <variant>

/**
 * The orders of a unit, first in first out. The front is the order the unit carries out now.
 * A new order replaces the queue; a carry-all gets a short sequence of orders at once (see #1823, #1825).
 *
 * A wait (n_Wait) is not an order to carry out: it pauses the unit in front of the order it is carrying out. The
 * queue keeps it apart: current(), currentAs<T>() and completeCurrent() look past it, and a new order does not
 * end it (a unit that is told to go elsewhere still has to wait for its next step).
 */
class UnitOrderQueue {
public:
    // a new order replaces whatever the unit was told before (a wait in progress carries on)
    void replace(const QueuedOrder &order) {
        const std::optional<n_Wait> pendingWait = waitToKeepWhenReplacingWith(order);
        m_orders.clear();
        if (pendingWait) m_orders.push_back(*pendingWait);
        m_orders.push_back(order);
    }

    // new orders, carried out one after the other, replace whatever the unit was told before (a wait in progress
    // carries on)
    void replace(std::initializer_list<QueuedOrder> orders) {
        const std::optional<n_Wait> pendingWait = orders.size() > 0 ? waitToKeepWhenReplacingWith(*orders.begin())
                                                                    : currentWait();
        m_orders.clear();
        if (pendingWait) m_orders.push_back(*pendingWait);
        m_orders.insert(m_orders.end(), orders.begin(), orders.end());
    }

    // the order the unit carries out now (the wait in front of it is not an order), nullptr when there is none
    [[nodiscard]] const QueuedOrder *current() const {
        if (m_orders.size() <= firstOrderIndex()) return nullptr;
        return &m_orders[firstOrderIndex()];
    }

    // the order the unit carries out now when it is of type T, else nullptr
    template <typename T>
    [[nodiscard]] const T *currentAs() const {
        const QueuedOrder *order = current();
        return order ? std::get_if<T>(order) : nullptr;
    }

    // the order the unit carries out now when it is of type T, else nullptr; to update it
    template <typename T>
    [[nodiscard]] T *currentAs() {
        if (m_orders.size() <= firstOrderIndex()) return nullptr;
        return std::get_if<T>(&m_orders[firstOrderIndex()]);
    }

    // true when an order of type T is current or waits in the queue
    template <typename T>
    [[nodiscard]] bool contains() const {
        return std::ranges::any_of(m_orders, [](const QueuedOrder &order) {
            return std::holds_alternative<T>(order);
        });
    }

    // the current order is done (or abandoned), the next one (if any) becomes current
    void completeCurrent() {
        if (m_orders.size() > firstOrderIndex()) {
            m_orders.erase(m_orders.begin() + static_cast<std::ptrdiff_t>(firstOrderIndex()));
        }
    }

    // pause the unit for thinkFastCycles thinkFast cycles (5 ms each), in front of its current order. A wait in
    // progress is restarted with this number of cycles. No cycles: no wait.
    void waitFirst(int thinkFastCycles) {
        if (thinkFastCycles <= 0) {
            stopWaiting();
            return;
        }
        if (n_Wait *wait = currentWaitAsOrder()) {
            wait->thinkFastCycles = thinkFastCycles;
            return;
        }
        m_orders.push_front(n_Wait{.thinkFastCycles = thinkFastCycles});
    }

    void stopWaiting() {
        if (firstOrderIndex() > 0) {
            m_orders.pop_front();
        }
    }

    [[nodiscard]] bool isWaiting() const {
        return waitCycles() > 0;
    }

    // the thinkFast cycles left to wait
    [[nodiscard]] int waitCycles() const {
        const std::optional<n_Wait> wait = currentWait();
        return wait ? std::max(0, wait->thinkFastCycles) : 0;
    }

    // one thinkFast cycle has passed: the wait (if any) gets one cycle shorter and ends when it is over
    void countDownWait() {
        n_Wait *wait = currentWaitAsOrder();
        if (wait && wait->countDown()) {
            stopWaiting();
        }
    }

    void clear() {
        m_orders.clear();
    }

    // true when there is no order to carry out
    [[nodiscard]] bool empty() const {
        return m_orders.size() <= firstOrderIndex();
    }

    // the number of orders (the wait is not one)
    [[nodiscard]] std::size_t size() const {
        return m_orders.size() - std::min(m_orders.size(), firstOrderIndex());
    }

private:
    [[nodiscard]] std::size_t firstOrderIndex() const {
        return (!m_orders.empty() && std::holds_alternative<n_Wait>(m_orders.front())) ? 1 : 0;
    }

    [[nodiscard]] n_Wait *currentWaitAsOrder() {
        return m_orders.empty() ? nullptr : std::get_if<n_Wait>(&m_orders.front());
    }

    [[nodiscard]] std::optional<n_Wait> currentWait() const {
        if (m_orders.empty()) return std::nullopt;
        if (const n_Wait *wait = std::get_if<n_Wait>(&m_orders.front())) return *wait;
        return std::nullopt;
    }

    // a wait in progress carries on, unless the new orders start with a wait of their own
    [[nodiscard]] std::optional<n_Wait> waitToKeepWhenReplacingWith(const QueuedOrder &firstNewOrder) const {
        if (std::holds_alternative<n_Wait>(firstNewOrder)) return std::nullopt;
        return currentWait();
    }

    std::deque<QueuedOrder> m_orders;
};
