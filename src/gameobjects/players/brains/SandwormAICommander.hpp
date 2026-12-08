/**
 * @file SandwormAICommander.hpp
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

#include "AICommander.hpp"

class cEventEmitter;
class cGameObjectContext;

namespace brains {

class SandwormAICommander : public AICommander {
public:
    SandwormAICommander(cGameObjectContext *objects, cEventEmitter *eventEmitter);

    void moveTo(UnitId unit, CellId cell) override;

    void die(UnitId unit) override;

    void attack(UnitId unit, UnitId target) override;

    void endHunt(UnitId worm) override;

    void createSandworm(CellId cell) override;

private:
    cGameObjectContext *m_objects;
    cEventEmitter *m_eventEmitter;
};

}
