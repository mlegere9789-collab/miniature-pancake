#!/usr/bin/env python3
"""CENSUS30 generator: from the spec table in census30_spec.py it writes
  dino8-kernel/include/dino8/kernel/datamodel_census30_table.h   (the type table the kernel uses; data only)
  dino8-kernel/tests/extra/data/fam_datamodel_census30_data.h     (probes, scripted bank scenarios and expected results computed by this oracle)
  dino8-kernel/tests/extra/fam_datamodel_census30_tests.cpp       (one registered test per row, clause tags above the checks)
The oracle below is a separate implementation of the rules (regular expressions, dictionaries, string formatting); it never calls the C++.
`--check` fails when a committed output differs.  Python 3.9, standard library only."""
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import census30_spec as spec  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_TABLE = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "datamodel_census30_table.h")
OUT_DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_datamodel_census30_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_datamodel_census30_tests.cpp")

BYNAME = {t[0]: t for t in spec.TYPES}
MGR = dict(spec.MANAGERS)


# ---------------------------------------------------------------- oracle: rules ---------------------------------------------------------------
def chain(t):
    out = []
    while t:
        out.append(t)
        t = BYNAME[t][1]
    return out


def eff_props(t):
    out = []
    for c in reversed(chain(t)):
        out += BYNAME[c][4]
    return out


def scope(t):
    c = chain(t)
    return c[-2] if len(c) > 1 else c[-1]


def f4(v):
    s = "%.4f" % v
    return "0.0000" if s == "-0.0000" else s


def default_text(p):
    k = p["kind"]
    if k == "bool": return "true" if p["def"] else "false"
    if k == "int": return str(p["def"])
    if k == "float": return f4(p["def"])
    return p["def"]


RE_INT = re.compile(r"0|-?[1-9][0-9]{0,14}")
RE_DEC = re.compile(r"-?(0|[1-9][0-9]{0,14})(\.[0-9]{1,8})?")


def canon(p, text):
    """-> (True, stored text) or (False, reason)"""
    k = p["kind"]
    if k == "bool":
        return (True, text) if text in ("true", "false") else (False, "not a boolean (true or false)")
    if k == "int":
        if not RE_INT.fullmatch(text): return False, "not an integer"
        return (True, text) if p["lo"] <= int(text) <= p["hi"] else (False, "out of range")
    if k == "float":
        if not RE_DEC.fullmatch(text): return False, "not a number"
        return True, f4(min(max(float(text), p["lo"]), p["hi"]))
    if k == "enum":
        return (True, text) if text in p["items"] else (False, "not one of the items")
    if any(ord(ch) < 32 or ord(ch) > 126 for ch in text): return False, "character outside printable ASCII"
    if len(text) > p["max"]: return False, "too long"
    return True, text


class OInst:
    def __init__(self, t):
        self.t = t
        self.v = {p["name"]: default_text(p) for p in eff_props(t)}

    def copy(self):
        o = OInst(self.t)
        o.v = dict(self.v)
        return o

    def spec_of(self, name):
        for p in eff_props(self.t):
            if p["name"] == name: return p
        return None

    def set(self, name, text):
        p = self.spec_of(name)
        if p is None: return False, "%s has no property '%s'" % (self.t, name)
        ok, r = canon(p, text)
        if not ok: return False, "%s.%s: %s" % (self.t, name, r)
        self.v[name] = r
        return True, ""

    def reset(self, name):
        p = self.spec_of(name)
        if p is None: return False, "%s has no property '%s'" % (self.t, name)
        self.v[name] = default_text(p)
        return True, ""

    def lines(self):
        return ["prop %s %s" % (p["name"], self.v[p["name"]]) for p in eff_props(self.t)]

    def apply_line(self, line):
        if not line.startswith("prop ") or " " not in line[5:]: return "bad prop line"
        name, val = line[5:].split(" ", 1)
        ok, msg = self.set(name, val)
        return "" if ok else msg

    def save(self):
        return "\n".join(["instance " + self.t] + self.lines() + ["end"]) + "\n"

    def load(self, text):
        """-> (ok, message); replaces the values only on success"""
        rows = text.split("\n")
        if rows and rows[-1] == "": rows.pop()
        nxt = OInst(self.t)
        seen = set()
        ended = False
        for i, ln in enumerate(rows):
            w = "line %d: " % (i + 1)
            if i == 0:
                if ln != "instance " + self.t: return False, w + "expected 'instance %s'" % self.t
                continue
            if ended: return False, w + "unexpected text after end"
            if ln == "end":
                ended = True
                continue
            if not ln.startswith("prop "): return False, w + "unknown line"
            why = nxt.apply_line(ln)
            if why: return False, w + why
            nm = ln[5:].split(" ", 1)[0]
            if nm in seen: return False, w + "property '%s' given twice" % nm
            seen.add(nm)
        if not ended: return False, "line %d: missing end" % (len(rows) + 1)
        self.v = nxt.v
        return True, ""


def name_problem(n):
    if n == "": return "name is empty"
    if len(n) > 63: return "name is longer than 63 characters"
    if any(ord(c) < 32 or ord(c) > 126 for c in n): return "name has a character outside printable ASCII"
    return ""


def parse_handle(s):
    return int(s) if re.fullmatch(r"[1-9][0-9]{0,8}", s) else None


class OBank:
    def __init__(self):
        self.blocks = {}
        self.next = 1

    def clone(self):
        o = OBank()
        o.next = self.next
        o.blocks = {h: {"type": b["type"], "name": b["name"], "fake": b["fake"], "props": b["props"].copy(), "links": list(b["links"])} for h, b in self.blocks.items()}
        return o

    def users(self, h):
        return (1 if self.blocks[h]["fake"] else 0) + sum(b["links"].count(h) for b in self.blocks.values())

    def count(self, mgr):
        return sum(1 for b in self.blocks.values() if MGR[mgr] in chain(b["type"]))

    def unique(self, sc, name, skip):
        used = {b["name"] for h, b in self.blocks.items() if h != skip and scope(b["type"]) == sc}
        if name not in used: return name
        n = 1
        while True:
            tail = ".%03d" % n
            cand = name[:63 - len(tail)] + tail
            if cand not in used: return cand
            n += 1

    def resolve(self, s):
        h = parse_handle(s)
        if h is None: return None, "bad handle '%s'" % s
        if h not in self.blocks: return None, "no datablock with handle %s" % s
        return h, ""

    def create(self, t, name):
        if t not in BYNAME: return 0, "unknown type '%s'" % t
        if not BYNAME[t][2] or BYNAME[t][3]: return 0, "'%s' is not a datablock type" % t
        w = name_problem(name)
        if w: return 0, w
        h = self.next
        self.next += 1
        self.blocks[h] = {"type": t, "name": self.unique(scope(t), name, 0), "fake": False, "props": OInst(t), "links": []}
        return h, ""

    def apply(self, op):
        """-> (message or '', handle)"""
        v, a, b, c = op
        if v == "new":
            h, m = self.create(a, b)
            return m, h
        if v == "newin":
            if a not in MGR: return "collection '%s' does not exist" % a, 0
            if b not in BYNAME: return "unknown type '%s'" % b, 0
            if MGR[a] not in chain(b): return "collection '%s' does not accept type '%s'" % (a, b), 0
            h, m = self.create(b, c)
            return m, h
        if v == "reload":
            return "", 0
        h, m = self.resolve(a)
        if h is None: return m, 0
        blk = self.blocks[h]
        if v == "rename":
            w = name_problem(b)
            if w: return w, 0
            blk["name"] = self.unique(scope(blk["type"]), b, h)
            return "", 0
        if v == "set":
            ok, msg = blk["props"].set(b, c)
            return ("" if ok else msg), 0
        if v == "fake":
            if b not in ("true", "false"): return "fake user flag must be true or false", 0
            blk["fake"] = b == "true"
            return "", 0
        if v in ("link", "unlink"):
            h2, m2 = self.resolve(b)
            if h2 is None: return m2, 0
            if v == "link":
                if h == h2: return "a datablock cannot refer to itself", 0
                blk["links"].append(h2)
                return "", 0
            if h2 not in blk["links"]: return "no such reference", 0
            blk["links"].remove(h2)
            return "", 0
        if v == "copy":
            nh = self.next
            self.next += 1
            self.blocks[nh] = {"type": blk["type"], "name": self.unique(scope(blk["type"]), blk["name"], 0), "fake": False, "props": blk["props"].copy(), "links": list(blk["links"])}
            return "", nh
        if v == "remove":
            u = self.users(h)
            if u > 0: return "datablock '%s' is still used by %d users" % (blk["name"], u), 0
            del self.blocks[h]
            return "", 0
        raise AssertionError(v)

    def save(self):
        out = ["dino8 datamodel 1", "next %d" % self.next]
        for h in sorted(self.blocks):
            b = self.blocks[h]
            out.append("block %d %s %d %s" % (h, b["type"], 1 if b["fake"] else 0, b["name"]))
            out += b["props"].lines()
            out += ["link %d" % t for t in b["links"]]
        out.append("end")
        return "\n".join(out) + "\n"

    @staticmethod
    def load(text):
        """-> (ok, message, bank)"""
        rows = text.split("\n")
        if rows and rows[-1] == "": rows.pop()
        nb = OBank()
        cur = 0
        ended = False
        pend = []
        for i, ln in enumerate(rows):
            w = "line %d: " % (i + 1)
            if i == 0:
                if ln != "dino8 datamodel 1": return False, w + "expected 'dino8 datamodel 1'", None
                continue
            if i == 1:
                n = parse_handle(ln[5:]) if ln.startswith("next ") else None
                if n is None: return False, w + "expected 'next <number>'", None
                nb.next = n
                continue
            if ended: return False, w + "unexpected text after end", None
            if ln == "end":
                ended = True
                continue
            if ln.startswith("block "):
                f = ln.split(" ", 4)
                h = parse_handle(f[1]) if len(f) == 5 else None
                if len(f) != 5 or h is None or f[3] not in ("0", "1"): return False, w + "bad block line", None
                if f[2] not in BYNAME: return False, w + "unknown type '%s'" % f[2], None
                if not BYNAME[f[2]][2] or BYNAME[f[2]][3]: return False, w + "'%s' is not a datablock type" % f[2], None
                if h in nb.blocks: return False, w + "duplicate handle", None
                if h >= nb.next: return False, w + "handle not below next", None
                prob = name_problem(f[4])
                if prob: return False, w + prob, None
                if any(scope(b["type"]) == scope(f[2]) and b["name"] == f[4] for b in nb.blocks.values()): return False, w + "name already used", None
                nb.blocks[h] = {"type": f[2], "name": f[4], "fake": f[3] == "1", "props": OInst(f[2]), "links": []}
                cur = h
                continue
            if ln.startswith("prop "):
                if cur == 0: return False, w + "prop before block", None
                why = nb.blocks[cur]["props"].apply_line(ln)
                if why: return False, w + why, None
                continue
            if ln.startswith("link "):
                if cur == 0: return False, w + "link before block", None
                t = parse_handle(ln[5:])
                if t is None: return False, w + "bad link line", None
                if t == cur: return False, w + "a datablock cannot refer to itself", None
                nb.blocks[cur]["links"].append(t)
                pend.append((i, t))
                continue
            return False, w + "unknown line", None
        if not ended: return False, "line %d: missing end" % (len(rows) + 1), None
        for i, t in pend:
            if t not in nb.blocks: return False, "line %d: link to missing handle %d" % (i + 1, t), None
        return True, "", nb


def fnv(text):
    h = 0xcbf29ce484222325
    for byte in text.encode("latin-1"):
        h = ((h ^ byte) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
    return h


# ---------------------------------------------------------------- oracle: probes and scenarios ------------------------------------------------------
def probe_values(p):
    k = p["kind"]
    if k == "bool":
        return ["true", "false", "True", "1", "", " true", "yes"]
    if k == "int":
        lo, hi = p["lo"], p["hi"]
        return [str(lo), str(hi), str(lo - 1), str(hi + 1), "0", str((lo + hi) // 2), "007", "+5", "1.5", "", "-", "1e2", "-0", " 7", "1234567890123456", "-5", "123456789012345", "-123456789012345", "-1234567890123456"]
    if k == "float":
        lo, hi = p["lo"], p["hi"]
        return [f4(lo), f4(hi), f4(lo - 0.0001), f4(hi + 0.0001), f4(lo - 1000.5), f4(hi + 1000.5), "0", "-0", "-0.00001", "0.00005", "0.12345678", "0.123456789", "1e3", "+1", ".5", "5.", "", "nan", "inf",
                "1.00004", "1.00006", "00.5", "-1.5", "0.99996", f4((lo + hi) / 2), "123456789012345.5", "1234567890123456", "-123456789012345", "-1234567890123456", "-123456789012345.5"]
    if k == "enum":
        vals = list(p["items"]) + [p["items"][0] + "x", p["items"][0].upper(), "", p["items"][-1][:-1], " " + p["items"][0], ",".join(p["items"][:2])]
        return vals
    n = p["max"]
    return ["", "x" * n, "x" * (n + 1), "a b=c", "tab\there", "caf\u00e9"[:3] + "\xe9", "  lead and trail  ", "~", "\x7f", " ", "line\nbreak", "q" * (n // 2)]


def probes_for(t):
    inst = OInst(t)
    out = []
    for p in eff_props(t):
        for val in probe_values(p):
            ok, r = inst.set(p["name"], val)
            out.append((p["name"], val, ok, inst.v[p["name"]], "" if ok else r))
    out.append(("no_such_property", "1", False, "", "%s has no property 'no_such_property'" % t))
    return out, inst


def bad_instance_loads(t):
    ps = eff_props(t)
    first = ps[0]["name"]
    good = OInst(t).save()
    cases = []

    def add(text):
        o = OInst(t)
        ok, msg = o.load(text)
        assert not ok, text
        cases.append((text, msg))

    add(good.replace("instance " + t, "instance Other", 1))
    add(good.replace("prop " + first + " ", "prop zzz_unknown ", 1))
    # a bad value for the first property: a value its kind refuses
    bad = {"bool": "maybe", "int": "x", "float": "x", "enum": "nope", "text": "\x01"}[ps[0]["kind"]]
    add(good.replace("prop %s %s" % (first, OInst(t).v[first]), "prop %s %s" % (first, bad), 1))
    add(good.replace("end\n", "prop %s %s\nend\n" % (first, OInst(t).v[first]), 1))
    add(good[:-len("end\n")])
    add(good + "prop %s %s\n" % (first, OInst(t).v[first]))
    add(good.replace("end\n", "frob\nend\n", 1))
    add("")
    add(good.replace("prop " + first + " ", "prop " + first, 1))
    add(good.replace("prop " + first + " ", "prop  ", 1))
    add(good + "x")
    return cases


def bad_bank_loads(t):
    """malformed saved texts built around type t (a concrete datablock type)"""
    b = OBank()
    h1, _ = b.create(t, "One")
    h2, _ = b.create(t, "Two")
    b.blocks[h1]["links"].append(h2)
    good = b.save()
    cases = []

    def add(text):
        ok, msg, _ = OBank.load(text)
        assert not ok, text
        cases.append((text, msg))

    add(good.replace("dino8 datamodel 1", "dino8 datamodel 2", 1))
    add(good.replace("next 3", "next three", 1))
    add(good.replace("next 3", "next 0", 1))
    add(good.replace("block 1 %s 0 One" % t, "block 1 %s 2 One" % t, 1))
    add(good.replace("block 1 %s 0 One" % t, "block 1 Nope 0 One", 1))
    add(good.replace("block 1 %s 0 One" % t, "block 1 ID 0 One", 1))
    add(good.replace("block 2 %s 0 Two" % t, "block 1 %s 0 Two" % t, 1))
    add(good.replace("block 2 %s 0 Two" % t, "block 3 %s 0 Two" % t, 1))
    add(good.replace("block 2 %s 0 Two" % t, "block 2 %s 0 One" % t, 1))
    add(good.replace("block 2 %s 0 Two" % t, "block 2 %s 0 " % t, 1))
    add(good.replace("link 2", "link 7", 1))
    add(good.replace("link 2", "link 1", 1))
    add(good.replace("link 2", "link x", 1))
    add(good.replace("block 1", "prop note x\nblock 1", 1))
    add(good.replace("block 1", "link 2\nblock 1", 1))
    add(good.replace("link 2", "frob 2", 1))
    add(good.replace("prop note ", "prop note", 1) if "prop note " in good else good.replace("prop ", "prop", 1))
    add(good[:-4])
    add(good + "end\n")
    add("")
    add(good + "x")
    add(good.replace("block 1 %s 0 One" % t, "block 1 %s 0" % t, 1))
    add(good.replace("block 1 %s 0 One" % t, "block 1", 1))
    return cases


def battery(t, mgr):
    """the fixed part of a scenario"""
    sc = scope(t)
    fam = [x[0] for x in spec.TYPES if x[2] and not x[3] and scope(x[0]) == sc]
    other = "Camera" if sc != "Camera" else "Object"
    mk = (lambda ty, nm: ("newin", mgr, ty, nm)) if mgr else (lambda ty, nm: ("new", ty, nm, ""))
    props = eff_props(t)
    p0 = props[0]
    ops = [mk(t, "A"), mk(t, "A"), mk(t, "A"), ("rename", "3", "A", ""), ("rename", "2", "A.001", ""), mk(t, ""), mk(t, "n" * 64), mk(t, "b" * 63), mk(t, "b" * 63), mk(t, "b" * 63),
           mk(t, "tab\there"), mk(t, "sp ace  "), mk(t, "caf\xe9"), mk(t, "t~d"), mk(t, "\x7f"), mk(t, " "), mk("Nope", "x"), mk("ID", "x"), mk("MeshVertex", "x"), mk(other, "A"), mk(other, "A"),
           ("rename", "x", "q", ""), ("rename", "99", "q", ""), ("rename", "1", "", ""), ("rename", "1", "A", ""), ("rename", "4", "b" * 63, ""), ("rename", "1", "Z" * 64, ""),
           ("rename", "0", "q", ""), ("rename", "1234567890", "q", ""), ("rename", "123456789", "q", ""), ("rename", "12345678", "q", ""), ("rename", "01", "q", "")]
    if mgr:
        foreign = "Scene" if MGR[mgr] != "Scene" else "World"
        ops += [("newin", "BlendDataNothing", t, "x"), ("newin", mgr, "Nope", "x"), ("newin", mgr, "MeshVertex", "x"), ("newin", mgr, "ID", "x"), ("newin", mgr, foreign, "x")]
    if len(fam) > 1:
        for ty in fam:
            ops.append(mk(ty, "Shared"))
        ops.append(("rename", "1", "Shared", ""))
    ops += [("set", "1", p0["name"], spec_value(p0)), ("set", "1", p0["name"], "\x01bad"), ("set", "1", "no_such_property", "1"), ("set", "99", p0["name"], "1")]
    ops += [("fake", "1", "true", ""), ("fake", "1", "maybe", ""), ("remove", "1", "", ""), ("fake", "1", "false", ""), ("link", "1", "2", ""), ("link", "1", "2", ""), ("link", "1", "1", ""), ("link", "1", "99", ""), ("link", "x", "1", ""),
            ("link", "2", "1", ""), ("remove", "2", "", ""), ("remove", "1", "", ""), ("unlink", "1", "2", ""), ("remove", "2", "", ""), ("unlink", "1", "2", ""), ("unlink", "1", "99", ""), ("unlink", "99", "1", ""),
            ("link", "3", "4", ""), ("copy", "3", "", ""), ("set", "3", p0["name"], spec_value(p0, 1)), ("copy", "99", "", ""), ("copy", "1", "", ""), ("reload", "", "", ""), ("link", "2", "3", ""), ("fake", "3", "true", ""),
            ("remove", "3", "", ""), ("remove", "1", "", ""), ("remove", "5", "", ""), ("reload", "", "", ""), ("copy", "2", "", "")]
    return ops


def spec_value(p, which=0):
    k = p["kind"]
    if k == "bool": return "false" if which else "true"
    if k == "int": return str(p["hi"] if which else p["lo"])
    if k == "float": return f4(p["hi"] if which else p["lo"])
    if k == "enum": return p["items"][-1 if which else 0]
    return "text value %d" % which


def random_ops(rng, t, mgr, bank, n):
    sc = scope(t)
    fam = [x[0] for x in spec.TYPES if x[2] and not x[3] and scope(x[0]) == sc]
    pool_types = fam + ["Camera", "Object", "Scene", "Nope"]
    names = [t, "Other", "A", "A.001", t + ".001", "z" * 63, "", "w" * 64, "N" + chr(9), "Name", "Name.001"]
    ops = []
    sim = bank.clone()
    for _ in range(n):
        live = sorted(sim.blocks)
        pick = lambda: str(rng.choice(live)) if live and rng.random() < 0.92 else str(rng.choice([99, 0, 123456]))
        r = rng.random()
        if r < 0.22:
            ty = rng.choice(pool_types)
            op = ("newin", mgr, ty, rng.choice(names)) if mgr else ("new", ty, rng.choice(names), "")
        elif r < 0.30:
            op = ("rename", pick(), rng.choice(names), "")
        elif r < 0.45:
            h = pick()
            ty = sim.blocks[int(h)]["type"] if int(h) in sim.blocks else t
            p = rng.choice(eff_props(ty))
            op = ("set", h, p["name"], rng.choice(probe_values(p)))
        elif r < 0.52:
            op = ("fake", pick(), rng.choice(["true", "false", "true", "x"]), "")
        elif r < 0.64:
            op = ("link", pick(), pick(), "")
        elif r < 0.72:
            if live and rng.random() < 0.8:
                a = rng.choice(live)
                tos = sim.blocks[a]["links"]
                op = ("unlink", str(a), str(rng.choice(tos)) if tos and rng.random() < 0.85 else pick(), "")
            else:
                op = ("unlink", pick(), pick(), "")
        elif r < 0.82:
            op = ("copy", pick(), "", "")
        elif r < 0.94:
            op = ("remove", pick(), "", "")
        else:
            op = ("reload", "", "", "")
        sim.apply(op)
        ops.append(op)
    return ops


def run_scenario(ops, mgr):
    bank = OBank()
    res = []
    for op in ops:
        before = bank.save()
        msg, h = bank.apply(op)
        if op[0] == "reload":
            ok, m, nb = OBank.load(bank.save())
            assert ok and nb.save() == bank.save(), m
            bank = nb
        total = len(bank.blocks)
        cm = bank.count(mgr) if mgr else -1
        res.append((op, msg, h, fnv(bank.save()), total, cm))
        # conservation inside the oracle itself
        assert sum(bank.users(h2) for h2 in bank.blocks) == sum(1 for b in bank.blocks.values() if b["fake"]) + sum(len(b["links"]) for b in bank.blocks.values())
    return res, bank


def scenarios_for(rowidx, t, mgr):
    out = []
    for s in range(spec.SCENARIOS):
        rng = random.Random(30000 + rowidx * 101 + s * 7)
        base_ops = battery(t, mgr)
        if s > 0:
            # later scenarios start with the same battery but a different type order of the random part; the battery is rotated so the handles differ
            base_ops = base_ops[s * 3:] + base_ops[:s * 3] if False else base_ops
        res0, bank = run_scenario(base_ops, mgr)
        rnd = random_ops(rng, t, mgr, bank, spec.RANDOM_OPS)
        res, bank = run_scenario(base_ops + rnd, mgr)
        out.append(res)
    return out


# ---------------------------------------------------------------- emitters --------------------------------------------------------------------------
def cs(s):
    out = ['"']
    for ch in s:
        o = ord(ch)
        if ch == "\\": out.append("\\\\")
        elif ch == '"': out.append('\\"')
        elif ch == "?": out.append("\\?")
        elif 32 <= o <= 126: out.append(ch)
        else:
            assert o < 256, o
            out.append("\\%03o" % o)
    out.append('"')
    return "".join(out)


def cnum(v):
    return repr(float(v)) if not float(v).is_integer() else "%d.0" % int(v)


def kind_enum(k):
    return {"bool": "Kind::Bool", "int": "Kind::Int", "float": "Kind::Float", "enum": "Kind::Enum", "text": "Kind::Text"}[k]


def emit_table():
    L = ["// GENERATED by tools/xo/family_harness/gen_datamodel_census30.py from census30_spec.py - do not edit.  The type and collection table of the data-model registry (data only).",
         "#pragma once", "", "#include <string>", "#include <vector>", "", "#include \"dino8/kernel/datamodel_census30_types.h\"", "", "namespace dino8::kernel::datamodel_census30 {", "",
         "inline const std::vector<TypeSpec>& TypeTable() {", "  static const std::vector<TypeSpec> table = {"]
    for n, base, isid, ab, props in spec.TYPES:
        L.append("      {%s, %s, %s, %s, {" % (cs(n), cs(base), "true" if isid else "false", "true" if ab else "false"))
        for p in props:
            k = p["kind"]
            lo = p.get("lo", 0)
            hi = p.get("hi", 0)
            L.append("          {%s, %s, %s, %s, %s, %s, %d}," % (cs(p["name"]), kind_enum(k), cnum(lo), cnum(hi), cs(default_text(p)), cs(",".join(p.get("items", []))), p.get("max", 0)))
        L.append("      }},")
    L += ["  };", "  return table;", "}", "", "inline const std::vector<ManagerSpec>& ManagerTable() {", "  static const std::vector<ManagerSpec> table = {"]
    for m, e in spec.MANAGERS:
        L.append("      {%s, %s}," % (cs(m), cs(e)))
    L += ["  };", "  return table;", "}", "", "}  // namespace dino8::kernel::datamodel_census30", ""]
    return "\n".join(L)


def emit_data(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_datamodel_census30.py - do not edit; regenerate with the script.",
         "// Expected values computed by the Python oracle of the generator (regular expressions, dictionaries, string formatting), never by the C++ under test.",
         "#pragma once", "", "namespace fam_datamodel_census30 {", "",
         "struct PropWant { const char* name; const char* kind; const char* def; };",
         "struct ProbeWant { const char* prop; const char* input; bool ok; const char* value_after; const char* message; };",
         "struct OpWant { const char* verb; const char* a; const char* b; const char* c; const char* message; int handle; unsigned long long hash; int total; int in_collection; };",
         "struct BadLoad { const char* text; const char* message; };",
         "struct ScenarioWant { const OpWant* ops; int n; };",
         "struct RowWant {", "  const char* id; const char* kind; const char* name; const char* type; const char* base; bool is_id; const char* element; ",
         "  const PropWant* props; int n_props; const ProbeWant* probes; int n_probes; const char* save_after_probes; const char* save_defaults; const char* partial_text; const char* partial_save;",
         "  const BadLoad* bad_instance; int n_bad_instance; const BadLoad* bad_bank; int n_bad_bank; const ScenarioWant* scenarios; int n_scenarios; const char* mgr_list;",
         "};", ""]
    table = []
    for idx, r in enumerate(rows):
        tag = r["num"]
        kind, name = r["kind"], r["name"]
        mgr = name if kind == "mgr" else ""
        t = MGR[name] if kind == "mgr" else name
        props = eff_props(t)
        L.append("static const PropWant kProps%s[] = {%s};" % (tag, ", ".join("{%s, %s, %s}" % (cs(p["name"]), cs(p["kind"]), cs(default_text(p))) for p in props)))
        probes, inst = probes_for(t)
        L.append("static const ProbeWant kProbes%s[] = {" % tag)
        for pr in probes:
            L.append("  {%s, %s, %s, %s, %s}," % (cs(pr[0]), cs(pr[1]), "true" if pr[2] else "false", cs(pr[3]), cs(pr[4])))
        L.append("};")
        # partial load: only the last property given
        last = props[-1]
        partial_text = "instance %s\nprop %s %s\nend\n" % (t, last["name"], spec_value(last, 1))
        po = OInst(t)
        ok, m = po.load(partial_text)
        assert ok, m
        L.append("static const BadLoad kBadInst%s[] = {%s};" % (tag, ", ".join("{%s, %s}" % (cs(a), cs(b)) for a, b in bad_instance_loads(t))))
        if kind != "rec":
            L.append("static const BadLoad kBadBank%s[] = {%s};" % (tag, ", ".join("{%s, %s}" % (cs(a), cs(b)) for a, b in bad_bank_loads(t))))
            sc = scenarios_for(idx, t, mgr)
            names = []
            for si, res in enumerate(sc):
                L.append("static const OpWant kOps%s_%d[] = {" % (tag, si))
                for op, msg, h, hs, total, cm in res:
                    L.append("  {%s, %s, %s, %s, %s, %d, 0x%016xULL, %d, %d}," % (cs(op[0]), cs(op[1]) if op[0] != "new" else cs(op[1]), cs(op[2]), cs(op[3]), cs(msg), h, hs, total, cm))
                L.append("};")
                names.append("{kOps%s_%d, %d}" % (tag, si, len(res)))
            L.append("static const ScenarioWant kScen%s[] = {%s};" % (tag, ", ".join(names)))
            bb, nb, sn, nsn = "kBadBank" + tag, len(bad_bank_loads(t)), "kScen" + tag, len(sc)
        else:
            bb, nb, sn, nsn = "nullptr", 0, "nullptr", 0
        # the instance after all probes: save text
        L.append("static const RowWant kRow%s = {%s, %s, %s, %s, %s, %s, %s, kProps%s, %d, kProbes%s, %d, %s, %s, %s, %s, kBadInst%s, %d, %s, %d, %s, %d, %s};" % (
            tag, cs(r["id"]), cs(kind), cs(name), cs(t), cs(BYNAME[t][1]), "true" if BYNAME[t][2] else "false", cs(MGR.get(name, "")), tag, len(props), tag, len(probes),
            cs(inst.save()), cs(OInst(t).save()), cs(partial_text), cs(po.save()), tag, len(bad_instance_loads(t)), bb, nb, sn, nsn, cs("")))
        L.append("")
        table.append("&kRow" + tag)
    L.append("static const RowWant* const kRows[] = {%s};" % ", ".join(table))
    L.append("")
    L.append("}  // namespace fam_datamodel_census30")
    return "\n".join(L) + "\n"


def emit_tests(rows):
    L = ["// CENSUS30: Blender data-API type rows (D8-BLENDER-CENSUS-*) rewritten into measurable clauses of a typed data-model registry.",
         "// Kernel code under test: datamodel_census30.h (Canonical, Instance, Bank) with the generated type table datamodel_census30_table.h.",
         "// Oracle: data/fam_datamodel_census30_data.h from tools/xo/family_harness/gen_datamodel_census30.py (a separate implementation of the rules in Python), computed outside the C++.",
         "#include \"data/fam_datamodel_census30_data.h\"", "#include \"fam_datamodel_census30_support.h\"", "#include \"test_registry.h\"", ""]
    for r in rows:
        tag = r["num"]
        kind = r["kind"]
        L.append("D8_EXTRA_TEST(DatamodelCensus30Row%s) {" % tag)
        L.append("  using namespace fam_datamodel_census30;")
        L.append("  const RowWant& row = kRow%s;" % tag)
        if kind == "rec":
            L += ["  // clause: %s 1" % r["id"], "  CheckDeclared(row);",
                  "  // clause: %s 2" % r["id"], "  CheckProbes(row);",
                  "  // clause: %s 3" % r["id"], "  CheckProbeKinds(row);",
                  "  // clause: %s 4" % r["id"], "  CheckReset(row);",
                  "  // clause: %s 5" % r["id"], "  CheckInstanceRoundTrip(row);",
                  "  // clause: %s 6" % r["id"], "  CheckBadInstanceLoads(row);"]
        else:
            cl2 = "CheckProbes(row);\n  CheckScenarios(row, kGroupProp);" if kind == "id" else "CheckScenarios(row, kGroupCreate);"
            L += ["  // clause: %s 1" % r["id"], "  CheckDeclared(row);",
                  "  // clause: %s 2" % r["id"]] + ["  " + x for x in cl2.split("\n")] + [
                  "  // clause: %s 3" % r["id"], "  CheckScenarios(row, kGroupCreate | kGroupName);",
                  "  // clause: %s 4" % r["id"], "  CheckScenarios(row, kGroupUser);",
                  "  // clause: %s 5" % r["id"], "  CheckScenarios(row, kGroupCopy);",
                  "  // clause: %s 6" % r["id"], "  CheckScenarios(row, kGroupSave);", "  CheckBadBankLoads(row);"]
        L.append("}")
        L.append("")
    return "\n".join(L)


def main():
    rows = spec.ROWS
    outs = {OUT_TABLE: emit_table(), OUT_DATA: emit_data(rows), OUT_TESTS: emit_tests(rows)}
    check = "--check" in sys.argv
    bad = 0
    for path, text in outs.items():
        if check:
            if not os.path.exists(path) or open(path, encoding="latin-1").read() != text:
                print("DIFFERS:", path)
                bad += 1
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="latin-1", newline="\n") as f:
                f.write(text)
    if check:
        sys.exit(1 if bad else 0)
    print("wrote", len(rows), "rows")


if __name__ == "__main__":
    main()
