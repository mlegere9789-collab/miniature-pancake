#!/usr/bin/env python3
"""Independent oracle of the census88 family (command prompt model): a Python reading of the grammar written from the row clauses, not from the C++.
It parses with regular expressions and exact decimal text rules, keeps its own journal, and never imports or calls anything from the kernel.
Standard library only (python 3.9)."""
import math
import re

REAL_RE = re.compile(r"[+-]?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?")
WHOLE_RE = re.compile(r"[+-]?[0-9]{1,9}")
HEX6_RE = re.compile(r"#[0-9a-fA-F]{6}")

SUCCESS, CANCEL, FAILURE, NOTHING = 0, 1, 2, 3
RESULT_NAMES = ["success", "cancel", "failure", "nothing"]


def trim(s):
    return s.strip(" \t")


def real_text(v):
    if v == 0:
        v = 0.0
    return "%.10g" % v


def parse_real(t):
    if len(t) > 40 or not REAL_RE.fullmatch(t):
        return None
    v = float(t)
    return None if (math.isinf(v) or math.isnan(v)) else v


def parse_whole(t):
    return int(t) if WHOLE_RE.fullmatch(t) else None


def classify(raw):
    t = trim(raw)
    if t == "":
        return "empty", t
    if t.lower() == "cancel":
        return "cancel", t
    return "value", t


def parse_result(t):
    for i, n in enumerate(RESULT_NAMES):
        if t == n or t == str(i):
            return i
    return None


def get_number(sp, raw):
    kind, v = classify(raw)
    if kind == "cancel":
        return (CANCEL, "", "", -1)
    if kind == "empty":
        if not sp["has_default"]:
            return (NOTHING, "", "", -1)
        return (SUCCESS, str(int(sp["def"])) if sp["whole"] else real_text(sp["def"]), "", -1)
    if sp["whole"]:
        w = parse_whole(v)
        if w is None:
            return (FAILURE, "", "number: not a whole number", -1)
        x = float(w)
    else:
        x = parse_real(v)
        if x is None:
            return (FAILURE, "", "number: not a number", -1)
    if x > sp["hi"] or x < sp["lo"] or (sp["lo_excl"] and x == sp["lo"]):
        return (FAILURE, "", "number: outside the allowed range", -1)
    return (SUCCESS, str(int(x)) if sp["whole"] else real_text(x), "", -1)


def get_string(sp, raw):
    kind, v = classify(raw)
    if kind == "cancel":
        return (CANCEL, "", "", -1)
    if kind == "empty":
        return (SUCCESS, sp["def"], "", -1) if sp["has_default"] else (NOTHING, "", "", -1)
    b = v.encode("latin-1")
    if len(b) > sp["max_len"]:
        return (FAILURE, "", "string: too long", -1)
    if any(c < 0x20 or c > 0x7E for c in b):
        return (FAILURE, "", "string: not printable text", -1)
    return (SUCCESS, v, "", -1)


def cos_deg(a):
    m = math.fmod(a, 360.0)
    if m < 0:
        m += 360.0
    if m == 0:
        return 1.0
    if m in (90.0, 270.0):
        return 0.0
    if m == 180.0:
        return -1.0
    return math.cos(math.radians(m))


def sin_deg(a):
    m = math.fmod(a, 360.0)
    if m < 0:
        m += 360.0
    if m in (0.0, 180.0):
        return 0.0
    if m == 90.0:
        return 1.0
    if m == 270.0:
        return -1.0
    return math.sin(math.radians(m))


def coord(t):
    v = parse_real(t)
    return v if (v is not None and abs(v) <= 1e9) else None


def get_point(last, raw):
    kind, v = classify(raw)
    if kind == "cancel":
        return (CANCEL, "", "", -1)
    if kind == "empty":
        return (NOTHING, "", "", -1)
    rel = v.startswith("@")
    if rel:
        v = v[1:]
    p = [0.0, 0.0, 0.0]
    if "<" in v:
        left, right = v.split("<", 1)
        r = coord(trim(left))
        a = parse_real(trim(right))
        if r is None or a is None:
            return (FAILURE, "", "point: bad distance or angle", -1)
        p[0] = r * cos_deg(a)
        p[1] = r * sin_deg(a)
    else:
        parts = [trim(x) for x in v.split(",")]
        if len(parts) < 2 or len(parts) > 3:
            return (FAILURE, "", "point: two or three coordinates are needed", -1)
        for i, s in enumerate(parts):
            c = coord(s)
            if c is None:
                return (FAILURE, "", "point: bad coordinate", -1)
            p[i] = c
    if rel:
        p = [p[i] + last[i] for i in range(3)]
    if any(abs(x) > 1e9 for x in p):
        return (FAILURE, "", "point: coordinate out of reach", -1)
    return (SUCCESS, ",".join(real_text(x) for x in p), "", -1)


def get_option(words, raw):
    kind, v = classify(raw)
    if kind == "cancel":
        return (CANCEL, "", "", -1)
    if kind == "empty":
        return (NOTHING, "", "", -1)
    w = v.lower()
    if w in words:
        return (SUCCESS, w, "", words.index(w))
    hits = [i for i, x in enumerate(words) if x.startswith(w)]
    if not hits:
        return (FAILURE, "", "option: no such word", -1)
    if len(hits) > 1:
        return (FAILURE, "", "option: more than one word starts like that", -1)
    return (SUCCESS, words[hits[0]], "", hits[0])


def parse_colour(t):
    if t.startswith("#"):
        if not HEX6_RE.fullmatch(t):
            return None
        c = [int(t[1 + 2 * i:3 + 2 * i], 16) for i in range(3)]
    else:
        parts = [trim(x) for x in t.split(",")]
        if len(parts) != 3:
            return None
        c = []
        for s in parts:
            w = parse_whole(s)
            if w is None or w < 0 or w > 255:
                return None
            c.append(w)
    return "%d,%d,%d" % tuple(c)


def canon_option(sp, v):
    """(canonical text, None) or (None, reason)"""
    k = sp["kind"]
    if k == "switch":
        if v.lower() in ("on", "true"):
            return "on", None
        if v.lower() in ("off", "false"):
            return "off", None
        return None, "expected on or off"
    if k == "real":
        x = parse_real(v)
        if x is None:
            return None, "not a number"
        if x < sp["lo"] or x > sp["hi"]:
            return None, "outside the allowed range"
        return real_text(x), None
    if k == "whole":
        w = parse_whole(v)
        if w is None:
            return None, "not a whole number"
        if w < sp["lo"] or w > sp["hi"]:
            return None, "outside the allowed range"
        return str(w), None
    if k == "colour":
        c = parse_colour(v)
        return (c, None) if c is not None else (None, "not a colour")
    if v.lower() in sp["words"]:
        return v.lower(), None
    return None, "not one of the words"


class Prompt:
    def __init__(self, specs):
        self.specs = specs
        self.values = [s["def"] for s in specs]
        self.undo = []
        self.redo = []

    def index(self, name):
        for i, s in enumerate(self.specs):
            if s["name"] == name:
                return i
        return -1

    def apply(self, raw):
        """-> (result, message)"""
        t = trim(raw)
        if t == "":
            return NOTHING, ""
        if "=" in t:
            left, right = t.split("=", 1)
            has_eq = True
        else:
            left, right, has_eq = t, "", False
        name = trim(left).lower()
        i = self.index(name)
        if i < 0:
            return FAILURE, "option: unknown name"
        sp = self.specs[i]
        if not has_eq:
            if sp["kind"] == "switch":
                canon = "off" if self.values[i] == "on" else "on"
            elif sp["kind"] == "words":
                w = sp["words"]
                canon = w[(w.index(self.values[i]) + 1) % len(w)]
            else:
                return FAILURE, name + ": a value is needed"
        else:
            canon, why = canon_option(sp, trim(right))
            if canon is None:
                return FAILURE, name + ": " + why
        if self.values[i] != canon:
            self.undo.append((i, self.values[i], canon))
            self.redo = []
            self.values[i] = canon
        return SUCCESS, ""

    def do_undo(self):
        if not self.undo:
            return False
        i, before, after = self.undo.pop()
        self.values[i] = before
        self.redo.append((i, before, after))
        return True

    def do_redo(self):
        if not self.redo:
            return False
        i, before, after = self.redo.pop()
        self.values[i] = after
        self.undo.append((i, before, after))
        return True

    def save(self):
        return "".join("%s=%s\n" % (s["name"], v) for s, v in zip(self.specs, self.values))

    def load(self, text):
        bad = 0
        for line in text.split("\n"):
            if trim(line) == "":
                continue
            if "=" not in line:
                bad += 1
                continue
            r, _ = self.apply(line)
            if r != SUCCESS:
                bad += 1
        return bad
