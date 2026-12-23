/**
 * @file CreditReservation.hpp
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

#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

#include <optional>
#include <variant>

namespace brains {

// what credits can be reserved for by name
using BuildItem = std::variant<structureID, unitTypeID>;

// the credits a rules brain keeps aside with reserve_money(); one reservation at a time, the last one wins
class CreditReservation {
public:
    void reserve(int amount) {
        m_amount = amount;
        m_item.reset();
    }

    // for this item, which alone may spend it
    void reserve(const BuildItem &item, int cost) {
        m_amount = cost;
        m_item = item;
    }

    int amount() const {
        return m_amount;
    }

    // The cost of an item that started in this tick. A started item is paid for step by step while it builds, so the
    // credits of the player do not drop at once: what is committed is counted as spent until the next tick.
    void commit(int cost) {
        m_committed += cost;
    }

    int committed() const {
        return m_committed;
    }

    // a new brain tick: what was committed is paid, or being paid, by now
    void newTick() {
        m_committed = 0;
    }

    // whether the credits left over after the reservation cover the cost; the item reserved for has no such limit,
    // but it can not spend what an item that started in this tick has committed
    bool allows(int credits, int cost, const std::optional<BuildItem> &item = std::nullopt) const {
        if (m_committed > 0 && cost > credits - m_committed) return false;
        if (item && item == m_item) return true;
        return m_amount == 0 || cost <= credits - m_amount;
    }

    // the production of the item started (or it was ordered): a reservation for it has done its work
    void onStarted(const BuildItem &item) {
        if (m_item == item) {
            reserve(0);
        }
    }

private:
    int m_amount = 0;
    int m_committed = 0;
    std::optional<BuildItem> m_item{};
};

}
