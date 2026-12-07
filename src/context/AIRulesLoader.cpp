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

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <format>
#include <map>
#include <sstream>

using brains::AIRule;
using brains::RuleAction;
using brains::RuleCondition;

namespace {

std::vector<std::string> splitWords(const std::string& value)
{
    std::istringstream stream(value);
    std::vector<std::string> words;
    for (std::string word; stream >> word;) {
        words.push_back(word);
    }
    return words;
}

std::optional<RuleCondition> toCondition(const std::string& word)
{
    if (word == "IDLE") return RuleCondition::IDLE;
    if (word == "NOT_WAITING") return RuleCondition::NOT_WAITING;
    if (word == "NO_FREE_CELL") return RuleCondition::NO_FREE_CELL;
    if (word == "READY_TO_HUNT") return RuleCondition::READY_TO_HUNT;
    if (word == "UNIT_WITHIN") return RuleCondition::UNIT_WITHIN;
    if (word == "FEWER_WORMS_THAN_DESIRED") return RuleCondition::FEWER_WORMS_THAN_DESIRED;
    return std::nullopt;
}

std::optional<RuleAction> toAction(const std::string& word)
{
    if (word == "MOVE_TO_RANDOM_CELL") return RuleAction::MOVE_TO_RANDOM_CELL;
    if (word == "DIE") return RuleAction::DIE;
    if (word == "ATTACK_UNIT") return RuleAction::ATTACK_UNIT;
    if (word == "CREATE_WORM") return RuleAction::CREATE_WORM;
    return std::nullopt;
}

std::optional<int> toNumber(const std::string& value)
{
    int number = 0;
    const char* end = value.data() + value.size();
    const auto [parsedUntil, error] = std::from_chars(value.data(), end, number);
    if (error != std::errc() || parsedUntil != end) return std::nullopt;
    return number;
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
        checkSubject(rule);
        checkTarget(rule);
        return rule;
    }

private:
    const cSection& m_section;
    const std::string& m_name;
    std::vector<std::string>& m_errors;
    std::map<std::string, std::string> m_values; // by KEY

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
            } else if (key != "WHEN" && key != "DO" && key != "PRIORITY" && key != "COOLDOWN") {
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

    // a rule is either about one worm, or creates one
    void checkSubject(const AIRule& rule)
    {
        const auto isAboutGame = [](RuleCondition condition) {
            return condition == RuleCondition::FEWER_WORMS_THAN_DESIRED;
        };
        if (rule.createsWorm()) {
            if (!std::ranges::all_of(rule.when, isAboutGame)) {
                fail("CREATE_WORM only goes with WHEN FEWER_WORMS_THAN_DESIRED");
            }
            return;
        }
        if (std::ranges::any_of(rule.when, isAboutGame)) {
            fail("FEWER_WORMS_THAN_DESIRED and CREATE_WORM only go together");
        }
        if (rule.maxCooldown != rule.cooldown) {
            fail("only a CREATE_WORM rule can have a random COOLDOWN");
        }
    }

    void checkTarget(const AIRule& rule)
    {
        if (rule.action == RuleAction::ATTACK_UNIT && !rule.unitRange) {
            fail("ATTACK_UNIT needs UNIT_WITHIN <cells> in WHEN");
        }
    }

    void readUnitRange(AIRule& rule, const std::string& word)
    {
        const std::optional<int> cells = toNumber(word);
        if (!cells || *cells < 0) {
            fail("UNIT_WITHIN needs a number of cells");
        } else if (rule.unitRange) {
            fail("UNIT_WITHIN can only be used once");
        } else {
            rule.unitRange = brains::Cells{*cells};
        }
    }

    void readWhen(AIRule& rule)
    {
        const std::vector<std::string> words = splitWords(readValue("WHEN"));
        bool expectsAnd = false;
        for (std::size_t i = 0; i < words.size(); i++) {
            if (expectsAnd) {
                if (words[i] != "AND") {
                    fail(std::format("expected AND in WHEN, found '{}'", words[i]));
                }
            } else if (const std::optional<RuleCondition> condition = toCondition(words[i])) {
                rule.when.push_back(*condition);
                if (condition == RuleCondition::UNIT_WITHIN) {
                    readUnitRange(rule, ++i < words.size() ? words[i] : "");
                }
            } else {
                fail(std::format("unknown condition '{}'", words[i]));
            }
            expectsAnd = !expectsAnd;
        }
        if (!words.empty() && !expectsAnd) {
            fail("WHEN ends with AND");
        }
    }

    void readDo(AIRule& rule)
    {
        const std::string word = readValue("DO");
        if (word.empty()) return;

        const std::optional<RuleAction> action = toAction(word);
        if (!action) {
            fail(std::format("unknown action '{}'", word));
        }
        rule.action = action.value_or(RuleAction{});
    }
};

} // namespace

bool AIRulesLoader::load(const std::string& filename, std::vector<AIRule>& rules, std::vector<std::string>& errors) const
{
    cIniFile file;
    if (!std::filesystem::exists(std::filesystem::path(std::u8string(filename.begin(), filename.end()))) || !file.load(filename)) {
        errors.push_back("could not open the file");
        return false;
    }

    for (const std::string& name : file.getSectionNames()) {
        const cSection section = file.getSection(name);
        rules.push_back(RuleReader(section, name, errors).read());
    }
    if (rules.empty()) {
        errors.push_back("the file has no rules");
    }
    return errors.empty();
}
