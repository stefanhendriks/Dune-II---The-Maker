/**
 * @file BrainSnapshot.cpp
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


#include "network/BrainSnapshot.hpp"

#include <cstdio>

namespace {
void appendString(std::string &out, const std::string &text)
{
    out += '"';
    for (const char c : text) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char escaped[8];
                    std::snprintf(escaped, sizeof(escaped), "\\u%04x", static_cast<unsigned>(c));
                    out += escaped;
                } else {
                    out += c;
                }
        }
    }
    out += '"';
}

const char *blockedName(brains::RuleBlock blocked)
{
    switch (blocked) {
        case brains::RuleBlock::NONE:
            return "";
        case brains::RuleBlock::QUEUE:
            return "queue";
        case brains::RuleBlock::CHANNEL:
            return "channel";
        case brains::RuleBlock::COMMANDER:
            return "commander";
    }
    return "";
}

const char *boolName(bool value)
{
    return value ? "true" : "false";
}
}

const char *ruleActionName(brains::RuleAction action)
{
    using brains::RuleAction;
    switch (action) {
        case RuleAction::MOVE_TO_RANDOM_CELL: return "move_to_random_sandworm_cell";
        case RuleAction::DIE: return "die";
        case RuleAction::ATTACK_UNIT: return "attack_unit";
        case RuleAction::CREATE_WORM: return "create_worm";
        case RuleAction::SET: return "set";
        case RuleAction::TRAIN_UNIT: return "train_unit";
        case RuleAction::BUILD_STRUCTURE: return "build_structure";
        case RuleAction::PLACE_STRUCTURE: return "place_structure";
        case RuleAction::ASSIGN_UNIT: return "assign_unit";
        case RuleAction::RELEASE_SQUAD: return "release_squad";
        case RuleAction::SELECT_SQUAD_TARGET: return "select_squad_target";
        case RuleAction::MOVE_SQUAD: return "move_squad";
        case RuleAction::TRAIN_MISSING_UNIT: return "train_missing_unit";
        case RuleAction::ASSIGN_MISSING_UNIT: return "assign_missing_unit";
        case RuleAction::ORDER_FROM_STARPORT: return "order_from_starport";
        case RuleAction::PLACE_NEW_STRUCTURE: return "place_new_structure";
        case RuleAction::CANCEL_STRUCTURE: return "cancel_structure";
        case RuleAction::REBUILD_LOST: return "rebuild_lost";
        case RuleAction::START_UPGRADE: return "start_upgrade";
        case RuleAction::LAUNCH_SPECIAL: return "launch_special";
        case RuleAction::SCOUT: return "scout";
        case RuleAction::RESERVE_MONEY: return "reserve_money";
        case RuleAction::REPAIR_STRUCTURE: return "repair_structure";
        case RuleAction::RECALL_DAMAGED_UNITS: return "recall_damaged_units";
        case RuleAction::SEND_TO_THREAT: return "send_to_threat";
        case RuleAction::SET_REPAIR_RATE: return "set_repair_rate";
        case RuleAction::EJECT_REPAIRING_UNITS: return "eject_repairing_units";
        case RuleAction::PAUSE: return "pause";
        case RuleAction::LOAD_RULES: return "load_rules";
    }
    return "";
}

std::string brainToLine(const BrainSnapshot &snapshot)
{
    std::string out = "{\"v\":1,\"tick\":" + std::to_string(snapshot.tick) + ",\"player\":" + std::to_string(snapshot.player) +
                      ",\"brain\":";
    appendString(out, snapshot.brain);
    out += ",\"paused\":" + std::to_string(snapshot.paused) + ",\"vars\":{";
    bool first = true;
    for (const auto &[name, value] : snapshot.vars) {
        if (!first) out += ',';
        first = false;
        appendString(out, name);
        out += ':' + std::to_string(value);
    }
    out += "},\"rules\":[";
    first = true;
    for (const brains::RuleSnapshot &rule : snapshot.rules) {
        if (!first) out += ',';
        first = false;
        out += "{\"name\":";
        appendString(out, rule.name);
        out += ",\"prio\":" + std::to_string(rule.priority) + ",\"action\":\"" + ruleActionName(rule.action) +
               "\",\"game_rule\":" + boolName(rule.gameRule) + ",\"weight\":" + std::to_string(rule.weight) +
               ",\"cooldown\":" + std::to_string(rule.cooldown) + ",\"cooldown_max\":" + std::to_string(rule.cooldownMax) +
               ",\"left\":" + std::to_string(rule.left) + ",\"when\":" + boolName(rule.when) +
               ",\"fired\":" + boolName(rule.fired) + ",\"blocked\":\"" + blockedName(rule.blocked) + "\"}";
    }
    out += "],\"reads\":{";
    first = true;
    for (const auto &[call, value] : snapshot.reads) {
        if (!first) out += ',';
        first = false;
        appendString(out, call);
        out += ':' + std::to_string(value);
    }
    out += "},\"squads\":[";
    first = true;
    for (const brains::SquadSnapshot &squad : snapshot.squads) {
        if (!first) out += ',';
        first = false;
        out += "{\"id\":" + std::to_string(squad.id) + ",\"units\":";
        appendString(out, squad.units);
        out += ",\"target\":";
        appendString(out, squad.target);
        out += '}';
    }
    out += "]}";
    return out;
}
