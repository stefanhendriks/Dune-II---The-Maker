/**
 * @file AIRulesLoader.cpp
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

#include "context/AIRulesLoader.hpp"

#include "utils/cIniFile.h"
#include "utils/cIniUtils.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <format>
#include <map>
#include <sstream>

using brains::AIRule;
using brains::CompareOp;
using brains::Comparison;
using brains::Condition;
using brains::Operand;
using brains::ScriptValue;
using brains::RuleAction;
using brains::RuleCondition;

namespace {

// parentheses are words of their own
std::vector<std::string> splitWords(const std::string& value)
{
    std::string spaced;
    for (const char c : value) {
        if (c == '(' || c == ')') {
            spaced += {' ', c, ' '};
        } else {
            spaced += c;
        }
    }
    std::istringstream stream(spaced);
    std::vector<std::string> words;
    for (std::string word; stream >> word;) {
        words.push_back(word);
    }
    return words;
}

std::optional<RuleCondition> toCondition(const std::string& word)
{
    if (word == "idle") return RuleCondition::IDLE;
    if (word == "waiting") return RuleCondition::WAITING;
    if (word == "no_free_cell") return RuleCondition::NO_FREE_CELL;
    if (word == "ready_to_hunt") return RuleCondition::READY_TO_HUNT;
    if (word == "unit_within") return RuleCondition::UNIT_WITHIN;
    return std::nullopt;
}

std::optional<RuleAction> toAction(const std::string& word)
{
    if (word == "move_to_random_sandworm_cell") return RuleAction::MOVE_TO_RANDOM_CELL;
    if (word == "die") return RuleAction::DIE;
    if (word == "attack_unit") return RuleAction::ATTACK_UNIT;
    if (word == "create_worm") return RuleAction::CREATE_WORM;
    if (word == "place_structure") return RuleAction::PLACE_STRUCTURE;
    if (word == "release_squad") return RuleAction::RELEASE_SQUAD;
    if (word == "move_squad") return RuleAction::MOVE_SQUAD;
    return std::nullopt;
}

// <name>()
std::optional<RuleAction> toActionCall(const std::vector<std::string>& words)
{
    if (words.size() != 3 || words[1] != "(" || words[2] != ")") return std::nullopt;
    return toAction(words[0]);
}

std::optional<brains::PlayerSensor> toPlayerSensor(const std::string& name)
{
    if (name == "money") return brains::PlayerSensor::MONEY;
    if (name == "power_balance") return brains::PlayerSensor::POWER_BALANCE;
    if (name == "spice_within_radius") return brains::PlayerSensor::SPICE_WITHIN_RADIUS;
    if (name == "idle_harvester_count") return brains::PlayerSensor::IDLE_HARVESTER_COUNT;
    if (name == "spice_capacity_ratio") return brains::PlayerSensor::SPICE_CAPACITY_RATIO;
    if (name == "count_building") return brains::PlayerSensor::COUNT_BUILDING;
    if (name == "count_unit") return brains::PlayerSensor::COUNT_UNIT;
    if (name == "is_building_structure") return brains::PlayerSensor::IS_BUILDING_STRUCTURE;
    if (name == "is_training_unit") return brains::PlayerSensor::IS_TRAINING_UNIT;
    if (name == "construction_yard_idle") return brains::PlayerSensor::CONSTRUCTION_YARD_IDLE;
    if (name == "factory_idle") return brains::PlayerSensor::FACTORY_IDLE;
    if (name == "can_afford_entity") return brains::PlayerSensor::CAN_AFFORD_ENTITY;
    if (name == "lost_structure_count") return brains::PlayerSensor::LOST_STRUCTURE_COUNT;
    if (name == "structure_awaiting_placement") return brains::PlayerSensor::STRUCTURE_AWAITING_PLACEMENT;
    if (name == "squad_size") return brains::PlayerSensor::SQUAD_SIZE;
    if (name == "idle_unit_count") return brains::PlayerSensor::IDLE_UNIT_COUNT;
    if (name == "squad_has_target") return brains::PlayerSensor::SQUAD_HAS_TARGET;
    if (name == "enemy_detected") return brains::PlayerSensor::ENEMY_DETECTED;
    if (name == "squad_arrived") return brains::PlayerSensor::SQUAD_ARRIVED;
    return std::nullopt;
}

bool isGameFunction(const std::string& name)
{
    return name == "worm_count" || name == "desired_worms" || toPlayerSensor(name);
}

std::optional<CompareOp> toCompareOp(const std::string& word)
{
    if (word == "<") return CompareOp::LESS;
    if (word == "IS") return CompareOp::EQUAL;
    return std::nullopt;
}

// the words of the language are in capitals; functions and variables in lower case, functions with ()
bool isVariableName(const std::string& word)
{
    const auto isLower = [](char c) { return c >= 'a' && c <= 'z'; };
    return !word.empty() && isLower(word.front()) && std::ranges::all_of(word, [&](char c) {
        return isLower(c) || (c >= '0' && c <= '9') || c == '_';
    });
}

std::optional<int> toNumber(const std::string& value)
{
    int number = 0;
    const char* end = value.data() + value.size();
    const auto [parsedUntil, error] = std::from_chars(value.data(), end, number);
    if (error != std::errc() || parsedUntil != end) return std::nullopt;
    return number;
}

std::optional<ScriptValue> toValue(const std::string& word)
{
    if (word == "TRUE") return ScriptValue{1};
    if (word == "FALSE") return ScriptValue{0};
    if (const std::optional<int> number = toNumber(word)) return ScriptValue{*number};
    return std::nullopt;
}

// a structure or unit is named as in structures.ini and units.ini
std::optional<brains::PlayerValue> toPlayerValue(brains::PlayerSensor sensor, const std::string& argument)
{
    using brains::PlayerSensor;
    const std::optional<structureID> structure = cIniUtils::findStructureType(argument);
    const std::optional<unitTypeID> unit = cIniUtils::findUnitType(argument);
    switch (sensor) {
        case PlayerSensor::SPICE_WITHIN_RADIUS:
            if (const std::optional<int> cells = toNumber(argument); cells && *cells >= 0) {
                return brains::PlayerValue{sensor, brains::Cells{*cells}};
            }
            break;
        case PlayerSensor::COUNT_BUILDING:
        case PlayerSensor::LOST_STRUCTURE_COUNT:
        case PlayerSensor::IS_BUILDING_STRUCTURE:
            if (structure) return brains::PlayerValue{sensor, *structure};
            break;
        case PlayerSensor::SQUAD_SIZE:
        case PlayerSensor::SQUAD_HAS_TARGET:
        case PlayerSensor::SQUAD_ARRIVED:
            if (const std::optional<int> squad = toNumber(argument); squad && *squad >= 0) {
                return brains::PlayerValue{sensor, brains::SquadId{*squad}};
            }
            break;
        case PlayerSensor::COUNT_UNIT:
        case PlayerSensor::IDLE_UNIT_COUNT:
        case PlayerSensor::IS_TRAINING_UNIT:
            if (unit) return brains::PlayerValue{sensor, *unit};
            break;
        case PlayerSensor::FACTORY_IDLE:
            if (structure == structureID::BARRACKS || structure == structureID::WOR ||
                    structure == structureID::LIGHTFACTORY || structure == structureID::HEAVYFACTORY ||
                    structure == structureID::HIGHTECH) {
                return brains::PlayerValue{sensor, *structure};
            }
            break;
        case PlayerSensor::CAN_AFFORD_ENTITY:
            if (structure) return brains::PlayerValue{sensor, *structure};
            if (unit) return brains::PlayerValue{sensor, *unit};
            break;
        case PlayerSensor::MONEY:
        case PlayerSensor::POWER_BALANCE:
        case PlayerSensor::IDLE_HARVESTER_COUNT:
        case PlayerSensor::SPICE_CAPACITY_RATIO:
        case PlayerSensor::CONSTRUCTION_YARD_IDLE:
        case PlayerSensor::STRUCTURE_AWAITING_PLACEMENT:
        case PlayerSensor::ENEMY_DETECTED:
            if (argument.empty()) return brains::PlayerValue{sensor};
            break;
    }
    return std::nullopt;
}

// what the function expects between its parentheses
std::string argumentError(const std::string& name)
{
    if (name == "spice_within_radius") return "spice_within_radius() needs a number of cells";
    if (name == "count_building" || name == "is_building_structure" || name == "lost_structure_count") return name + "() needs a structure";
    if (name == "squad_size" || name == "squad_has_target" || name == "squad_arrived") return name + "() needs the number of a squad";
    if (name == "count_unit" || name == "is_training_unit" || name == "idle_unit_count") return name + "() needs a unit";
    if (name == "factory_idle") return "factory_idle() needs BARRACKS, WOR, LIGHTFACTORY, HEAVYFACTORY or HIGHTECH";
    if (name == "can_afford_entity") return "can_afford_entity() needs a structure or a unit";
    return std::format("unknown value '{}()'", name);
}

// a function that is not about a worm
std::optional<Operand> toGameFunction(const std::string& name, const std::string& argument)
{
    if (const std::optional<brains::PlayerSensor> sensor = toPlayerSensor(name)) {
        return toPlayerValue(*sensor, argument);
    }
    if (!argument.empty()) return std::nullopt;
    if (name == "worm_count") return brains::WormCount{};
    if (name == "desired_worms") return brains::DesiredWorms{};
    return std::nullopt;
}

class RuleReader {
public:
    RuleReader(const cSection& section, const std::string& name, std::vector<std::string>& errors) :
        m_section(section),
        m_name(name),
        m_errors(errors)
    {
    }

    AIRule read()
    {
        readLines();

        AIRule rule;
        rule.name = m_name;
        readWhen(rule);
        readDo(rule);
        rule.priority = brains::RulePriority{readNumber("PRIORITY")};
        readCooldown(rule);
        readSquad(rule);
        checkSubject(rule);
        checkTarget(rule);
        return rule;
    }

private:
    const cSection& m_section;
    const std::string& m_name;
    std::vector<std::string>& m_errors;
    std::map<std::string, std::string> m_values; // by KEY
    std::vector<std::string> m_words; // of WHEN
    std::size_t m_at = 0; // the next of m_words

    // every line is "KEY value"
    void readLines()
    {
        // the INI reader takes KEY=value lines apart, so they are not in getData()
        for (const std::string& key : m_section.getKeys()) {
            fail(std::format("line '{}={}' uses '=', write '{} {}'", key, m_section.getStringValue(key),
                             key, m_section.getStringValue(key)));
        }
        for (const std::string& line : m_section.getData()) {
            const std::size_t keyEnd = line.find_first_of(" \t");
            const std::string key = line.substr(0, keyEnd);
            if (line.contains('=')) {
                fail(std::format("line '{}' uses '=', write KEY value", line));
            } else if (key != "WHEN" && key != "DO" && key != "PRIORITY" && key != "COOLDOWN" && key != "SQUAD") {
                fail(std::format("unknown line '{}'", line));
            } else if (keyEnd == std::string::npos) {
                fail(std::format("{} has no value", key));
            } else if (!m_values.emplace(key, line.substr(line.find_first_not_of(" \t", keyEnd))).second) {
                fail(std::format("{} is given twice", key));
            }
        }
    }

    void fail(const std::string& reason)
    {
        m_errors.push_back(std::format("rule [{}]: {}", m_name, reason));
    }

    std::string readValue(const std::string& key)
    {
        const auto found = m_values.find(key);
        if (found == m_values.end()) {
            fail(std::format("{} is missing", key));
            return "";
        }
        return found->second;
    }

    int readNumber(const std::string& key)
    {
        const std::string value = readValue(key);
        if (value.empty()) return 0;

        const std::optional<int> number = toNumber(value);
        if (!number) {
            fail(std::format("{} '{}' is not a whole number", key, value));
        }
        return number.value_or(0);
    }

    // COOLDOWN <ticks> or COOLDOWN <least ticks> TO <most ticks>
    void readCooldown(AIRule& rule)
    {
        const std::string value = readValue("COOLDOWN");
        if (value.empty()) return;

        const std::vector<std::string> words = splitWords(value);
        const bool isRange = words.size() == 3 && words[1] == "TO";
        const std::optional<int> least = toNumber(isRange ? words[0] : value);
        const std::optional<int> most = isRange ? toNumber(words[2]) : least;
        if (!least || !most) {
            fail(std::format("COOLDOWN '{}' is not <number> or <number> TO <number>", value));
        } else if (*least < 0) {
            fail("COOLDOWN can not be negative");
        } else if (*most < *least) {
            fail("COOLDOWN goes from the least to the most ticks");
        } else {
            rule.cooldown = brains::BrainTicks{*least};
            rule.maxCooldown = brains::BrainTicks{*most};
        }
    }

    // conditions about one worm only go with rules that run for every worm
    void checkSubject(const AIRule& rule)
    {
        if (rule.action == RuleAction::CREATE_WORM && brains::hasWormCondition(rule.when)) {
            fail("create_worm() only goes with comparisons, not with conditions about a worm");
        }
        const bool isAboutSquad = rule.action == RuleAction::ASSIGN_UNIT || rule.action == RuleAction::RELEASE_SQUAD ||
                                  rule.action == RuleAction::SELECT_SQUAD_TARGET || rule.action == RuleAction::MOVE_SQUAD;
        const bool isBuild = rule.action == RuleAction::TRAIN_UNIT || rule.action == RuleAction::BUILD_STRUCTURE ||
                             rule.action == RuleAction::PLACE_STRUCTURE;
        if ((isBuild || isAboutSquad) && brains::hasWormCondition(rule.when)) {
            fail("train_unit(), build_structure(), place_structure() and the actions about a squad are not about a worm: no conditions about a worm in WHEN");
        }
        if (isAboutSquad && !rule.squad) {
            fail("an action about a squad needs a line SQUAD <number>");
        } else if (!isAboutSquad && rule.squad) {
            fail("SQUAD only goes with assign_unit(), release_squad(), select_squad_target() and move_squad()");
        }
        if (!rule.isGameRule() && rule.maxCooldown != rule.cooldown) {
            fail("only a rule that is not about a worm can have a random COOLDOWN");
        }
    }

    // unit_within() must hold whenever the rule matches, so one inside a NOT does not count
    static bool hasTarget(const std::vector<Condition>& conditions)
    {
        return std::ranges::any_of(conditions, [](const Condition& condition) {
            if (condition.negated) return false;
            if (const auto* group = std::get_if<std::vector<Condition>>(&condition.term)) return hasTarget(*group);
            const auto* function = std::get_if<RuleCondition>(&condition.term);
            return function && *function == RuleCondition::UNIT_WITHIN;
        });
    }

    void checkTarget(const AIRule& rule)
    {
        if (rule.action == RuleAction::ATTACK_UNIT && !hasTarget(rule.when)) {
            fail("attack_unit() needs unit_within(<cells>) in WHEN");
        }
    }

    bool readUnitRange(AIRule& rule, const std::string& word)
    {
        const std::optional<int> cells = toNumber(word);
        if (!cells || *cells < 0) {
            fail("unit_within() needs a number of cells");
        } else if (rule.unitRange) {
            fail("unit_within() can only be used once");
        } else {
            rule.unitRange = brains::Cells{*cells};
            return true;
        }
        return false;
    }

    // the word of WHEN this far ahead, empty past the end
    std::string peek(std::size_t ahead = 0) const
    {
        return m_at + ahead < m_words.size() ? m_words[m_at + ahead] : "";
    }

    std::string take()
    {
        const std::string word = peek();
        m_at++;
        return word;
    }

    bool accept(const std::string& word)
    {
        if (peek() != word) return false;
        m_at++;
        return true;
    }

    // the '(' of a function follows its name directly: "idle()", not "idle ()"
    bool checkCalls(const std::string& value)
    {
        for (std::size_t at = value.find('('); at != std::string::npos; at = value.find('(', at + 1)) {
            const std::size_t last = at == 0 ? std::string::npos : value.find_last_not_of(" \t", at - 1);
            if (last == std::string::npos || last == at - 1) continue;

            const std::size_t space = value.find_last_of(" \t()", last);
            const std::size_t first = space == std::string::npos ? 0 : space + 1;
            const std::string name = value.substr(first, last + 1 - first);
            if (isVariableName(name)) {
                fail(std::format("no space allowed between '{}' and '('", name));
                return false;
            }
        }
        return true;
    }

    void readWhen(AIRule& rule)
    {
        const std::string value = readValue("WHEN");
        m_words = splitWords(value);
        m_at = 0;
        if (m_words.empty() || !checkCalls(value)) return;

        std::optional<std::vector<Condition>> when = readAll(rule);
        if (!when) return;

        if (m_at < m_words.size()) {
            fail("')' without '('");
            return;
        }
        rule.when = std::move(*when);
    }

    // <condition> [AND <condition> ...], up to the end or a ')'
    std::optional<std::vector<Condition>> readAll(AIRule& rule)
    {
        std::vector<Condition> conditions;
        do {
            std::optional<Condition> condition = readCondition(rule);
            if (!condition) return std::nullopt;
            conditions.push_back(std::move(*condition));
        } while (accept("AND"));

        if (!peek().empty() && peek() != ")") {
            fail(std::format("expected AND in WHEN, found '{}'", peek()));
            return std::nullopt;
        }
        return conditions;
    }

    std::optional<Condition> readCondition(AIRule& rule)
    {
        // NOT negates the one condition, or the group in parentheses, after it
        const bool negated = accept("NOT");
        if (negated && (peek().empty() || peek() == "NOT" || peek() == "AND" || peek() == ")")) {
            fail("NOT needs a condition after it");
        } else if (peek().empty()) {
            fail("WHEN ends with AND");
        } else if (peek() == "AND" || peek() == ")") {
            fail(std::format("expected a condition, found '{}'", peek()));
        } else if (accept("(")) {
            std::optional<std::vector<Condition>> group = readAll(rule);
            if (!group) return std::nullopt;
            if (accept(")")) return Condition{std::move(*group), negated};
            fail("'(' is not closed");
        } else {
            return readTest(rule, negated);
        }
        return std::nullopt;
    }

    // a function(), or <value> <operator> <value>
    std::optional<Condition> readTest(AIRule& rule, bool negated)
    {
        const bool isCall = peek(1) == "(";
        std::size_t length = 1; // words of the first value
        if (isCall) {
            while (!peek(length).empty() && peek(length) != ")") length++;
            length++;
        }
        const std::string first = isCall ? peek() + "()" : peek();

        if (!toCompareOp(peek(length))) {
            const std::optional<brains::PlayerSensor> sensor = toPlayerSensor(peek());
            if (isCall && sensor && brains::isYesNo(*sensor)) {
                const std::optional<Operand> value = readOperand(rule);
                if (!value) return std::nullopt;
                return Condition{Comparison{*value, CompareOp::EQUAL, ScriptValue{1}}, negated};
            }
            if (!isCall || isGameFunction(peek())) {
                fail(std::format("unknown condition '{}'", first));
            } else if (const std::optional<RuleCondition> function = readFunction(rule)) {
                return Condition{*function, negated};
            }
            return std::nullopt;
        }
        if (peek(length + 1).empty()) {
            fail(std::format("nothing to compare '{}' with", first));
            return std::nullopt;
        }
        const std::optional<Operand> left = readOperand(rule);
        if (!left) return std::nullopt;
        const CompareOp op = *toCompareOp(take());
        const std::optional<Operand> right = readOperand(rule);
        if (!right) return std::nullopt;
        return asCondition(Comparison{*left, op, *right}, negated);
    }

    // "idle() IS FALSE" is stored as "NOT idle()", so every check on a function sees both forms
    static Condition asCondition(const Comparison& comparison, bool negated)
    {
        if (comparison.op == CompareOp::EQUAL) {
            for (const auto& [side, other] : {std::pair{comparison.left, comparison.right},
                                              std::pair{comparison.right, comparison.left}}) {
                const auto* function = std::get_if<RuleCondition>(&side);
                const auto* value = std::get_if<ScriptValue>(&other);
                if (function && value && (*value == ScriptValue{0} || *value == ScriptValue{1})) {
                    return Condition{*function, negated != (*value == ScriptValue{0})};
                }
            }
        }
        return Condition{comparison, negated};
    }

    // <name>() or unit_within(<cells>)
    std::optional<RuleCondition> readFunction(AIRule& rule)
    {
        const std::string name = take();
        take(); // (
        const std::optional<RuleCondition> function = toCondition(name);
        if (!function) {
            fail(std::format("unknown condition '{}()'", name));
            return std::nullopt;
        }
        if (function == RuleCondition::UNIT_WITHIN && !readUnitRange(rule, peek() == ")" ? "" : take())) {
            return std::nullopt;
        }
        if (!accept(")")) {
            fail(std::format("expected ')' after {}(", name));
            return std::nullopt;
        }
        return function;
    }

    std::optional<Operand> readOperand(AIRule& rule)
    {
        if (peek(1) == "(" && !isGameFunction(peek())) {
            const std::optional<RuleCondition> function = readFunction(rule);
            if (!function) return std::nullopt;
            return Operand{*function};
        }
        const std::string word = take();
        if (accept("(")) {
            const std::string argument = peek() == ")" ? "" : take();
            const std::optional<Operand> function = toGameFunction(word, argument);
            if (function && accept(")")) return function;
            fail(argumentError(word));
            return std::nullopt;
        }
        if (const std::optional<ScriptValue> value = toValue(word)) return *value;
        if (isVariableName(word)) return brains::VariableName{word};
        fail(std::format("unknown value '{}'", word));
        return std::nullopt;
    }

    void readDo(AIRule& rule)
    {
        const std::string value = readValue("DO");
        if (value.empty() || !checkCalls(value)) return;

        const std::vector<std::string> words = splitWords(value);
        if (words.front() == "SET") {
            readSet(rule, words);
        } else if (words.front() == "train_unit" || words.front() == "build_structure") {
            readBuild(rule, words);
        } else if (words.front() == "assign_unit") {
            readAssignUnit(rule, words);
        } else if (words.front() == "select_squad_target") {
            readSelectSquadTarget(rule, words);
        } else if (const std::optional<RuleAction> action = toActionCall(words)) {
            rule.action = *action;
        } else {
            fail(std::format("unknown action '{}'", value));
        }
    }

    // train_unit(<unit>) or build_structure(<structure>), named as in units.ini and structures.ini
    void readBuild(AIRule& rule, const std::vector<std::string>& words)
    {
        const bool isUnit = words.front() == "train_unit";
        rule.action = isUnit ? RuleAction::TRAIN_UNIT : RuleAction::BUILD_STRUCTURE;
        if (words.size() != 4 || words[1] != "(" || words[3] != ")") {
            fail(std::format("{}() needs {}", words.front(), isUnit ? "a unit" : "a structure"));
        } else if (isUnit) {
            rule.unit = cIniUtils::findUnitType(words[2]);
            if (!rule.unit) fail(std::format("train_unit() needs a unit, '{}' is not one", words[2]));
        } else {
            rule.structure = cIniUtils::findStructureType(words[2]);
            if (!rule.structure) fail(std::format("build_structure() needs a structure, '{}' is not one", words[2]));
        }
    }

    // SQUAD <number>, the squad the actions of the rule are about
    void readSquad(AIRule& rule)
    {
        const auto found = m_values.find("SQUAD");
        if (found == m_values.end()) return;

        const std::optional<int> number = toNumber(found->second);
        if (!number || *number < 0) {
            fail(std::format("SQUAD '{}' is not a whole number", found->second));
        } else {
            rule.squad = brains::SquadId{*number};
        }
    }

    // assign_unit(<unit>)
    void readAssignUnit(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::ASSIGN_UNIT;
        if (words.size() != 4 || words[1] != "(" || words[3] != ")") {
            fail("assign_unit() needs a unit");
        } else {
            rule.unit = cIniUtils::findUnitType(words[2]);
            if (!rule.unit) fail(std::format("assign_unit() needs a unit, '{}' is not one", words[2]));
        }
    }

    // select_squad_target(RANDOM_CELL) or select_squad_target(ENEMY)
    void readSelectSquadTarget(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SELECT_SQUAD_TARGET;
        if (words.size() != 4 || words[1] != "(" || words[3] != ")" || (words[2] != "RANDOM_CELL" && words[2] != "ENEMY")) {
            fail("select_squad_target() needs RANDOM_CELL or ENEMY");
        } else {
            rule.squadTarget = words[2] == "ENEMY" ? brains::SquadTarget::ENEMY : brains::SquadTarget::RANDOM_CELL;
        }
    }

    // SET <variable> TO <value>
    void readSet(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SET;
        if (words.size() < 4 || !isVariableName(words[1]) || words[2] != "TO") {
            fail("SET is written as SET <variable> TO <value>");
            return;
        }
        m_words = words;
        m_at = 3;
        const std::optional<Operand> value = readOperand(rule);
        if (!value) return;

        if (std::holds_alternative<brains::VariableName>(*value) || m_at != m_words.size()) {
            fail("SET needs TRUE, FALSE, a number or one function after TO");
            return;
        }
        rule.assignment = brains::Assignment{words[1], *value};
    }
};

void collectVariables(const std::vector<Condition>& conditions, std::vector<std::string>& names)
{
    for (const Condition& condition : conditions) {
        if (const auto* group = std::get_if<std::vector<Condition>>(&condition.term)) {
            collectVariables(*group, names);
        } else if (const auto* comparison = std::get_if<Comparison>(&condition.term)) {
            for (const Operand& operand : {comparison->left, comparison->right}) {
                if (const auto* variable = std::get_if<brains::VariableName>(&operand)) {
                    names.push_back(variable->name);
                }
            }
        }
    }
}

// a variable that is not listed is most likely a typo
void checkVariables(const brains::AIRuleSet& ruleSet, std::vector<std::string>& errors)
{
    for (const AIRule& rule : ruleSet.rules) {
        std::vector<std::string> names;
        collectVariables(rule.when, names);
        if (rule.assignment) {
            names.push_back(rule.assignment->variable);
        }
        for (const std::string& name : names) {
            if (!ruleSet.stateVariables.contains(name)) {
                errors.push_back(std::format("rule [{}]: variable '{}' is not listed in [StateVariables]", rule.name, name));
            }
        }
    }
}

// [Meta] and [StateVariables] have "name = value" lines, which the INI reader has taken apart already
void checkOnlyKeyValues(const cSection& section, const std::string& name, std::vector<std::string>& errors)
{
    for (const std::string& line : section.getData()) {
        errors.push_back(std::format("section [{}]: line '{}' is not 'name = value'", name, line));
    }
}

void readMeta(const cSection& section, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors)
{
    checkOnlyKeyValues(section, "Meta", errors);
    for (const std::string& key : section.getKeys()) {
        if (key != "name") {
            errors.push_back(std::format("section [Meta]: unknown name '{}'", key));
        }
    }

    ruleSet.name = section.getStringValue("name", "");
    if (ruleSet.name.empty()) {
        errors.push_back("section [Meta]: name is missing");
    }
}

// TRUE, FALSE, a number or a function that is not about a worm
std::optional<Operand> toStartValue(const std::string& value)
{
    if (const std::optional<ScriptValue> number = toValue(value)) return *number;
    const std::vector<std::string> words = splitWords(value);
    if (words.size() < 3 || words.size() > 4 || !value.starts_with(words[0] + "(") || words.back() != ")") return std::nullopt;
    return toGameFunction(words[0], words.size() == 4 ? words[2] : "");
}

void readStateVariables(const cSection& section, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors)
{
    checkOnlyKeyValues(section, "StateVariables", errors);
    for (const std::string& name : section.getKeys()) {
        const std::optional<Operand> value = toStartValue(section.getStringValue(name));
        if (!isVariableName(name)) {
            errors.push_back(std::format("section [StateVariables]: '{}' is not a variable name in lower case", name));
        } else if (!value) {
            errors.push_back(std::format("section [StateVariables]: '{}' needs TRUE, FALSE, a number or a function that is not about a worm", name));
        } else {
            ruleSet.stateVariables.emplace(name, *value);
        }
    }
}

// the name in "Rule: <name>", empty when the section is not a rule
std::string toRuleName(const std::string& sectionName)
{
    constexpr std::string_view PREFIX = "Rule:";
    if (!sectionName.starts_with(PREFIX)) return "";
    const std::size_t start = sectionName.find_first_not_of(" \t", PREFIX.size());
    return start == std::string::npos ? "" : sectionName.substr(start);
}

} // namespace

bool AIRulesLoader::load(const std::string& filename, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors) const
{
    cIniFile file;
    if (!std::filesystem::exists(std::filesystem::path(std::u8string(filename.begin(), filename.end()))) || !file.load(filename)) {
        errors.push_back("could not open the file");
        return false;
    }

    for (const std::string& sectionName : file.getSectionNames()) {
        const cSection section = file.getSection(sectionName);
        if (sectionName == "Meta") {
            readMeta(section, ruleSet, errors);
        } else if (sectionName == "StateVariables") {
            readStateVariables(section, ruleSet, errors);
        } else if (const std::string ruleName = toRuleName(sectionName); !ruleName.empty()) {
            ruleSet.rules.push_back(RuleReader(section, ruleName, errors).read());
        } else {
            errors.push_back(std::format("unknown section [{}], a rule is written as [Rule: <name>]", sectionName));
        }
    }
    if (!file.hasSection("Meta")) {
        errors.push_back("section [Meta] is missing");
    }
    checkVariables(ruleSet, errors);
    return errors.empty();
}
