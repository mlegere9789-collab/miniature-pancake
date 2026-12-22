#!/usr/bin/env python3
"""Unit tests for the pure parts of tools/xo (python3 tools/xo/test_xo.py). Standard library only."""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import integrate  # noqa: E402
import lint_cpp  # noqa: E402
from xo_common import gate_decision, strip_cpp, test_functions  # noqa: E402


def g(valid, killed):
    return {"mutants_tried": valid, "compile_failed": 0, "killed": killed}


class GatePolicy(unittest.TestCase):
    def test_boundaries(self):
        self.assertTrue(gate_decision([g(20, 18)])[0])         # 20 valid, 90.0 percent
        self.assertFalse(gate_decision([g(20, 17)])[0])        # 85 percent
        self.assertFalse(gate_decision([g(19, 19)])[0])        # under 20 valid needs own mutants
        self.assertTrue(gate_decision([g(19, 19)], 8, 8)[0])
        self.assertFalse(gate_decision([g(19, 19)], 8, 7)[0])  # own 87.5 percent
        self.assertFalse(gate_decision([g(19, 19)], 7, 7)[0])  # fewer than 8 own
        self.assertFalse(gate_decision([])[0])

    def test_compile_failures_are_not_valid_mutants(self):
        ok, note = gate_decision([{"mutants_tried": 30, "compile_failed": 10, "killed": 18}])
        self.assertTrue(ok, note)                               # 18/20
        ok, _ = gate_decision([{"mutants_valid": 25, "raw_killed": 24, "killed": 1}])
        self.assertTrue(ok)
        self.assertTrue(gate_decision([g(10, 10), g(10, 8)])[0])  # grouped gate files add up: 18/20


class Invariants(unittest.TestCase):
    JOBS = [["1", "j%d" % i, "success"] for i in range(26)]

    def run_inv(self, prev, new, clean, held, jobs=None, before=None, now=None):
        return integrate.check_invariants(set(prev), set(new), clean, held, self.JOBS if jobs is None else jobs, 26, before, now)

    def test_pass(self):
        f, _ = self.run_inv("abc", "abcde", ["d", "e"], ["h"], before="x", now="x")
        self.assertEqual(f, [])

    def test_each_violation(self):
        self.assertTrue(any("lost" in x for x in self.run_inv("abc", "ab" + "de", ["d", "e"], [])[0]))
        self.assertTrue(any("gained" in x for x in self.run_inv("abc", "abcdef", ["d", "e"], [])[0]))
        self.assertTrue(any("gained" in x for x in self.run_inv("abc", "abcd", ["d", "e"], [])[0]))
        self.assertTrue(any("held" in x for x in self.run_inv("abc", "abcde", ["d", "e"], ["e"])[0]))
        bad = [list(j) for j in self.JOBS]
        bad[3][2] = "failure"
        self.assertTrue(any("not success" in x for x in self.run_inv("abc", "abcde", ["d", "e"], [], jobs=bad)[0]))
        self.assertTrue(any("jobs, expected" in x for x in self.run_inv("abc", "abcde", ["d", "e"], [], jobs=self.JOBS[:25])[0]))
        self.assertTrue(any("PR branch head moved" in x for x in self.run_inv("abc", "abcde", ["d", "e"], [], before="aaaaaaaa", now="bbbbbbbb")[0]))
        self.assertTrue(any("no jobs.tsv" in x for x in integrate.check_invariants({"a"}, {"a"}, [], [], None, 26, None, None)[0]))

    def test_clean_row_already_credited_is_not_expected_as_gain(self):
        f, _ = self.run_inv("abc", "abcd", ["c", "d"], [])
        self.assertEqual(f, [])


class Lint(unittest.TestCase):
    def lint(self, src):
        return lint_cpp.lint_added_lines("x.cpp", src, set(range(1, src.count("\n") + 2)))

    def test_banned(self):
        self.assertTrue(any("to_chars" in m for _, _, m in self.lint("auto r = std::to_chars(b, e, 1.5);\n")))
        self.assertTrue(any("int128" in m for _, _, m in self.lint("__int128 x;\n")))
        self.assertTrue(any("'near'" in m for _, _, m in self.lint("double f(double near, double far) { return near; }\n")))
        self.assertTrue(any("'max'" in m for _, _, m in self.lint("static double max = 0;\n")))
        self.assertTrue(any("'far'" in m for _, _, m in self.lint("double a = 0, far = 1;\n")))
        self.assertTrue(any("'interface'" in m for _, _, m in self.lint("const Foo& interface = x;\n")))

    def test_allowed(self):
        self.assertEqual(self.lint("double x = std::max(a, b); return std::min(a, b);\n"), [])
        self.assertEqual(self.lint("// double near = 1;\nconst char* s = \"double max = 1\";\n"), [])
        self.assertEqual(self.lint("auto r = std::to_chars(b, e, 5);  // d8lint: ok integer\n"), [])
        self.assertEqual(self.lint("return max;\n"), [])
        self.assertEqual(self.lint("x.near = 1; p->far = 2;\n"), [])


class Text(unittest.TestCase):
    def test_strip_keeps_lines(self):
        s = 'int a; // c\n/* x\ny */ const char* s = "a//b"; char c = \'"\';\nint b = 1\'000;\n'
        t = strip_cpp(s)
        self.assertEqual(t.count("\n"), s.count("\n"))
        self.assertNotIn("a//b", t)
        self.assertIn("int b", t)

    def test_test_functions(self):
        src = "D8_EXTRA_TEST(A) {\n  if (x) { y(); }\n}\nD8_EXTRA_TEST(B) {\n}\n"
        tf = test_functions(src)
        self.assertEqual(set(tf), {"A", "B"})
        self.assertEqual(tf["A"][0], 1)
        self.assertEqual(tf["A"][1], 3)


if __name__ == "__main__":
    unittest.main()
