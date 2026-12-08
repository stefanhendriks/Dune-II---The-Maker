/**
 * @file cPlayerBrainEmpty.h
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

#include "cPlayerBrain.h"
#include "AIRuleRunner.hpp"

namespace brains {

// runs EmptyRules.brn
class cPlayerBrainEmpty : public brains::cPlayerBrain {

public:
    explicit cPlayerBrainEmpty(cPlayer *player);

    void think() override;

private:
    AIRuleRunner m_ruleRunner;
    ScriptMemory m_scriptMemory;
    AIBlackboard m_blackboard; // sees nothing
    AICommander m_commander; // does nothing
};

}
