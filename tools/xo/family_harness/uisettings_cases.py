"""Case scripts of the UI settings family (census44): per Register row, the scripted cases of each clause group.
Groups: 1 main (closed-form result), 2 edge (boundaries of each rule), 3 refusal (message, nothing changes), 4 undo and redo.
Only scripts live here; the expected transcripts come from oracle_uisettings.py."""

PROPS = [
    "decl_bool wm.flag 0", "decl_bool ui.on 1", "decl_bool wmx.val 0",
    "decl_int wm.count 0 10 5", "decl_int wm.neg -3 3 0", "decl_int ui.level 1 3 2",
    "decl_float wm.ratio -1.5 4 1", "decl_float wm.small 0 1 0.25",
    "decl_string wm.label 5 abc",
    "decl_enum wm.mode 1 red,green,blue", "decl_enum wm.solo 0 only",
]
KEYS = ["keymap global", "keymap view", "factory global file.save S c", "factory global file.open O c", "factory global edit.undo Z c",
        "factory global edit.redo Z cs", "factory view view.all A -", "factory view view.zoom SPACE s"]
WORK = ["workspace Layout", "workspace Modeling", "workspace Sculpting", "workspace UV", "workspace Shading"]
EDIT = ["contexts tool,render,output,scene,world"]
HIST = ["depth"]


def C(group, label, *lines):
    return (group, label, list(lines))


def U(first, *probe):
    """An undo and redo case: run `first` (commands), probe, undo, probe, redo, probe, undo, undo."""
    lines = list(first) + ["depth"] + list(probe) + ["undo", "depth"] + list(probe) + ["redo", "depth"] + list(probe) + ["undo", "undo", "depth"]
    return lines


def prop_rows():
    R = {}
    # ---- set boolean
    R["set_bool"] = ("props", [
        C(1, "set on", "set_bool wm.flag 1", "get wm.flag", "isset wm.flag"),
        C(1, "set off after on", "set_bool wm.flag 1", "set_bool wm.flag 0", "get wm.flag"),
        C(1, "default kept untouched", "get wm.flag", "get ui.on", "isset wm.flag", "isset ui.on"),
        C(1, "second property independent", "set_bool ui.on 0", "get ui.on", "get wm.flag", "isset ui.on", "isset wm.flag"),
        C(2, "same value twice counts two steps", "set_bool wm.flag 1", "set_bool wm.flag 1", "depth", "get wm.flag"),
        C(2, "setting the default value marks it set", "set_bool wm.flag 0", "isset wm.flag", "get wm.flag", "depth"),
        C(3, "unknown name", "set_bool unknown.name 1", "get unknown.name", "isset unknown.name", "depth"),
        C(3, "integer property refused", "set_bool wm.count 1", "get wm.count", "depth"),
        C(3, "enum property refused", "set_bool wm.mode 1", "get wm.mode", "depth"),
        C(3, "duplicate declaration", "decl_bool wm.flag 1", "get wm.flag"),
        C(3, "bad declaration name", "decl_bool bad-name 1", "decl_bool ~ 1"),
        C(4, "undo and redo", *U(["set_bool wm.flag 1"], "get wm.flag", "isset wm.flag")),
        C(4, "a new command after an undo empties the redo list", "set_bool wm.flag 1", "undo", "depth", "set_bool wm.flag 0", "depth", "redo", "get wm.flag"),
        C(4, "a declaration empties both lists", "set_bool wm.flag 1", "depth", "decl_bool late.one 0", "depth", "set_bool wm.flag 0", "undo", "depth", "decl_bool late.two 0", "depth", "redo"),
    ])
    # ---- set integer
    R["set_int"] = ("props", [
        C(1, "inside the range", "set_int wm.count 7", "get wm.count", "isset wm.count"),
        C(1, "negative range", "set_int wm.neg -2", "get wm.neg", "set_int wm.neg 2", "get wm.neg"),
        C(1, "second property independent", "set_int ui.level 3", "get ui.level", "get wm.count"),
        C(2, "lower bound accepted", "set_int wm.count 0", "get wm.count", "set_int wm.neg -3", "get wm.neg", "set_int ui.level 1", "get ui.level"),
        C(2, "upper bound accepted", "set_int wm.count 10", "get wm.count", "set_int wm.neg 3", "get wm.neg"),
        C(2, "one below the bound refused", "set_int wm.count -1", "set_int wm.neg -4", "set_int ui.level 0", "get wm.count", "depth"),
        C(2, "one above the bound refused", "set_int wm.count 11", "set_int wm.neg 4", "set_int ui.level 4", "get wm.count", "depth"),
        C(2, "range of one value declares", "decl_int pin.only 3 3 3", "set_int pin.only 3", "set_int pin.only 4", "get pin.only"),
        C(3, "far outside", "set_int wm.count 1000000", "set_int wm.count -1000000", "get wm.count", "isset wm.count"),
        C(3, "unknown name", "set_int unknown.name 1", "depth"),
        C(3, "boolean property refused", "set_int wm.flag 1", "get wm.flag", "depth"),
        C(3, "float property refused", "set_int wm.ratio 1", "get wm.ratio"),
        C(3, "inverted range declaration", "decl_int bad.r 5 1 3", "get bad.r"),
        C(3, "default above the range declaration", "decl_int bad.hi 0 5 6", "decl_int bad.lo 0 5 -1"),
        C(4, "undo and redo", *U(["set_int wm.count 9"], "get wm.count", "isset wm.count")),
    ])
    # ---- set float
    R["set_float"] = ("props", [
        C(1, "inside the range", "set_float wm.ratio 2.5", "get wm.ratio", "isset wm.ratio"),
        C(1, "unit range", "set_float wm.small 0.75", "get wm.small", "set_float wm.small 0.5", "get wm.small"),
        C(1, "negative value", "set_float wm.ratio -1", "get wm.ratio"),
        C(2, "bounds accepted", "set_float wm.ratio -1.5", "get wm.ratio", "set_float wm.ratio 4", "get wm.ratio", "set_float wm.small 0", "get wm.small", "set_float wm.small 1", "get wm.small"),
        C(2, "just below the lower bound refused", "set_float wm.ratio -1.5000001", "set_float wm.small -0.0000001", "get wm.ratio", "depth"),
        C(2, "just above the upper bound refused", "set_float wm.ratio 4.0000001", "set_float wm.small 1.0000001", "get wm.small", "depth"),
        C(2, "negative zero accepted", "set_float wm.small -0", "get wm.small"),
        C(2, "text keeps twelve significant digits", "set_float wm.ratio 1.23456789012345", "get wm.ratio", "set_float wm.ratio -2.99999999999999e-1", "get wm.ratio"),
        C(2, "degenerate range declares", "decl_float one.v 2 2 2", "set_float one.v 2", "set_float one.v 2.5", "get one.v"),
        C(3, "not a number", "set_float wm.ratio nan", "get wm.ratio", "depth"),
        C(3, "infinities", "set_float wm.ratio inf", "set_float wm.ratio -inf", "get wm.ratio", "depth"),
        C(3, "unknown name", "set_float unknown.name 1", "depth"),
        C(3, "integer property refused", "set_float wm.count 1", "get wm.count"),
        C(3, "inverted range declaration", "decl_float bad.r 2 1 1.5", "get bad.r"),
        C(3, "default outside the range", "decl_float bad.hi 0 1 1.5", "decl_float bad.lo 0 1 -0.5", "decl_float bad.nan nan 1 0"),
        C(4, "undo and redo", *U(["set_float wm.ratio 3.25"], "get wm.ratio", "isset wm.ratio")),
    ])
    # ---- set string
    R["set_string"] = ("props", [
        C(1, "plain text", "set_string wm.label hi", "get wm.label", "isset wm.label"),
        C(1, "text with a space and a backslash", "set_string wm.label a\\_b", "get wm.label", "set_string wm.label \\\\", "get wm.label"),
        C(1, "default text", "get wm.label"),
        C(2, "empty text accepted", "set_string wm.label ~", "get wm.label", "isset wm.label"),
        C(2, "exactly the limit accepted", "set_string wm.label abcde", "get wm.label"),
        C(2, "one over the limit refused", "set_string wm.label abcdef", "get wm.label", "depth"),
        C(2, "line feed counts as one character", "set_string wm.label a\\nb", "get wm.label", "set_string wm.label a\\nbcde", "get wm.label"),
        C(2, "declaration with default exactly at the limit", "decl_string ok.s 3 abc", "get ok.s"),
        C(2, "empty default and zero limit", "decl_string zero.s 0 ~", "set_string zero.s ~", "set_string zero.s x", "get zero.s"),
        C(3, "unknown name", "set_string unknown.name x", "depth"),
        C(3, "integer property refused", "set_string wm.count 5", "get wm.count"),
        C(3, "default longer than the limit", "decl_string bad.s 2 abc", "get bad.s"),
        C(4, "undo and redo", *U(["set_string wm.label xy"], "get wm.label", "isset wm.label")),
    ])
    # ---- set enum
    R["set_enum"] = ("props", [
        C(1, "each item", "set_enum wm.mode red", "get wm.mode", "set_enum wm.mode blue", "get wm.mode", "set_enum wm.mode green", "get wm.mode", "isset wm.mode"),
        C(1, "default item", "get wm.mode", "get wm.solo"),
        C(2, "single item enum", "set_enum wm.solo only", "get wm.solo", "isset wm.solo"),
        C(2, "last declared item", "decl_enum big.e 3 a,b,c,d", "get big.e", "set_enum big.e a", "get big.e"),
        C(2, "item names are case sensitive", "set_enum wm.mode Red", "get wm.mode", "depth"),
        C(3, "undeclared item", "set_enum wm.mode pink", "get wm.mode", "depth"),
        C(3, "item of another enum", "set_enum wm.mode only", "set_enum wm.solo red", "get wm.solo"),
        C(3, "unknown name", "set_enum unknown.name red", "depth"),
        C(3, "integer property refused", "set_enum wm.count 1", "get wm.count"),
        C(3, "repeated item declaration", "decl_enum bad.e 0 a,a", "get bad.e"),
        C(3, "default index past the items", "decl_enum bad.i 3 a,b,c", "get bad.i"),
        C(3, "no items", "decl_enum bad.n 0 ~", "get bad.n"),
        C(3, "item with a bad name", "decl_enum bad.m 0 a,b-c", "decl_enum bad.k 0 a,,b", "decl_enum bad.f 0 a-b,c", "decl_enum bad.e 0 ,a"),
        C(4, "undo and redo", *U(["set_enum wm.mode blue"], "get wm.mode", "isset wm.mode")),
    ])
    # ---- toggle
    R["toggle"] = ("props", [
        C(1, "flip twice", "toggle wm.flag", "get wm.flag", "toggle wm.flag", "get wm.flag"),
        C(1, "default on flips off", "toggle ui.on", "get ui.on", "isset ui.on"),
        C(1, "other property untouched", "toggle wm.flag", "get ui.on", "get wmx.val"),
        C(2, "three flips", "toggle ui.on", "toggle ui.on", "toggle ui.on", "get ui.on", "depth"),
        C(2, "toggle after a set", "set_bool wm.flag 1", "toggle wm.flag", "get wm.flag"),
        C(3, "unknown name", "toggle unknown.name", "depth"),
        C(3, "integer property refused", "toggle wm.count", "get wm.count", "depth"),
        C(3, "enum property refused", "toggle wm.mode", "get wm.mode"),
        C(4, "undo and redo", *U(["toggle wm.flag"], "get wm.flag", "isset wm.flag")),
    ])
    # ---- cycle integer
    R["cycle_int"] = ("props", [
        C(1, "forward", "cycle_int wm.count 1 0", "get wm.count", "cycle_int wm.count 1 1", "get wm.count"),
        C(1, "backward", "cycle_int wm.count 0 0", "get wm.count", "cycle_int wm.count 0 1", "get wm.count"),
        C(1, "negative range forward", "cycle_int wm.neg 1 0", "get wm.neg", "isset wm.neg"),
        C(2, "forward wrap from the top", "set_int wm.count 10", "cycle_int wm.count 1 1", "get wm.count"),
        C(2, "backward wrap from the bottom", "set_int wm.count 0", "cycle_int wm.count 0 1", "get wm.count"),
        C(2, "negative range wraps", "set_int wm.neg 3", "cycle_int wm.neg 1 1", "get wm.neg", "cycle_int wm.neg 0 1", "get wm.neg"),
        C(2, "last step before the top needs no wrap", "set_int wm.count 9", "cycle_int wm.count 1 0", "get wm.count"),
        C(2, "first step above the bottom needs no wrap", "set_int wm.count 1", "cycle_int wm.count 0 0", "get wm.count"),
        C(2, "ends of the long long range wrap", "decl_int ext.v -9223372036854775808 9223372036854775807 9223372036854775806", "cycle_int ext.v 1 0", "get ext.v", "cycle_int ext.v 1 1", "get ext.v", "cycle_int ext.v 0 1", "get ext.v", "cycle_int ext.v 0 0", "get ext.v"),
        C(2, "ends of the long long range without wrap", "decl_int ext.v -9223372036854775808 9223372036854775807 9223372036854775807", "cycle_int ext.v 1 0", "get ext.v", "set_int ext.v -9223372036854775808", "cycle_int ext.v 0 0", "get ext.v", "cycle_int ext.v 1 0", "get ext.v", "depth"),
        C(3, "forward at the top without wrap", "set_int wm.count 10", "cycle_int wm.count 1 0", "get wm.count", "depth"),
        C(3, "backward at the bottom without wrap", "set_int wm.count 0", "cycle_int wm.count 0 0", "get wm.count", "depth"),
        C(3, "unknown name", "cycle_int unknown.name 1 1", "depth"),
        C(3, "float property refused", "cycle_int wm.ratio 1 1", "get wm.ratio"),
        C(4, "undo and redo", *U(["cycle_int wm.count 1 0"], "get wm.count", "isset wm.count")),
    ])
    # ---- cycle enum
    R["cycle_enum"] = ("props", [
        C(1, "forward through the items", "set_enum wm.mode red", "cycle_enum wm.mode 1 0", "get wm.mode", "cycle_enum wm.mode 1 0", "get wm.mode"),
        C(1, "backward through the items", "cycle_enum wm.mode 0 0", "get wm.mode", "cycle_enum wm.mode 0 0", "get wm.mode"),
        C(1, "marks the property as set", "cycle_enum wm.mode 1 1", "isset wm.mode", "get wm.mode"),
        C(2, "forward wrap from the last item", "set_enum wm.mode blue", "cycle_enum wm.mode 1 1", "get wm.mode"),
        C(2, "backward wrap from the first item", "set_enum wm.mode red", "cycle_enum wm.mode 0 1", "get wm.mode"),
        C(2, "single item enum wraps onto itself", "cycle_enum wm.solo 1 1", "get wm.solo", "cycle_enum wm.solo 0 1", "get wm.solo", "depth"),
        C(2, "step to the last item needs no wrap", "cycle_enum wm.mode 1 0", "get wm.mode"),
        C(3, "forward at the last item without wrap", "set_enum wm.mode blue", "cycle_enum wm.mode 1 0", "get wm.mode", "depth"),
        C(3, "backward at the first item without wrap", "set_enum wm.mode red", "cycle_enum wm.mode 0 0", "get wm.mode", "depth"),
        C(3, "single item without wrap", "cycle_enum wm.solo 1 0", "cycle_enum wm.solo 0 0", "depth"),
        C(3, "unknown name", "cycle_enum unknown.name 1 1", "depth"),
        C(3, "integer property refused", "cycle_enum wm.count 1 1", "get wm.count"),
        C(4, "undo and redo", *U(["cycle_enum wm.mode 1 0"], "get wm.mode", "isset wm.mode")),
    ])
    # ---- scale integer
    R["scale_int"] = ("props", [
        C(1, "double", "scale_int wm.count 2", "get wm.count", "isset wm.count"),
        C(1, "halve an even value", "set_int wm.count 4", "scale_int wm.count 0.5", "get wm.count"),
        C(1, "factor one keeps the value", "scale_int wm.count 1", "get wm.count"),
        C(1, "factor zero gives the nearest allowed value", "scale_int wm.count 0", "get wm.count", "scale_int ui.level 0", "get ui.level"),
        C(2, "half rounds away from zero upward", "set_int wm.count 5", "scale_int wm.count 0.5", "get wm.count", "set_int wm.count 3", "scale_int wm.count 0.5", "get wm.count", "set_int wm.count 1", "scale_int wm.count 0.5", "get wm.count"),
        C(2, "half rounds away from zero downward", "set_int wm.neg -3", "scale_int wm.neg 0.5", "get wm.neg", "set_int wm.neg -1", "scale_int wm.neg 0.5", "get wm.neg"),
        C(2, "result above the range is clamped", "scale_int wm.count 3", "get wm.count", "scale_int ui.level 5", "get ui.level"),
        C(2, "result below the range is clamped", "scale_int wm.count -1", "get wm.count", "scale_int wm.neg -1", "get wm.neg", "set_int wm.neg 2", "scale_int wm.neg -2", "get wm.neg"),
        C(2, "exactly the top is kept", "scale_int wm.count 2", "get wm.count"),
        C(2, "negative factor in a symmetric range", "set_int wm.neg 2", "scale_int wm.neg -1", "get wm.neg"),
        C(2, "wide range keeps large exact values", "decl_int big.v -1152921504606846976 1152921504606846976 1152921504606846976", "scale_int big.v 1", "get big.v", "scale_int big.v 0.5", "get big.v", "scale_int big.v 4", "get big.v", "scale_int big.v -8", "get big.v"),
        C(2, "limits of the long long range clamp", "decl_int ext.v -9223372036854775808 9223372036854775807 5", "scale_int ext.v 1e30", "get ext.v", "scale_int ext.v 1", "get ext.v", "scale_int ext.v -1e30", "get ext.v", "scale_int ext.v 1", "get ext.v", "scale_int ext.v 0.5", "get ext.v"),
        C(2, "product just beyond the lower limit clamps", "decl_int ext.v -9223372036854775808 9223372036854775807 9223372036854775807", "scale_int ext.v -1.5", "get ext.v", "scale_int ext.v -1", "get ext.v"),
        C(2, "huge factor on a small value", "set_int wm.count 3", "scale_int wm.count 1e300", "get wm.count", "scale_int wm.count -1e300", "get wm.count"),
        C(3, "not a number factor", "scale_int wm.count nan", "get wm.count", "depth"),
        C(3, "infinite factor", "scale_int wm.count inf", "scale_int wm.count -inf", "get wm.count", "depth"),
        C(3, "unknown name", "scale_int unknown.name 2", "depth"),
        C(3, "float property refused", "scale_int wm.ratio 2", "get wm.ratio"),
        C(4, "undo and redo", *U(["scale_int wm.count 1.5"], "get wm.count", "isset wm.count")),
    ])
    # ---- scale float
    R["scale_float"] = ("props", [
        C(1, "double", "scale_float wm.ratio 2", "get wm.ratio", "isset wm.ratio"),
        C(1, "quarter", "scale_float wm.ratio 0.25", "get wm.ratio"),
        C(1, "unit range", "scale_float wm.small 3", "get wm.small", "scale_float wm.small 0.5", "get wm.small"),
        C(1, "factor zero", "scale_float wm.ratio 0", "get wm.ratio"),
        C(2, "clamped to the top", "scale_float wm.ratio 8", "get wm.ratio", "scale_float wm.small 8", "get wm.small"),
        C(2, "clamped to the bottom", "scale_float wm.ratio -8", "get wm.ratio"),
        C(2, "exactly the top is kept", "scale_float wm.ratio 4", "get wm.ratio"),
        C(2, "text keeps twelve significant digits", "set_float wm.ratio 1.23456789012345", "scale_float wm.ratio 1", "get wm.ratio", "scale_float wm.ratio 1.00000000001", "get wm.ratio"),
        C(2, "exactly the bottom is kept", "scale_float wm.ratio -1.5", "get wm.ratio"),
        C(2, "negative factor flips the sign", "set_float wm.ratio 1.5", "scale_float wm.ratio -1", "get wm.ratio"),
        C(2, "a factor above the top by a hair", "set_float wm.ratio 4", "scale_float wm.ratio 1.0000001", "get wm.ratio"),
        C(3, "not a number factor", "scale_float wm.ratio nan", "get wm.ratio", "depth"),
        C(3, "infinite factor", "scale_float wm.ratio inf", "scale_float wm.ratio -inf", "depth"),
        C(3, "unknown name", "scale_float unknown.name 2", "depth"),
        C(3, "integer property refused", "scale_float wm.count 2", "get wm.count"),
        C(4, "undo and redo", *U(["scale_float wm.ratio 2.5"], "get wm.ratio", "isset wm.ratio")),
    ])
    # ---- reset to default (assign default button)
    R["reset"] = ("props", [
        C(1, "boolean", "set_bool wm.flag 1", "reset wm.flag", "get wm.flag"),
        C(1, "integer", "set_int wm.count 9", "reset wm.count", "get wm.count"),
        C(1, "float", "set_float wm.ratio 3", "reset wm.ratio", "get wm.ratio"),
        C(1, "string", "set_string wm.label zz", "reset wm.label", "get wm.label"),
        C(1, "enum", "set_enum wm.mode blue", "reset wm.mode", "get wm.mode"),
        C(2, "the set flag stays", "set_int wm.count 9", "reset wm.count", "isset wm.count"),
        C(2, "untouched property still takes a step", "reset ui.level", "get ui.level", "isset ui.level", "depth"),
        C(2, "other properties keep their values", "set_int wm.count 9", "set_int ui.level 3", "reset wm.count", "get ui.level"),
        C(3, "unknown name", "reset unknown.name", "depth"),
        C(4, "undo and redo", *U(["set_int wm.count 9", "reset wm.count"], "get wm.count", "isset wm.count")),
    ])
    # ---- unset property
    R["unset"] = ("props", [
        C(1, "boolean", "set_bool wm.flag 1", "unset wm.flag", "get wm.flag", "isset wm.flag"),
        C(1, "integer", "set_int wm.count 9", "unset wm.count", "get wm.count", "isset wm.count"),
        C(1, "float", "set_float wm.ratio 3", "unset wm.ratio", "get wm.ratio", "isset wm.ratio"),
        C(1, "string", "set_string wm.label zz", "unset wm.label", "get wm.label", "isset wm.label"),
        C(1, "enum", "set_enum wm.mode blue", "unset wm.mode", "get wm.mode", "isset wm.mode"),
        C(2, "never set property takes a step", "unset ui.level", "isset ui.level", "get ui.level", "depth"),
        C(2, "other properties keep their set flag", "set_int wm.count 9", "set_int ui.level 3", "unset wm.count", "isset ui.level", "get ui.level"),
        C(3, "unknown name", "unset unknown.name", "depth"),
        C(4, "undo and redo", *U(["set_int wm.count 9", "unset wm.count"], "get wm.count", "isset wm.count")),
    ])
    # ---- operator defaults
    R["op_defaults"] = ("props", [
        C(1, "everything under one prefix", "set_bool wm.flag 1", "set_int wm.count 9", "set_float wm.ratio 3", "set_string wm.label zz", "set_enum wm.mode blue", "op_defaults wm",
          "get wm.flag", "get wm.count", "get wm.ratio", "get wm.label", "get wm.mode", "isset wm.count"),
        C(1, "other prefixes keep their values", "set_int ui.level 3", "set_bool wmx.val 1", "set_int wm.count 9", "op_defaults wm", "get ui.level", "get wmx.val", "get wm.count"),
        C(1, "second prefix", "set_int ui.level 3", "set_bool ui.on 0", "op_defaults ui", "get ui.level", "get ui.on", "isset ui.level"),
        C(2, "the number of properties reset is reported", "op_defaults wm", "op_defaults ui", "depth"),
        C(2, "the prefix must end at a dot", "set_bool wmx.val 1", "op_defaults wm", "get wmx.val", "op_defaults wmx", "get wmx.val"),
        C(2, "a longer dotted prefix", "decl_int a.b.c 0 5 1", "decl_int a.b.d 0 5 2", "decl_int a.x 0 5 3", "set_int a.b.c 4", "set_int a.x 4", "op_defaults a.b", "get a.b.c", "get a.x"),
        C(3, "empty prefix", "op_defaults ~", "depth"),
        C(3, "nothing under the prefix", "op_defaults zzz", "op_defaults wm.cou", "op_defaults wm.count", "depth"),
        C(3, "a prefix with trailing dot", "op_defaults wm.", "depth"),
        C(4, "undo and redo", *U(["set_int wm.count 9", "set_bool wm.flag 1", "op_defaults wm"], "get wm.count", "get wm.flag", "isset wm.flag")),
    ])
    return R


def key_rows():
    R = {}
    R["key_add"] = ("keys", [
        C(1, "plain item", "key_add global a.b A -", "list global"),
        C(1, "second map independent", "key_add view v.x F5 c", "list view", "list global"),
        C(1, "ids continue after the factory items", "key_add global a.b A -", "key_add view c.d B s", "key_add global e.f C a"),
        C(1, "modifiers are put in canonical order", "key_add global a.b A sc", "key_add global a.c A asc", "key_add global a.d A as", "key_add global a.e A ca", "list global"),
        C(2, "every kind of key", "key_add global k.a F1 -", "key_add global k.b F12 -", "key_add global k.c 0 -", "key_add global k.d 9 -", "key_add global k.e Z -", "key_add global k.f SPACE -", "key_add global k.j F9 -", "key_add global k.k F10 -", "key_add global k.l F11 -", "key_add global k.g TAB -", "key_add global k.h RET -", "key_add global k.i ESC -", "list view", "list global"),
        C(2, "operator name characters", "key_add global A_b.9 A -", "key_add global op0.x5 A -", "key_add global op9.zZ A -", "list global"),
        C(3, "function key past the last", "key_add global a.b F13 -", "key_add global a.b F0 -", "key_add global a.b F01 -", "key_add global a.b F99 -", "key_add global a.b F1A -", "key_add global a.b FA -", "key_add global a.b F123 -", "key_add global a.b F10x -", "key_add global a.b F: -", "key_add global a.b F/ -", "depth"),
        C(3, "bad key text", "key_add global a.b a -", "key_add global a.b AB -", "key_add global a.b ~ -", "key_add global a.b F -", "key_add global a.b @ -", "depth"),
        C(3, "bad modifiers", "key_add global a.b A cc", "key_add global a.b A x", "key_add global a.b A c-", "key_add global a.b A ~", "key_add global a.b A ccs", "depth"),
        C(3, "bad operator name", "key_add global a-b A -", "key_add global ~ A -", "key_add global a\\_b A -", "depth"),
        C(3, "unknown keymap", "key_add nomap a.b A -", "list nomap", "depth"),
        C(3, "factory definitions are checked too", "factory global bad-op A -", "factory global a.b ~ -", "factory global a.b A zz", "factory nomap a.b A -", "keymap global", "keymap bad-map", "keymap ~", "list global"),
        C(4, "undo and redo", *U(["key_add global a.b A c"], "list global")),
        C(4, "keymap and factory definitions empty both lists", "key_add global a.b A c", "depth", "keymap extra", "depth", "key_add global a.b B c", "undo", "depth", "keymap more", "depth",
          "key_add global a.b C c", "depth", "factory global x.y B -", "depth", "key_add global a.b D c", "undo", "depth", "factory global x.y C -", "depth", "list global"),
    ])
    R["key_remove"] = ("keys", [
        C(1, "remove a user item", "key_add global a.b A -", "key_remove global 7", "list global"),
        C(1, "remove a factory item", "key_remove global 2", "list global"),
        C(1, "other items keep their ids", "key_remove global 1", "key_add global a.b A -", "list global"),
        C(2, "removed item no longer listed in conflicts", "key_add global a.b O c", "conflicts global", "key_remove global 7", "conflicts global"),
        C(2, "ids of a second map", "key_remove view 6", "list view", "list global"),
        C(3, "unknown id", "key_remove global 99", "key_remove global 0", "key_remove global -1", "depth"),
        C(3, "id of another keymap", "key_remove global 6", "list view", "depth"),
        C(3, "removing twice", "key_remove global 1", "key_remove global 1", "depth"),
        C(3, "unknown keymap", "key_remove nomap 1", "depth"),
        C(4, "undo and redo", *U(["key_remove global 1"], "list global")),
        C(4, "undo a user item removal", *U(["key_add global a.b A -", "key_remove global 7"], "list global")),
    ])
    R["key_restore"] = ("keys", [
        C(1, "edited factory item", "key_edit global 1 Q a", "list global", "key_restore global 1", "list global"),
        C(1, "removed factory item", "key_remove global 3", "list global", "key_restore global 3", "list global"),
        C(1, "removed and edited item", "key_edit global 2 F2 s", "key_remove global 2", "key_restore global 2", "list global"),
        C(2, "unmodified item takes a step", "key_restore global 1", "list global", "depth"),
        C(2, "other items keep their edits", "key_edit global 1 Q a", "key_edit global 2 R a", "key_restore global 1", "list global"),
        C(2, "second keymap", "key_edit view 5 B c", "key_restore view 5", "list view"),
        C(3, "user item", "key_add global a.b A -", "key_restore global 7", "list global", "depth"),
        C(3, "unknown id", "key_restore global 99", "depth"),
        C(3, "item of another keymap", "key_restore global 5", "depth"),
        C(3, "unknown keymap", "key_restore nomap 1", "depth"),
        C(3, "edit validation", "key_edit global 1 ~ c", "key_edit global 1 Q cc", "key_edit global 99 Q c", "key_edit nomap 1 Q c", "key_remove global 4", "key_edit global 4 Q c", "list global"),
        C(4, "undo and redo", *U(["key_edit global 1 Q a", "key_restore global 1"], "list global")),
    ])
    R["map_restore"] = ("keys", [
        C(1, "user items disappear", "key_add global a.b A -", "key_add global c.d B s", "map_restore global", "list global"),
        C(1, "edited and removed factory items return", "key_edit global 1 Q a", "key_remove global 2", "key_remove global 3", "map_restore global", "list global"),
        C(1, "other keymap untouched", "key_edit view 5 B c", "key_add view v.x C -", "key_remove global 1", "map_restore global", "list view", "list global"),
        C(2, "pristine keymap takes a step", "map_restore global", "list global", "depth"),
        C(2, "ids are not reused", "key_add global a.b A -", "map_restore global", "key_add global a.b A -", "list global"),
        C(3, "unknown keymap", "map_restore nomap", "depth"),
        C(4, "undo and redo", *U(["key_add global a.b A -", "key_remove global 1", "map_restore global"], "list global")),
    ])
    R["conflicts"] = ("keys", [
        C(1, "no conflict in the factory maps", "conflicts global", "conflicts view"),
        C(1, "two items on one key", "key_add global x.y S c", "conflicts global"),
        C(1, "three items on one key", "key_add global x.y S c", "key_add global x.z S c", "conflicts global"),
        C(1, "two separate clashes", "key_add global x.y S c", "key_add global x.z O c", "conflicts global"),
        C(2, "modifiers separate items", "key_add global x.y Z c", "key_add global x.z Z cs", "conflicts global"),
        C(2, "modifier order does not matter", "key_add global x.y A cs", "key_add global x.z A sc", "conflicts global"),
        C(2, "same key different modifiers", "key_add view x.y A s", "conflicts view"),
        C(2, "removed items are ignored", "key_add global x.y S c", "key_remove global 1", "conflicts global", "key_restore global 1", "conflicts global"),
        C(2, "a removed first item does not hide later clashes", "key_add global x.y O c", "key_remove global 1", "conflicts global", "key_remove global 2", "conflicts global"),
        C(2, "an edit creates and resolves a clash", "key_edit global 2 S c", "conflicts global", "key_edit global 2 P c", "conflicts global"),
        C(2, "keymaps are checked separately", "key_add view x.y S c", "conflicts view", "conflicts global"),
        C(3, "unknown keymap", "conflicts nomap"),
    ])
    R["export"] = ("keys", [
        C(1, "factory keymaps", "export"),
        C(1, "added and edited items", "key_add global a.b A sc", "key_edit global 1 Q a", "key_add view v.x F5 -", "export"),
        C(2, "removed items are left out", "key_remove global 1", "key_remove view 6", "export"),
        C(2, "no keymaps at all", "@bare", "export", "depth"),
        C(4, "undo and redo", *U(["key_add global a.b A -"], "export")),
    ])
    R["import"] = ("keys", [
        C(1, "replaces the live items of a keymap", "import map\\_global\\nitem\\_a.b\\_A\\_c\\nitem\\_a.c\\_B\\_-\\n", "list global", "list view", "export"),
        C(1, "item order is kept and ids are new", "key_add global z.z Z -", "import map\\_global\\nitem\\_b.b\\_B\\_s\\nitem\\_a.a\\_A\\_s\\n", "list global"),
        C(1, "modifiers are canonicalised", "import map\\_view\\nitem\\_a.b\\_A\\_sc\\n", "list view"),
        C(1, "an empty text changes nothing visible", "import ~", "list global", "depth"),
        C(1, "a keymap header without items empties it", "import map\\_view\\n", "list view", "list global"),
        C(2, "a keymap named twice is cleared once", "import map\\_global\\nitem\\_a.b\\_A\\_c\\nmap\\_global\\nitem\\_c.d\\_B\\_s\\n", "list global"),
        C(2, "factory items removed by an import come back by restore", "import map\\_global\\nitem\\_a.b\\_A\\_c\\n", "map_restore global", "list global"),
        C(2, "round trip: export, import of that text, export", "key_add global a.b A sc", "key_edit global 1 Q a", "key_remove view 6", "export", "@roundtrip", "export", "list global"),
        C(3, "unknown keymap", "import map\\_nomap\\n", "list global", "depth"),
        C(3, "item before any map", "import item\\_a.b\\_A\\_c\\n", "depth"),
        C(3, "missing final line end", "import map\\_global\\nitem\\_a.b\\_A\\_c", "import x", "import map\\_global", "depth"),
        C(3, "empty line inside", "import map\\_global\\n\\nitem\\_a.b\\_A\\_c\\n", "depth"),
        C(3, "line of the wrong shape", "import map\\_global\\nitem\\_a.b\\_A\\n", "import map\\_global\\_x\\n", "import foo\\_bar\\n", "import map\\n", "depth"),
        C(3, "bad key, modifiers and operator", "import map\\_global\\nitem\\_a.b\\_a\\_c\\n", "import map\\_global\\nitem\\_a.b\\_A\\_zz\\n", "import map\\_global\\nitem\\_a-b\\_A\\_c\\n", "depth"),
        C(3, "a refused import leaves earlier lines unapplied", "import map\\_global\\nitem\\_a.b\\_A\\_c\\nmap\\_nomap\\n", "list global", "export"),
        C(4, "undo and redo", *U(["import map\\_global\\nitem\\_a.b\\_A\\_c\\n"], "list global")),
    ])
    return R


def ws_rows():
    R = {}
    R["ws_dup"] = ("work", [
        C(1, "copy goes right after the original", "ws_dup Layout", "ws_list"),
        C(1, "copy of a middle tab", "ws_dup Sculpting", "ws_dup Sculpting", "ws_list"),
        C(1, "copy of a copy uses the base name", "ws_dup Layout", "ws_dup Layout.001", "ws_list"),
        C(1, "the pin flag is copied", "pin_toggle UV", "ws_dup UV", "ws_list"),
        C(2, "lowest unused suffix is taken", "ws_dup Layout", "ws_dup Layout", "ws_delete Layout.001", "ws_dup Layout", "ws_list"),
        C(2, "active tab stays the same tab when the copy lands before it", "screen_set Shading", "ws_dup Layout", "ws_list", "ws_dup Shading", "ws_list"),
        C(2, "active tab stays when the copy lands after it", "ws_dup Modeling", "ws_list"),
        C(2, "a two digit suffix is not a copy suffix", "workspace A.12", "ws_dup A.12", "ws_list"),
        C(2, "a four digit suffix is not a copy suffix", "workspace A.1234", "ws_dup A.1234", "ws_list"),
        C(2, "a suffix of three digits needs the dot", "workspace A001", "ws_dup A001", "ws_list"),
        C(2, "a name that is only a suffix", "workspace .001", "ws_dup .001", "ws_list"),
        C(2, "a name of 63 characters is accepted", "workspace " + "w" * 63, "ws_list"),
        C(2, "digits of the copy suffix", "workspace B.000", "workspace C.999", "workspace D.00/", "workspace E.00:", "ws_dup B.000", "ws_dup C.999", "ws_dup D.00/", "ws_dup E.00:", "ws_list"),
        C(2, "names of the longest length", "workspace " + "n" * 59, "ws_dup " + "n" * 59, "ws_list"),
        C(3, "copy name would be too long", "workspace " + "m" * 60, "ws_dup " + "m" * 60, "ws_list"),
        C(3, "unknown tab", "ws_dup Nothing", "depth"),
        C(3, "setup refusals", "workspace Layout", "workspace ~", "workspace " + "q" * 64, "ws_list"),
        C(4, "undo and redo", *U(["ws_dup Layout"], "ws_list")),
        C(4, "a workspace definition empties both lists", "ws_dup Layout", "depth", "workspace Extra", "depth", "ws_dup Layout", "undo", "depth", "workspace More", "depth", "ws_list"),
    ])
    R["ws_delete"] = ("work", [
        C(1, "an inactive tab", "ws_delete UV", "ws_list"),
        C(1, "the active tab in the middle", "screen_set Sculpting", "ws_delete Sculpting", "ws_list"),
        C(1, "the active first tab", "ws_delete Layout", "ws_list"),
        C(2, "the active last tab", "screen_set Shading", "ws_delete Shading", "ws_list"),
        C(2, "a tab before the active one", "screen_set UV", "ws_delete Modeling", "ws_list"),
        C(2, "a tab after the active one", "screen_set Modeling", "ws_delete Shading", "ws_list"),
        C(2, "the tab right after the active one", "ws_delete Modeling", "ws_list"),
        C(2, "down to the last tab", "ws_delete Layout", "ws_delete Modeling", "ws_delete Sculpting", "ws_delete UV", "ws_list", "ws_delete Shading", "ws_list"),
        C(2, "pin flags travel with their tabs", "pin_toggle UV", "pin_toggle Shading", "ws_delete Modeling", "ws_list"),
        C(3, "unknown tab", "ws_delete Nothing", "depth"),
        C(4, "undo and redo", *U(["screen_set UV", "ws_delete UV"], "ws_list")),
    ])
    R["ws_front"] = ("work", [
        C(1, "last tab to the front", "ws_front Shading", "ws_list"),
        C(1, "middle tab to the front", "ws_front Sculpting", "ws_list"),
        C(2, "first tab stays first and takes a step", "ws_front Layout", "ws_list", "depth"),
        C(2, "second tab to the front", "ws_front Modeling", "ws_list"),
        C(2, "the active tab stays active", "screen_set Sculpting", "ws_front Shading", "ws_list", "ws_front Sculpting", "ws_list"),
        C(2, "a pinned tab keeps its pin", "pin_toggle Shading", "ws_front Shading", "ws_list"),
        C(3, "unknown tab", "ws_front Nothing", "depth"),
        C(4, "undo and redo", *U(["ws_front Shading"], "ws_list")),
    ])
    R["ws_back"] = ("work", [
        C(1, "first tab to the back", "ws_back Layout", "ws_list"),
        C(1, "middle tab to the back", "ws_back Sculpting", "ws_list"),
        C(2, "last tab stays last and takes a step", "ws_back Shading", "ws_list", "depth"),
        C(2, "second to last tab to the back", "ws_back UV", "ws_list"),
        C(2, "the active tab stays active", "screen_set Sculpting", "ws_back Layout", "ws_list", "ws_back Sculpting", "ws_list"),
        C(2, "a pinned tab keeps its pin", "pin_toggle Layout", "ws_back Layout", "ws_list"),
        C(3, "unknown tab", "ws_back Nothing", "depth"),
        C(4, "undo and redo", *U(["ws_back Layout"], "ws_list")),
    ])
    R["ws_cycle"] = ("work", [
        C(1, "forward", "ws_cycle 1", "ws_list", "ws_cycle 1", "ws_list"),
        C(1, "backward", "screen_set UV", "ws_cycle 0", "ws_list"),
        C(2, "forward wraps from the last tab", "screen_set Shading", "ws_cycle 1", "ws_list"),
        C(2, "backward wraps from the first tab", "ws_cycle 0", "ws_list"),
        C(2, "one tab only", "ws_delete Modeling", "ws_delete Sculpting", "ws_delete UV", "ws_delete Shading", "ws_cycle 1", "ws_cycle 0", "ws_list", "depth"),
        C(2, "full round forward", "ws_cycle 1", "ws_cycle 1", "ws_cycle 1", "ws_cycle 1", "ws_cycle 1", "ws_list"),
        C(3, "no tabs at all", "@bare", "ws_cycle 1", "ws_cycle 0", "ws_list", "depth"),
        C(4, "undo and redo", *U(["ws_cycle 1"], "ws_list")),
    ])
    R["screen_set"] = ("work", [
        C(1, "an inactive tab", "screen_set Sculpting", "ws_list"),
        C(1, "back to the first tab", "screen_set Shading", "screen_set Layout", "ws_list"),
        C(2, "the active tab takes a step", "screen_set Layout", "ws_list", "depth"),
        C(2, "pin flags untouched", "pin_toggle UV", "screen_set UV", "ws_list"),
        C(3, "unknown tab", "screen_set Nothing", "ws_list", "depth"),
        C(3, "names are case sensitive", "screen_set layout", "depth"),
        C(4, "undo and redo", *U(["screen_set Sculpting"], "ws_list")),
    ])
    R["pin_toggle"] = ("work", [
        C(1, "pin and unpin", "pin_toggle UV", "ws_list", "pin_toggle UV", "ws_list"),
        C(1, "only the named tab changes", "pin_toggle Layout", "pin_toggle Shading", "ws_list"),
        C(2, "the active tab can be pinned", "pin_toggle Layout", "ws_list"),
        C(3, "unknown tab", "pin_toggle Nothing", "depth"),
        C(4, "undo and redo", *U(["pin_toggle UV"], "ws_list")),
    ])
    R["status_set"] = ("work", [
        C(1, "plain text", "status_set Ready", "status_get"),
        C(1, "replacing and clearing", "status_set one", "status_set two", "status_get", "status_set ~", "status_get"),
        C(1, "text with a space and a line feed", "status_set a\\_b\\nc", "status_get"),
        C(2, "exactly 120 characters", "status_set " + "x" * 120, "status_get"),
        C(3, "121 characters", "status_set " + "x" * 121, "status_get", "depth"),
        C(3, "121 characters after a good text", "status_set ok", "status_set " + "y" * 121, "status_get", "depth"),
        C(4, "undo and redo", *U(["status_set Ready"], "status_get")),
    ])
    return R


def edit_rows():
    R = {}
    R["toggle_pin"] = ("edit", [
        C(1, "pin and unpin", "toggle_pin", "editor", "toggle_pin", "editor"),
        C(1, "the context is kept", "ctx_change world", "toggle_pin", "editor"),
        C(2, "pinning keeps the filter", "filter_start abc", "toggle_pin", "editor"),
        C(3, "no contexts defined", "@bare", "toggle_pin", "editor", "depth"),
        C(4, "undo and redo", *U(["toggle_pin"], "editor")),
    ])
    R["ctx_cycle"] = ("edit", [
        C(1, "forward", "ctx_cycle 1", "editor", "ctx_cycle 1", "editor"),
        C(1, "backward", "ctx_change scene", "ctx_cycle 0", "editor"),
        C(2, "forward wraps from the last context", "ctx_change world", "ctx_cycle 1", "editor"),
        C(2, "backward wraps from the first context", "ctx_cycle 0", "editor"),
        C(2, "one context only", "contexts only", "ctx_cycle 1", "ctx_cycle 0", "editor", "depth"),
        C(2, "unpinning allows it again", "toggle_pin", "toggle_pin", "ctx_cycle 1", "editor"),
        C(3, "pinned", "toggle_pin", "ctx_cycle 1", "ctx_cycle 0", "editor", "depth"),
        C(3, "no contexts defined", "@bare", "ctx_cycle 1", "ctx_cycle 0", "editor", "depth"),
        C(4, "undo and redo", *U(["ctx_cycle 1"], "editor")),
    ])
    R["ctx_change"] = ("edit", [
        C(1, "an inactive context", "ctx_change scene", "editor"),
        C(1, "back to the first", "ctx_change world", "ctx_change tool", "editor"),
        C(2, "the current context takes a step", "ctx_change tool", "editor", "depth"),
        C(2, "unpinned again", "toggle_pin", "toggle_pin", "ctx_change output", "editor"),
        C(3, "unknown context", "ctx_change nothing", "editor", "depth"),
        C(3, "pinned", "toggle_pin", "ctx_change world", "editor", "depth"),
        C(3, "unknown context is reported before the pin", "toggle_pin", "ctx_change nothing", "depth"),
        C(3, "definition refusals", "contexts a,a", "contexts a,b-c", "contexts a,,b", "contexts b-c,a", "contexts ~", "editor"),
        C(2, "a new definition resets the pin and the filter", "toggle_pin", "filter_start abc", "ctx_change world", "editor", "contexts a,b", "editor"),
        C(4, "undo and redo", *U(["ctx_change world"], "editor")),
        C(4, "a context definition empties both lists", "ctx_change world", "depth", "contexts a,b", "depth", "toggle_pin", "undo", "depth", "contexts c,d", "depth", "editor"),
    ])
    R["filter_start"] = ("edit", [
        C(1, "plain filter", "filter_start abc", "editor"),
        C(1, "replacing the filter", "filter_start abc", "filter_start xyz", "editor"),
        C(1, "filter with a space", "filter_start a\\_b", "editor"),
        C(2, "exactly 64 characters", "filter_start " + "f" * 64, "editor"),
        C(3, "65 characters", "filter_start " + "f" * 65, "editor", "depth"),
        C(3, "empty filter", "filter_start ~", "editor", "depth"),
        C(3, "no contexts defined still takes a filter", "@bare", "filter_start abc", "editor", "filter_clear", "editor"),
        C(4, "undo and redo", *U(["filter_start abc"], "editor")),
    ])
    R["filter_clear"] = ("edit", [
        C(1, "clears the filter", "filter_start abc", "filter_clear", "editor"),
        C(1, "the context is kept", "ctx_change scene", "filter_start abc", "filter_clear", "editor"),
        C(2, "clearing twice", "filter_start abc", "filter_clear", "filter_clear", "depth"),
        C(3, "no filter", "filter_clear", "editor", "depth"),
        C(4, "undo and redo", *U(["filter_start abc", "filter_clear"], "editor")),
    ])
    return R


PRELUDE = {"props": PROPS, "keys": KEYS, "work": WORK, "edit": EDIT}


def _expand(lines):
    """@roundtrip becomes an import of the text that the oracle exports at that point of the script."""
    import oracle_uisettings as o
    out = []
    for ln in lines:
        if ln == "@roundtrip":
            w = o.World()
            for prev in out:
                w.run(prev)
            ln = "import " + w.export_text().replace("\\", "\\\\").replace("\n", "\\n").replace(" ", "\\_")
        out.append(ln)
    return out


def all_cases():
    out = {}
    for fn in (prop_rows, key_rows, ws_rows, edit_rows):
        for k, (pre, cases) in fn().items():
            out[k] = [(g, lab, _expand(lines[1:] if lines[:1] == ["@bare"] else PRELUDE[pre] + lines)) for (g, lab, lines) in cases]
    return out
