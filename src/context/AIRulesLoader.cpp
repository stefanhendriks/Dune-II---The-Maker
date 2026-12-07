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
    if (word == "FEWER_WORMS_THAN_DESIRED") return RuleCondition::FEWER_WORMS_THAN_DESIRED;
    return std::nullopt;
}

std::optional<RuleAction> toAction(const std::string& word)
{
    if (word == "MOVE_TO_RANDOM_CELL") return RuleAction::MOVE_TO_RANDOM_CELL;
    if (word == "DIE") return RuleAction::DIE;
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
        for (const std::string& line : m_section.getData()) {
            fail(std::format("line '{}' is not KEY=value", line));
        }
        for (const std::string& key : m_section.getKeys()) {
            if (key != "WHEN" && key != "DO" && key != "PRIORITY" && key != "COOLDOWN") {
                fail(std::format("unknown key '{}'", key));
            }
        }

        AIRule rule;
        rule.name = m_name;
        readWhen(rule);
        readDo(rule);
        rule.priority = brains::RulePriority{readNumber("PRIORITY")};
        readCooldown(rule);
        checkSubject(rule);
        return rule;
    }

private:
    const cSection& m_section;
    const std::string& m_name;
    std::vector<std::string>& m_errors;

    void fail(const std::string& reason)
    {
        m_errors.push_back(std::format("rule [{}]: {}", m_name, reason));
    }

    std::string readValue(const std::string& key)
    {
        if (!m_section.hasValue(key)) {
            fail(std::format("{} is missing", key));
            return "";
        }
        return m_section.getStringValue(key);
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

    // COOLDOWN=<ticks> or COOLDOWN=<least ticks> TO <most ticks>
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
            if (!std::ranges::all_of(rule.when, isAboutGame) || rule.otherwise) {
                fail("CREATE_WORM only goes with WHEN=FEWER_WORMS_THAN_DESIRED and without ELSE");
            }
            return;
        }
        if (std::ranges::any_of(rule.when, isAboutGame) || rule.otherwise == RuleAction::CREATE_WORM) {
            fail("FEWER_WORMS_THAN_DESIRED and CREATE_WORM only go together");
        }
        if (rule.maxCooldown != rule.cooldown) {
            fail("only a CREATE_WORM rule can have a random COOLDOWN");
        }
    }

    void readWhen(AIRule& rule)
    {
        const std::vector<std::string> words = splitWords(readValue("WHEN"));
        for (std::size_t i = 0; i < words.size(); i++) {
            // conditions are on the even positions, AND is between them
            if (i % 2 == 1) {
                if (words[i] != "AND") {
                    fail(std::format("expected AND in WHEN, found '{}'", words[i]));
                }
            } else if (const std::optional<RuleCondition> condition = toCondition(words[i])) {
                rule.when.push_back(*condition);
            } else {
                fail(std::format("unknown condition '{}'", words[i]));
            }
        }
        if (!words.empty() && words.size() % 2 == 0) {
            fail("WHEN ends with AND");
        }
    }

    void readDo(AIRule& rule)
    {
        const std::vector<std::string> words = splitWords(readValue("DO"));
        if (words.empty()) return;

        if (words.size() != 1 && (words.size() != 3 || words[1] != "ELSE")) {
            fail("DO must be <action> or <action> ELSE <action>");
            return;
        }
        rule.action = readAction(words[0]);
        if (words.size() == 3) {
            rule.otherwise = readAction(words[2]);
        }
    }

    RuleAction readAction(const std::string& word)
    {
        const std::optional<RuleAction> action = toAction(word);
        if (!action) {
            fail(std::format("unknown action '{}'", word));
        }
        return action.value_or(RuleAction{});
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
