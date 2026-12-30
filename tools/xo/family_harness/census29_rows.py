#!/usr/bin/env python3
"""The rows of the CENSUS29 batch: narrowed statements, acceptance corpus, clauses, remainder rows.  Built from census29_spec.py; shared by apply_register_census29.py and
make_manifest_census29.py.  Python 3.9, standard library only."""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census29_spec import SPEC, QUANTITY  # noqa: E402

DATA = "fam_census29_tests.cpp with data/fam_census29_data.h (gen_census29.py)"
P = "D8-BLENDER-CENSUS-"
S = "D8-BLENDER-SPLITB-"
FIRST_REMAINDER = 8301
REL = "text, order and counts are exact; unit conversions relative 1e-12 (a 0.1 percent error in a factor is caught)"

COMMON = [
    "the property is declared with its own default value, setting the default is accepted and records no undo step, and an undeclared name is unknown",
    "every accepted text is stored in its normalised form and is one undo step exactly when it changes the value",
    "every refused text is refused with a message that names the property and the reason, and the value and the undo history stay as they were",
    "each change is one undo step: undo restores the earlier value, redo applies it again, a set to the held value records nothing, and a new change ends the redo chain",
    "the whole registry saves as one name=value line per property and reloads to the same values; a bad line, an unknown name, a repeated name or a line without = refuses the whole load and names the line; a property the text leaves out gets its default",
]


def describe(s):
    n, name, title, path, kind, lo, hi, ch, d = s
    if kind == "b":
        return "a yes/no property that accepts exactly the text true or false (default %s)" % d
    if kind == "i":
        return "a whole-number property that accepts plain integer text from %s to %s inclusive (default %s)" % (lo, hi, d)
    if kind == "f":
        return "a decimal-number property that accepts plain decimal text (no exponent) from %s to %s inclusive (default %s)" % (lo, hi, d)
    if kind == "e":
        return "a choice property that accepts exactly one of %s, spelled that way (default %s)" % (", ".join(ch), d)
    if kind == "t":
        return "a text property of at most %s bytes without control characters (default %s)" % (hi, '"%s"' % d if d else "empty")
    return "a three-number property written as three plain decimals separated by single spaces, each from %s to %s inclusive (default %s)" % (lo, hi, d)


def make(s):
    n, name, title, path, kind, lo, hi, ch, d = s
    rid = P + n
    idx = [x[0] for x in SPEC].index(n)
    rem = S + str(FIRST_REMAINDER + idx)
    stmt = ("The kernel holds the setting \"%s\" (%s) as the declared property %s: %s. It refuses any other text with a message that names the property and the reason and leaves the value unchanged, "
            "saves it as one name=value line that reloads to the same value, and records each change of the value as one undo step." % (title, path, name, describe(s)))
    clauses = list(COMMON)
    extra = ""
    if n in QUANTITY:
        stmt += (" Converting a number between any two of its units follows the closed-form factor of the unit definitions (the %s units %s) and an unknown unit is refused." % (QUANTITY[n], ", ".join(ch)))
        clauses.append("converting a value between any two units of the quantity follows the closed form (factor to the base unit, and the shift for temperature) and the property's choices are exactly the units; unknown units and quantities are refused")
        extra = ", the unit conversions of the other quantities"
    if n == "0927":
        stmt += " The length in metres of a stored value is the value times this scale times the factor of the length unit."
        clauses.append("the length in metres of a value in a length unit is value x scale x the unit's factor, and an unknown unit is refused")
    corpus = DATA + ": the %s property %s with probes at both ends of the declaration and one step beyond, malformed text, near-miss spellings, a history of every accepted probe, and load documents with a bad, unknown, repeated, unterminated and missing line" % (kind_word(kind), name)
    remainder = ("What D8-BLENDER-CENSUS-%s leaves unpinned: what the setting does to rendering or to the scene (the effect of each value on an image or a model), the way a user reaches it in the properties editor, "
                 "and equality of its ranges, defaults, spellings and behaviour with the reference application's setting of that name; the declaration above (name, range, choices, default) is defined by Dino 8%s." % (n, extra))
    return {"id": rid, "remainder": rem, "test": "extra::Census29Row" + n, "tests": ["extra::Census29Row" + n], "statement": stmt, "corpus": corpus,
            "tolerance": {"class": "TOLERANCE" if (n in QUANTITY or n == "0927") else "EXACT", "threshold": REL if (n in QUANTITY or n == "0927") else "exact text, count and order comparison"},
            "clauses": clauses, "remainder_text": remainder,
            "note": "narrowed to the declared property %s of the typed property registry (blender_props29.h: set, refusals, undo, save and reload); the rest is in %s." % (name, rem)}


def kind_word(k):
    return {"b": "yes/no", "i": "whole-number", "f": "decimal", "e": "choice", "t": "text", "v": "three-number"}[k]


ROWS = [make(s) for s in SPEC]
