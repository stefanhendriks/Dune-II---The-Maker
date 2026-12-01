/**
 * @file CarryState.hpp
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

// What a unit is doing with a carry-all, as one state instead of loose ids and flags. A unit is in exactly one:
// - none
// - awaiting a carry-all X: X is on its way to pick this unit up
// - carried by X: this unit sits (hidden) in carry-all X
// - carrying X: this unit is a carry-all that holds unit X
// The pickup and drop orders (n_Pickup, n_Drop) drive the transitions.
class CarryState
{
public:
    void awaitCarryAll(int carryAllId) {
        m_kind = eKind::AWAITING_CARRY_ALL;
        m_otherUnitId = carryAllId;
    }

    void beCarriedBy(int carryAllId) {
        m_kind = eKind::CARRIED;
        m_otherUnitId = carryAllId;
    }

    void carry(int unitId) {
        m_kind = eKind::CARRYING;
        m_otherUnitId = unitId;
    }

    void clear() {
        m_kind = eKind::NONE;
        m_otherUnitId = -1;
    }

    // the carry-all stops coming, only when it is this carry-all (another one may have taken over)
    void stopAwaiting(int carryAllId) {
        if (isAwaitingCarryAll() && m_otherUnitId == carryAllId) clear();
    }

    [[nodiscard]] bool isAwaitingCarryAll() const { return m_kind == eKind::AWAITING_CARRY_ALL; }
    [[nodiscard]] bool isCarried() const { return m_kind == eKind::CARRIED; }
    [[nodiscard]] bool isCarriedBy(int carryAllId) const { return isCarried() && m_otherUnitId == carryAllId; }
    [[nodiscard]] bool isCarrying() const { return m_kind == eKind::CARRYING; }

    // the carry-all that is coming or carries this unit, -1 when there is none
    [[nodiscard]] int carryAllId() const { return isAwaitingCarryAll() || isCarried() ? m_otherUnitId : -1; }

    // the unit this carry-all holds, -1 when it holds none
    [[nodiscard]] int carriedUnitId() const { return isCarrying() ? m_otherUnitId : -1; }

private:
    enum class eKind { NONE, AWAITING_CARRY_ALL, CARRIED, CARRYING };

    eKind m_kind = eKind::NONE;
    int m_otherUnitId = -1;
};
