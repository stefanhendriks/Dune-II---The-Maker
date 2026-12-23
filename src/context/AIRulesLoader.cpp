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

#include "gameobjects/players/brains/EventSensors.hpp"
#include "utils/cIniFile.h"
#include "utils/cIniUtils.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string_view>

using brains::AIRule;
using brains::Arithmetic;
using brains::ArithmeticOp;
using brains::CompareOp;
using brains::Comparison;
using brains::Condition;
using brains::Operand;
using brains::ScriptValue;
using brains::SquadComposition;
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
    if (word == "cancel_structure") return RuleAction::CANCEL_STRUCTURE;
    if (word == "release_squad") return RuleAction::RELEASE_SQUAD;
    if (word == "move_squad") return RuleAction::MOVE_SQUAD;
    if (word == "train_missing_unit") return RuleAction::TRAIN_MISSING_UNIT;
    if (word == "assign_missing_unit") return RuleAction::ASSIGN_MISSING_UNIT;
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
    if (name == "army_size") return brains::PlayerSensor::ARMY_SIZE;
    if (name == "idle_army_count") return brains::PlayerSensor::IDLE_ARMY_COUNT;
    if (name == "game_time") return brains::PlayerSensor::GAME_TIME;
    if (name == "reserved_money") return brains::PlayerSensor::RESERVED_MONEY;
    if (name == "mission_level") return brains::PlayerSensor::MISSION_LEVEL;
    if (name == "count_building") return brains::PlayerSensor::COUNT_BUILDING;
    if (name == "count_unit") return brains::PlayerSensor::COUNT_UNIT;
    if (name == "is_building_structure") return brains::PlayerSensor::IS_BUILDING_STRUCTURE;
    if (name == "is_training_unit") return brains::PlayerSensor::IS_TRAINING_UNIT;
    if (name == "construction_yard_idle") return brains::PlayerSensor::CONSTRUCTION_YARD_IDLE;
    if (name == "factory_idle") return brains::PlayerSensor::FACTORY_IDLE;
    if (name == "can_afford_entity") return brains::PlayerSensor::CAN_AFFORD_ENTITY;
    if (name == "can_build_entity") return brains::PlayerSensor::CAN_BUILD_ENTITY;
    if (name == "build_time") return brains::PlayerSensor::BUILD_TIME;
    if (name == "upgrade_available") return brains::PlayerSensor::UPGRADE_AVAILABLE;
    if (name == "upgrade_applied") return brains::PlayerSensor::UPGRADE_APPLIED;
    if (name == "is_upgrading") return brains::PlayerSensor::IS_UPGRADING;
    if (name == "special_available") return brains::PlayerSensor::SPECIAL_AVAILABLE;
    if (name == "special_ready") return brains::PlayerSensor::SPECIAL_READY;
    if (name == "lost_structure_count") return brains::PlayerSensor::LOST_STRUCTURE_COUNT;
    if (name == "power_drain") return brains::PlayerSensor::POWER_DRAIN;
    if (name == "structure_awaiting_placement") return brains::PlayerSensor::STRUCTURE_AWAITING_PLACEMENT;
    if (name == "has_lost_structure") return brains::PlayerSensor::HAS_LOST_STRUCTURE;
    if (name == "placement_blocked") return brains::PlayerSensor::PLACEMENT_BLOCKED;
    if (name == "squad_size") return brains::PlayerSensor::SQUAD_SIZE;
    if (name == "idle_unit_count") return brains::PlayerSensor::IDLE_UNIT_COUNT;
    if (name == "unassigned_unit_count") return brains::PlayerSensor::UNASSIGNED_UNIT_COUNT;
    if (name == "can_assemble_squad") return brains::PlayerSensor::CAN_ASSEMBLE_SQUAD;
    if (name == "squad_has_target") return brains::PlayerSensor::SQUAD_HAS_TARGET;
    if (name == "enemy_detected") return brains::PlayerSensor::ENEMY_DETECTED;
    if (name == "enemy_base_found") return brains::PlayerSensor::ENEMY_BASE_FOUND;
    if (name == "squad_arrived") return brains::PlayerSensor::SQUAD_ARRIVED;
    if (name == "squad_complete") return brains::PlayerSensor::SQUAD_COMPLETE;
    if (name == "squad_missing_idle") return brains::PlayerSensor::SQUAD_MISSING_IDLE;
    if (name == "squad_missing_training") return brains::PlayerSensor::SQUAD_MISSING_TRAINING;
    if (name == "chance") return brains::PlayerSensor::CHANCE;
    if (name == "alarm_ticks_left") return brains::PlayerSensor::ALARM_TICKS_LEFT;
    if (name == "alarm_ticks_since") return brains::PlayerSensor::ALARM_TICKS_SINCE;
    if (name == "starport_accepts_orders") return brains::PlayerSensor::STARPORT_ACCEPTS_ORDERS;
    return std::nullopt;
}

bool isGameFunction(const std::string& name)
{
    return name == "worm_count" || name == "desired_worms" || toPlayerSensor(name);
}

std::optional<CompareOp> toCompareOp(const std::string& word)
{
    if (word == "<") return CompareOp::LESS;
    if (word == ">") return CompareOp::GREATER;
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

// the squad that THIS_SQUAD is in a rule: the SQUAD of that rule
constexpr std::string_view THIS_SQUAD = "THIS_SQUAD";
// SQUAD EACH_TEMPLATE: the rule is there once for every template
constexpr std::string_view EACH_TEMPLATE = "EACH_TEMPLATE";

using Templates = std::map<std::string, SquadComposition>; // by name

// what a squad can be called in a rule: its number, the name of its template or THIS_SQUAD
struct SquadNames {
    const Templates& templates;
    std::optional<brains::SquadId> thisSquad{};
    std::optional<SquadComposition> thisComposition{}; // when the SQUAD of the rule is a template
};

std::optional<brains::SquadId> toSquad(const SquadNames& names, const std::string& word)
{
    if (word == THIS_SQUAD) return names.thisSquad;
    if (const auto found = names.templates.find(word); found != names.templates.end()) return found->second.squad;
    const std::optional<int> number = toNumber(word);
    if (number && *number >= 0 && *number < std::to_underlying(brains::FIRST_TEMPLATE_SQUAD)) return brains::SquadId{*number};
    return std::nullopt;
}

std::optional<SquadComposition> toComposition(const SquadNames& names, const std::string& word)
{
    if (word == THIS_SQUAD) return names.thisComposition;
    if (const auto found = names.templates.find(word); found != names.templates.end()) return found->second;
    return std::nullopt;
}

// without the spaces and tabs around it
std::string trimmed(const std::string& text)
{
    const std::size_t start = text.find_first_not_of(" \t");
    return start == std::string::npos ? std::string{} : text.substr(start, text.find_last_not_of(" \t") + 1 - start);
}

// "<least>, <most>": two whole numbers, the first not above the second
std::optional<brains::NumberRange> toNumberRange(const std::string& argument)
{
    const std::size_t comma = argument.find(',');
    if (comma == std::string::npos) return std::nullopt;
    const std::optional<int> least = toNumber(trimmed(argument.substr(0, comma)));
    const std::optional<int> most = toNumber(trimmed(argument.substr(comma + 1)));
    if (!least || !most || *least > *most) return std::nullopt;
    return brains::NumberRange{*least, *most};
}

// a special is named as in specials.ini
std::optional<brains::SpecialType> toSpecial(const std::string& name)
{
    if (cIniUtils::caseInsCompare(name, "SABOTEUR")) return brains::SpecialType::SABOTEUR;
    if (cIniUtils::caseInsCompare(name, "FREMEN")) return brains::SpecialType::FREMEN;
    if (cIniUtils::caseInsCompare(name, "DEATHHAND")) return brains::SpecialType::DEATHHAND;
    return std::nullopt;
}

// a structure, unit or upgrade is named as in structures.ini, units.ini and upgrades.ini
std::optional<brains::PlayerValue> toPlayerValue(brains::PlayerSensor sensor, const std::string& argument, const SquadNames& names)
{
    using brains::PlayerSensor;
    const std::optional<structureID> structure = cIniUtils::findStructureType(argument);
    const std::optional<unitTypeID> unit = cIniUtils::findUnitType(argument);
    const upgradeTypeID upgrade = cIniUtils::findUpgradeType(argument);
    switch (sensor) {
        case PlayerSensor::SPICE_WITHIN_RADIUS:
            if (const std::optional<int> cells = toNumber(argument); cells && *cells >= 0) {
                return brains::PlayerValue{sensor, brains::Cells{*cells}};
            }
            break;
        case PlayerSensor::COUNT_BUILDING:
        case PlayerSensor::LOST_STRUCTURE_COUNT:
        case PlayerSensor::POWER_DRAIN:
        case PlayerSensor::IS_BUILDING_STRUCTURE:
            if (structure) return brains::PlayerValue{sensor, *structure};
            break;
        case PlayerSensor::STRUCTURE_AWAITING_PLACEMENT:
            if (structure) return brains::PlayerValue{sensor, *structure};
            break;
        case PlayerSensor::SQUAD_SIZE:
        case PlayerSensor::SQUAD_UNIT_COUNT:
            // "squad_size(<squad>)" or "squad_size(<squad>, <unit>)"
            if (const std::size_t comma = argument.find(','); comma != std::string::npos) {
                const std::optional<brains::SquadId> squad = toSquad(names, trimmed(argument.substr(0, comma)));
                const std::optional<unitTypeID> type = cIniUtils::findUnitType(trimmed(argument.substr(comma + 1)));
                if (squad && type) {
                    return brains::PlayerValue{brains::PlayerSensor::SQUAD_UNIT_COUNT, brains::SquadUnit{*squad, *type}};
                }
                break;
            }
            [[fallthrough]];
        case PlayerSensor::SQUAD_HAS_TARGET:
        case PlayerSensor::SQUAD_ARRIVED:
            if (const std::optional<brains::SquadId> squad = toSquad(names, argument)) {
                return brains::PlayerValue{sensor, *squad};
            }
            break;
        case PlayerSensor::SQUAD_COMPLETE:
        case PlayerSensor::SQUAD_MISSING_IDLE:
        case PlayerSensor::SQUAD_MISSING_TRAINING:
        case PlayerSensor::CAN_ASSEMBLE_SQUAD:
            if (const std::optional<SquadComposition> composition = toComposition(names, argument)) {
                return brains::PlayerValue{sensor, *composition};
            }
            break;
        case PlayerSensor::COUNT_UNIT:
        case PlayerSensor::IDLE_UNIT_COUNT:
        case PlayerSensor::UNASSIGNED_UNIT_COUNT:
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
        case PlayerSensor::CAN_BUILD_ENTITY:
            if (structure) return brains::PlayerValue{sensor, *structure};
            if (unit) return brains::PlayerValue{sensor, *unit};
            break;
        case PlayerSensor::UPGRADE_AVAILABLE:
            if (structure) return brains::PlayerValue{sensor, *structure};
            if (unit) return brains::PlayerValue{sensor, *unit};
            if (upgrade != upgradeTypeID::INVALID) return brains::PlayerValue{sensor, upgrade};
            break;
        case PlayerSensor::UPGRADE_APPLIED:
        case PlayerSensor::IS_UPGRADING:
            if (upgrade != upgradeTypeID::INVALID) return brains::PlayerValue{sensor, upgrade};
            break;
        case PlayerSensor::SPECIAL_AVAILABLE:
        case PlayerSensor::SPECIAL_READY:
            if (const std::optional<brains::SpecialType> special = toSpecial(argument)) {
                return brains::PlayerValue{sensor, *special};
            }
            break;
        case PlayerSensor::CHANCE:
            if (const std::optional<brains::NumberRange> range = toNumberRange(argument)) {
                return brains::PlayerValue{sensor, *range};
            }
            break;
        case PlayerSensor::ALARM_TICKS_LEFT:
        case PlayerSensor::ALARM_TICKS_SINCE:
            if (brains::EventSensors::isAlarm(argument)) return brains::PlayerValue{sensor, brains::VariableName{argument}};
            break;
        case PlayerSensor::BUILD_TIME:
            // "build_time(<unit>, <percent>)"
            if (const std::size_t comma = argument.find(','); comma != std::string::npos) {
                const std::optional<unitTypeID> type = cIniUtils::findUnitType(trimmed(argument.substr(0, comma)));
                const std::optional<int> percent = toNumber(trimmed(argument.substr(comma + 1)));
                if (type && percent && *percent >= 0) {
                    return brains::PlayerValue{sensor, brains::UnitPercent{*type, *percent}};
                }
            }
            break;
        case PlayerSensor::MONEY:
        case PlayerSensor::POWER_BALANCE:
        case PlayerSensor::IDLE_HARVESTER_COUNT:
        case PlayerSensor::ARMY_SIZE:
        case PlayerSensor::IDLE_ARMY_COUNT:
        case PlayerSensor::GAME_TIME:
        case PlayerSensor::MISSION_LEVEL:
        case PlayerSensor::RESERVED_MONEY:
        case PlayerSensor::SPICE_CAPACITY_RATIO:
        case PlayerSensor::CONSTRUCTION_YARD_IDLE:
        case PlayerSensor::PLACEMENT_BLOCKED:
        case PlayerSensor::HAS_LOST_STRUCTURE:
        case PlayerSensor::ENEMY_DETECTED:
        case PlayerSensor::ENEMY_BASE_FOUND:
        case PlayerSensor::STARPORT_ACCEPTS_ORDERS:
            if (argument.empty()) return brains::PlayerValue{sensor};
            break;
    }
    return std::nullopt;
}

// what the function expects between its parentheses
std::string argumentError(const std::string& name)
{
    if (name == "spice_within_radius") return "spice_within_radius() needs a number of cells";
    if (name == "count_building" || name == "is_building_structure" || name == "lost_structure_count" || name == "power_drain") return name + "() needs a structure";
    if (name == "structure_awaiting_placement") return "structure_awaiting_placement() needs a structure: two structures can be finished at the same time, so name the one to place";
    if (name == "squad_size") return "squad_size() needs the number or the template of a squad, and optionally a unit: squad_size(1, TANK)";
    if (name == "squad_has_target" || name == "squad_arrived") return name + "() needs the number or the template of a squad";
    if (name == "squad_complete" || name == "squad_missing_idle" || name == "squad_missing_training" || name == "can_assemble_squad") return name + "() needs the name of a squad template";
    if (name == "count_unit" || name == "is_training_unit" || name == "idle_unit_count" || name == "unassigned_unit_count") return name + "() needs a unit";
    if (name == "factory_idle") return "factory_idle() needs BARRACKS, WOR, LIGHTFACTORY, HEAVYFACTORY or HIGHTECH";
    if (name == "can_afford_entity") return "can_afford_entity() needs a structure or a unit";
    if (name == "can_build_entity") return "can_build_entity() needs a structure or a unit";
    if (name == "build_time") return "build_time() needs a unit and a percentage: build_time(TANK, 125)";
    if (name == "upgrade_available") return "upgrade_available() needs a structure, a unit or an upgrade";
    if (name == "upgrade_applied" || name == "is_upgrading") return name + "() needs an upgrade, named as in upgrades.ini";
    if (name == "special_available" || name == "special_ready") return name + "() needs SABOTEUR, FREMEN or DEATHHAND";
    if (name == "alarm_ticks_left" || name == "alarm_ticks_since") return name + "() needs the name of an alarm: base_attacked, harvester_attacked, unit_attacked, structure_decayed, constyard_attacked, repair_attacked or enemy_near_base";
    if (name == "chance") return "chance() needs two whole numbers, the first not above the second: chance(1, 100)";
    return std::format("unknown value '{}()'", name);
}

// the argument of a call without the spaces before commas, and with the squad that THIS_SQUAD stands for
std::string readableArgument(std::string argument, const SquadNames& names)
{
    for (std::size_t at = argument.find(" ,"); at != std::string::npos; at = argument.find(" ,")) {
        argument.erase(at, 1);
    }
    const std::size_t at = argument.find(THIS_SQUAD);
    if (at == std::string::npos || !names.thisSquad) return argument;
    std::string squad = std::to_string(std::to_underlying(*names.thisSquad));
    for (const auto& [templateName, composition] : names.templates) {
        if (composition.squad == *names.thisSquad) squad = templateName;
    }
    return argument.replace(at, THIS_SQUAD.size(), squad);
}

// a function that is not about a worm
std::optional<Operand> toGameFunction(const std::string& name, const std::string& argument, const SquadNames& names)
{
    if (const std::optional<brains::PlayerSensor> sensor = toPlayerSensor(name)) {
        std::optional<brains::PlayerValue> value = toPlayerValue(*sensor, argument, names);
        if (!value) return std::nullopt;
        value->text = std::format("{}({})", name, readableArgument(argument, names));
        return *value;
    }
    if (!argument.empty()) return std::nullopt;
    if (name == "worm_count") return brains::WormCount{};
    if (name == "desired_worms") return brains::DesiredWorms{};
    return std::nullopt;
}

// "FOR <variable> IN <item>, <item>, ...": the rule is loaded once per item, with $<variable> replaced by the item
struct ForLoop {
    std::string variable;
    std::vector<std::string> items;
};

// one item of a ForLoop
struct ForItem {
    std::string variable;
    std::string item;
};

// the length of the $<variable> at the start of text (0 when there is none)
std::size_t variableReferenceLength(std::string_view text)
{
    if (text.size() < 2 || text.front() != '$') return 0;
    std::size_t end = 1;
    while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '_')) {
        end++;
    }
    return end;
}

// text with every $<variable> replaced by the item; other $words stay as they are
std::string substituteForItem(const std::string& text, const ForItem& forItem)
{
    std::string result;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t length = variableReferenceLength(std::string_view(text).substr(at));
        if (length > 0 && text.compare(at + 1, length - 1, forItem.variable) == 0) {
            result += forItem.item;
        } else if (length > 0) {
            result += text.substr(at, length);
        } else {
            result += text[at];
        }
        at += std::max<std::size_t>(length, 1);
    }
    return result;
}

// the first $word in text that is not $<variable>, empty when there is none
std::string findUnknownVariable(const std::string& text, const std::string& variable)
{
    for (std::size_t at = text.find('$'); at != std::string::npos; at = text.find('$', at + 1)) {
        const std::size_t length = variableReferenceLength(std::string_view(text).substr(at));
        if (length == 0) {
            return "$";
        }
        if (text.compare(at + 1, length - 1, variable) != 0) {
            return text.substr(at, length);
        }
    }
    return "";
}

// "FOR s IN A, B, C" without the FOR
std::optional<ForLoop> toForLoop(const std::string& value, const std::string& ruleName, std::vector<std::string>& errors)
{
    const auto fail = [&](const std::string& reason) {
        errors.push_back(std::format("rule [{}]: {}", ruleName, reason));
        return std::nullopt;
    };
    const std::vector<std::string> words = splitWords(value);
    if (words.size() < 2 || words[1] != "IN" || !isVariableName(words[0])) {
        return fail("FOR is written as FOR <variable> IN <item>, <item>, ...");
    }
    const std::size_t afterIn = value.find("IN", value.find(words[0]) + words[0].size()) + 2;
    const std::string listText = value.substr(afterIn);
    ForLoop loop{words[0], {}};
    std::istringstream list(listText);
    if (const std::size_t lastChar = listText.find_last_not_of(" \t"); lastChar != std::string::npos && listText[lastChar] == ',') {
        return fail("FOR has an empty item in its list");
    }
    for (std::string item; std::getline(list, item, ',');) {
        const std::size_t first = item.find_first_not_of(" \t");
        const std::size_t last = item.find_last_not_of(" \t");
        if (first == std::string::npos) {
            return fail("FOR has an empty item in its list");
        }
        item = item.substr(first, last - first + 1);
        if (item.find_first_of(" \t") != std::string::npos) {
            return fail(std::format("FOR item '{}' has a space, separate items with a comma", item));
        }
        loop.items.push_back(item);
    }
    if (loop.items.empty()) {
        return fail("FOR has no items");
    }
    return loop;
}

class RuleReader {
public:
    // squadOverride: the template this rule is written for, instead of its SQUAD EACH_TEMPLATE
    RuleReader(const cSection& section, const std::string& name, const Templates& templates, std::vector<std::string>& errors,
               std::optional<std::string> squadOverride = std::nullopt, std::optional<ForItem> forItem = std::nullopt) :
        m_section(section),
        m_name(name),
        m_errors(errors),
        m_names{templates},
        m_squadOverride(std::move(squadOverride)),
        m_forItem(std::move(forItem))
    {
    }

    AIRule read()
    {
        readLines();

        AIRule rule;
        rule.name = m_name;
        readSquad(rule);
        readWhen(rule);
        readDo(rule);
        rule.priority = brains::RulePriority{readNumber("PRIORITY")};
        readCooldown(rule);
        readThrottle(rule);
        rule.once = m_once;
        readWeight(rule);
        checkSubject(rule);
        checkTarget(rule);
        return rule;
    }

private:
    const cSection& m_section;
    const std::string& m_name;
    std::vector<std::string>& m_errors;
    SquadNames m_names;
    std::optional<std::string> m_squadOverride;
    std::optional<ForItem> m_forItem; // the FOR item this copy of the rule is written for
    std::map<std::string, std::string> m_values; // by KEY
    bool m_once = false; // a line ONCE, which has no value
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
        for (std::string line : m_section.getData()) {
            const std::size_t keyEnd = line.find_first_of(" \t");
            const std::string key = line.substr(0, keyEnd);
            if (key == "FOR" && m_forItem) {
                continue; // read by the loader
            }
            if (m_forItem) {
                line = substituteForItem(line, *m_forItem);
            }
            if (key == "ONCE" && (keyEnd == std::string::npos || line.find_first_not_of(" \t", keyEnd) == std::string::npos)) {
                if (m_once) {
                    fail("ONCE is given twice");
                }
                m_once = true;
                continue;
            }
            if (line.contains('=')) {
                fail(std::format("line '{}' uses '=', write KEY value", line));
            } else if (key != "WHEN" && key != "DO" && key != "PRIORITY" && key != "COOLDOWN" && key != "THROTTLE" && key != "SQUAD" && key != "WEIGHT") {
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

    // WEIGHT <number> or a sum of numbers and functions about the player, optional, 1 when left out:
    // WEIGHT 20 + 5 * count_unit(TRIKE) - count_building(SILO). It counts as 1 to 100 when the game plays.
    void readWeight(AIRule& rule)
    {
        if (!m_values.contains("WEIGHT")) return;
        const std::string value = readValue("WEIGHT");
        m_words = splitWords(value);
        m_at = 0;
        if (m_words.empty() || !checkCalls(value)) return;

        brains::Weight weight;
        weight.terms.clear();
        bool negative = false;
        do {
            brains::WeightTerm term{negative, {}};
            do {
                const std::optional<Operand> factor = readOperand(rule);
                if (!factor) return;
                if (!std::holds_alternative<brains::ScriptValue>(*factor) && !std::holds_alternative<brains::PlayerValue>(*factor)) {
                    fail("WEIGHT only takes numbers and functions about the player");
                    return;
                }
                term.factors.push_back(*factor);
            } while (accept("*"));
            weight.terms.push_back(std::move(term));
            negative = peek() == "-";
        } while (accept("+") || accept("-"));

        if (m_at < m_words.size()) {
            fail(std::format("WEIGHT '{}': expected + - or * after a number or function, found '{}'", value, peek()));
            return;
        }
        rule.weight = std::move(weight);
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

    // THROTTLE <ticks>, optional: a rule that is not about a worm is not checked for that many ticks after its conditions
    // did not hold or its action did nothing
    void readThrottle(AIRule& rule)
    {
        if (!m_values.contains("THROTTLE")) return;

        const std::string value = readValue("THROTTLE");
        const std::optional<int> ticks = toNumber(value);
        if (!ticks) {
            fail(std::format("THROTTLE '{}' is not a whole number", value));
        } else if (*ticks < 0) {
            fail("THROTTLE can not be negative");
        } else {
            rule.throttle = brains::BrainTicks{*ticks};
        }
    }

    // conditions about one worm only go with rules that run for every worm
    void checkSubject(const AIRule& rule)
    {
        if (rule.action == RuleAction::CREATE_WORM && brains::hasWormCondition(rule.when)) {
            fail("create_worm() only goes with comparisons, not with conditions about a worm");
        }
        const bool isAboutTemplate = rule.action == RuleAction::TRAIN_MISSING_UNIT || rule.action == RuleAction::ASSIGN_MISSING_UNIT;
        const bool isAboutSquad = isAboutTemplate || rule.action == RuleAction::ASSIGN_UNIT || rule.action == RuleAction::RELEASE_SQUAD ||
                                  rule.action == RuleAction::SELECT_SQUAD_TARGET || rule.action == RuleAction::MOVE_SQUAD;
        const bool takesSquad = rule.action == RuleAction::RECALL_DAMAGED_UNITS || rule.action == RuleAction::SEND_TO_THREAT;
        const bool isBuild = rule.action == RuleAction::TRAIN_UNIT || rule.action == RuleAction::BUILD_STRUCTURE ||
                             rule.action == RuleAction::PLACE_STRUCTURE || rule.action == RuleAction::PLACE_NEW_STRUCTURE || rule.action == RuleAction::CANCEL_STRUCTURE || rule.action == RuleAction::REBUILD_LOST || rule.action == RuleAction::ORDER_FROM_STARPORT ||
                             rule.action == RuleAction::START_UPGRADE || rule.action == RuleAction::LAUNCH_SPECIAL || rule.action == RuleAction::SCOUT ||
                             rule.action == RuleAction::RESERVE_MONEY || rule.action == RuleAction::PAUSE || rule.action == RuleAction::LOAD_RULES ||
                             rule.action == RuleAction::REPAIR_STRUCTURE || rule.action == RuleAction::SET_REPAIR_RATE || rule.action == RuleAction::EJECT_REPAIRING_UNITS || takesSquad;
        if ((isBuild || isAboutSquad) && brains::hasWormCondition(rule.when)) {
            fail("train_unit(), build_structure(), rebuild_lost(), place_structure(), place_new_structure(), cancel_structure(), order_from_starport(), start_upgrade(), launch_special(), scout(), reserve_money(), pause(), repair_structure(), recall_damaged_units(), send_to_threat(), set_repair_rate(), eject_repairing_units(), load_rules() and the actions about a squad are not about a worm: no conditions about a worm in WHEN");
        }
        if (isAboutSquad && !rule.squad) {
            fail("an action about a squad needs a line SQUAD <number or template>");
        } else if (!isAboutSquad && !takesSquad && rule.squad) {
            fail("SQUAD only goes with the actions about a squad: assign_unit(), release_squad(), select_squad_target(), move_squad(), train_missing_unit() and assign_missing_unit(), and optionally with recall_damaged_units() and send_to_threat()");
        } else if (isAboutTemplate && !rule.composition) {
            fail("train_missing_unit() and assign_missing_unit() need a SQUAD that is the name of a squad template");
        }
        if (!rule.isGameRule() && m_values.contains("WEIGHT")) {
            fail("WEIGHT only goes with a rule that is not about a worm");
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
            if (const auto* group = std::get_if<std::vector<Condition>>(&condition.term)) {
                if (!condition.anyOf) return hasTarget(*group);
                return std::ranges::all_of(*group, [](const Condition& side) { return hasTarget({side}); });
            }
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

        std::optional<std::vector<Condition>> when = readAny(rule);
        if (!when) return;

        if (m_at < m_words.size()) {
            fail("')' without '('");
            return;
        }
        rule.when = std::move(*when);
    }

    // <all> [OR <all> ...], up to the end or a ')': AND binds stronger than OR
    std::optional<std::vector<Condition>> readAny(AIRule& rule)
    {
        std::optional<std::vector<Condition>> first = readAll(rule);
        if (!first || peek() != "OR") return first;

        std::vector<Condition> sides{Condition{std::move(*first)}};
        while (accept("OR")) {
            std::optional<std::vector<Condition>> side = readAll(rule);
            if (!side) return std::nullopt;
            sides.push_back(Condition{std::move(*side)});
        }
        return std::vector<Condition>{Condition{std::move(sides), false, true}};
    }

    // <condition> [AND <condition> ...], up to the end, a ')' or an OR
    std::optional<std::vector<Condition>> readAll(AIRule& rule)
    {
        std::vector<Condition> conditions;
        do {
            std::optional<Condition> condition = readCondition(rule);
            if (!condition) return std::nullopt;
            conditions.push_back(std::move(*condition));
        } while (accept("AND"));

        if (!peek().empty() && peek() != ")" && peek() != "OR") {
            fail(std::format("expected AND or OR in WHEN, found '{}'", peek()));
            return std::nullopt;
        }
        return conditions;
    }

    std::optional<Condition> readCondition(AIRule& rule)
    {
        // NOT negates the one condition, or the group in parentheses, after it
        const bool negated = accept("NOT");
        if (negated && (peek().empty() || peek() == "NOT" || peek() == "AND" || peek() == "OR" || peek() == ")")) {
            fail("NOT needs a condition after it");
        } else if (peek().empty()) {
            fail(std::format("WHEN ends with {}", m_words[m_at - 1]));
        } else if (peek() == "AND" || peek() == "OR" || peek() == ")") {
            fail(std::format("expected a condition, found '{}'", peek()));
        } else if (peek() == "(" && !comparesAhead() && accept("(")) {
            std::optional<std::vector<Condition>> group = readAny(rule);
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
        const std::string first = isCall ? peek() + "()" : peek();

        if (!comparesAhead()) {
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
        const std::size_t start = m_at;
        const std::optional<Operand> left = readExpression(rule);
        if (!left) return std::nullopt;
        const std::string leftText = wordsAsText(start, m_at);
        const std::optional<CompareOp> op = toCompareOp(peek());
        if (!op) {
            fail(std::format("expected < > IS or an operator after '{}', found '{}'", leftText, peek()));
            return std::nullopt;
        }
        take();
        if (peek().empty()) {
            fail(std::format("nothing to compare '{}' with", leftText));
            return std::nullopt;
        }
        const std::optional<Operand> right = readExpression(rule);
        if (!right) return std::nullopt;
        return asCondition(Comparison{*left, *op, *right}, negated);
    }

    // the words from up to (not including) until, as they were written: "money() + 5"
    std::string wordsAsText(std::size_t from, std::size_t until) const
    {
        std::string text;
        for (std::size_t at = from; at < until; at++) {
            const std::string& word = m_words[at];
            const bool glued = word == "(" || word == ")" || text.empty() || text.back() == '(';
            text += (glued ? "" : " ") + word;
        }
        return text;
    }

    // whether a < > or IS follows before the end of this condition (outside parentheses that are opened after this
    // point), so "(a + 1) < b" is a comparison and "(a < 1 AND b < 2)" is a group
    bool comparesAhead() const
    {
        int depth = 0;
        for (std::size_t ahead = 0; !peek(ahead).empty(); ahead++) {
            const std::string word = peek(ahead);
            if (word == "(") {
                depth++;
            } else if (word == ")") {
                if (depth == 0) return false;
                depth--;
            } else if (depth == 0 && toCompareOp(word)) {
                return true;
            } else if (depth == 0 && (word == "AND" || word == "OR")) {
                return false;
            }
        }
        return false;
    }

    // numbers, variables and functions with + - and *, and parentheses: "money() - 2 * count_building(SILO)". The
    // operators are words of their own, so with spaces around them. * goes before + and -, the rest goes from left to
    // right. A single value is itself, so it can be a function about a worm.
    std::optional<Operand> readExpression(AIRule& rule)
    {
        std::optional<Operand> result = readProduct(rule);
        while (result && (peek() == "+" || peek() == "-")) {
            const ArithmeticOp op = take() == "+" ? ArithmeticOp::ADD : ArithmeticOp::SUBTRACT;
            result = readArithmetic(rule, *result, op, &RuleReader::readProduct);
        }
        return result;
    }

    std::optional<Operand> readProduct(AIRule& rule)
    {
        std::optional<Operand> result = readTerm(rule);
        while (result && accept("*")) {
            result = readArithmetic(rule, *result, ArithmeticOp::MULTIPLY, &RuleReader::readTerm);
        }
        return result;
    }

    std::optional<Operand> readArithmetic(AIRule& rule, const Operand& left, ArithmeticOp op,
                                          std::optional<Operand> (RuleReader::*readRight)(AIRule&))
    {
        const char symbol = op == ArithmeticOp::ADD ? '+' : (op == ArithmeticOp::SUBTRACT ? '-' : '*');
        if (peek().empty() || peek() == ")") {
            fail(std::format("expected a value after '{}'", symbol));
            return std::nullopt;
        }
        const std::optional<Operand> right = (this->*readRight)(rule);
        if (!right) return std::nullopt;
        if (std::holds_alternative<RuleCondition>(left) || std::holds_alternative<RuleCondition>(*right)) {
            fail("a function about a worm can not be used in arithmetic");
            return std::nullopt;
        }
        return Operand{std::make_shared<const Arithmetic>(Arithmetic{left, op, *right})};
    }

    // a value, or an expression in parentheses
    std::optional<Operand> readTerm(AIRule& rule)
    {
        if (!accept("(")) return readOperand(rule);

        const std::optional<Operand> inner = readExpression(rule);
        if (inner && !accept(")")) {
            fail(peek().empty() ? "'(' is not closed" : std::format("expected '+', '-', '*' or ')', found '{}'", peek()));
            return std::nullopt;
        }
        return inner;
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
            std::string argument;
            while (!peek().empty() && peek() != ")") {
                argument += (argument.empty() ? "" : " ") + take();
            }
            const std::optional<Operand> function = toGameFunction(word, argument, m_names);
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
        } else if (words.front() == "train_unit" || words.front() == "build_structure" || words.front() == "place_new_structure" || words.front() == "order_from_starport") {
            readBuild(rule, words);
        } else if (words.front() == "rebuild_lost") {
            readRebuildLost(rule, words);
        } else if (words.front() == "pause") {
            readPause(rule, words);
        } else if (words.front() == "load_rules") {
            readLoadRules(rule, words);
        } else if (words.front() == "start_upgrade") {
            readStartUpgrade(rule, words);
        } else if (words.front() == "reserve_money") {
            readReserveMoney(rule, words);
        } else if (words.front() == "repair_structure" || words.front() == "recall_damaged_units") {
            readBelowPercent(rule, words);
        } else if (words.front() == "set_repair_rate") {
            readSetRepairRate(rule, words);
        } else if (words.front() == "eject_repairing_units") {
            readEjectRepairingUnits(rule, words);
        } else if (words.front() == "send_to_threat") {
            readSendToThreat(rule, words);
        } else if (words.front() == "launch_special") {
            readLaunchSpecial(rule, words);
        } else if (words.front() == "assign_unit") {
            readAssignUnit(rule, words);
        } else if (words.front() == "select_squad_target") {
            readSelectSquadTarget(rule, words);
        } else if (words.front() == "scout") {
            readScout(rule, words);
        } else if (const std::optional<RuleAction> action = toActionCall(words)) {
            rule.action = *action;
        } else {
            fail(std::format("unknown action '{}'", value));
        }
    }

    // train_unit(<unit>), order_from_starport(<unit>), build_structure(<structure>) or place_new_structure(<structure>), named as in units.ini and
    // structures.ini
    void readBuild(AIRule& rule, const std::vector<std::string>& words)
    {
        const bool isUnit = words.front() != "build_structure" && words.front() != "place_new_structure";
        if (words.front() == "place_new_structure") {
            rule.action = RuleAction::PLACE_NEW_STRUCTURE;
        } else if (!isUnit) {
            rule.action = RuleAction::BUILD_STRUCTURE;
        } else if (words.front() == "train_unit") {
            rule.action = RuleAction::TRAIN_UNIT;
        } else {
            rule.action = RuleAction::ORDER_FROM_STARPORT;
        }
        if (words.size() != 4 || words[1] != "(" || words[3] != ")") {
            fail(std::format("{}() needs {}", words.front(), isUnit ? "a unit" : "a structure"));
        } else if (isUnit) {
            rule.unit = cIniUtils::findUnitType(words[2]);
            if (!rule.unit) fail(std::format("{}() needs a unit, '{}' is not one", words.front(), words[2]));
        } else {
            rule.structure = cIniUtils::findStructureType(words[2]);
            if (!rule.structure) fail(std::format("{}() needs a structure, '{}' is not one", words.front(), words[2]));
        }
    }

    // rebuild_lost(<structure>, <structure>, ...), named as in structures.ini: the list is the order of the rebuilding
    void readRebuildLost(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::REBUILD_LOST;
        constexpr const char* needs = "rebuild_lost() needs one or more structures, like rebuild_lost(WINDTRAP, REFINERY)";
        if (words.size() < 4 || words[1] != "(" || words.back() != ")") {
            fail(needs);
            return;
        }
        std::string list;
        for (std::size_t i = 2; i + 1 < words.size(); i++) {
            list += words[i];
        }
        std::istringstream stream(list);
        for (std::string name; std::getline(stream, name, ',');) {
            const std::optional<structureID> type = cIniUtils::findStructureType(name);
            if (!type) {
                fail(std::format("rebuild_lost() needs structures, '{}' is not one", name));
                return;
            }
            if (std::ranges::find(rule.structures, *type) != rule.structures.end()) {
                fail(std::format("rebuild_lost() has {} twice", name));
                return;
            }
            rule.structures.push_back(*type);
        }
        if (rule.structures.empty() || list.back() == ',' || list.find(",,") != std::string::npos) fail(needs);
    }

    // scout() or scout(<unit>), the unit named as in units.ini
    void readScout(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SCOUT;
        const bool hasUnit = words.size() == 4;
        if ((words.size() != 3 && !hasUnit) || words[1] != "(" || words.back() != ")") {
            fail("scout() needs nothing or a unit");
        } else if (hasUnit) {
            rule.unit = cIniUtils::findUnitType(words[2]);
            if (!rule.unit) fail(std::format("scout() needs a unit, '{}' is not one", words[2]));
        }
    }

    // start_upgrade(<upgrade>), named as in upgrades.ini
    void readStartUpgrade(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::START_UPGRADE;
        if (words.size() != 4 || words[1] != "(" || words[3] != ")") {
            fail("start_upgrade() needs an upgrade, named as in upgrades.ini");
            return;
        }
        const upgradeTypeID upgrade = cIniUtils::findUpgradeType(words[2]);
        if (upgrade == upgradeTypeID::INVALID) {
            fail(std::format("start_upgrade() needs an upgrade, '{}' is not one", words[2]));
        } else {
            rule.upgrade = upgrade;
        }
    }

    // reserve_money(<amount>), an amount being a whole number or a variable, or reserve_money(<structure or unit>)
    void readReserveMoney(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::RESERVE_MONEY;
        const std::string error = "reserve_money() needs an amount of 0 or more, a variable, a structure or a unit";
        if (words.size() != 4 || words[1] != "(" || words[3] != ")") {
            fail(error);
            return;
        }
        const std::string& argument = words[2];
        if (const std::optional<int> amount = toNumber(argument); amount && *amount >= 0) {
            rule.reserve = Operand{ScriptValue{*amount}};
        } else if (const std::optional<structureID> structure = cIniUtils::findStructureType(argument)) {
            rule.reserve = *structure;
        } else if (const std::optional<unitTypeID> unit = cIniUtils::findUnitType(argument)) {
            rule.reserve = *unit;
        } else if (isVariableName(argument)) {
            rule.reserve = Operand{brains::VariableName{argument}};
        } else {
            fail(error);
        }
    }

    // launch_special(<special>) or launch_special(<special>, <target>): ENEMY (the default), ENEMY_STRUCTURE,
    // ENEMY_UNIT, or a cell as a whole number or a variable
    void readLaunchSpecial(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::LAUNCH_SPECIAL;
        const std::string error = "launch_special() needs DEATHHAND, and optionally a target: ENEMY, ENEMY_STRUCTURE, ENEMY_UNIT, a cell or a variable";
        if (words.size() < 4 || words[1] != "(" || words.back() != ")") {
            fail(error);
            return;
        }
        std::string arguments;
        for (std::size_t i = 2; i + 1 < words.size(); i++) {
            arguments += words[i];
        }
        const std::size_t comma = arguments.find(',');
        const std::optional<brains::SpecialType> special = toSpecial(arguments.substr(0, comma));
        const std::string target = comma == std::string::npos ? "ENEMY" : arguments.substr(comma + 1);
        if (!special) {
            fail(error);
            return;
        }
        if (*special != brains::SpecialType::DEATHHAND) {
            fail("launch_special() only fires DEATHHAND: the saboteur and the fremen arrive by themselves");
            return;
        }

        brains::SpecialLaunch launch{*special, brains::SpecialTarget::ENEMY};
        if (target == "ENEMY_STRUCTURE") {
            launch.target = brains::SpecialTarget::ENEMY_STRUCTURE;
        } else if (target == "ENEMY_UNIT") {
            launch.target = brains::SpecialTarget::ENEMY_UNIT;
        } else if (const std::optional<int> cell = toNumber(target); cell && *cell >= 0) {
            launch.target = Operand{ScriptValue{*cell}};
        } else if (isVariableName(target)) {
            launch.target = Operand{brains::VariableName{target}};
        } else if (target != "ENEMY") {
            fail(error);
            return;
        }
        rule.launch = launch;
    }

    // SQUAD <number> or SQUAD <template name>, the squad the actions of the rule are about
    void readSquad(AIRule& rule)
    {
        const auto found = m_values.find("SQUAD");
        if (found == m_values.end()) return;

        const std::string& word = m_squadOverride ? *m_squadOverride : found->second;
        if (const std::optional<SquadComposition> composition = toComposition(m_names, word)) {
            rule.squad = composition->squad;
            rule.composition = composition;
            m_names.thisComposition = composition;
        } else if (const std::optional<brains::SquadId> squad = word == THIS_SQUAD ? std::nullopt : toSquad(m_names, word)) {
            rule.squad = squad;
        } else {
            fail(std::format("SQUAD '{}' is not a whole number below {}, or the name of a [SquadTemplate]", word,
                             std::to_underlying(brains::FIRST_TEMPLATE_SQUAD)));
        }
        m_names.thisSquad = rule.squad;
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

    // select_squad_target(RANDOM_CELL), select_squad_target(ENEMY), (ENEMY_STRUCTURE) or (ANY_ENEMY)
    void readSelectSquadTarget(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SELECT_SQUAD_TARGET;
        if (words.size() != 4 || words[1] != "(" || words[3] != ")" || (words[2] != "RANDOM_CELL" && words[2] != "ENEMY" && words[2] != "ENEMY_STRUCTURE" && words[2] != "ANY_ENEMY")) {
            fail("select_squad_target() needs RANDOM_CELL, ENEMY, ENEMY_STRUCTURE or ANY_ENEMY");
        } else {
            if (words[2] == "ENEMY") {
                rule.squadTarget = brains::SquadTarget::ENEMY;
            } else if (words[2] == "ANY_ENEMY") {
                rule.squadTarget = brains::SquadTarget::ANY_ENEMY;
            } else if (words[2] == "ENEMY_STRUCTURE") {
                rule.squadTarget = brains::SquadTarget::ENEMY_STRUCTURE;
            } else {
                rule.squadTarget = brains::SquadTarget::RANDOM_CELL;
            }
        }
    }

    // a whole number of 0 or more, or a variable
    static std::optional<Operand> toAmount(const std::string& word)
    {
        if (const std::optional<int> amount = toNumber(word); amount && *amount >= 0) return Operand{ScriptValue{*amount}};
        if (isVariableName(word)) return Operand{brains::VariableName{word}};
        return std::nullopt;
    }

    // repair_structure(<percent>) or recall_damaged_units(<percent>[, <percent near a fight>])
    void readBelowPercent(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = words.front() == "repair_structure" ? RuleAction::REPAIR_STRUCTURE : RuleAction::RECALL_DAMAGED_UNITS;
        std::string arguments;
        if (words.size() >= 4 && words[1] == "(" && words.back() == ")") {
            for (std::size_t i = 2; i + 1 < words.size(); i++) {
                arguments += words[i];
            }
        }
        const std::size_t comma = arguments.find(',');
        rule.belowPercent = toAmount(arguments.substr(0, comma));
        if (comma != std::string::npos && rule.action == RuleAction::RECALL_DAMAGED_UNITS) {
            rule.belowPercentNearFight = toAmount(arguments.substr(comma + 1));
            if (!rule.belowPercentNearFight) rule.belowPercent.reset();
        } else if (comma != std::string::npos) {
            rule.belowPercent.reset();
        }
        if (!rule.belowPercent) {
            fail(std::format("{}() needs a percent of the hit points: a whole number of 0 or more, or a variable", words.front()));
        }
    }

    // load_rules("<file>"): the file is read when the action runs, from the working directory of the game
    void readLoadRules(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::LOAD_RULES;
        std::string file;
        if (words.size() >= 4 && words[1] == "(" && words.back() == ")") {
            for (std::size_t i = 2; i + 1 < words.size(); i++) {
                file += (file.empty() ? "" : " ") + words[i];
            }
        }
        if (file.size() > 2 && file.front() == '"' && file.back() == '"' && file.find('"', 1) == file.size() - 1) {
            rule.rulesFile = file.substr(1, file.size() - 2);
        } else {
            fail("load_rules() needs the name of a rule file between quotes: load_rules(\"Combat.brn\")");
        }
    }

    // set_repair_rate(<percent>)
    void readSetRepairRate(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SET_REPAIR_RATE;
        if (words.size() == 4 && words[1] == "(" && words[3] == ")" && words[2] != "0") {
            rule.repairRate = toAmount(words[2]);
        }
        if (!rule.repairRate) fail("set_repair_rate() needs a percent: a whole number of 1 or more, or a variable");
    }

    // eject_repairing_units(<cell>)
    void readEjectRepairingUnits(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::EJECT_REPAIRING_UNITS;
        if (words.size() == 4 && words[1] == "(" && words[3] == ")") {
            rule.ejectCell = toAmount(words[2]);
        }
        if (!rule.ejectCell) fail("eject_repairing_units() needs a cell: a whole number or a variable");
    }

    // send_to_threat(<cell>, <count>)
    void readSendToThreat(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SEND_TO_THREAT;
        std::string arguments;
        if (words.size() >= 4 && words[1] == "(" && words.back() == ")") {
            for (std::size_t i = 2; i + 1 < words.size(); i++) {
                arguments += words[i];
            }
        }
        const std::size_t comma = arguments.find(',');
        if (comma != std::string::npos) {
            const std::optional<Operand> cell = toAmount(arguments.substr(0, comma));
            const std::optional<Operand> count = toAmount(arguments.substr(comma + 1));
            if (cell && count) {
                rule.threat = brains::ThreatResponse{*cell, *count};
                return;
            }
        }
        fail("send_to_threat() needs a cell and a number of units, each a whole number or a variable");
    }

    // pause(<ticks>) or pause(chance(<least>, <most>)), not below 0
    void readPause(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::PAUSE;
        const std::string error = "pause() needs a whole number of brain ticks, 0 or more, or chance(<least>, <most>) with least 0 or more";
        if (words.size() < 4 || words[1] != "(" || words.back() != ")") {
            fail(error);
            return;
        }
        m_words = words;
        m_at = 2;
        const std::optional<Operand> ticks = readOperand(rule);
        if (!ticks) return;

        const auto* number = std::get_if<ScriptValue>(&*ticks);
        const auto* function = std::get_if<brains::PlayerValue>(&*ticks);
        const bool isNumber = number && std::to_underlying(*number) >= 0;
        const bool isChance = function && function->sensor == brains::PlayerSensor::CHANCE &&
                              std::get<brains::NumberRange>(function->argument).least >= 0;
        if ((!isNumber && !isChance) || m_at != m_words.size() - 1) {
            fail(error);
            return;
        }
        rule.pauseTicks = *ticks;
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
        const std::optional<Operand> value = readExpression(rule);
        if (!value) return;

        if (m_at != m_words.size()) {
            fail(peek() == "/" ? "there is no division, only + - and *" :
                 std::format("SET needs one value or an expression with + - and * after TO, found '{}' after it", peek()));
            return;
        }
        rule.assignment = brains::Assignment{words[1], *value};
    }
};

void collectVariables(const Operand& operand, std::vector<std::string>& names)
{
    if (const auto* variable = std::get_if<brains::VariableName>(&operand)) {
        names.push_back(variable->name);
    } else if (const auto* arithmetic = std::get_if<std::shared_ptr<const brains::Arithmetic>>(&operand)) {
        collectVariables((*arithmetic)->left, names);
        collectVariables((*arithmetic)->right, names);
    }
}

void collectVariables(const std::vector<Condition>& conditions, std::vector<std::string>& names)
{
    for (const Condition& condition : conditions) {
        if (const auto* group = std::get_if<std::vector<Condition>>(&condition.term)) {
            collectVariables(*group, names);
        } else if (const auto* comparison = std::get_if<Comparison>(&condition.term)) {
            collectVariables(comparison->left, names);
            collectVariables(comparison->right, names);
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
            collectVariables(rule.assignment->value, names);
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

// the INI reader keeps the last value, the rule file has to say which one is meant.
// Only for [StateVariables] and [Alarms]: a name given twice elsewhere, like in [Meta], is not checked.
void checkNoDuplicateNames(const cSection& section, const std::string& name, std::vector<std::string>& errors)
{
    for (const std::string& key : section.getDuplicateKeys()) {
        errors.push_back(std::format("section [{}]: '{}' is given more than once", name, key));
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

// "<alarm> = <brain ticks>": how long an alarm stays on when no rule handles it
void readAlarms(const cSection& section, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors)
{
    checkOnlyKeyValues(section, "Alarms", errors);
    checkNoDuplicateNames(section, "Alarms", errors);
    for (const std::string& name : section.getKeys()) {
        const std::optional<int> ticks = toNumber(section.getStringValue(name));
        if (!brains::EventSensors::isAlarm(name)) {
            errors.push_back(std::format("section [Alarms]: '{}' is not an alarm", name));
        } else if (!ticks || *ticks < 1) {
            errors.push_back(std::format("section [Alarms]: '{}' needs a whole number of brain ticks, at least 1", name));
        } else {
            ruleSet.alarmTicks.emplace(name, *ticks);
        }
    }
}

// TRUE, FALSE, a number or a function that is not about a worm
std::optional<Operand> toStartValue(const std::string& value, const Templates& templates)
{
    if (const std::optional<ScriptValue> number = toValue(value)) return *number;
    const std::vector<std::string> words = splitWords(value);
    if (words.size() < 3 || words.size() > 4 || !value.starts_with(words[0] + "(") || words.back() != ")") return std::nullopt;
    return toGameFunction(words[0], words.size() == 4 ? words[2] : "", SquadNames{templates});
}

void readStateVariables(const cSection& section, const Templates& templates, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors)
{
    checkOnlyKeyValues(section, "StateVariables", errors);
    checkNoDuplicateNames(section, "StateVariables", errors);
    for (const std::string& name : section.getKeys()) {
        const std::optional<Operand> value = toStartValue(section.getStringValue(name), templates);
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

// the name in "SquadTemplate: <name>", empty when the section is not a squad template
std::string toTemplateName(const std::string& sectionName)
{
    constexpr std::string_view PREFIX = "SquadTemplate:";
    if (!sectionName.starts_with(PREFIX)) return "";
    const std::size_t start = sectionName.find_first_not_of(" \t", PREFIX.size());
    return start == std::string::npos ? "" : sectionName.substr(start);
}

// a letter, then letters, digits or '_': it can not be taken for a number, and is one word
bool isTemplateName(const std::string& name)
{
    const auto isLetter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    return !name.empty() && isLetter(name.front()) && std::ranges::all_of(name, [&](char c) {
        return isLetter(c) || (c >= '0' && c <= '9') || c == '_';
    });
}

// <unit>:<count>, <unit>:<count>, ... with the units named as in units.ini
std::optional<std::vector<brains::SquadSlot>> readComposition(const std::string& value, const std::string& name,
                                                             std::vector<std::string>& errors)
{
    std::vector<brains::SquadSlot> slots;
    std::istringstream stream(value);
    for (std::string item; std::getline(stream, item, ',');) {
        const std::size_t start = item.find_first_not_of(" \t");
        const std::size_t end = item.find_last_not_of(" \t");
        const std::string text = start == std::string::npos ? "" : item.substr(start, end - start + 1);
        const std::size_t colon = text.find(':');
        const std::string unitName = text.substr(0, colon);
        const std::optional<unitTypeID> unit = cIniUtils::findUnitType(unitName);
        const std::optional<int> count = toNumber(colon == std::string::npos ? "" : text.substr(colon + 1));
        if (!unit || !count || *count < 1) {
            errors.push_back(std::format("squad template [{}]: '{}' is not <unit>:<count>, with a unit as in units.ini and a count of at least 1", name, text));
            return std::nullopt;
        }
        if (std::ranges::any_of(slots, [&](const brains::SquadSlot& slot) { return slot.unit == *unit; })) {
            errors.push_back(std::format("squad template [{}]: '{}' is given twice", name, unitName));
            return std::nullopt;
        }
        slots.push_back({*unit, brains::UnitCount{*count}});
    }
    if (slots.empty()) {
        errors.push_back(std::format("squad template [{}]: composition has no units", name));
        return std::nullopt;
    }
    return slots;
}

// [SquadTemplate: <name>] has one line: composition = <unit>:<count>, ...
void readSquadTemplate(const cSection& section, const std::string& name, Templates& templates, brains::AIRuleSet& ruleSet,
                       std::vector<std::string>& errors)
{
    for (const std::string& line : section.getData()) {
        errors.push_back(std::format("squad template [{}]: line '{}' is not 'name = value'", name, line));
    }
    for (const std::string& key : section.getKeys()) {
        if (key != "composition") {
            errors.push_back(std::format("squad template [{}]: unknown name '{}'", name, key));
        }
    }
    if (!isTemplateName(name) || name == THIS_SQUAD || name == EACH_TEMPLATE) {
        errors.push_back(std::format("squad template [{}]: the name is a letter followed by letters, digits or '_', and not {} or {}", name, THIS_SQUAD, EACH_TEMPLATE));
        return;
    }
    if (templates.contains(name)) {
        errors.push_back(std::format("squad template [{}] is given twice", name));
        return;
    }
    const std::vector<std::string> keys = section.getKeys();
    if (std::ranges::find(keys, "composition") == keys.end()) {
        errors.push_back(std::format("squad template [{}]: composition is missing", name));
        return;
    }
    const std::optional<std::vector<brains::SquadSlot>> slots = readComposition(section.getStringValue("composition"), name, errors);
    if (!slots) return;

    const brains::SquadId squad{std::to_underlying(brains::FIRST_TEMPLATE_SQUAD) + static_cast<int>(templates.size())};
    const SquadComposition composition{squad, *slots};
    templates.emplace(name, composition);
    ruleSet.squadTemplates.push_back({name, composition});
}

// whether the rule is written for every template: SQUAD EACH_TEMPLATE
bool isForEachTemplate(const cSection& section)
{
    return std::ranges::any_of(section.getData(), [](const std::string& line) {
        return splitWords(line) == std::vector<std::string>{"SQUAD", std::string(EACH_TEMPLATE)};
    });
}

// the value of the FOR line of the rule, when it has one
std::optional<std::string> findForLine(const cSection& section)
{
    for (const std::string& line : section.getData()) {
        if (line == "FOR" || line.starts_with("FOR ") || line.starts_with("FOR\t")) {
            return line.size() > 3 ? line.substr(3) : "";
        }
    }
    return std::nullopt;
}

// a rule with a FOR line becomes one rule per item, in list order
void readForRule(const cSection& section, const std::string& ruleName, const std::string& forValue, const Templates& templates,
                 brains::AIRuleSet& ruleSet, std::vector<std::string>& errors)
{
    const std::optional<ForLoop> loop = toForLoop(forValue, ruleName, errors);
    if (!loop) return;

    std::vector<std::string> texts{ruleName};
    int forLines = 0;
    for (const std::string& line : section.getData()) {
        if (line != "FOR" && !line.starts_with("FOR ") && !line.starts_with("FOR\t")) {
            texts.push_back(line);
        } else {
            forLines++;
        }
    }
    if (forLines > 1) {
        errors.push_back(std::format("rule [{}]: FOR is given more than once, a rule has one FOR line", ruleName));
        return;
    }
    for (const std::string& text : texts) {
        if (const std::string unknown = findUnknownVariable(text, loop->variable); !unknown.empty()) {
            errors.push_back(std::format("rule [{}]: unknown variable '{}', only ${} is set by FOR", ruleName, unknown, loop->variable));
            return;
        }
    }
    std::vector<std::string> names;
    for (const std::string& item : loop->items) {
        const ForItem forItem{loop->variable, item};
        const std::string name = substituteForItem(ruleName, forItem);
        if (std::ranges::find(names, name) != names.end()) {
            errors.push_back(std::format("rule [{}]: FOR gives two rules named '{}', put ${} in the name and list every item once", ruleName, name, loop->variable));
            return;
        }
        names.push_back(name);
        ruleSet.rules.push_back(RuleReader(section, name, templates, errors, std::nullopt, forItem).read());
    }
}

} // namespace

bool AIRulesLoader::load(const std::string& filename, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors) const
{
    cIniFile file;
    if (!std::filesystem::exists(std::filesystem::path(std::u8string(filename.begin(), filename.end()))) || !file.load(filename)) {
        errors.push_back("could not open the file");
        return false;
    }

    // rules and variables can name a template that is further down the file
    Templates templates;
    for (const std::string& sectionName : file.getSectionNames()) {
        if (const std::string templateName = toTemplateName(sectionName); !templateName.empty()) {
            readSquadTemplate(file.getSection(sectionName), templateName, templates, ruleSet, errors);
        }
    }
    for (const std::string& sectionName : file.getSectionNames()) {
        const cSection section = file.getSection(sectionName);
        if (sectionName == "Meta") {
            readMeta(section, ruleSet, errors);
        } else if (sectionName == "Alarms") {
            readAlarms(section, ruleSet, errors);
        } else if (sectionName == "StateVariables") {
            readStateVariables(section, templates, ruleSet, errors);
        } else if (const std::string ruleName = toRuleName(sectionName); !ruleName.empty()) {
            if (const auto forLine = findForLine(section)) {
                readForRule(section, ruleName, *forLine, templates, ruleSet, errors);
            } else if (isForEachTemplate(section)) {
                for (const brains::SquadTemplate& squadTemplate : ruleSet.squadTemplates) {
                    ruleSet.rules.push_back(RuleReader(section, std::format("{} ({})", ruleName, squadTemplate.name), templates, errors, squadTemplate.name).read());
                }
            } else {
                ruleSet.rules.push_back(RuleReader(section, ruleName, templates, errors).read());
            }
        } else if (!toTemplateName(sectionName).empty()) {
            continue; // read above
        } else {
            errors.push_back(std::format("unknown section [{}], a rule is written as [Rule: <name>] and a squad template as [SquadTemplate: <name>]", sectionName));
        }
    }
    if (!file.hasSection("Meta")) {
        errors.push_back("section [Meta] is missing");
    }
    checkVariables(ruleSet, errors);
    return errors.empty();
}
