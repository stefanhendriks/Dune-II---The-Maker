/**
 * @file cPlayerBrainSandworm.h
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
#include "AICommander.hpp"
#include "AIRuleRunner.hpp"

#include <memory>

namespace brains {

class cPlayerBrainSandworm : public cPlayerBrain {

public:
    explicit cPlayerBrainSandworm(cPlayer *player);
    ~cPlayerBrainSandworm();

    void serviceInit(sGameServices* services) override;

    void think() override;

    std::optional<RunnerSnapshot> ruleSnapshot() const override { return m_ruleRunner.snapshot(m_scriptMemory); }

    void thinkFast() override;

    void onNotifyGameEvent(const s_GameEvent &event) override;

    void addBuildOrder(s_buildOrder order) override;

private:
    AIRuleRunner m_ruleRunner;
    ScriptMemory m_scriptMemory; // one for all worms
    std::unique_ptr<AIBlackboard> m_blackboard;
    std::unique_ptr<AICommander> m_commander;
};

}
