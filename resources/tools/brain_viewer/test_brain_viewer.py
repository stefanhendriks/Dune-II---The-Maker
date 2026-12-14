"""Run with: python -m unittest test_brain_viewer (in this folder). Needs no display."""
import json
import os
import unittest

import brain_viewer

SAMPLE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sample_brain.txt")


def frame(tick, **extra):
    data = {"v": 1, "tick": tick, "player": 3, "brain": "B", "paused": 0, "vars": {}, "rules": []}
    data.update(extra)
    return json.dumps(data)


def rule(name, **extra):
    data = {"name": name, "prio": 1, "when": True, "fired": False, "blocked": ""}
    data.update(extra)
    return data


class ParseLineTest(unittest.TestCase):
    def test_ok_line(self):
        self.assertEqual(brain_viewer.parse_line("OK SUBSCRIBE BRAIN version=1"), ("ok", "1"))
        self.assertIsNone(brain_viewer.parse_line("OK SUBSCRIBE POSITIONS version=1 width=1 height=1"))

    def test_error_line(self):
        self.assertEqual(brain_viewer.parse_line("ERROR unknown topic"), ("error", "ERROR unknown topic"))

    def test_notices_and_noise_are_skipped(self):
        for line in ("", "# 3 lines dropped", "not json", "{broken", "[1,2]", "42"):
            self.assertIsNone(brain_viewer.parse_line(line), line)

    def test_frame(self):
        kind, data = brain_viewer.parse_line(frame(5))
        self.assertEqual((kind, data["tick"]), ("frame", 5))

    def test_parse_address(self):
        self.assertEqual(brain_viewer.parse_address(""), ("127.0.0.1", 5700))
        self.assertEqual(brain_viewer.parse_address("pc:99"), ("pc", 99))


class HelpersTest(unittest.TestCase):
    def test_show_value(self):
        self.assertEqual(brain_viewer.show_value(True), "true")
        self.assertEqual(brain_viewer.show_value(False), "false")
        self.assertEqual(brain_viewer.show_value(None), "")
        self.assertEqual(brain_viewer.show_value(7), "7")

    def test_rule_columns_known_first_unknown_after(self):
        columns = brain_viewer.rule_columns([{"zzz": 1, "fired": False, "name": "a", "prio": 1}, {"extra": 2}])
        self.assertEqual(columns, ["prio", "name", "fired", "zzz", "extra"])

    def test_rule_tag(self):
        self.assertEqual(brain_viewer.rule_tag(rule("a", fired=True)), "good")
        self.assertEqual(brain_viewer.rule_tag(rule("a", blocked="channel")), "warn")
        self.assertEqual(brain_viewer.rule_tag(rule("a", when=False)), "dim")
        self.assertEqual(brain_viewer.rule_tag(rule("a")), "")


class StateTest(unittest.TestCase):
    def test_frame_fills_header_vars_and_rules(self):
        state = brain_viewer.BrainState()
        state.feed("OK SUBSCRIBE BRAIN version=1")
        changed, error = state.feed(frame(7, paused=1, vars={"eat_count": 2}, rules=[rule("Hunt")]))
        self.assertEqual((changed, error), (True, None))
        self.assertEqual((state.version, state.tick, state.player, state.brain, state.paused), ("1", 7, 3, "B", True))
        self.assertEqual(state.variables, {"eat_count": 2})
        self.assertEqual(state.rules[0]["name"], "Hunt")

    def test_optional_keys_are_none_when_absent(self):
        state = brain_viewer.BrainState()
        state.feed(frame(1))
        self.assertEqual((state.reads, state.squads, state.events), (None, None, None))
        state.feed(frame(2, reads={"money()": 5}, squads=[{"id": 1}], events=[{"tick": 2, "rule": "r", "text": "t"}]))
        self.assertEqual(state.reads, {"money()": 5})
        self.assertEqual(state.squads, [{"id": 1}])
        self.assertEqual(state.log(), ([{"tick": 2, "rule": "r", "text": "t"}], True))

    def test_unknown_keys_and_wrong_types_are_ignored(self):
        state = brain_viewer.BrainState()
        state.feed(frame(1, future="x", vars=[1], rules="no", reads=3))
        self.assertEqual((state.variables, state.rules, state.reads), ({}, [], None))

    def test_events_are_derived_from_fired_rules(self):
        state = brain_viewer.BrainState()
        state.feed(frame(10, rules=[rule("Hunt", action="attack_unit", fired=True), rule("Wander")]))
        events, from_game = state.log()
        self.assertFalse(from_game)
        self.assertEqual(events, [{"tick": 10, "rule": "Hunt", "text": "fired: attack_unit"}])
        state.feed(frame(10, rules=[rule("Hunt", fired=True)]))  # the same tick again adds nothing
        self.assertEqual(len(state.log()[0]), 1)
        state.feed(frame(11, rules=[rule("Hunt", fired=True)]))
        self.assertEqual([e["tick"] for e in state.log()[0]], [11, 10])  # newest first

    def test_derived_events_keep_the_newest_50(self):
        state = brain_viewer.BrainState()
        for tick in range(80):
            state.feed(frame(tick, rules=[rule("Hunt", fired=True)]))
        events = state.log()[0]
        self.assertEqual((len(events), events[0]["tick"]), (50, 79))

    def test_ok_line_forgets_everything(self):
        state = brain_viewer.BrainState()
        state.feed(frame(10, rules=[rule("Hunt", fired=True)]))
        state.feed("OK SUBSCRIBE BRAIN version=1")
        self.assertEqual((state.tick, state.rules, state.log()[0]), (None, [], []))

    def test_error_line_is_reported(self):
        self.assertEqual(brain_viewer.BrainState().feed("ERROR no such player"), (False, "ERROR no such player"))

    def test_sample_file(self):
        state = brain_viewer.BrainState()
        with open(SAMPLE, encoding="utf-8") as f:
            for line in f:
                state.feed(line)
        self.assertEqual((state.tick, state.brain, state.player), (8122, "Sandworm Classic", 6))
        self.assertEqual(state.variables["eat_count"], 7)
        self.assertEqual(len(state.rules), 4)
        self.assertEqual(len(state.squads), 1)
        self.assertEqual(state.reads["worm 52 waiting()"], True)
        self.assertEqual(state.log()[0][0]["rule"], "Wait after eating")


if __name__ == "__main__":
    unittest.main()
