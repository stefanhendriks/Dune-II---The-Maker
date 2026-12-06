/**
 * @file cRepairFacility.h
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

#include "cAbstractStructure.h"
#include "gameobjects/structures/StructureID.hpp"
#include "include/enums/CombatEnums.h"

class cRepairFacility : public cAbstractStructure {
private:
    void think_animation_unitDeploy();

    int TIMER_repairunit;

    eAnimationDirection animDir;

public:
    cRepairFacility();

    void thinkFast() override;

    void thinkSlow() override {}

    void think_animation() override;

    void think_guard() override;

    structureID getType() const override;

    void think_repairUnit();

    // the unit inside (if any) leaves, keeping the hit points repaired so far
    void ejectUnit();

    void startAnimating() override;

    void draw() override {
        drawWithShadow();
    }

    std::string getStatusForMessageBar() const override {
        return getDefaultStatusMessageBar();
    }

    void onNotifyGameEvent(const s_GameEvent &) override;
};
