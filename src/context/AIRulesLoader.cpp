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
    return std::nullopt;
}

std::optional<RuleAction> toAction(const std::string& word)
{
    if (word == "MOVE_TO_RANDOM_CELL") return RuleAction::MOVE_TO_RANDOM_CELL;
    if (word == "DIE") return RuleAction::DIE;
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
        const int cooldown = readNumber("COOLDOWN");
        if (cooldown < 0) {
            fail("COOLDOWN can not be negative");
        }
        rule.cooldown = brains::BrainTicks{cooldown};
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
