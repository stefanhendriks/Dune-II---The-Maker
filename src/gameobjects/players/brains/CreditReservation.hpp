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

    // whether the credits left over after the reservation cover the cost; the item reserved for has no such limit
    bool allows(int credits, int cost, const std::optional<BuildItem> &item = std::nullopt) const {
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
    std::optional<BuildItem> m_item{};
};

}
