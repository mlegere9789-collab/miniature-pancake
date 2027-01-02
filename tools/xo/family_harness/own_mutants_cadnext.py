#!/usr/bin/env python3
"""Hand-written mutants for the CADNEXT claim groups with fewer than 20 generated mutants.  Each mutant replaces one exact text of one kernel header; the headers are
header-only, so the test file, the registry and a tiny main are compiled against an overlay directory holding the mutated copy and the test binary is run with the
test name as filter.  A mutant is killed when the run exits non-zero or prints a FAILED line.  Python 3.9, standard library only.
usage: own_mutants_cadnext.py <worktree> <scratch dir> [group ...]   (prints one line per mutant and a summary line per group)"""
import os
import shutil
import subprocess
import sys

K = "dino8-kernel/include/dino8/kernel/"
LW_TABLE = [0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211]
LW_LINE = "static const std::array<int, 24> t = {" + ", ".join(str(x) for x in LW_TABLE) + "};"
# the generated gate has no mutants in the initialiser of the table, so each of its 24 entries is changed by hand (one more than the entry)
LW_MUTANTS = [(K + "cad2d_units_calc.h", LW_LINE, "static const std::array<int, 24> t = {" + ", ".join(str(x + (k == j)) for k, x in enumerate(LW_TABLE)) + "};",
               "standard width %d changed to %d" % (LW_TABLE[j], LW_TABLE[j] + 1)) for j in range(24)]

GROUPS = {
    "rot": ("Sq29CadnextRotateAboutAxisThroughPointWithReferenceAngle", [
        (K + "cad2d_geom.h", "s * Cross(axis_unit, v)", "-s * Cross(axis_unit, v)", "opposite handedness"),
        (K + "cad2d_geom.h", "(Dot(axis_unit, v) * (1 - c))", "(Dot(axis_unit, v) * (1 + c))", "axis component with 1 + cos"),
        (K + "cad2d_geom.h", "return axis_pt + (c * v", "return (c * v", "axis point not added back"),
        (K + "cad2d_geom.h", "const V3 v = p - axis_pt;", "const V3 v = p;", "axis point not subtracted"),
        (K + "cad2d_geom.h", "const double t = deg * kPi / 180.0, c", "const double t = deg * kPi / 360.0, c", "half angle"),
        (K + "cad2d_geom.h", "(c * v + s", "(v + s", "cosine term of the component across the axis dropped"),
        (K + "cad2d_geom.h", "Cross(axis_unit, v)", "Cross(v, axis_unit)", "cross product operands swapped"),
        (K + "cad2d_sq11_geom.h", "return new_deg - reference_deg;", "return reference_deg - new_deg;", "reference turn reversed"),
        (K + "cad2d_sq11_geom.h", "return new_deg - reference_deg;", "return new_deg;", "reference angle ignored"),
    ]),
    "stair": ("Sq29CadnextRepeatedStairRisersFollowTheLevelHeights", [
        (K + "bim4_calc.h", "r > max_riser + 1e-12", "r > max_riser + 1e-3", "loose slack above the largest riser"),
        (K + "bim4_calc.h", "std::ceil(h / max_riser - 1e-9)", "std::ceil(h / max_riser - 1e-6)", "loose slack on the recomputed count"),
        (K + "bim4_calc.h", "std::ceil(h / max_riser - 1e-9)", "std::floor(h / max_riser)", "count rounded down"),
        (K + "bim4_calc.h", "r < min_riser - 1e-12", "r < min_riser - 1e-9", "loose slack below the smallest riser"),
        (K + "bim4_calc.h", "out.push_back({n, h / n});", "out.push_back({n, h / base_risers});", "riser from the base count"),
        (K + "bim4_calc.h", "int n = base_risers;", "int n = base_risers + 1;", "base count off by one"),
        (K + "bim4_calc.h", "r > max_riser + 1e-12 || r < min_riser", "r > max_riser + 1e-12 && r < min_riser", "either limit becomes both"),
        (K + "bim4_calc.h", "std::ceil(h / max_riser - 1e-9)", "std::ceil(h / min_riser - 1e-9)", "count from the smallest riser"),
        (K + "bim4_calc.h", "n = (int)std::ceil(h / max_riser - 1e-9);", "n = base_risers;", "never recomputed"),
    ]),
    # survivors of the generated gate that read before the start of an empty string: checked with the standard library and sanitizers aborting on the invalid access
    "ub": ("Sq29CadnextPolarEntryAbsoluteRelativeAnglesAndBearings", [
        (K + "cad2d_sysvars.h", "while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;", "while (b >= a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;", "trailing blanks loop reads before an empty string"),
    ], ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-D_GLIBCXX_ASSERTIONS"]),
    "polar": ("Sq29CadnextPolarEntryAbsoluteRelativeAnglesAndBearings", [
        (K + "cad2d_sq11_geom.h", "} else if (t[i] == 'R' && i + 1 == t.size()) {", "} else if (t[i] == 'R' && i + 1 == t.size()) {\n    plain = true;", "a radians suffix read as a bare number"),
        (K + "cad2d_sq11_geom.h", "} else if (t[i] == 'G' && i + 1 == t.size()) {", "} else if (t[i] == 'G' && i + 1 == t.size()) {\n    plain = true;", "a grads suffix read as a bare number"),
        (K + "cad2d_sq11_geom.h", "} else if (t[i] == 'D') {", "} else if (t[i] == 'D') {\n    plain = true;", "a degrees suffix read as a bare number"),
        (K + "cad2d_sq11_geom.h", "} else if (plain) {", "} else if (true) {", "every angle read in the unit of the drawing"),
        (K + "cad2d_sq11_geom.h", "radians = u.angbase + (u.angdir == 1 ? -rel : rel);", "radians = rel;", "base direction and sense ignored"),
        (K + "cad2d_sq11_geom.h", "radians = u.angbase + (u.angdir == 1 ? -rel : rel);", "radians = u.angbase + rel;", "clockwise sense ignored"),
        (K + "cad2d_sq11_geom.h", "radians = u.angbase + (u.angdir == 1 ? -rel : rel);", "radians = (u.angdir == 1 ? -rel : rel);", "base direction ignored"),
        (K + "cad2d_sq11_geom.h", "(toward_west ? base + deg : base - deg) : (toward_west ? base - deg : base + deg)", "(toward_west ? base - deg : base + deg) : (toward_west ? base - deg : base + deg)", "north-west bearings turned the wrong way"),
        (K + "cad2d_sq11_geom.h", "const double base = ns == 'N' ? 90.0 : 270.0;", "const double base = 90.0;", "south bearings measured from north"),
    ]),
    "lw": ("Sq29CadnextChangePropertiesLinetypeLineweightThicknessTransparencyMaterial", LW_MUTANTS),
    "num": ("Sq29CadnextRoomNumbersSkipHandTypedAndFormatWide", [
        (K + "bim4_calc.h", '"%0*d"', '"%*d"', "padded with blanks"),
        (K + "bim4_calc.h", "return r.prefix + b + r.suffix;", "return r.suffix + b + r.prefix;", "prefix and suffix swapped"),
        (K + "bim4_calc.h", "const int advance = r.step > 0 ? r.step : 1;", "const int advance = r.step;", "a non-positive step used as given"),
        (K + "bim4_calc.h", "if (in_use.count(s)) continue;", "if (false) continue;", "numbers in use not skipped"),
        (K + "bim4_calc.h", "int n = r.start;", "int n = r.start + 1;", "start value skipped"),
        (K + "bim4_calc.h", "while (out.size() < count) {", "while (out.size() <= count) {", "one room too many"),
        (K + "bim4_calc.h", "if (in_use.count(s)) continue;", "if (in_use.count(s)) { out.push_back(s); continue; }", "a skipped number still counted as a room"),
        (K + "bim4_calc.h", "std::snprintf(&b[0], b.size(), fmt, r.digits, n);", "std::snprintf(&b[0], b.size(), fmt, r.digits + 1, n);", "one digit too many"),
        (K + "bim4_calc.h", "const int len = std::snprintf(nullptr, 0, fmt, r.digits, n);", "const int len = 31;", "a text limited to 31 characters (the earlier fixed buffer)"),
        (K + "bim4_calc.h", "const int advance = r.step > 0 ? r.step : 1;", "const int advance = r.step > 0 ? r.step : 2;", "a non-positive step advances by two"),
    ]),
}


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, scratch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    names = sys.argv[3:] or list(GROUPS)
    os.makedirs(scratch, exist_ok=True)
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    for name in names:
        test, muts = GROUPS[name][0], GROUPS[name][1]
        flags = GROUPS[name][2] if len(GROUPS[name]) > 2 else []
        killed = 0
        for k, (path, old, new, what) in enumerate(muts):
            src = open(os.path.join(wt, path)).read()
            assert src.count(old) == 1, "%s: %r occurs %d times" % (what, old, src.count(old))
            ovl = os.path.join(scratch, "ovl")
            shutil.rmtree(ovl, ignore_errors=True)
            dst = os.path.join(ovl, os.path.relpath(path, "dino8-kernel/include"))
            os.makedirs(os.path.dirname(dst))
            open(dst, "w").write(src.replace(old, new))
            exe = os.path.join(scratch, "mut.bin")
            c = run(base + flags + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/sq29_cadnext_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
            if c.returncode != 0:
                print("%s #%d COMPILE-FAILED %s" % (name, k + 1, what))
                continue
            r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER=test), timeout=300)
            dead = r.returncode != 0 or "FAILED" in r.stdout
            killed += dead
            print("%s #%d %s %s" % (name, k + 1, "killed " if dead else "SURVIVED", what))
        print("own mutants %s: %d of %d killed" % (name, killed, len(muts)))


if __name__ == "__main__":
    main()
