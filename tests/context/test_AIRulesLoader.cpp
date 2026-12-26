#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "context/AIRulesLoader.hpp"
#include "utils/cIniUtils.h"

using brains::AIRule;
using brains::RuleAction;
using brains::RuleCondition;

namespace {

const std::string META = "[Meta]\nname = test\n";

struct LoadResult {
    bool success = false;
    brains::AIRuleSet ruleSet;
    std::vector<AIRule>& rules = ruleSet.rules;
    std::vector<std::string> errors;
};

LoadResult loadFile(const std::string& contents)
{
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("d2tm_test_rules_" + std::to_string(timestamp) + ".brn");
    std::ofstream(path) << contents;

    LoadResult result;
    result.success = AIRulesLoader().load(path.string(), result.ruleSet, result.errors);
    std::filesystem::remove(path);
    return result;
}

LoadResult loadRules(const std::string& rules)
{
    return loadFile(META + rules);
}

} // namespace

TEST_CASE("AIRulesLoader reads every rule of the file in file order", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "; comment\n"
        "[Rule: wander]\nWHEN NOT waiting() AND idle()\nDO move_to_random_sandworm_cell()\nPRIORITY 10\nCOOLDOWN 5\n"
        "[Rule:give up]\n  WHEN\tidle()\nDO   die()\nPRIORITY -1\nCOOLDOWN 0\n");

    REQUIRE(result.success);
    REQUIRE(result.errors.empty());
    REQUIRE(result.rules.size() == 2);

    const AIRule& wander = result.rules[0];
    CHECK(wander.name == "wander");
    REQUIRE(wander.when.size() == 2);
    CHECK(std::get<RuleCondition>(wander.when[0].term) == RuleCondition::WAITING);
    CHECK(wander.when[0].negated);
    CHECK(std::get<RuleCondition>(wander.when[1].term) == RuleCondition::IDLE);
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
        const LoadResult result = loadRules("[Rule: r]\nWHEN " + when + "\nDO " + action + "\n" + rest);
        REQUIRE_FALSE(result.success);
        REQUIRE(result.errors.size() == 1);
        return result.errors.front();
    };
    const std::string numbers = "PRIORITY 1\nCOOLDOWN 1\n";

    CHECK(errorOf("hungry()", "die()", numbers) == "rule [r]: unknown condition 'hungry()'");
    CHECK(errorOf("IDLE", "die()", numbers) == "rule [r]: unknown condition 'IDLE'");
    CHECK(errorOf("idle", "die()", numbers) == "rule [r]: unknown condition 'idle'");
    CHECK(errorOf("Idle()", "die()", numbers) == "rule [r]: unknown condition 'Idle()'");
    CHECK(errorOf("worm_count()", "die()", numbers) == "rule [r]: unknown condition 'worm_count()'");
    CHECK(errorOf("idle()", "sleep()", numbers) == "rule [r]: unknown action 'sleep()'");
    CHECK(errorOf("idle()", "die", numbers) == "rule [r]: unknown action 'die'");
    CHECK(errorOf("idle()", "DIE", numbers) == "rule [r]: unknown action 'DIE'");
    CHECK(errorOf("idle()", "die() ELSE die()", numbers) == "rule [r]: unknown action 'die() ELSE die()'");
    CHECK(errorOf("idle() or waiting()", "die()", numbers) == "rule [r]: expected AND or OR in WHEN, found 'or'");
    CHECK(errorOf("idle() and waiting()", "die()", numbers) == "rule [r]: expected AND or OR in WHEN, found 'and'");
    CHECK(errorOf("idle() OR", "die()", numbers) == "rule [r]: WHEN ends with OR");
    CHECK(errorOf("OR idle()", "die()", numbers) == "rule [r]: expected a condition, found 'OR'");
    CHECK(errorOf("idle() OR AND waiting()", "die()", numbers) == "rule [r]: expected a condition, found 'AND'");
    CHECK(errorOf("idle() AND NOT OR waiting()", "die()", numbers) == "rule [r]: NOT needs a condition after it");
    CHECK(errorOf("unit_within(3) OR idle()", "attack_unit()", numbers) == "rule [r]: attack_unit() needs unit_within(<cells>) in WHEN");
    CHECK(errorOf("idle() AND NOT", "die()", numbers) == "rule [r]: NOT needs a condition after it");
    CHECK(errorOf("NOT NOT idle()", "die()", numbers) == "rule [r]: NOT needs a condition after it");
    CHECK(errorOf("(idle() AND waiting()", "die()", numbers) == "rule [r]: '(' is not closed");
    CHECK(errorOf("idle())", "die()", numbers) == "rule [r]: ')' without '('");
    CHECK(errorOf("()", "die()", numbers) == "rule [r]: expected a condition, found ')'");
    CHECK(errorOf("idle ()", "die()", numbers) == "rule [r]: no space allowed between 'idle' and '('");
    CHECK(errorOf("NOT (unit_within\t(3))", "die()", numbers) == "rule [r]: no space allowed between 'unit_within' and '('");
    CHECK(errorOf("worm_count () < 2", "die()", numbers) == "rule [r]: no space allowed between 'worm_count' and '('");
    CHECK(errorOf("idle()", "die ()", numbers) == "rule [r]: no space allowed between 'die' and '('");
    CHECK(errorOf("idle(3)", "die()", numbers) == "rule [r]: expected ')' after idle(");
    CHECK(errorOf("unit_within()", "die()", numbers) == "rule [r]: unit_within() needs a number of cells");
    CHECK(errorOf("NOT unit_within(3)", "attack_unit()", numbers) == "rule [r]: attack_unit() needs unit_within(<cells>) in WHEN");
    CHECK(errorOf("NOT (idle() AND unit_within(3))", "attack_unit()", numbers) == "rule [r]: attack_unit() needs unit_within(<cells>) in WHEN");
    CHECK(errorOf("idle() AND", "die()", numbers) == "rule [r]: WHEN ends with AND");
    CHECK(errorOf("idle()", "die()", numbers + "CHANCE 5\n") == "rule [r]: unknown line 'CHANCE 5'");
    CHECK(errorOf("idle()", "die()", numbers + "CHANCE=5\n") == "rule [r]: line 'CHANCE=5' uses '=', write 'CHANCE 5'");
    CHECK(errorOf("idle()", "die()", numbers + "DO=\n") == "rule [r]: line 'DO=' uses '=', write KEY value");
    CHECK(errorOf("idle()", "die()", numbers + "DO die()\n") == "rule [r]: DO is given twice");
    CHECK(errorOf("idle()", "die()", "PRIORITY high\nCOOLDOWN 1\n") == "rule [r]: PRIORITY 'high' is not a whole number");
    CHECK(errorOf("idle()", "attack_unit()", numbers) == "rule [r]: attack_unit() needs unit_within(<cells>) in WHEN");
    CHECK(errorOf("idle()", "die()", "PRIORITY 1\nCOOLDOWN 1 TO 5\n") == "rule [r]: only a rule that is not about a worm can have a random COOLDOWN");
    CHECK(errorOf("(idle())", "create_worm()", numbers) == "rule [r]: create_worm() only goes with comparisons, not with conditions about a worm");
    CHECK(errorOf("worm_count() <", "die()", numbers) == "rule [r]: nothing to compare 'worm_count()' with");
    CHECK(errorOf("worm_count() < MANY", "die()", numbers) == "rule [r]: unknown value 'MANY'");
    CHECK(errorOf("hungry() IS TRUE", "die()", numbers) == "rule [r]: unknown condition 'hungry()'");
    CHECK(errorOf("idle() IS", "die()", numbers) == "rule [r]: nothing to compare 'idle()' with");
    CHECK(errorOf("idle() IS TRUE", "create_worm()", numbers) == "rule [r]: create_worm() only goes with comparisons, not with conditions about a worm");
    CHECK(errorOf("NOT (panic_mod IS TRUE)", "die()", numbers) == "rule [r]: variable 'panic_mod' is not listed in [StateVariables]");
    CHECK(errorOf("idle()", "SET panic_mode TO TRUE", numbers) == "rule [r]: variable 'panic_mode' is not listed in [StateVariables]");
    const std::string setForm = "rule [r]: SET is written as SET <variable> TO <value>";
    CHECK(errorOf("idle()", "SET panic_mode", numbers) == setForm);
    CHECK(errorOf("idle()", "SET panic_mode TRUE", numbers) == setForm);
    CHECK(errorOf("idle()", "SET panic_mode TO", numbers) == setForm);
    CHECK(errorOf("idle()", "SET PANIC TO TRUE", numbers) == setForm);
    CHECK(errorOf("idle()", "SET panic_mode TO 1 2", numbers) == "rule [r]: SET needs one value or an expression with + - and * after TO, found '2' after it");
    CHECK(errorOf("idle()", "SET panic_mode TO 4 / 2", numbers) == "rule [r]: there is no division, only + - and *");
    CHECK(errorOf("idle()", "SET panic_mode TO 4 +", numbers) == "rule [r]: expected a value after '+'");
    CHECK(errorOf("idle()", "SET panic_mode TO 4 * (2 + 1", numbers) == "rule [r]: '(' is not closed");
    CHECK(errorOf("idle()", "SET panic_mode TO (4 5)", numbers) == "rule [r]: expected '+', '-', '*' or ')', found '5'");
    CHECK(errorOf("idle()", "SET panic_mode TO 1 + idle()", numbers) == "rule [r]: a function about a worm can not be used in arithmetic");
    CHECK(errorOf("money() + 5", "die()", numbers) == "rule [r]: unknown condition 'money()'");
    CHECK(errorOf("money() + 5 5 < 1", "create_worm()", numbers) == "rule [r]: expected < > IS or an operator after 'money() + 5', found '5'");
    CHECK(errorOf("(money() + 5) <", "create_worm()", numbers) == "rule [r]: nothing to compare '(money() + 5)' with");
    CHECK(errorOf("1 < 2 * (money()", "create_worm()", numbers) == "rule [r]: '(' is not closed");
    CHECK(errorOf("worm_count() < desired_worms()", "create_worm()", "PRIORITY 1\nCOOLDOWN 5 TO 1\n") == "rule [r]: COOLDOWN goes from the least to the most ticks");
    CHECK(errorOf("idle()", "die()", "PRIORITY 1\nCOOLDOWN -1\n") == "rule [r]: COOLDOWN can not be negative");
    CHECK(errorOf("idle()", "die()", "PRIORITY 1\n") == "rule [r]: COOLDOWN is missing");
}

TEST_CASE("AIRulesLoader reads THROTTLE of a rule that is not about a worm, and rejects mistakes in it", "[ai][rules]")
{
    const std::string when = "worm_count() < desired_worms()";
    const auto errorOf = [](const std::string& when, const std::string& action, const std::string& rest) {
        const LoadResult result = loadRules("[Rule: r]\nWHEN " + when + "\nDO " + action + "\n" + rest);
        REQUIRE_FALSE(result.success);
        REQUIRE(result.errors.size() == 1);
        return result.errors.front();
    };
    const LoadResult loaded = loadRules("[Rule: r]\nWHEN " + when + "\nDO create_worm()\nPRIORITY 1\nCOOLDOWN 2\nTHROTTLE 7\n");
    REQUIRE(loaded.success);
    CHECK(std::to_underlying(loaded.rules[0].throttle) == 7);

    const LoadResult without = loadRules("[Rule: r]\nWHEN " + when + "\nDO create_worm()\nPRIORITY 1\nCOOLDOWN 2\n");
    REQUIRE(without.success);
    CHECK(std::to_underlying(without.rules[0].throttle) == 0);

    CHECK(errorOf(when, "create_worm()", "PRIORITY 1\nCOOLDOWN 1\nTHROTTLE often\n") == "rule [r]: THROTTLE 'often' is not a whole number");
    CHECK(errorOf(when, "create_worm()", "PRIORITY 1\nCOOLDOWN 1\nTHROTTLE -1\n") == "rule [r]: THROTTLE can not be negative");
    const LoadResult worm = loadRules("[Rule: r]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\nTHROTTLE 5\n");
    CHECK(worm.success); // accepted: the runner ignores it for a rule about a worm
}

TEST_CASE("AIRulesLoader lets attack_unit() only follow a unit_within() that must hold", "[ai][rules]")
{
    const auto loads = [](const std::string& when) {
        return loadRules("[StateVariables]\nflag = FALSE\n"
                         "[Rule: r]\nWHEN " + when + "\nDO attack_unit()\nPRIORITY 1\nCOOLDOWN 1\n").success;
    };

    CHECK(loads("unit_within(3) IS TRUE"));
    CHECK(loads("TRUE IS unit_within(3)"));
    CHECK(loads("unit_within(3) IS 1"));
    CHECK(loads("NOT unit_within(3) IS FALSE"));
    CHECK(loads("idle() AND (unit_within(3) IS TRUE)"));

    CHECK_FALSE(loads("unit_within(3) IS FALSE"));
    CHECK_FALSE(loads("FALSE IS unit_within(3)"));
    CHECK_FALSE(loads("NOT unit_within(3) IS TRUE"));
    CHECK_FALSE(loads("NOT (unit_within(3) IS TRUE)"));
    CHECK_FALSE(loads("unit_within(3) IS flag"));
    CHECK_FALSE(loads("unit_within(3) IS idle()"));
    CHECK_FALSE(loads("unit_within(3) < TRUE"));
}

TEST_CASE("AIRulesLoader reads [Meta] and [StateVariables]", "[ai][rules]")
{
    const LoadResult result = loadFile(
        "[Meta]\nname = \"Sandworm Classic\"\n"
        "[StateVariables]\neat_count = 0\npanic_mode = TRUE\n"
        "[Rule: r]\nWHEN eat_count < 1\nDO SET panic_mode TO FALSE\nPRIORITY 1\nCOOLDOWN 1\n");

    REQUIRE(result.success);
    CHECK(result.ruleSet.name == "Sandworm Classic");
    REQUIRE(result.ruleSet.stateVariables.size() == 2);
    CHECK(std::get<brains::ScriptValue>(result.ruleSet.stateVariables.at("eat_count")) == brains::ScriptValue{0});
    CHECK(std::get<brains::ScriptValue>(result.ruleSet.stateVariables.at("panic_mode")) == brains::ScriptValue{1});
}

TEST_CASE("AIRulesLoader accepts functions as values", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "[StateVariables]\ndesired_worms = desired_worms()\nalive = worm_count()\n"
        "[Rule: a]\nWHEN worm_count() < desired_worms\nDO SET desired_worms TO desired_worms()\nPRIORITY 1\nCOOLDOWN 1\n"
        "[Rule: b]\nWHEN alive IS 1\nDO SET alive TO unit_within(8)\nPRIORITY 1\nCOOLDOWN 1\n");

    REQUIRE(result.success);
    CHECK(result.rules[0].isGameRule());
    CHECK_FALSE(result.rules[1].isGameRule()); // a function about a worm after TO
    CHECK(result.rules[1].unitRange == brains::Cells{8});
}

TEST_CASE("AIRulesLoader rejects a wrong use of a function about the player", "[ai][rules]")
{
    const auto loads = [](const std::string& when) {
        return loadRules("[Rule: r]\nWHEN " + when + "\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n").success;
    };

    CHECK(loads("spice_within_radius(8) < 10"));
    CHECK_FALSE(loads("money()"));
    CHECK_FALSE(loads("money(3) < 10"));
    CHECK_FALSE(loads("spice_within_radius() < 10"));
    CHECK_FALSE(loads("spice_within_radius(-1) < 10"));
    CHECK_FALSE(loads("spice_within_radius(far) < 10"));
}

TEST_CASE("AIRulesLoader reads the functions about buildings and units", "[ai][rules]")
{
    const auto loads = [](const std::string& when) {
        return loadRules("[Rule: r]\nWHEN " + when + "\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n").success;
    };

    CHECK(loads("count_building(REFINERY) < 2 AND count_unit(HARVESTER) < 2"));
    CHECK(loads("construction_yard_idle() AND NOT is_building_structure(WINDTRAP)"));
    CHECK(loads("lost_structure_count(WINDTRAP) < 1 AND structure_awaiting_placement(WINDTRAP)"));
    CHECK(loads("NOT enemy_detected()"));
    CHECK(loads("NOT enemy_base_found()"));
    CHECK(loads("factory_idle(WOR) AND NOT is_training_unit(TROOPER) IS FALSE"));
    CHECK(loads("can_afford_entity(WINDTRAP) AND can_afford_entity(TRIKE) IS TRUE"));
    CHECK(loads("factory_idle(HIGHTECH) AND NOT is_training_unit(CARRYALL) AND NOT is_training_unit(ORNITHOPTER)"));
    CHECK_FALSE(loads("count_building(REFINERY)"));
    CHECK_FALSE(loads("count_building(TRIKE) < 2"));
    CHECK_FALSE(loads("count_unit(WINDTRAP) < 2"));
    CHECK_FALSE(loads("count_unit() < 2"));
    CHECK_FALSE(loads("factory_idle(STARPORT)"));
    CHECK_FALSE(loads("construction_yard_idle(CONSTYARD)"));
    CHECK_FALSE(loads("lost_structure_count(TRIKE) < 1"));
    CHECK(loads("power_balance() < power_drain(PALACE)"));
    CHECK_FALSE(loads("power_drain(TRIKE) < 1"));
    CHECK_FALSE(loads("power_balance() < power_drain()"));
    CHECK(loads("structure_awaiting_placement(WINDTRAP) AND NOT structure_awaiting_placement(RADAR)"));
    CHECK_FALSE(loads("structure_awaiting_placement()"));
    CHECK_FALSE(loads("structure_awaiting_placement(NOTHING)"));
    CHECK_FALSE(loads("structure_awaiting_placement(TRIKE)"));
    CHECK_FALSE(loads("enemy_detected(1)"));
    CHECK(loads("can_build_entity(RADAR) AND NOT can_build_entity(LAUNCHER)"));
    CHECK(loads("game_time() > 2 * (build_time(TANK, 125) + 600)"));
    CHECK(loads("upgrade_available(LAUNCHER) AND NOT upgrade_available(ROCKETTURRET) IS TRUE"));
    CHECK(loads("special_available(DEATHHAND) AND NOT special_ready(deathhand)"));
    CHECK_FALSE(loads("special_available(NOTHING)"));
    CHECK_FALSE(loads("special_ready()"));
    CHECK_FALSE(loads("special_ready(1)"));
    CHECK(loads("army_size() > 10 AND idle_army_count() > 3"));
    CHECK_FALSE(loads("army_size(TANK) > 1"));
    CHECK_FALSE(loads("idle_army_count(1) > 1"));
    CHECK(loads("game_time() > 6000 AND count_unit(TANK) < 5"));
    CHECK_FALSE(loads("game_time(1) > 6000"));
    CHECK(loads("mission_level() > 3 AND count_unit(TANK) < 5"));
    CHECK_FALSE(loads("mission_level(1) > 3"));
    CHECK_FALSE(loads("can_afford_entity(NOTHING)"));
    CHECK_FALSE(loads("can_build_entity(NOTHING)"));
    CHECK_FALSE(loads("can_build_entity()"));
    CHECK_FALSE(loads("build_time(TANK) < 1"));
    CHECK_FALSE(loads("build_time(RADAR, 100) < 1"));
    CHECK_FALSE(loads("build_time(TANK, -1) < 1"));
    CHECK_FALSE(loads("upgrade_available(NOTHING)"));
    CHECK(loads("upgrade_available(HITECH_ORNI) AND NOT is_upgrading(HITECH_ORNI) AND NOT upgrade_applied(hitech_orni)"));
    CHECK_FALSE(loads("is_upgrading(ORNITHOPTER)"));
    CHECK_FALSE(loads("upgrade_applied()"));
    CHECK_FALSE(loads("can_build_entity(HITECH_ORNI)"));
}

TEST_CASE("AIRulesLoader rejects wrong sections", "[ai][rules]")
{
    const std::string rule = "[Rule: r]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n";
    const auto errorOf = [](const std::string& contents) {
        const LoadResult result = loadFile(contents);
        REQUIRE_FALSE(result.success);
        REQUIRE(result.errors.size() == 1);
        return result.errors.front();
    };

    CHECK(errorOf(META + rule + "[Wander]\n") == "unknown section [Wander], a rule is written as [Rule: <name>] and a squad template as [SquadTemplate: <name>]");
    CHECK(errorOf(META + rule + "[Rule:]\n") == "unknown section [Rule:], a rule is written as [Rule: <name>] and a squad template as [SquadTemplate: <name>]");
    CHECK(errorOf(META + rule + "[rule: x]\n") == "unknown section [rule: x], a rule is written as [Rule: <name>] and a squad template as [SquadTemplate: <name>]");
    CHECK(errorOf(rule) == "section [Meta] is missing");
    CHECK(errorOf("[Meta]\n" + rule) == "section [Meta]: name is missing");
    CHECK(errorOf(META + "think_interval = 1\n" + rule) == "section [Meta]: unknown name 'think_interval'");
    CHECK(errorOf(META + "speed = 2\n" + rule) == "section [Meta]: unknown name 'speed'");
    CHECK(errorOf(META + "speed 2\n" + rule) == "section [Meta]: line 'speed 2' is not 'name = value'");
    CHECK(errorOf(META + "[StateVariables]\neat_count 0\n" + rule) == "section [StateVariables]: line 'eat_count 0' is not 'name = value'");
    CHECK(errorOf(META + "[StateVariables]\nEatCount = 0\n" + rule) == "section [StateVariables]: 'EatCount' is not a variable name in lower case");
    const std::string startValue = "section [StateVariables]: 'eat_count' needs TRUE, FALSE, a number or a function that is not about a worm";
    CHECK(errorOf(META + "[StateVariables]\neat_count = many\n" + rule) == startValue);
    CHECK(errorOf(META + "[StateVariables]\neat_count = idle()\n" + rule) == startValue);
    CHECK(errorOf(META + "[StateVariables]\neat_count = worm_count ()\n" + rule) == startValue);
}

TEST_CASE("AIRulesLoader fails on a missing file or a file without rules", "[ai][rules]")
{
    CHECK_FALSE(loadFile("; nothing here\n").success);
    CHECK(loadRules("; no rules\n").success);

    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    CHECK_FALSE(AIRulesLoader().load("does_not_exist.ini", rules, errors));
    CHECK(errors.size() == 1);
}

TEST_CASE("AIRulesLoader reads train_unit, build_structure and place_structure", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "[Rule: a]\nWHEN money() < 5\nDO train_unit(HARVESTER)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: b]\nWHEN money() < 5\nDO build_structure(REFINERY)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: c]\nWHEN money() < 5\nDO place_structure()\nPRIORITY 1\nCOOLDOWN 0\n");

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::TRAIN_UNIT);
    CHECK(result.rules[0].unit == unitTypeID::HARVESTER);
    CHECK(result.rules[1].action == RuleAction::BUILD_STRUCTURE);
    CHECK(result.rules[1].structure == structureID::REFINERY);
    CHECK(result.rules[2].action == RuleAction::PLACE_STRUCTURE);
    CHECK(result.rules[2].isGameRule());
}

TEST_CASE("AIRulesLoader refuses build actions without a known thing, or about a worm", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO train_unit()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO train_unit(REFINERY)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO build_structure(HARVESTER)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO build_structure(REFINERY)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads the actions and sensors about a squad", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "[Rule: a]\nWHEN squad_size(1) < 2 AND 0 < idle_unit_count(TRIKE)\nDO assign_unit(TRIKE)\nSQUAD 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: b]\nWHEN NOT squad_has_target(1)\nDO select_squad_target(RANDOM_CELL)\nSQUAD 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: c]\nWHEN squad_arrived(1)\nDO move_squad()\nSQUAD 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: d]\nWHEN squad_arrived(1)\nDO release_squad()\nSQUAD 2\nPRIORITY 1\nCOOLDOWN 0\n");

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::ASSIGN_UNIT);
    CHECK(result.rules[0].unit == unitTypeID::TRIKE);
    CHECK(result.rules[0].squad == brains::SquadId{1});
    CHECK(result.rules[1].squadTarget == brains::SquadTarget::RANDOM_CELL);
    CHECK(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO select_squad_target(ENEMY)\nSQUAD 1\nPRIORITY 1\nCOOLDOWN 0\n").rules[0].squadTarget == brains::SquadTarget::ENEMY);
    CHECK(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO select_squad_target(ANY_ENEMY)\nSQUAD 1\nPRIORITY 1\nCOOLDOWN 0\n").rules[0].squadTarget == brains::SquadTarget::ANY_ENEMY);
    CHECK(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO select_squad_target(ENEMY_STRUCTURE)\nSQUAD 1\nPRIORITY 1\nCOOLDOWN 0\n").rules[0].squadTarget == brains::SquadTarget::ENEMY_STRUCTURE);
    CHECK(result.rules[2].action == RuleAction::MOVE_SQUAD);
    CHECK(result.rules[3].squad == brains::SquadId{2});
    CHECK(result.rules[3].isGameRule());
}

TEST_CASE("AIRulesLoader refuses a squad action without SQUAD, or SQUAD without a squad action", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO move_squad()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO move_squad()\nSQUAD x" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO place_structure()\nSQUAD 1" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO move_squad()\nSQUAD 1" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO select_squad_target(NOWHERE)\nSQUAD 1" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_arrived(1)\nDO assign_unit(REFINERY)\nSQUAD 1" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_size(TRIKE) < 1\nDO move_squad()\nSQUAD 1" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle_unit_count(1) < 1\nDO move_squad()\nSQUAD 1" + tail).success);
}

namespace {

const std::string TEMPLATES =
    "[SquadTemplate: Harvester_Escort]\ncomposition = TANK:2, TROOPER:2\n"
    "[SquadTemplate: Raiders]\ncomposition = SIEGETANK:1\n";

const std::string TAIL = "\nPRIORITY 1\nCOOLDOWN 0\n";

}

TEST_CASE("AIRulesLoader reads squad templates, each with a squad number of its own", "[ai][rules][squad]")
{
    const LoadResult result = loadRules(TEMPLATES);

    REQUIRE(result.success);
    REQUIRE(result.ruleSet.squadTemplates.size() == 2);
    const brains::SquadTemplate& escort = result.ruleSet.squadTemplates[0];
    CHECK(escort.name == "Harvester_Escort");
    CHECK(escort.composition.squad == brains::FIRST_TEMPLATE_SQUAD);
    REQUIRE(escort.composition.slots.size() == 2);
    CHECK(escort.composition.slots[0].unit == unitTypeID::TANK);
    CHECK(escort.composition.slots[0].count == brains::UnitCount{2});
    CHECK(escort.composition.slots[1].unit == unitTypeID::TROOPER);
    CHECK(result.ruleSet.squadTemplates[1].composition.squad == brains::SquadId{1001});
}

TEST_CASE("AIRulesLoader lets a rule call a squad by its template name, also from further up in the file", "[ai][rules][squad]")
{
    const LoadResult result = loadRules(
        "[StateVariables]\nescort_size = squad_size(Harvester_Escort)\n"
        "[Rule: a]\nWHEN squad_size(Harvester_Escort) < 4\nDO assign_unit(TANK)\nSQUAD Harvester_Escort" + TAIL + TEMPLATES);

    REQUIRE(result.success);
    CHECK(result.rules[0].squad == brains::FIRST_TEMPLATE_SQUAD);
    const auto& comparison = std::get<brains::Comparison>(result.rules[0].when[0].term);
    const auto& size = std::get<brains::PlayerValue>(comparison.left);
    CHECK(std::get<brains::SquadId>(size.argument) == brains::FIRST_TEMPLATE_SQUAD);
}

TEST_CASE("AIRulesLoader keeps squads with a number working", "[ai][rules][squad]")
{
    const LoadResult result = loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_size(2) < 4\nDO move_squad()\nSQUAD 2" + TAIL);

    REQUIRE(result.success);
    CHECK(result.rules[0].squad == brains::SquadId{2});
    CHECK_FALSE(result.rules[0].composition.has_value());
}

TEST_CASE("AIRulesLoader fills in SQUAD EACH_TEMPLATE and THIS_SQUAD for every template", "[ai][rules][squad]")
{
    const LoadResult result = loadRules(TEMPLATES +
        "[Rule: Train]\nWHEN NOT squad_complete(THIS_SQUAD) AND squad_size(THIS_SQUAD) < 9\nDO train_missing_unit()\nSQUAD EACH_TEMPLATE" + TAIL);

    REQUIRE(result.success);
    REQUIRE(result.rules.size() == 2);
    CHECK(result.rules[0].name == "Train (Harvester_Escort)");
    CHECK(result.rules[0].action == RuleAction::TRAIN_MISSING_UNIT);
    CHECK(result.rules[0].squad == brains::FIRST_TEMPLATE_SQUAD);
    CHECK(result.rules[1].name == "Train (Raiders)");
    REQUIRE(result.rules[1].composition.has_value());
    CHECK(result.rules[1].composition->slots[0].unit == unitTypeID::SIEGETANK);

    const auto& complete = std::get<brains::Comparison>(result.rules[1].when[0].term);
    const auto& value = std::get<brains::PlayerValue>(complete.left);
    CHECK(value.sensor == brains::PlayerSensor::SQUAD_COMPLETE);
    CHECK(std::get<brains::SquadComposition>(value.argument).squad == brains::SquadId{1001});
    CHECK(result.rules[0].when[0].negated);
}

TEST_CASE("AIRulesLoader refuses a broken squad template", "[ai][rules][squad]")
{
    CHECK_FALSE(loadRules("[SquadTemplate: A]\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition =\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = TANK\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = TANK:0\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = TANK:x\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = COMBAT_TANK:2\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = TANK:1, TANK:2\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = TANK:1\n[SquadTemplate:  A]\ncomposition = TANK:1\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: 7]\ncomposition = TANK:1\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate: THIS_SQUAD]\ncomposition = TANK:1\n").success);
    CHECK_FALSE(loadRules("[SquadTemplate:]\ncomposition = TANK:1\n").success);
    // later steps: not read yet
    CHECK_FALSE(loadRules("[SquadTemplate: A]\ncomposition = TANK:1\nengage_policy = HOLD\n").success);
}

TEST_CASE("AIRulesLoader refuses a template squad that is not there, or used where it does not fit", "[ai][rules][squad]")
{
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_size(Nobody) < 1\nDO move_squad()\nSQUAD 1" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_arrived(1)\nDO move_squad()\nSQUAD Nobody" + TAIL).success);
    // numbers from 1000 belong to the templates
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_arrived(1000)\nDO move_squad()\nSQUAD 1" + TAIL).success);
    // the new functions and actions need a template
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_complete(1)\nDO move_squad()\nSQUAD 1" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_arrived(1)\nDO train_missing_unit()\nSQUAD 1" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_arrived(1)\nDO assign_missing_unit()" + TAIL).success);
    // THIS_SQUAD without a SQUAD
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN squad_complete(THIS_SQUAD)\nDO place_structure()" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN idle()\nDO train_missing_unit()\nSQUAD Raiders" + TAIL).success);
}

TEST_CASE("AIRulesLoader reads unassigned_unit_count() and can_assemble_squad()", "[ai][rules][squad]")
{
    const LoadResult result = loadRules(TEMPLATES +
        "[Rule: a]\nWHEN can_assemble_squad(Raiders) AND 1 < unassigned_unit_count(TANK)\nDO assign_missing_unit()\nSQUAD Raiders" + TAIL);

    REQUIRE(result.success);
    const auto& assemble = std::get<brains::Comparison>(result.rules[0].when[0].term);
    const auto& value = std::get<brains::PlayerValue>(assemble.left);
    CHECK(value.sensor == brains::PlayerSensor::CAN_ASSEMBLE_SQUAD);
    CHECK(std::get<brains::SquadComposition>(value.argument).squad == brains::SquadId{1001});
    const auto& count = std::get<brains::Comparison>(result.rules[0].when[1].term);
    const auto& unassigned = std::get<brains::PlayerValue>(count.right);
    CHECK(unassigned.sensor == brains::PlayerSensor::UNASSIGNED_UNIT_COUNT);
    CHECK(std::get<unitTypeID>(unassigned.argument) == unitTypeID::TANK);

    // THIS_SQUAD works too
    CHECK(loadRules(TEMPLATES + "[Rule: a]\nWHEN can_assemble_squad(THIS_SQUAD)\nDO assign_missing_unit()\nSQUAD EACH_TEMPLATE" + TAIL).success);
}

TEST_CASE("AIRulesLoader refuses the unit and squad functions with the wrong argument", "[ai][rules][squad]")
{
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN can_assemble_squad(1)\nDO place_structure()" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN can_assemble_squad(Nobody)\nDO place_structure()" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN can_assemble_squad(TANK)\nDO place_structure()" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN 1 < unassigned_unit_count(Raiders)\nDO place_structure()" + TAIL).success);
    CHECK_FALSE(loadRules(TEMPLATES + "[Rule: a]\nWHEN 1 < unassigned_unit_count(REFINERY)\nDO place_structure()" + TAIL).success);
}

TEST_CASE("AIRulesLoader reads squad_size() of a unit type", "[ai][rules][squad]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN squad_size(2, TANK) < 1\nDO place_structure()" + tail);

    REQUIRE(result.success);
    const auto& count = std::get<brains::PlayerValue>(std::get<brains::Comparison>(result.rules[0].when[0].term).left);
    CHECK(count.sensor == brains::PlayerSensor::SQUAD_UNIT_COUNT);
    CHECK(std::get<brains::SquadUnit>(count.argument).squad == brains::SquadId{2});
    CHECK(std::get<brains::SquadUnit>(count.argument).unit == unitTypeID::TANK);

    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_size(2, NOTHING) < 1\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_size(Nobody, TANK) < 1\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN squad_has_target(2, TANK)\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads chance() with two whole numbers, the first not above the second", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[StateVariables]\nroll = 0\n[Rule: a]\nWHEN roll IS 0\nDO SET roll TO chance(1, 100)" + tail);

    REQUIRE(result.success);
    const auto& value = std::get<brains::PlayerValue>(result.rules[0].assignment->value);
    CHECK(value.sensor == brains::PlayerSensor::CHANCE);
    CHECK(std::get<brains::NumberRange>(value.argument).least == 1);
    CHECK(std::get<brains::NumberRange>(value.argument).most == 100);

    CHECK(loadRules("[Rule: a]\nWHEN chance(3, 3) < 5\nDO place_structure()" + tail).success);
    CHECK(loadRules("[Rule: a]\nWHEN chance(-5,5) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(5, 1) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(a, 3) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(1) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance() < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(1, 2, 3) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(1, 2)\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads alarm_ticks_left() of an alarm", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[StateVariables]\nbase_attacked = FALSE\n[Rule: a]\nWHEN base_attacked IS 1 AND alarm_ticks_left(base_attacked) < 200\nDO SET base_attacked TO FALSE" + tail);

    REQUIRE(result.success);
    CHECK(loadRules("[Rule: a]\nWHEN alarm_ticks_left(unit_attacked) > 0 + 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_left(threat_cell) > 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_left(foo) > 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_left() > 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_left(base_attacked)\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads the [Alarms] section", "[ai][rules]")
{
    const std::string rule = "[Rule: a]\nWHEN money() < 5\nDO place_structure()\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Alarms]\nbase_attacked = 100\nunit_attacked = 7\n" + rule);

    REQUIRE(result.success);
    CHECK(result.ruleSet.alarmTicks.at("base_attacked") == 100);
    CHECK(result.ruleSet.alarmTicks.at("unit_attacked") == 7);
    CHECK_FALSE(result.ruleSet.alarmTicks.contains("harvester_attacked"));

    CHECK(loadRules(rule).ruleSet.alarmTicks.empty());
    CHECK_FALSE(loadRules("[Alarms]\nbase_attacked = 0\n" + rule).success);
    CHECK_FALSE(loadRules("[Alarms]\nbase_attacked = x\n" + rule).success);
    CHECK_FALSE(loadRules("[Alarms]\nthreat_cell = 5\n" + rule).success);
    CHECK_FALSE(loadRules("[Alarms]\nfoo = 5\n" + rule).success);
}

TEST_CASE("AIRulesLoader reads alarm_ticks_since() of an alarm", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN alarm_ticks_since(base_attacked) < 50\nDO place_structure()" + tail);

    REQUIRE(result.success);
    const auto& comparison = std::get<brains::Comparison>(result.rules[0].when[0].term);
    CHECK(std::get<brains::PlayerValue>(comparison.left).sensor == brains::PlayerSensor::ALARM_TICKS_SINCE);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_since(threat_cell) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_since(foo) < 5\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN alarm_ticks_since() < 5\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads start_upgrade() for every upgrade type", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN idle_unit_count(TRIKE) < 1\nDO start_upgrade(HEAVYFCTRY_LAUNCHER)" + tail);

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::START_UPGRADE);
    CHECK(result.rules[0].upgrade == upgradeTypeID::HEAVYFCTRY_LAUNCHER);
    CHECK(result.rules[0].isGameRule());

    for (const char *name : {"CONSTYARD_SLAB4", "CONSTYARD_RTURRET", "LIGHTFCTRY_QUAD", "HEAVYFCTRY_MVC", "HEAVYFCTRY_LAUNCHER",
                             "HEAVYFCTRY_SIEGETANK", "HITECH_ORNI", "WOR_TROOPERS", "BARRACKS_INFANTRY", "HEAVYFCTRY_SONICTANK",
                             "HEAVYFCTRY_DEVIATOR", "HEAVYFCTRY_DEVASTATOR", "WOR_SARDAUKARS", "WOR_SARDAUKAR", "WOR_HARKONNEN_TROOPERS", "WOR_HARKONNEN_GUNNERS"}) {
        INFO(name);
        const LoadResult each = loadRules(std::string("[Rule: a]\nWHEN money() > 0\nDO start_upgrade(") + name + ")" + tail);
        REQUIRE(each.success);
        CHECK(each.rules[0].upgrade == cIniUtils::findUpgradeType(name));
    }

    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() > 0\nDO start_upgrade(FOO)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() > 0\nDO start_upgrade(LAUNCHER)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() > 0\nDO start_upgrade()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO start_upgrade(HITECH_ORNI)" + tail).success);
}

TEST_CASE("AIRulesLoader reads launch_special() with and without a target", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const auto read = [&](const std::string &call) {
        return loadRules("[Rule: a]\nWHEN money() > 0\nDO " + call + tail);
    };

    const LoadResult result = read("launch_special(deathhand)");
    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::LAUNCH_SPECIAL);
    CHECK(result.rules[0].launch->special == brains::SpecialType::DEATHHAND);
    CHECK(std::get<brains::SpecialTarget>(result.rules[0].launch->target) == brains::SpecialTarget::ENEMY);
    CHECK(result.rules[0].isGameRule());

    CHECK(std::get<brains::SpecialTarget>(read("launch_special(DEATHHAND, ENEMY_UNIT)").rules[0].launch->target) == brains::SpecialTarget::ENEMY_UNIT);
    CHECK(std::get<brains::SpecialTarget>(read("launch_special(DEATHHAND,ENEMY_STRUCTURE)").rules[0].launch->target) == brains::SpecialTarget::ENEMY_STRUCTURE);
    CHECK(read("launch_special(DEATHHAND, 130)").success);
    CHECK(read("launch_special(DEATHHAND, threat_cell)").success);

    CHECK_FALSE(read("launch_special()").success);
    CHECK_FALSE(read("launch_special(NUKE)").success);
    for (const std::string& arriving : {"SABOTEUR", "FREMEN"}) {
        const LoadResult refused = read("launch_special(" + arriving + ")");
        REQUIRE(refused.errors.size() == 1);
        CHECK(refused.errors.front() == "rule [a]: launch_special() only fires DEATHHAND: the saboteur and the fremen arrive by themselves");
    }
    CHECK_FALSE(read("launch_special(DEATHHAND, -1)").success);
    CHECK_FALSE(read("launch_special(DEATHHAND, ENEMY, 3)").success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO launch_special(DEATHHAND)" + tail).success);
}

TEST_CASE("AIRulesLoader reads starport_accepts_orders() and order_from_starport()", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN starport_accepts_orders()\nDO order_from_starport(SIEGETANK)" + tail);

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::ORDER_FROM_STARPORT);
    CHECK(result.rules[0].unit == unitTypeID::SIEGETANK);
    CHECK(result.rules[0].isGameRule());

    CHECK_FALSE(loadRules("[Rule: a]\nWHEN starport_accepts_orders()\nDO order_from_starport(FOO)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN starport_accepts_orders()\nDO order_from_starport(REFINERY)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN starport_accepts_orders()\nDO order_from_starport()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO order_from_starport(TANK)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN starport_accepts_orders(TANK)\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads the shipped SkirmishRules.brn without errors", "[ai][rules]")
{
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    CHECK(AIRulesLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/brn/SkirmishRules.brn", rules, errors));
    CHECK(errors.empty());
}

TEST_CASE("AIRulesLoader reads the shipped skirmish rules of every house without errors", "[ai][rules]")
{
    for (const char* house : {"Atreides", "Harkonnen", "Ordos", "Sardaukar"}) {
        brains::AIRuleSet rules;
        std::vector<std::string> errors;
        const std::string file = std::string("SkirmishRules") + house + ".brn";
        CHECK(AIRulesLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/brn/" + file, rules, errors));
        for (const std::string& error : errors) {
            UNSCOPED_INFO(file << ": " << error);
        }
        CHECK(errors.empty());
    }
}

TEST_CASE("AIRulesLoader reads the shipped SteeringRules.brn without errors", "[ai][rules]")
{
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    CHECK(AIRulesLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/brn/SteeringRules.brn", rules, errors));
    CHECK(errors.empty());
}

TEST_CASE("AIRulesLoader reads pause() with a whole number of ticks or chance(), never below 0", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(10)" + tail);

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::PAUSE);
    CHECK(result.rules[0].isGameRule());
    CHECK(std::get<brains::ScriptValue>(*result.rules[0].pauseTicks) == brains::ScriptValue{10});

    const LoadResult random = loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(chance(0, 24))" + tail);
    REQUIRE(random.success);
    CHECK(std::get<brains::PlayerValue>(*random.rules[0].pauseTicks).sensor == brains::PlayerSensor::CHANCE);

    CHECK(loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(0)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(-1)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO pause()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(5 5)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(chance(-1, 3))" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() < 5\nDO pause(money())" + tail).success);
    CHECK_FALSE(loadRules("[StateVariables]\nx = 3\n[Rule: a]\nWHEN money() < 5\nDO pause(x)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO pause(5)" + tail).success);
}

namespace {

// the shipped SkirmishRules.brn with one piece of it replaced
LoadResult loadSkirmishRulesWith(const std::string& from, const std::string& to)
{
    std::ifstream file(std::string(D2TM_SOURCE_DIR) + "/resources/bin/brn/SkirmishRules.brn");
    std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const std::size_t at = contents.find(from);
    REQUIRE(at != std::string::npos);
    contents.replace(at, from.size(), to);
    return loadFile(contents);
}

bool mentions(const std::vector<std::string>& errors, const std::string& text)
{
    return std::ranges::any_of(errors, [&text](const std::string& error) {
        return error.find(text) != std::string::npos;
    });
}

}

TEST_CASE("AIRulesLoader reads the shipped SkirmishRules.brn as the rules the skirmish brain needs", "[ai][rules]")
{
    const LoadResult result = loadSkirmishRulesWith("", "");
    REQUIRE(result.success);
    CHECK(result.ruleSet.name == "Skirmish");
    CHECK(result.ruleSet.stateVariables.contains("started"));
    CHECK(result.ruleSet.stateVariables.contains("starport_roll"));
    for (const AIRule& rule : result.rules) {
        CHECK(rule.isGameRule());
    }
}

TEST_CASE("AIRulesLoader names the rule of a mistake in SkirmishRules.brn", "[ai][rules]")
{
    const LoadResult backwards = loadSkirmishRulesWith("pause(chance(0, 24))", "pause(chance(24, 0))");
    CHECK_FALSE(backwards.success);
    CHECK(mentions(backwards.errors, "Start_Pause"));

    const LoadResult negative = loadSkirmishRulesWith("pause(chance(0, 24))", "pause(chance(-1, 24))");
    CHECK_FALSE(negative.success);
    CHECK(mentions(negative.errors, "Start_Pause"));

    const LoadResult unknownUnit = loadSkirmishRulesWith("order_from_starport(QUAD)", "order_from_starport(QAUD)");
    CHECK_FALSE(unknownUnit.success);
    CHECK(mentions(unknownUnit.errors, "QAUD"));

    const LoadResult unlistedVariable = loadSkirmishRulesWith("starport_roll = 100", "starport_dice = 100");
    CHECK_FALSE(unlistedVariable.success);
    CHECK(mentions(unlistedVariable.errors, "starport_roll"));

    const LoadResult noCooldown = loadSkirmishRulesWith("PRIORITY 6\nCOOLDOWN 14", "PRIORITY 6");
    CHECK_FALSE(noCooldown.success);
    CHECK(mentions(noCooldown.errors, "Starport_Roll"));
}

TEST_CASE("AIRulesLoader reads chance() with equal numbers, and with spaces anywhere", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN chance(7, 7) < 8\nDO place_structure()" + tail);
    REQUIRE(result.success);
    const auto& comparison = std::get<brains::Comparison>(result.rules[0].when[0].term);
    const auto& value = std::get<brains::PlayerValue>(comparison.left);
    CHECK(std::get<brains::NumberRange>(value.argument).least == 7);
    CHECK(std::get<brains::NumberRange>(value.argument).most == 7);

    CHECK(loadRules("[Rule: a]\nWHEN chance( 1 ,2 ) < 8\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(1,) < 8\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(, 2) < 8\nDO place_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN chance(1.5, 2) < 8\nDO place_structure()" + tail).success);
}

TEST_CASE("AIRulesLoader reads WEIGHT, which is 1 when left out", "[ai][rules]")
{
    const std::string tail = "WHEN construction_yard_idle()\nDO build_structure(SILO)\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\n" + tail + "WEIGHT 7\n[Rule: b]\n" + tail + "[Rule: c]\n" + tail + "WEIGHT -3\n[Rule: d]\n" + tail + "WEIGHT 500\n");
    const std::string firstError = result.errors.empty() ? std::string() : result.errors[0];
    INFO(firstError);
    REQUIRE(result.success);
    CHECK(result.rules[0].weight.constant() == 7);
    CHECK(result.rules[1].weight.constant() == 1);
    CHECK(result.rules[2].weight.constant() == -3); // limited to 1 to 100 when the rule is rolled
    CHECK(result.rules[3].weight.constant() == 500);

    const LoadResult notNumber = loadRules("[Rule: a]\n" + tail + "WEIGHT heavy\n");
    CHECK_FALSE(notNumber.success);
    CHECK(mentions(notNumber.errors, "WEIGHT"));

    const LoadResult twice = loadRules("[Rule: a]\n" + tail + "WEIGHT 1\nWEIGHT 2\n");
    CHECK_FALSE(twice.success);

    const LoadResult aboutWorm = loadRules("[Rule: a]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 0\nWEIGHT 1\n");
    CHECK_FALSE(aboutWorm.success);
    CHECK(mentions(aboutWorm.errors, "WEIGHT"));
}

TEST_CASE("AIRulesLoader reads WEIGHT as a sum of numbers and functions about the player", "[ai][rules]")
{
    const std::string tail = "WHEN construction_yard_idle()\nDO build_structure(SILO)\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\n" + tail + "WEIGHT 20 + 5 * count_unit(TRIKE) - count_building(SILO)\n");
    REQUIRE(result.success);
    const brains::Weight& weight = result.rules[0].weight;
    REQUIRE(weight.terms.size() == 3);
    CHECK_FALSE(weight.constant().has_value());
    CHECK(weight.terms[0].factors.size() == 1);
    CHECK_FALSE(weight.terms[0].negative);
    CHECK(weight.terms[1].factors.size() == 2);
    CHECK_FALSE(weight.terms[1].negative);
    CHECK(weight.terms[2].factors.size() == 1);
    CHECK(weight.terms[2].negative);

    for (const std::string bad : {"20 +", "+ 20", "20 5", "* 3", "idle()", "worm_count()", "heavy + 1", "count_unit(NOTAUNIT)"}) {
        const LoadResult broken = loadRules("[Rule: a]\n" + tail + "WEIGHT " + bad + "\n");
        INFO(bad);
        CHECK_FALSE(broken.success);
    }
}

TEST_CASE("AIRulesLoader loads a rule with FOR as one rule per item, in list order", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "[Rule: Rebuild $s]\n"
        "FOR s IN PALACE, WINDTRAP, SILO, REFINERY, RADAR\n"
        "WHEN 0 < lost_structure_count($s) AND construction_yard_idle() AND can_afford_entity($s)\n"
        "DO build_structure($s)\n"
        "PRIORITY 1\nCOOLDOWN 0\n");

    REQUIRE(result.success);
    REQUIRE(result.rules.size() == 5);
    const std::vector<std::string> items{"PALACE", "WINDTRAP", "SILO", "REFINERY", "RADAR"};
    for (std::size_t i = 0; i < items.size(); i++) {
        CHECK(result.rules[i].name == "Rebuild " + items[i]);
        CHECK(result.rules[i].action == RuleAction::BUILD_STRUCTURE);
        CHECK(result.rules[i].priority == brains::RulePriority{1});
    }

    // the same as five rules written out
    const LoadResult written = loadRules(
        "[Rule: Rebuild PALACE]\nWHEN 0 < lost_structure_count(PALACE) AND construction_yard_idle() AND can_afford_entity(PALACE)\n"
        "DO build_structure(PALACE)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: Rebuild WINDTRAP]\nWHEN 0 < lost_structure_count(WINDTRAP) AND construction_yard_idle() AND can_afford_entity(WINDTRAP)\n"
        "DO build_structure(WINDTRAP)\nPRIORITY 1\nCOOLDOWN 0\n");
    REQUIRE(written.success);
    for (std::size_t i = 0; i < 2; i++) {
        CHECK(result.rules[i].structure == written.rules[i].structure);
        CHECK(result.rules[i].when.size() == written.rules[i].when.size());
    }
    CHECK(result.rules[0].structure != result.rules[1].structure);
}

TEST_CASE("AIRulesLoader keeps the order of the FOR list, also for one item and with odd spacing", "[ai][rules]")
{
    const LoadResult reversed = loadRules("[Rule: r $s]\nFOR s IN RADAR,SILO ,  PALACE\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n");
    REQUIRE(reversed.success);
    REQUIRE(reversed.rules.size() == 3);
    CHECK(reversed.rules[0].name == "r RADAR");
    CHECK(reversed.rules[1].name == "r SILO");
    CHECK(reversed.rules[2].name == "r PALACE");

    const LoadResult one = loadRules("[Rule: r $s]\nFOR s IN SILO\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n");
    REQUIRE(one.success);
    CHECK(one.rules.size() == 1);
}

TEST_CASE("AIRulesLoader replaces the FOR variable only as a whole word and keeps rules in file order", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "[Rule: before]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: $s and $sx]\nFOR s IN SILO\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n");
    // $sx is another variable than $s
    CHECK_FALSE(result.success);

    const LoadResult ordered = loadRules(
        "[Rule: before]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: r $s]\nFOR s IN SILO, RADAR\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: after]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 0\n");
    REQUIRE(ordered.success);
    REQUIRE(ordered.rules.size() == 4);
    CHECK(ordered.rules[0].name == "before");
    CHECK(ordered.rules[1].name == "r SILO");
    CHECK(ordered.rules[2].name == "r RADAR");
    CHECK(ordered.rules[3].name == "after");
}

TEST_CASE("AIRulesLoader says why a FOR line can not be read", "[ai][rules]")
{
    const std::string tail = "WHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n";

    const LoadResult empty = loadRules("[Rule: r $s]\nFOR s IN\n" + tail);
    CHECK_FALSE(empty.success);
    CHECK(mentions(empty.errors, "FOR"));

    const LoadResult trailingComma = loadRules("[Rule: r $s]\nFOR s IN SILO,\n" + tail);
    CHECK_FALSE(trailingComma.success);
    CHECK(mentions(trailingComma.errors, "empty item"));

    const LoadResult noIn = loadRules("[Rule: r $s]\nFOR s SILO\n" + tail);
    CHECK_FALSE(noIn.success);
    CHECK(mentions(noIn.errors, "FOR"));

    const LoadResult spaceInItem = loadRules("[Rule: r $s]\nFOR s IN SILO RADAR\n" + tail);
    CHECK_FALSE(spaceInItem.success);
    CHECK(mentions(spaceInItem.errors, "comma"));

    const LoadResult unknownVariable = loadRules("[Rule: r $s]\nFOR s IN SILO\nWHEN 0 < lost_structure_count($t)\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n");
    CHECK_FALSE(unknownVariable.success);
    CHECK(mentions(unknownVariable.errors, "$t"));

    const LoadResult unknownInName = loadRules("[Rule: r $t]\nFOR s IN SILO\n" + tail);
    CHECK_FALSE(unknownInName.success);
    CHECK(mentions(unknownInName.errors, "$t"));

    const LoadResult sameNames = loadRules("[Rule: r]\nFOR s IN SILO, RADAR\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n");
    CHECK_FALSE(sameNames.success);
    CHECK(mentions(sameNames.errors, "two rules named"));

    const LoadResult repeated = loadRules("[Rule: r $s]\nFOR s IN SILO, SILO\n" + tail);
    CHECK_FALSE(repeated.success);

    const LoadResult twice = loadRules("[Rule: r $s]\nFOR s IN SILO\nFOR s IN RADAR\n" + tail);
    CHECK_FALSE(twice.success);
}

TEST_CASE("AIRulesLoader gives an item that is not a structure the usual error", "[ai][rules]")
{
    const LoadResult result = loadRules("[Rule: r $s]\nFOR s IN SILO, NOTABUILDING\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\n");
    CHECK_FALSE(result.success);
    CHECK(mentions(result.errors, "NOTABUILDING"));
}

TEST_CASE("AIRulesLoader reads power_drain() with a structure from FOR", "[ai][rules]")
{
    const LoadResult result = loadRules("[Rule: Power for the $s]\nFOR s IN HIGHTECH, PALACE\nWHEN construction_yard_idle() AND power_balance() < power_drain($s)\nDO build_structure(WINDTRAP)\nPRIORITY 1\nCOOLDOWN 0\n");
    CHECK(result.success);
    CHECK(result.rules.size() == 2);
}

TEST_CASE("AIRulesLoader reads cancel_structure() and placement_blocked()", "[ai][rules]")
{
    const LoadResult result = loadRules("[Rule: a]\nWHEN placement_blocked()\nDO cancel_structure()\nPRIORITY 1\nCOOLDOWN 0\n");
    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::CANCEL_STRUCTURE);
    CHECK(result.rules[0].isGameRule());

    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO cancel_structure()\nPRIORITY 1\nCOOLDOWN 0\n").success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN placement_blocked(REFINERY)\nDO die()\nPRIORITY 1\nCOOLDOWN 0\n").success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN placement_blocked()\nDO cancel_structure(REFINERY)\nPRIORITY 1\nCOOLDOWN 0\n").success);
}

TEST_CASE("AIRulesLoader reads place_new_structure(<structure>)", "[ai][rules]")
{
    const LoadResult result = loadRules("[Rule: a]\nWHEN structure_awaiting_placement(WINDTRAP)\nDO place_new_structure(WINDTRAP)\nPRIORITY 1\nCOOLDOWN 0\n");
    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::PLACE_NEW_STRUCTURE);
    CHECK(result.rules[0].structure == structureID::WINDTRAP);
    CHECK(result.rules[0].isGameRule());

    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN structure_awaiting_placement(WINDTRAP)\nDO place_new_structure()" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN structure_awaiting_placement(WINDTRAP)\nDO place_new_structure(TRIKE)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO place_new_structure(WINDTRAP)" + tail).success);
}

TEST_CASE("AIRulesLoader reads > like <, with the words split on spaces", "[ai][rules]")
{
    const std::string tail = "\nDO create_worm()\nPRIORITY 1\nCOOLDOWN 1\n";
    const LoadResult result = loadRules("[Rule: r]\nWHEN worm_count() > 2" + tail);
    REQUIRE(result.success);
    REQUIRE(result.rules[0].when.size() == 1);
    CHECK(std::get<brains::Comparison>(result.rules[0].when[0].term).op == brains::CompareOp::GREATER);

    CHECK(loadRules("[Rule: r]\nWHEN NOT (worm_count() > desired_worms() AND 1 > money())" + tail).success);
    CHECK_FALSE(loadRules("[Rule: r]\nWHEN worm_count() >2" + tail).success);  // no space: one unknown word
    CHECK_FALSE(loadRules("[Rule: r]\nWHEN worm_count() >= 2" + tail).success); // not an operator
    CHECK_FALSE(loadRules("[Rule: r]\nWHEN unit_within(3) > TRUE" + tail).success);
}

TEST_CASE("AIRulesLoader reads every example in resources/bin/brn/examples without errors", "[ai][rules]")
{
    const std::filesystem::path folder = std::filesystem::path(D2TM_SOURCE_DIR) / "resources" / "bin" / "brn" / "examples";
    REQUIRE(std::filesystem::is_directory(folder));

    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".brn") continue;
        INFO(entry.path().filename().string());
        brains::AIRuleSet rules;
        std::vector<std::string> errors;
        CHECK(AIRulesLoader().load(entry.path().string(), rules, errors));
        CHECK(errors.empty());
        count++;
    }
    CHECK(count == 31); // 01 up to and including 30, where 29 has a package file; a new example is added to docs/ai-rules-examples.md and here
}

TEST_CASE("AIRulesLoader reads scout()", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN money() > 0\nDO scout()" + tail);

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::SCOUT);
    CHECK(result.rules[0].isGameRule());
    CHECK_FALSE(result.rules[0].unit);

    const LoadResult named = loadRules("[Rule: a]\nWHEN money() > 0\nDO scout(DEVASTATOR)" + tail);
    REQUIRE(named.success);
    CHECK(named.rules[0].unit == unitTypeID::DEVASTATOR);

    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() > 0\nDO scout" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() > 0\nDO scout(NOTHING)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN money() > 0\nDO scout(TRIKE, QUAD)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO scout()" + tail).success);
}

TEST_CASE("AIRulesLoader reads reserve_money() and reserved_money()", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const auto read = [&](const std::string &call) {
        return loadRules("[Rule: a]\nWHEN reserved_money() < 100\nDO " + call + tail);
    };

    const LoadResult result = read("reserve_money(PALACE)");
    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::RESERVE_MONEY);
    CHECK(std::get<structureID>(*result.rules[0].reserve) == structureID::PALACE);
    CHECK(result.rules[0].isGameRule());

    CHECK(std::get<unitTypeID>(*read("reserve_money(SIEGETANK)").rules[0].reserve) == unitTypeID::SIEGETANK);
    CHECK(read("reserve_money(0)").success);
    CHECK(read("reserve_money(wanted)").success);

    CHECK_FALSE(read("reserve_money()").success);
    CHECK_FALSE(read("reserve_money(-1)").success);
    CHECK_FALSE(read("reserve_money(NOTHING)").success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO reserve_money(0)" + tail).success);
}

TEST_CASE("AIRulesLoader reads load_rules() with a file name between quotes", "[ai][rules]")
{
    const auto read = [&](const std::string &call) {
        return loadRules("[Rule: a]\nWHEN money() > 0\nDO " + call + "\nPRIORITY 1\nCOOLDOWN 5\n");
    };

    const LoadResult result = read("load_rules(\"Combat.brn\")");
    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::LOAD_RULES);
    CHECK(result.rules[0].rulesFile == "Combat.brn");
    CHECK(result.rules[0].isGameRule());

    CHECK_FALSE(read("load_rules(Combat.brn)").success);
    CHECK_FALSE(read("load_rules()").success);
    CHECK_FALSE(read("load_rules(\"\")").success);
    CHECK_FALSE(read("load_rules(\"a.brn\", \"b.brn\")").success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO load_rules(\"Combat.brn\")\nPRIORITY 1\nCOOLDOWN 0\n").success);
}

TEST_CASE("AIRulesLoader reads the defence words", "[ai][rules]")
{
    const auto read = [&](const std::string &call, const std::string &extra = "") {
        return loadRules("[Rule: a]\nWHEN money() > 0\nDO " + call + "\n" + extra + "PRIORITY 1\nCOOLDOWN 0\n");
    };

    CHECK(read("repair_structure(75)").rules[0].action == RuleAction::REPAIR_STRUCTURE);
    CHECK(read("repair_structure(75)").rules[0].isGameRule());
    CHECK(read("recall_damaged_units(limit)").rules[0].action == RuleAction::RECALL_DAMAGED_UNITS);
    CHECK(read("send_to_threat(threat_cell, 4)").rules[0].action == RuleAction::SEND_TO_THREAT);
    CHECK(read("recall_damaged_units(35)", "SQUAD 2\n").rules[0].squad == brains::SquadId{2});
    CHECK(read("send_to_threat(12,count)", "SQUAD 2\n").success);

    CHECK(read("set_repair_rate(200)").rules[0].action == RuleAction::SET_REPAIR_RATE);
    CHECK(read("set_repair_rate(speed)").rules[0].isGameRule());
    CHECK_FALSE(read("set_repair_rate(0)").success);
    CHECK_FALSE(read("set_repair_rate()").success);

    CHECK_FALSE(read("repair_structure(75)", "SQUAD 2\n").success);
    CHECK_FALSE(read("repair_structure()").success);
    CHECK_FALSE(read("recall_damaged_units(-1)").success);
    CHECK_FALSE(read("send_to_threat(threat_cell)").success);
    CHECK_FALSE(read("send_to_threat(1, 2, 3)").success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO repair_structure(75)\nPRIORITY 1\nCOOLDOWN 0\n").success);
}

TEST_CASE("AIRulesLoader refuses a name that is given twice in [StateVariables] or [Alarms]", "[ai][rules]")
{
    const std::string rule = "[Rule: r]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 0\n";

    const LoadResult variables = loadRules("[StateVariables]\nflag = TRUE\nflag = FALSE\n" + rule);
    REQUIRE(variables.errors.size() == 1);
    CHECK(variables.errors.front() == "section [StateVariables]: 'flag' is given more than once");

    const LoadResult alarms = loadRules("[Alarms]\nbase_attacked = 10\nbase_attacked = 20\n" + rule);
    REQUIRE(alarms.errors.size() == 1);
    CHECK(alarms.errors.front() == "section [Alarms]: 'base_attacked' is given more than once");
}

TEST_CASE("AIRulesLoader reads a ONCE line without a value", "[ai][rules]")
{
    const LoadResult result = loadRules(
        "[Rule: one]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\nONCE\n"
        "[Rule: two]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"
        "[Rule: $s]\nFOR s IN SILO, PALACE\nWHEN construction_yard_idle()\nDO build_structure($s)\nPRIORITY 1\nCOOLDOWN 0\nONCE\n");

    REQUIRE(result.success);
    REQUIRE(result.rules.size() == 4);
    CHECK(result.rules[0].once);
    CHECK_FALSE(result.rules[1].once);
    CHECK(result.rules[2].once);
    CHECK(result.rules[3].once);
}

TEST_CASE("AIRulesLoader refuses a ONCE line with a value or given twice", "[ai][rules]")
{
    const LoadResult withValue = loadRules("[Rule: r]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\nONCE 3\n");
    REQUIRE_FALSE(withValue.success);
    CHECK(withValue.errors.front() == "rule [r]: unknown line 'ONCE 3'");

    const LoadResult twice = loadRules("[Rule: r]\nWHEN idle()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\nONCE\nONCE\n");
    REQUIRE_FALSE(twice.success);
    CHECK(twice.errors.front() == "rule [r]: ONCE is given twice");
}

TEST_CASE("AIRulesLoader reads rebuild_lost() with its structures in order", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const LoadResult result = loadRules("[Rule: a]\nWHEN construction_yard_idle()\nDO rebuild_lost(WINDTRAP,  REFINERY ,SILO)" + tail);

    REQUIRE(result.success);
    CHECK(result.rules[0].action == RuleAction::REBUILD_LOST);
    CHECK(result.rules[0].structures == std::vector<structureID>{structureID::WINDTRAP, structureID::REFINERY, structureID::SILO});
    CHECK(result.rules[0].isGameRule());
    CHECK(loadRules("[Rule: a]\nWHEN construction_yard_idle()\nDO rebuild_lost(SILO)" + tail).success);
}

TEST_CASE("AIRulesLoader refuses rebuild_lost() without structures, with a unit or twice the same, or about a worm", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    const std::string when = "[Rule: a]\nWHEN construction_yard_idle()\nDO ";
    CHECK_FALSE(loadRules(when + "rebuild_lost()" + tail).success);
    CHECK_FALSE(loadRules(when + "rebuild_lost(HARVESTER)" + tail).success);
    CHECK_FALSE(loadRules(when + "rebuild_lost(SILO, SILO)" + tail).success);
    CHECK_FALSE(loadRules(when + "rebuild_lost(SILO,)" + tail).success);
    CHECK_FALSE(loadRules(when + "rebuild_lost(,SILO)" + tail).success);
    CHECK_FALSE(loadRules(when + "rebuild_lost(SILO,,RADAR)" + tail).success);
    CHECK_FALSE(loadRules(when + "rebuild_lost SILO" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN idle()\nDO rebuild_lost(SILO)" + tail).success);
}

TEST_CASE("AIRulesLoader reads has_lost_structure() as a condition without an argument", "[ai][rules]")
{
    const std::string tail = "\nPRIORITY 1\nCOOLDOWN 0\n";
    CHECK(loadRules("[Rule: a]\nWHEN has_lost_structure() AND construction_yard_idle()\nDO build_structure(SILO)" + tail).success);
    CHECK(loadRules("[Rule: a]\nWHEN NOT has_lost_structure()\nDO build_structure(SILO)" + tail).success);
    CHECK_FALSE(loadRules("[Rule: a]\nWHEN has_lost_structure(SILO)\nDO build_structure(SILO)" + tail).success);
}
