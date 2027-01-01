#!/usr/bin/env python3
"""Generator of the census105 family: SketchUp command rows with a document-state effect on one small model board: the six flips of a group or a component
along one of its own local axes (red, green, blue), the repeat of the last push-pull distance and the repeat of the last offset distance.

Writes dino8-kernel/tests/extra/data/fam_censushundredfive_data.h, fam_censushundredfive_tests.cpp and tools/xo/family_harness/censushundredfive_rows.json.
Every expected text comes only from censushundredfive_oracle.py (an independent exact-arithmetic model).

Command table (own words, written for this family): one command per line, words separated by single spaces. Whole numbers: optional '-', 1 to 9 digits.
Items get the next free number. A refused command answers "<command>: <reason>" and changes nothing and records nothing. Every stored number is a multiple of
1/64 of magnitude at most 1e10.
  add_group / add_component X0 Y0 Z0 X1 Y1 Z1 (a box with X0 < X1 and so on, identity placement) | add_face X0 Y0 X1 Y1 Z (a horizontal rectangle at height Z)
  select ID... (the selection; a number named twice counts once; refused as a whole when one is missing) | undo | redo
  flip_group_red/green/blue, flip_component_red/green/blue: mirror every selected group (component) about its own local x (y, z) axis through the centre of its
      local box: the matrix column of that axis changes sign and the translation column moves by twice the box centre times that column
  move DX DY DZ (adds the vector to the translation of every selected instance) | rotate_z K PX PY (K quarter turns, counter-clockwise seen from +z, about the
      vertical line through PX PY; a multiple of four is refused)
  pushpull ID DIST (the face becomes a box: same rectangle, from the face height to height + DIST; the face is consumed) | pushpull_keep ID DIST (same, the face stays)
  pushpull_repeat ID (pushpull with the last distance used by pushpull or pushpull_keep) | offset ID DIST (a new face, the rectangle grown by DIST on every side, a
  negative DIST shrinks it; a result without area is refused; the original stays) | offset_repeat ID (offset with the last offset distance)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censushundredfive_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
FAM = "FamCensusHundredFive"
NS = "fam_censushundredfive"


def S(*parts):
    out = []
    for p in parts:
        out += p if isinstance(p, list) else [p]
    return out


INST = ["add_group 0 1 2 3 5 9", "add_component -2 -3 -4 4 2 3", "add_group 1 0 5 4 7 8", "add_component 0 0 0 3 5 7"]   # ids 1 group, 2 component, 3 group, 4 component
FACES = ["add_face 0 1 10 7 2", "add_face -3 -2 3 5 7", "add_face 2 3 9 4 -5"]
FILL = ["add_group 0 0 0 1 1 1", "add_group 0 0 0 1 1 2", "add_group 0 0 0 1 1 3"]

C1 = "every scripted call that the declared grammar accepts succeeds, answers the model's message and leaves the board exactly as the independent model's text says (items in creation order with kind, numbers and matrix, the selection, the two remembered distances)"
C2 = "every other scripted call (wrong argument count, number outside the declared form, missing item, wrong item kind, empty selection, refused effect, unknown command, malformed line) is refused with exactly the model's message, and the board text and the two undo depths stay as they were"
C3 = "after every call the undo and redo depths equal the model's, and for a call that is an undo step the text after one undo is the text from before the call and after one redo the text from after it; a call that is not an undo step leaves both depths as they were; a recorded call made after two undos clears the two pending redo entries"
CLAUSES = [{"id": "c1", "text": C1}, {"id": "c2", "text": C2}, {"id": "c3", "text": C3}]
ROWS = []


def corner_cases(prefix, dims, extra=""):
    """valid boxes in which one axis's low value is not below another axis's high value (every axis pair, both ways), so a wrong axis pairing in the order check is seen"""
    out = []
    for a in range(dims):
        for b in range(dims):
            if a == b:
                continue
            lo, hi = [0] * dims, [3] * dims
            lo[a], hi[a], hi[b] = 10, 20, 1
            out.append(prefix + " " + " ".join(str(x) for x in lo + hi) + extra)
    return out


VALID_FACE = corner_cases("add_face", 2, " 4")
VALID_INST = corner_cases("add_group", 3)
BAD_INST = ["add_group 0 0 0 1 1 1", "add_group 1 0 0 1 1 1", "add_group 0 1 0 1 1 1", "add_group 0 0 1 1 1 1", "add_group 2 0 0 1 1 1", "add_group 0 2 0 1 1 1", "add_group 0 0 2 1 1 1", "add_group 0 0 0 1 1", "add_group 0 0 0 1 1 1 1",
            "add_group 0 0 0 1 1 x", "add_group 0 0 0 1 x 1", "add_group 0 0 0 x 1 1", "add_group 0 0 x 1 1 1", "add_group 0 x 0 1 1 1", "add_group x 0 0 1 1 1", "add_component 1 0 0 1 1 1", "add_component 0 1 0 1 1 1", "add_component 0 0 1 1 1 1",
            "add_component 0 0 0 1 1 x", "add_component 0 0 0 1 1 1", "add_group 0 0 0 999999999 1 1", "add_group 0 0 0 1000000000 1 1", "add_group -999999999 0 0 1 1 1", "add_group -1000000000 0 0 1 1 1", "add_group 0 0 0 1 1 -", "add_group 0 0 0 1 1 --1",
            "add_group +0 0 0 1 1 1", "add_group 0 0 0 1 1 1.0", "add_group 0 0 0 1 1 -0", "add_group 0 0 0 1 1 007", "add_group -1 -1 -1 0 0 0"]
BAD_FACE = ["add_face 0 0 1 1 0", "add_face 1 0 1 1 0", "add_face 0 1 1 1 0", "add_face 2 0 1 1 0", "add_face 0 2 1 1 0", "add_face 0 0 1 1", "add_face 0 0 1 1 x", "add_face 0 0 1 1 0 0", "add_face 0 0 1 1 1000000000", "add_face 0 0 1 1 -999999999",
            "add_face 0 0 1 x 0", "add_face 0 0 x 1 0", "add_face 0 x 1 1 0", "add_face x 0 1 1 0"]
BAD_SELECT = ["select", "select 0", "select -1", "select 1000000000", "select x", "select 1 9", "select 9 1", "select 1.5", "select 1 x"]
MALFORMED = ["", " ", "select  1", "select 1 ", " select 1", "frobnicate", "Select 1", "undo 1", "redo 1", "undo", "redo", "move", "move 1 1 1 1", "flip_group_red 1", "offset_repeat "]
PP = ["add_face 0 1 10 7 2"]


def mid(setup, good):
    """a recorded call made with two redo entries pending while the undo cursor is above zero and below the journal length"""
    return S(setup, FILL, "undo", "undo", good)


def row(rid, test, cmd, feat, effect, rest, cases):
    ROWS.append({"id": rid, "test": test, "cmd": cmd, "feat": feat, "effect": effect, "rest": rest, "cases": cases})


def flip_cases(cmd, kind):
    ids = [1, 3] if kind == "group" else [2, 4]
    oth = [2, 4] if kind == "group" else [1, 3]
    colour = cmd.split("_")[2]
    a = ids[0]
    return [S(INST, "select %d" % a, cmd), S(INST, "select %d %d" % tuple(ids), cmd), S(INST, "select %d" % oth[0], cmd), S(INST, "select %d %d" % (a, oth[0]), cmd), S(INST, cmd), S(INST, "select %d" % a, cmd, cmd),
            S(INST, "select %d" % a, "rotate_z 1 0 0", cmd), S(INST, "select %d" % a, "rotate_z 2 5 -3", cmd), S(INST, "select %d" % a, "rotate_z 3 2 1", cmd), S(INST, "select %d" % ids[1], "move 3 -4 5", "rotate_z 3 2 1", cmd),
            S(INST, "select %d" % a, cmd, "undo", "redo"), S(INST, "select %d" % a, cmd + " 1"), S(INST, FACES[:1], "select 5", cmd), S(INST, "select %d" % a, "flip_group_red", "flip_group_green", "flip_group_blue", "flip_component_red", cmd),
            S(VALID_INST, "select 1 2 3 4 5 6", "flip_group_red", "flip_group_green", "flip_group_blue"), S(VALID_INST, "select 1 2 3 4 5 6", cmd),
            S("add_%s 0 0 0 1 1 1" % kind, "add_%s 0 0 0 999999998 1 1" % kind, "select 2", "move 999999999 0 0", "move 999999999 0 0", "select 1 2", cmd),
            S("add_%s 0 0 0 1 1 1" % kind, "add_%s 0 0 0 999999998 1 1" % kind, "select 2", "move 999999999 0 0", "move 999999999 0 0", "move 999999999 0 0", "move 999999999 0 0", "move 999999999 0 0", "select 1 2", cmd),
            S("add_%s 0 0 0 1 1 1" % kind, "add_%s 0 0 0 999999998 1 1" % kind, "select 2", [("move 999999999 0 0")] * 10, "move 1 0 0", "select 1 2", cmd)]


def helper_cases():
    """the helper commands move, rotate_z, select, the creation commands and the line grammar: values, refusals and boundaries"""
    c = [S(INST, "select 1", "move 3 -4 5"), S(INST, "select 1 2", "move 1 0 0"), S(INST, "select 1", "move 5 0 0", "move 0 5 0", "move 0 0 5", "move 5 5 0", "move 0 5 5", "move 5 0 5"),
         S(INST, "select 1", "move 0 0 0"), S(INST, "move 1 1 1"), S(INST, FACES[:1], "select 5", "move 1 1 1"), S(INST, "select 1", "move 1 1"), S(INST, "select 1", "move 1 1 x"), S(INST, "select 1 2", "move 1 1 1", "undo", "redo"),
         S(INST, "select 1", "move 999999999 0 0", "move 999999999 0 0"), S(INST, "select 1", [["move 999999999 0 0"]] * 0, ["move 999999999 0 0"] * 10, "move 10 0 0", "move 1 0 0", "move 0 1 0"),
         S(INST, "select 1", ["move -999999999 0 0"] * 10, "move -10 0 0", "move -1 0 0"), S(INST, "select 1", ["move 0 999999999 0"] * 10, "move 0 10 0", "move 0 1 0"), S(INST, "select 1", ["move 0 0 999999999"] * 10, "move 0 0 10", "move 0 0 1"),
         S(INST, "select 1", "rotate_z 1 0 0"), S(INST, "select 1", "rotate_z 2 4 -2"), S(INST, "select 1", "rotate_z -1 1 1"), S(INST, "select 1", "rotate_z 3 1 1"), S(INST, "select 1", "rotate_z 5 1 1"), S(INST, "select 1", "rotate_z 4 1 1"),
         S(INST, "select 1", "rotate_z 0 1 1"), S(INST, "select 1", "rotate_z -4 1 1"), S(INST, "select 1 2", "rotate_z 1 2 3", "rotate_z 1 2 3", "rotate_z 1 2 3", "rotate_z 1 2 3"), S(INST, "select 1", "rotate_z x 0 0"), S(INST, "select 1", "rotate_z 1 0"),
         S(INST, "select 1", "rotate_z 1 999999999 0"), S(INST, FACES[:1], "select 5", "rotate_z 1 0 0"), S(INST, "rotate_z 1 0 0"), S(INST, "select 1 2", "rotate_z 2 0 0", "move 1 2 3", "flip_group_red", "rotate_z 1 4 4"),
         S(INST, "select 1 5", "move 1 1 1"), S(INST, FACES, "select 4 5 6", "move 1 1 1", "flip_component_red")] + \
        [S(INST, "select 1", "rotate_z %d 1 1" % k) for k in (-2, -3, -5, -6, -7, -8, 6, 7, 8, 999999999, -999999999)]
    c += [S(INST, BAD_INST), S(VALID_INST, BAD_INST[:10]), S(INST, BAD_SELECT, "select 4 3 3", "select 2"), S(INST, "select 1 2", "select 3", "select 2 2", "select 4", "select 1 4"), S(MALFORMED, INST, MALFORMED),
          S(INST, "undo", "redo", "redo", "undo 1", "redo 1", "undo", "undo", "undo", "undo", "undo"), S(INST, "select 1", "move 1 1 1", "select 2", "move 1 1 1", "undo", "undo", "select 1", "move 2 2 2", "redo"),
          S("add_group 1 2 3 4 5 6", "add_component -6 -5 -4 -3 -2 -1", "select 1 2", "move -1 -2 -3", "undo")]
    return c


def face_cases(repeat_cmd):
    push = repeat_cmd.startswith("p")
    main = "pushpull" if push else "offset"
    first = S(FACES)
    c = [S(FACES, main + " 1 5", repeat_cmd + " 2"), S(FACES, main + " 1 -3", repeat_cmd + " 2", repeat_cmd + " 3"), S(FACES, repeat_cmd + " 1"), S(FACES, main + " 1 2", "undo", repeat_cmd + " 2"),
         S(FACES, main + " 1 2", repeat_cmd + " 9"), S(FACES, main + " 1 2", repeat_cmd + " 0"), S(FACES, main + " 1 2", repeat_cmd + " -1"), S(FACES, INST[:1], main + " 1 2", repeat_cmd + " 4"), S(FACES, main + " 1 2", repeat_cmd),
         S(FACES, main + " 1 2", repeat_cmd + " 2 3"), S(FACES, main + " 1 2", repeat_cmd + " x"), S(FACES, main + " 1 2", repeat_cmd + " 2", "undo", "redo"), S(FACES, main + " 1 2", "undo", "redo", repeat_cmd + " 2"),
         S(FACES, main + " 1 2", main + " 2 7", repeat_cmd + " 3"), S(FACES, "pushpull 1 5", "offset 2 1", repeat_cmd + " 3"), S(FACES, "pushpull_keep 1 -4", "offset 2 3", repeat_cmd + " 3", repeat_cmd + " 2")]
    if push:
        c += [S(FACES, "pushpull_keep 1 5"), S(FACES, "pushpull_keep 1 -5"), S(FACES, "pushpull_keep 2 3", "pushpull_keep 3 4"), S(FACES, "pushpull 1 5"), S(FACES, "pushpull 3 -2"), S(FACES, "select 1 2", "pushpull 1 5"),
              S(FACES, "select 1 2", "pushpull_keep 1 5"), S(FACES, "pushpull_keep 1 0"), S(FACES, "pushpull 1 0"), S(FACES, "pushpull_keep 9 5"), S(FACES, "pushpull_keep 0 5"), S(FACES, "pushpull_keep -1 5"), S(FACES, INST[:1], "pushpull_keep 4 5"),
              S(FACES, "pushpull_keep 1"), S(FACES, "pushpull_keep 1 5 6"), S(FACES, "pushpull_keep 1 x"), S(FACES, "pushpull_keep x 5"), S(FACES, "pushpull_keep 1 1.5"), S(FACES, "pushpull_keep 1 999999999"), S(FACES, "pushpull_keep 1 1000000000"),
              S(FACES, "pushpull_keep 1 5", "undo", "redo"), S(FACES, "pushpull 1 5", "undo", "redo"), S(FACES, "pushpull_keep 1 5", "pushpull_keep 1 7"), S(FACES, "pushpull_keep 1 5", "pushpull 1 7", "pushpull 1 7"),
              S(FACES, "pushpull 1 -7", "pushpull_keep 2 9"), S(FACES, "select 3", "pushpull_keep 3 4"), S(FACES, "select 3", "pushpull 3 4"), S(FACES, BAD_FACE), S(FACES, VALID_FACE, "pushpull_keep 4 3", "pushpull 5 -3", "pushpull_repeat 6")]
    else:
        c += [S(FACES, "offset 1 -4"), S(FACES, "offset 1 -5"), S(FACES, "offset 1 -6"), S(FACES, "offset 3 -1"), S(FACES, "offset 3 -2"), S(FACES, "offset 1 -2", "offset_repeat 2"), S(FACES, "offset 1 0"), S(FACES, "offset 1"), S(FACES, "offset x 2"),
              S(FACES, "offset 1 x"), S(FACES, "offset 9 2"), S(FACES, INST[:1], "offset 4 2"), S(FACES, "offset 2 -3"), S(FACES, "offset 2 -2", "offset_repeat 1"), S(FACES, "offset 1 999999999"), S(FACES, "offset 1 2", "offset 1 3", "undo", "undo", "redo"),
              S(FACES, VALID_FACE, "offset 4 1", "offset 5 1", "offset 4 2", "offset 5 2", "offset 1 -2", "offset 2 -1", "offset 3 -1", "offset 3 -2", "offset 4 -1", "offset 5 -1"),
              S("add_face 0 0 2 9 3", "add_face 0 0 9 2 3", "add_face 0 0 3 9 3", "add_face 0 0 9 3 3", "offset 1 -1", "offset 2 -1", "offset 3 -1", "offset 4 -1", "offset 3 1", "offset 4 1"), S(FACES, "offset 1 2", "offset_repeat 1", "offset_repeat 1")]
    return c


# ------------------------------------------------------------------------------------------------------------------------------ flips along instance axes
for n, kind, colour in [(123, "group", "red"), (124, "group", "green"), (125, "group", "blue"), (126, "component", "red"), (127, "component", "green"), (128, "component", "blue")]:
    cmd = "flip_%s_%s" % (kind, colour)
    ax = {"red": "x", "green": "y", "blue": "z"}[colour]
    cs = flip_cases(cmd, kind)
    if n == 123:
        cs = cs + helper_cases()
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Flip%s%s" % (kind.capitalize(), colour.capitalize()), cmd, "Flip Along %s's %s" % (kind.capitalize(), colour.capitalize()),
        "mirrors every selected %s about its own local %s axis through the centre of its local box (the matrix column of that axis changes sign and the translation moves by twice the box centre times that column, so the world position of the box centre stays), and is refused when nothing is selected or the selection holds anything but %ss or when a value would leave the range of 1e10; one undo step, and two flips restore the matrix" % (kind, ax, kind),
        "the reference program's own axis definition for groups and components, nested instances and the context menu", cs)
row("D8-SKETCHUP-CENSUS-0120", "PushPullRepeat", "pushpull_repeat", "Push/Pull double-click repeat",
    "pushpull_repeat extrudes the named face by the distance of the last pushpull or pushpull_keep (the remembered distance is part of the board and is restored by undo), into a box from the face height to height plus that distance (volume = rectangle area times the distance size, a negative distance goes down), consuming the face like plain pushpull, and is refused when no distance has been used yet, for a missing or non-face item, or when the distance is zero; one undo step",
    "the double-click gesture and the reference program's own rule for what counts as the last extrusion", face_cases("pushpull_repeat"))
row("D8-SKETCHUP-CENSUS-0121", "OffsetRepeat", "offset_repeat", "Offset double-click repeat",
    "offset adds, for the given non-zero distance, a new face at the same height whose rectangle is the original grown by the distance on every side (a negative distance shrinks it, a result with no area is refused) and keeps the original; offset_repeat does the same to the named face with the remembered distance of the last offset (restored by undo) and is refused when none has been used, for a missing or non-face item; one undo step",
    "the double-click gesture, non-rectangular faces and the reference program's own offset of curves and holes", face_cases("offset_repeat"))


# ------------------------------------------------------------------------------------------------------------------------------ build
def run_case(lines):
    b = O.Board()
    steps = []
    pdump = b.dump()
    pu, pr = 0, 0
    for ln in lines:
        ok, msg = b.run(ln)
        now = b.dump()
        rec = ok and len(b.undo) == pu + 1 and len(b.redo) == 0 and ln.split(" ")[0] not in ("undo", "redo")
        steps.append({"cmd": ln, "ok": ok, "msg": msg, "dump": now, "prev": pdump, "uprev": pdump, "u": len(b.undo), "r": len(b.redo), "pu": pu, "pr": pr, "rec": rec})
        pdump, pu, pr = now, len(b.undo), len(b.redo)
    return steps


def cstr(t):
    out = []
    for byte in t.encode("utf-8"):
        c = chr(byte)
        if c == "\\" or c == '"':
            out.append("\\" + c)
        elif c == "\n":
            out.append("\\n")
        elif 32 <= byte < 127:
            out.append(c)
        else:
            out.append("\\%03o" % byte)
    return '"' + "".join(out) + '"'


def cmdstr(t):
    return 'std::string(%s, %d)' % (cstr(t), len(t.encode("utf-8"))) if "\x00" in t else cstr(t)


def main():
    pool, pool_idx = [], {}

    def pid(t):
        if t not in pool_idx:
            pool_idx[t] = len(pool)
            pool.append(t)
        return pool_idx[t]
    rows_out, data, seen = [], [], set()
    stats = {}
    for r in ROWS:
        assert r["id"] not in seen
        seen.add(r["id"])
        cases = [list(c) for c in r["cases"]]
        # the case with two redo entries pending: the first case's setup, fillers, two undos, then the row's own call (and, when that call is no undo step, a recorded call)
        base = [c for c in cases if run_case(c)[-1]["ok"]][0]
        last = base[-1]
        if O.TABLE[last.split(" ")[0]][2] == 1:
            cases.append(mid(base[:-1], last))
        else:
            cases.append(mid(base, "layer_add Fa9"))
        out_cases = []
        nacc = nref = nrec = nmid = 0
        for lines in cases:
            st = run_case(lines)
            nref += len(st)
            nacc += sum(1 for s in st if s["ok"])
            nrec += sum(1 for s in st if s["rec"])
            out_cases.append("{" + ", ".join('{%s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s}' % (cmdstr(s["cmd"]), "true" if s["ok"] else "false", cstr(s["msg"]), pid(s["dump"]), pid(s["prev"]), pid(s["uprev"]), s["u"], s["r"], s["pu"], s["pr"], "true" if s["rec"] else "false") for s in st) + "}")
            # the mid-journal case: some step made with redo >= 2 pending and cursor above 0 must be a recorded accepted call that clears the redo list
            for i, s in enumerate(st):
                if i > 0 and st[i - 1]["r"] >= 2 and st[i - 1]["u"] >= 1 and s["rec"] and s["r"] == 0:
                    nmid += 1
        assert nmid >= 1, r["id"]
        assert any(s["ok"] for c in cases for s in run_case(c) if s["cmd"].split(" ")[0] == r["cmd"]) or r["cmd"] in ("copy_toggle", "uniform_toggle"), r["id"]
        assert any((not s["ok"]) for c in cases for s in run_case(c)), r["id"]
        stats[r["id"]] = (len(cases), nref, nacc, nrec, nmid)
        data.append((r, out_cases, len(cases), nref))
        feat = r["feat"]
        stmt = "Dino 8 keeps the %s feature as the command %s of its layout and modelling edit model: it %s; it takes only the declared arguments and refuses every other call (a line with an empty word is refused as malformed) with a message that starts with the command name, leaving the board and the undo list as they were." % (feat, r["cmd"], r["effect"])
        sid = "D8-SKETCHUP-SPLITB-%d" % (6550 + len(rows_out) + 1)
        rows_out.append({"id": r["id"], "test": "extra::" + FAM + r["test"], "program": "sketchup", "op": "the model command %s: %s" % (r["cmd"], r["effect"]),
                         "statement": stmt, "split_id": sid, "rest": r["rest"],
                         "corpus": "fam_censushundredfive_tests.cpp: %d scripted calls in %d cases of the model command %s (%d accepted, %d undo steps, %d with two redo entries pending; refused, undone, redone) replayed against the independent model's texts" % (nref, len(cases), r["cmd"], nacc, nrec, nmid),
                         "tolerance": {"class": "EXACT", "threshold": "board texts, messages and depths compared exactly"}, "clauses": CLAUSES,
                         "notes": "P2 census105 2026-12-31: test extra::%s%s in dino8-kernel/tests/extra/fam_censushundredfive_tests.cpp, tables from tools/xo/family_harness/gen_censushundredfive.py (oracle: censushundredfive_oracle.py, a Python model with exact rational arithmetic and a copied-state undo journal); clauses c1, c2, c3 all asserted; narrowed to the model command %s of the layout and modelling edit model, remainder in open row %s" % (FAM, r["test"], r["cmd"], sid)})
    h = ["// GENERATED by tools/xo/family_harness/gen_censushundredfive.py - do not edit; regenerate with the script.",
         "// Case tables of the census105 family. Every expected text comes from tools/xo/family_harness/censushundredfive_oracle.py.", "#pragma once", "",
         "#include <string>", "#include <vector>", "", '#include "../fam_censushundredfive_types.h"', "", "namespace fam_censushundredfive {", "",
         "inline const std::vector<const char*> k_texts = {"]
    h += ["    %s," % cstr(t) for t in pool]
    h += ["};", "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, cases, _, _ in data:
        h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "}  // namespace fam_censushundredfive", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censushundredfive_data.h"), "w").write("\n".join(h))
    t = ["// GENERATED by tools/xo/family_harness/gen_censushundredfive.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censushundredfive_data.h through fam_censushundredfive_support.h.",
         '#include "data/fam_censushundredfive_data.h"', '#include "fam_censushundredfive_support.h"', '#include "test_registry.h"', ""]
    for r, _, _, _ in data:
        t.append("D8_EXTRA_TEST(%s%s) {" % (FAM, r["test"]))
        for c in ("c1", "c2", "c3"):
            t.append("  // clause: %s %s" % (r["id"], c))
            t.append('  %s::CheckDoc("%s", %d);' % (NS, r["id"], int(c[1])))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censushundredfive_tests.cpp"), "w").write("\n".join(t))
    # Rows 0120, 0121, 0123 and 0124 were taken by another branch while this one was gated: their tests stay (they pin code the claimed rows rely on) but they are not claimed here.
    claimed = {"D8-SKETCHUP-CENSUS-0125", "D8-SKETCHUP-CENSUS-0126", "D8-SKETCHUP-CENSUS-0127", "D8-SKETCHUP-CENSUS-0128"}
    json.dump([r for r in rows_out if r["id"] in claimed], open(os.path.join(HERE, "censushundredfive_rows.json"), "w"), indent=1)
    print("rows %d, texts %d, calls %d" % (len(ROWS), len(pool), sum(d[3] for d in data)))
    for k, v in stats.items():
        print(k, v)


if __name__ == "__main__":
    main()
