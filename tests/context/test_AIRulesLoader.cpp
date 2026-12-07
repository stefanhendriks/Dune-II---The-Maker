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
        "[wander]\nWHEN NOT WAITING AND IDLE\nDO MOVE_TO_RANDOM_CELL\nPRIORITY 10\nCOOLDOWN 5\n"
        "[give up]\n  WHEN\tIDLE\nDO   DIE\nPRIORITY -1\nCOOLDOWN 0\n");

    REQUIRE(result.success);
    REQUIRE(result.errors.empty());
    REQUIRE(result.rules.size() == 2);

    const AIRule& wander = result.rules[0];
    CHECK(wander.name == "wander");
    REQUIRE(wander.when.size() == 2);
    CHECK(wander.when[0].condition == RuleCondition::WAITING);
    CHECK(wander.when[0].negated);
    CHECK(wander.when[1].condition == RuleCondition::IDLE);
    CHECK_FALSE(wander.when[1].negated);
    CHECK(wander.action == RuleAction::MOVE_TO_RANDOM_CELL);
    CHECK(wander.priority == brains::RulePriority{10});
    CHECK(wander.cooldown == brains::BrainTicks{5});

    const AIRule& giveUp = result.rules[1];
    CHECK(giveUp.name == "give up");
    CHECK(giveUp.action == RuleAction::DIE);
    CHECK(giveUp.priority == brains::RulePriority{-1});
}

TEST_CASE("AIRulesLoader names the rule and the word it does not understand", "[ai][rules]")
{
    const auto errorOf = [](const std::string& when, const std::string& action, const std::string& rest) {
        const LoadResult result = loadRules("[r]\nWHEN " + when + "\nDO " + action + "\n" + rest);
        REQUIRE_FALSE(result.success);
        REQUIRE(result.errors.size() == 1);
        return result.errors.front();
    };
    const std::string numbers = "PRIORITY 1\nCOOLDOWN 1\n";

    CHECK(errorOf("HUNGRY", "DIE", numbers) == "rule [r]: unknown condition 'HUNGRY'");
    CHECK(errorOf("IDLE", "SLEEP", numbers) == "rule [r]: unknown action 'SLEEP'");
    CHECK(errorOf("IDLE", "DIE ELSE DIE", numbers) == "rule [r]: unknown action 'DIE ELSE DIE'");
    CHECK(errorOf("IDLE OR WAITING", "DIE", numbers) == "rule [r]: expected AND in WHEN, found 'OR'");
    CHECK(errorOf("IDLE AND NOT", "DIE", numbers) == "rule [r]: NOT needs a condition after it");
    CHECK(errorOf("NOT NOT IDLE", "DIE", numbers) == "rule [r]: NOT needs a condition after it");
    CHECK(errorOf("NOT_WAITING", "DIE", numbers) == "rule [r]: unknown condition 'NOT_WAITING'");
    CHECK(errorOf("NOT UNIT_WITHIN 3", "ATTACK_UNIT", numbers) == "rule [r]: ATTACK_UNIT needs UNIT_WITHIN <cells> in WHEN");
    CHECK(errorOf("IDLE AND", "DIE", numbers) == "rule [r]: WHEN ends with AND");
    CHECK(errorOf("IDLE", "DIE", numbers + "CHANCE 5\n") == "rule [r]: unknown line 'CHANCE 5'");
    CHECK(errorOf("IDLE", "DIE", numbers + "CHANCE=5\n") == "rule [r]: line 'CHANCE=5' uses '=', write 'CHANCE 5'");
    CHECK(errorOf("IDLE", "DIE", numbers + "DO=\n") == "rule [r]: line 'DO=' uses '=', write KEY value");
    CHECK(errorOf("IDLE", "DIE", numbers + "DO DIE\n") == "rule [r]: DO is given twice");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY high\nCOOLDOWN 1\n") == "rule [r]: PRIORITY 'high' is not a whole number");
    CHECK(errorOf("IDLE", "ATTACK_UNIT", numbers) == "rule [r]: ATTACK_UNIT needs UNIT_WITHIN <cells> in WHEN");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY 1\nCOOLDOWN 1 TO 5\n") == "rule [r]: only a rule that is not about a worm can have a random COOLDOWN");
    CHECK(errorOf("IDLE", "CREATE_WORM", numbers) == "rule [r]: CREATE_WORM only goes with comparisons, not with conditions about a worm");
    CHECK(errorOf("WORM_COUNT <", "DIE", numbers) == "rule [r]: nothing to compare 'WORM_COUNT' with");
    CHECK(errorOf("WORM_COUNT < MANY", "DIE", numbers) == "rule [r]: unknown value 'MANY'");
    CHECK(errorOf("panic_mod IS TRUE", "DIE", numbers) == "rule [r]: variable 'panic_mod' is never SET");
    CHECK(errorOf("IDLE", "SET panic_mode", numbers) == "rule [r]: SET needs a variable in lower case and TRUE, FALSE or a number");
    CHECK(errorOf("IDLE", "SET PANIC TRUE", numbers) == "rule [r]: SET needs a variable in lower case and TRUE, FALSE or a number");
    CHECK(errorOf("WORM_COUNT < desired_worms", "CREATE_WORM", "PRIORITY 1\nCOOLDOWN 5 TO 1\n") == "rule [r]: COOLDOWN goes from the least to the most ticks");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY 1\nCOOLDOWN -1\n") == "rule [r]: COOLDOWN can not be negative");
    CHECK(errorOf("IDLE", "DIE", "PRIORITY 1\n") == "rule [r]: COOLDOWN is missing");
}

TEST_CASE("AIRulesLoader fails on a missing file or a file without rules", "[ai][rules]")
{
    CHECK_FALSE(loadRules("; nothing here\n").success);

    std::vector<AIRule> rules;
    std::vector<std::string> errors;
    CHECK_FALSE(AIRulesLoader().load("does_not_exist.ini", rules, errors));
    CHECK(errors.size() == 1);
}
