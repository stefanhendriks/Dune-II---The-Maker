/**
 * @file cHighTech.h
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

class cHighTech : public cAbstractStructure {
private:
    void think_animation_unitDeploy();

    eAnimationDirection animDir;

public:
    cHighTech();

    // overloaded functions
    void thinkFast() override;

    void thinkSlow() override {}

    void startAnimating() override;

    void draw() override {
        drawWithShadow();
    }

    void think_animation() override;

    void think_guard() override;

    structureID getType() const override;

    std::string getStatusForMessageBar() const override {
        return getDefaultStatusMessageBar();
    }

    void onNotifyGameEvent(const s_GameEvent &) override {}
};
