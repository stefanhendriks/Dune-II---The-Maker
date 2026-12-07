#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "context/AIRulesLoader.hpp"

using brains::AIRule;
using brains::RuleAction;
using brains::RuleCondition;

namespace {

struct LoadResult {
    bool success = false;
    std::vector<AIRule> rules;
    std::vector<std::string> errors;
};

LoadResult loadRules(const std::string& contents)
{
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("d2tm_test_rules_" + std::to_string(timestamp) + ".ini");
    std::ofstream(path) << contents;

    LoadResult result;
    result.success = AIRulesLoader().load(path.string(), result.rules, result.errors);
    std::filesystem::remove(path);
    return result;
}

} // namespace

TEST_CASE("AIRulesLoader reads every rule of the file in file order", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "; comment\n"
        "[wander]\nWHEN=NOT_WAITING AND IDLE\nDO=MOVE_TO_RANDOM_CELL ELSE DIE\nPRIORITY=10\nCOOLDOWN=5\n"
        "[give up]\nWHEN = IDLE\nDO = DIE\nPRIORITY = -1\nCOOLDOWN = 0\n");

    REQUIRE(result.success);
    REQUIRE(result.errors.empty());
    REQUIRE(result.rules.size() == 2);

    const AIRule& wander = result.rules[0];
    CHECK(wander.name == "wander");
    CHECK(wander.when == std::vector<RuleCondition>{RuleCondition::NOT_WAITING, RuleCondition::IDLE});
    CHECK(wander.action == RuleAction::MOVE_TO_RANDOM_CELL);
    CHECK(wander.otherwise == RuleAction::DIE);
    CHECK(wander.priority == brains::RulePriority{10});
    CHECK(wander.cooldown == brains::BrainTicks{5});

    const AIRule& giveUp = result.rules[1];
    CHECK(giveUp.name == "give up");
    CHECK(giveUp.action == RuleAction::DIE);
    CHECK_FALSE(giveUp.otherwise.has_value());
    CHECK(giveUp.priority == brains::RulePriority{-1});
}

TEST_CASE("AIRulesLoader names the rule and the word it does not understand", "[ai][rules]")
{
    const auto errorOf = [](const std::string& when, const std::string& action, const std::string& rest) {
        const LoadResult result = loadRules("[r]\nWHEN=" + when + "\nDO=" + action + "\n" + rest);
        REQUIRE_FALSE(result.success);
        REQUIRE(result.errors.size() == 1);
        return result.errors.front();
    };
    const std::string numbers = "PRIORITY=1\nCOOLDOWN=1\n";

    CHECK(errorOf("HUNGRY", "DIE", numbers) == "rule [r]: unknown condition 'HUNGRY'");
    CHECK(errorOf("IDLE", "SLEEP", numbers) == "rule [r]: unknown action 'SLEEP'");
    CHECK(errorOf("IDLE", "DIE ELSE SLEEP", numbers) == "rule [r]: unknown action 'SLEEP'");
    CHECK(errorOf("IDLE OR NOT_WAITING", "DIE", numbers) == "rule [r]: expected AND in WHEN, found 'OR'");
    CHECK(errorOf("IDLE AND", "DIE", numbers) == "rule [r]: WHEN ends with AND");
    CHECK(errorOf("IDLE", "DIE DIE", numbers) == "rule [r]: DO must be <action> or <action> ELSE <action>");
    CHECK(errorOf("IDLE", "DIE", numbers + "CHANCE=5\n") == "rule [r]: unknown key 'CHANCE'");
    CHECK(errorOf("IDLE", "DIE", numbers + "WHEN IDLE\n") == "rule [r]: line 'WHEN IDLE' is not KEY=value");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY=high\nCOOLDOWN=1\n") == "rule [r]: PRIORITY 'high' is not a whole number");
    CHECK(errorOf("IDLE", "ATTACK_UNIT", numbers) == "rule [r]: ATTACK_UNIT needs UNIT_WITHIN <cells> in WHEN");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY=1\nCOOLDOWN=1 TO 5\n") == "rule [r]: only a CREATE_WORM rule can have a random COOLDOWN");
    CHECK(errorOf("IDLE", "CREATE_WORM", numbers) == "rule [r]: CREATE_WORM only goes with WHEN=FEWER_WORMS_THAN_DESIRED and without ELSE");
    CHECK(errorOf("FEWER_WORMS_THAN_DESIRED", "DIE", numbers) == "rule [r]: FEWER_WORMS_THAN_DESIRED and CREATE_WORM only go together");
    CHECK(errorOf("FEWER_WORMS_THAN_DESIRED", "CREATE_WORM", "PRIORITY=1\nCOOLDOWN=5 TO 1\n") == "rule [r]: COOLDOWN goes from the least to the most ticks");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY=1\nCOOLDOWN=-1\n") == "rule [r]: COOLDOWN can not be negative");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY=1\n") == "rule [r]: COOLDOWN is missing");
}

TEST_CASE("AIRulesLoader fails on a missing file or a file without rules", "[ai][rules]")
{
    CHECK_FALSE(loadRules("; nothing here\n").success);

    std::vector<AIRule> rules;
    std::vector<std::string> errors;
    CHECK_FALSE(AIRulesLoader().load("does_not_exist.ini", rules, errors));
    CHECK(errors.size() == 1);
}
