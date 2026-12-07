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
using brains::CompareOp;
using brains::Comparison;
using brains::Operand;
using brains::ScriptValue;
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
    if (word == "WAITING") return RuleCondition::WAITING;
    if (word == "NO_FREE_CELL") return RuleCondition::NO_FREE_CELL;
    if (word == "READY_TO_HUNT") return RuleCondition::READY_TO_HUNT;
    if (word == "UNIT_WITHIN") return RuleCondition::UNIT_WITHIN;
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

std::optional<CompareOp> toCompareOp(const std::string& word)
{
    if (word == "<") return CompareOp::LESS;
    if (word == "IS") return CompareOp::EQUAL;
    return std::nullopt;
}

// variables are written in lower case, the words of the rules in capitals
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

    // conditions about one worm only go with rules that run for every worm
    void checkSubject(const AIRule& rule)
    {
        if (rule.action == RuleAction::CREATE_WORM && !rule.when.empty()) {
            fail("CREATE_WORM only goes with comparisons, not with conditions about a worm");
        }
        if (!rule.isGameRule() && rule.maxCooldown != rule.cooldown) {
            fail("only a rule that is not about a worm can have a random COOLDOWN");
        }
    }

    void checkTarget(const AIRule& rule)
    {
        const bool hasTarget = std::ranges::any_of(rule.when, [](const brains::Condition& condition) {
            return condition.condition == RuleCondition::UNIT_WITHIN && !condition.negated;
        });
        if (rule.action == RuleAction::ATTACK_UNIT && !hasTarget) {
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
            // NOT negates the one condition after it
            const bool negated = !expectsAnd && words[i] == "NOT";
            if (negated && (++i == words.size() || words[i] == "NOT" || words[i] == "AND")) {
                fail("NOT needs a condition after it");
                return;
            }
            if (expectsAnd) {
                if (words[i] != "AND") {
                    fail(std::format("expected AND in WHEN, found '{}'", words[i]));
                }
            } else if (i + 1 < words.size() && toCompareOp(words[i + 1])) {
                readComparison(rule, words, i, negated);
                i += 2;
            } else if (const std::optional<RuleCondition> condition = toCondition(words[i])) {
                rule.when.push_back({*condition, negated});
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

    // <left> <operator> <right>, starting at words[at]
    void readComparison(AIRule& rule, const std::vector<std::string>& words, std::size_t at, bool negated)
    {
        if (at + 2 >= words.size()) {
            fail(std::format("nothing to compare '{}' with", words[at]));
            return;
        }
        const std::optional<Operand> left = readOperand(words[at]);
        const std::optional<Operand> right = readOperand(words[at + 2]);
        if (left && right) {
            rule.comparisons.push_back(Comparison{*left, *toCompareOp(words[at + 1]), *right, negated});
        }
    }

    std::optional<Operand> readOperand(const std::string& word)
    {
        if (word == "WORM_COUNT") return brains::WormCount{};
        if (const std::optional<ScriptValue> value = toValue(word)) return *value;
        if (isVariableName(word)) return brains::VariableName{word};
        fail(std::format("unknown value '{}'", word));
        return std::nullopt;
    }

    void readDo(AIRule& rule)
    {
        const std::string value = readValue("DO");
        if (value.empty()) return;

        const std::vector<std::string> words = splitWords(value);
        if (words.front() == "SET") {
            readSet(rule, words);
        } else if (const std::optional<RuleAction> action = toAction(value)) {
            rule.action = *action;
        } else {
            fail(std::format("unknown action '{}'", value));
        }
    }

    // SET <variable> <value>
    void readSet(AIRule& rule, const std::vector<std::string>& words)
    {
        rule.action = RuleAction::SET;
        const std::optional<ScriptValue> value = words.size() == 3 ? toValue(words[2]) : std::nullopt;
        if (!value || !isVariableName(words[1])) {
            fail("SET needs a variable in lower case and TRUE, FALSE or a number");
            return;
        }
        rule.assignment = brains::Assignment{words[1], *value};
    }
};

// a variable that is read but never set is most likely a typo
void checkVariables(const std::vector<AIRule>& rules, std::vector<std::string>& errors)
{
    const auto isSet = [&](const std::string& name) {
        return name == brains::DESIRED_WORMS || std::ranges::any_of(rules, [&](const AIRule& rule) {
            return rule.assignment && rule.assignment->variable == name;
        });
    };
    for (const AIRule& rule : rules) {
        for (const Comparison& comparison : rule.comparisons) {
            for (const Operand& operand : {comparison.left, comparison.right}) {
                const auto* variable = std::get_if<brains::VariableName>(&operand);
                if (variable && !isSet(variable->name)) {
                    errors.push_back(std::format("rule [{}]: variable '{}' is never SET", rule.name, variable->name));
                }
            }
        }
    }
}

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
    checkVariables(rules, errors);
    return errors.empty();
}
