/**
 * @file cStarPort.h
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

class cStarPort : public cAbstractStructure {
private:
    void think_deployment();

    bool frigateDroppedPackage;

    // TIMERs
    int TIMER_deploy;

    void think_deploy();            // starport uses this to deploy unit

public:
    cStarPort();

    // overloaded functions
    void thinkFast() override;

    void thinkSlow() override;

    void think_animation() override;

    void think_guard() override;

    structureID getType() const override;

    void setFrigateDroppedPackage(bool value) {
        frigateDroppedPackage = value;
    }

    void startAnimating() override {}

    void draw() override {
        drawWithShadow();
    }

    std::string getStatusForMessageBar() const override {
        return getDefaultStatusMessageBar();
    }

    void onNotifyGameEvent(const s_GameEvent &) override {}
};

