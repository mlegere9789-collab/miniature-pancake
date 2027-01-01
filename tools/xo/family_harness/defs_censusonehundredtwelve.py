#!/usr/bin/env python3
"""Row definitions of census112: narrowed statements, clause texts, corpus and remainder rows (python 3.9, standard library only).
Used by apply_register_censusonehundredtwelve.py and make_manifest_censusonehundredtwelve.py. Words are our own."""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
INFO = json.load(open(os.path.join(HERE, "censusonehundredtwelve_rows.json")))
P = "D8-AUTOCAD-CENSUS-"
NOT_CLAIMED = "What the effect does to the layout and drawing of the rest of the program, and equality with the reference application, are not claimed here."

MTEXT_COMMON = {
    "c3": "the effect ends at the closing brace of the curly-brace group it was set in and a group still open at the end of the text is closed there; a closing brace with no opening one makes the whole text refused",
    "c4": "the effect sits alongside the effects of the other codes in the same text (each keeps its own value), and a backslash that is itself escaped does not start the code",
    "c5": "writing the runs back out gives the declared spelling of the code and reading that text gives the same runs",
}


def toggle(word, on, off):
    return {
        "name": "%s code" % word,
        "statement": "Dino 8 reads the multiline text code %s (%s on) and its partner %s (%s off): text after %s carries the %s until %s or the end of the brace group, text before it does not, a repeat changes nothing, neighbouring text of equal format stays one run, the code takes no value (a semicolon after it is text), an unknown code letter or a lone backslash at the end refuses the whole text; the effect is confined to its brace group, combines with the other codes and is written back as %s. %s" % (on, word, off, word, on, word, off, on, NOT_CLAIMED),
        "clauses": {
            "c1": "text after the on code carries the %s and text before it does not; a repeat of the code, the off code when already off, and an on code followed at once by the off code leave neighbouring text in one run; an on code at the very end adds no run" % word,
            "c2": "the code takes no value (a semicolon after it is plain text), an escaped backslash before the letter is text, an unknown code letter refuses the whole text and so does a lone backslash at the end",
            **{k: MTEXT_COMMON[k] for k in ("c3", "c4", "c5")}},
        "rest": "how the %s is drawn, its thickness and distance, and how it interacts with text mirroring and with fonts that lack the line" % word,
    }


def valued(letter, what, extra):
    return {
        "name": "%s code" % what,
        "statement": "Dino 8 reads the multiline text code \\%s<value>; (%s): the value is a plain decimal number larger than zero%s; zero, a negative number, an empty or non-numeric value, a value with a second point, a blank anywhere in it, a plus sign, an exponent, a hexadecimal form, inf or nan, and a missing closing semicolon refuse the whole text; the setting holds from the code to the end of its brace group, combines with the other codes and is written back as the same code. %s" % (letter, what, extra, NOT_CLAIMED),
        "clauses": {
            "c1": "text after the code carries the %s value and text before it does not; a second code replaces the first; an equal value keeps the text in one run; a code at the very end adds no run" % what,
            "c2": "values above zero (whole, decimal, leading or trailing point) are accepted, and zero, negatives, empty, non-numeric, repeated signs or points, a blank (leading, trailing or inside), a plus sign, an exponent form, a hexadecimal form, inf, nan and a missing semicolon refuse the whole text%s" % (" (the sibling oblique angle code Q, which accepts any real value, is checked in the same way)" if letter == "W" else ""),
            **{k: MTEXT_COMMON[k] for k in ("c3", "c4", "c5")}},
        "rest": "how the %s changes the drawn glyphs and the measured extent of the text" % what,
    }


DEFS = {
    "1025": {
        "name": "paragraph break code",
        "statement": "Dino 8 reads the multiline text code \\P (paragraph break): each unescaped \\P becomes one newline in the text of the current run without splitting the run or changing its format (also at the start, at the end and several in a row); an escaped backslash before the letter stays two characters of text, a lower-case p or a lone backslash at the end refuses the whole text, a semicolon after the code is text; the code works inside brace groups and beside the other codes, and a newline is written back as \\P. " + NOT_CLAIMED,
        "clauses": {
            "c1": "each unescaped \\P gives one newline in the text of the current run (start, end and several in a row included) and the run is neither split nor re-formatted",
            "c2": "an escaped backslash before the letter stays as text, a lower-case p and a lone final backslash refuse the whole text, a semicolon after the code is text; the escapes for braces and the non-breaking space and the stacked fractions that share the parser read as specified",
            "c3": MTEXT_COMMON["c3"], "c4": MTEXT_COMMON["c4"], "c5": MTEXT_COMMON["c5"]},
        "rest": "how a paragraph break moves the following text in the layout, paragraph spacing and justification",
    },
    "1026": toggle("underline", "\\L", "\\l"),
    "1027": toggle("overline", "\\O", "\\o"),
    "1028": toggle("strike-through", "\\K", "\\k"),
    "1029": {
        "name": "font change code",
        "statement": "Dino 8 reads the multiline text font codes \\F<name>; (a font file by name) and \\f<name>|b<0 or 1>|i<0 or 1>|c<n>|p<n>; (an installed font with bold, italic, character set and pitch options, none to four of them in any order): an empty name, a missing semicolon, options on the file form, an option letter other than b i c p, bold or italic other than 0 or 1 and an option without a number refuse the whole text; the font holds to the end of its brace group, combines with the other codes and is written back in the same spelling. " + NOT_CLAIMED,
        "clauses": {
            "c1": "text after the code carries the named font (and the bold, italic, character set and pitch options when given, the others staying 0) and text before it does not; a second font code replaces the first",
            "c2": "an empty name, a missing semicolon, any option on the file form, an unknown option letter, a bold or italic value other than 0 or 1, an option without a number or with a non-digit refuse the whole text",
            **{k: MTEXT_COMMON[k] for k in ("c3", "c4", "c5")}},
        "rest": "how fonts are found and substituted on a machine, the glyphs drawn, and the file formats of font files",
    },
    "1030": valued("H", "text height", ", optionally followed by x to mean that many times the current height (the flag is kept with the value)"),
    "1031": valued("W", "width factor", ""),
    "1033": valued("T", "tracking factor", ""),
    "1034": {
        "name": "vertical alignment code",
        "statement": "Dino 8 reads the multiline text code \\A<0, 1 or 2>; (vertical alignment of the text against the line: bottom, centre, top): only the whole numbers 0, 1 and 2 are accepted; 3, negative numbers, fractions, empty, non-numeric values, a blank anywhere in the value, a plus sign, an exponent form, a hexadecimal form, inf, nan and a missing semicolon refuse the whole text; the alignment holds from the code to the end of its brace group, combines with the other codes and is written back as the same code. " + NOT_CLAIMED,
        "clauses": {
            "c1": "text after the code carries the alignment and text before it does not; a second code replaces the first; the value 0 is the plain alignment; a code at the very end adds no run",
            "c2": "the values 0, 1 and 2 are accepted and every other text (3, 10, 12, negatives, fractions, empty, letters, a leading, trailing or inner blank, a plus sign, an exponent form, a hexadecimal form, inf, nan, a missing semicolon) refuses the whole text",
            **{k: MTEXT_COMMON[k] for k in ("c3", "c4", "c5")}},
        "rest": "how the three alignments place the text against the line height in drawing",
    },
    "1035": {
        "name": "colour code",
        "statement": "Dino 8 reads the multiline text colour codes \\C<index>; (colour index, whole numbers 0 to 256) and \\c<rgb>; (true colour, whole numbers 0 to 16777215): values above the range, negatives, fractions, empty, non-numeric values, a blank anywhere in the value, a plus sign, an exponent form, a hexadecimal form, inf, nan and a missing semicolon refuse the whole text; the colour holds from the code to the end of its brace group, combines with the other codes and is written back as the same code. " + NOT_CLAIMED,
        "clauses": {
            "c1": "text after the code carries the colour (index or true colour) and text before it does not; a second colour code replaces the first, also when it is of the other kind",
            "c2": "index values 0 to 256 and true colour values 0 to 16777215 are accepted (both ends included) and the values one above, negatives, fractions, empty, letters, a digit followed by a letter, a leading, trailing or inner blank, a plus sign, an exponent form, a hexadecimal form, inf, nan and a missing semicolon refuse the whole text",
            **{k: MTEXT_COMMON[k] for k in ("c3", "c4", "c5")}},
        "rest": "what colour an index stands for in the reference application's palette and how true colours are shown on screen",
    },
    "1036": {
        "name": "unicode escape code",
        "statement": "Dino 8 turns the single-line text escape \\U+XXXX (exactly four hexadecimal digits, either letter case) into the character of that code point as UTF-8 bytes, shortest form (one byte up to 7F, two up to 7FF, three up to FFFF, four above, checked on the encoder itself for code points up to 10FFFF); anything else (fewer than four digits, a non-hex character in the four, lower-case u, a missing plus, a doubled backslash) stays as written, and the digits after the four are ordinary text. Lone surrogate code points and the code point 0 are not claimed. " + NOT_CLAIMED,
        "clauses": {
            "c1": "each escape with four hexadecimal digits (either letter case) becomes the character, several in a row and inside other text",
            "c2": "texts that are not a full escape (fewer than four digits, a non-hex digit, wrong letter case of U, no plus sign, a doubled backslash) stay byte for byte as written",
            "c3": "the UTF-8 encoder gives the shortest encoding at the edges 7F/80, 7FF/800, FFFF/10000 and 10FFFF, for code points that are not surrogates"},
        "rest": "surrogate and zero code points, escapes with more than four digits, and the set of symbols the reference application's text editor offers",
    },
    "1037": {"name": "degree symbol code"}, "1038": {"name": "plus-minus symbol code"}, "1039": {"name": "diameter symbol code"},
    "1040": {"name": "overscore toggle code"}, "1041": {"name": "underscore toggle code"},
}


def pct_symbol(letter, sym_name, cp):
    return {
        "name": "%s symbol code" % sym_name,
        "statement": "Dino 8 turns the single-line text code %%%%%s (the letter in either case) into the %s sign U+%04X as UTF-8 bytes, anywhere in the text (start, end, beside digits, several in a row); a double percent sign with another letter, a single percent sign, a percent pair at the very end of the text, a space between the percent pair and the letter and a doubled pair read left to right stay as written, and it combines with the other percent codes and with the unicode escape. %s" % (letter, sym_name, cp, NOT_CLAIMED),
        "clauses": {
            "c1": "the code in either letter case becomes the sign, alone, at the start and end of a text, next to digits and several in a row",
            "c2": "incomplete or different codes (one percent, a percent pair at the end, another letter, a space inside, a run of percent signs read left to right) stay as written",
            "c3": "the code works together with the other percent codes and the unicode escape in one text"},
        "rest": "how the sign is drawn in the fonts of the reference application and which further percent codes it offers",
    }


def pct_toggle(letter, word):
    return {
        "name": "%s toggle code" % word,
        "statement": "Dino 8 reads the single-line text code %%%%%s (the letter in either case) as a switch for the %s: the text after it is in the %s until the code appears again, the text before it is not, runs of equal format are merged and empty ones dropped, and the percent symbol codes and the unicode escape work inside; a percent pair at the very end, a single percent sign, another letter after the pair and a run of percent signs read left to right stay as written. %s" % (letter, word, word, NOT_CLAIMED),
        "clauses": {
            "c1": "the code switches the %s on and off (either letter case), in the middle, at the start and at the end of a text, several times, with equal-format neighbours merged and empty runs dropped" % word,
            "c2": "incomplete or different codes (one percent, a pair at the end, another letter, a space inside, a run of percent signs read left to right) stay as written",
            "c3": "the switch works independently of the other line switch, of the symbol codes and of the unicode escape in the same text"},
        "rest": "how the %s is drawn, its thickness and how it combines with the multiline text codes" % word,
    }


DEFS["1037"] = pct_symbol("d", "degree", 0xB0)
DEFS["1038"] = pct_symbol("p", "plus-minus", 0xB1)
DEFS["1039"] = pct_symbol("c", "diameter", 0x2300)
DEFS["1040"] = pct_toggle("o", "overline")
DEFS["1041"] = pct_toggle("u", "underline")

LT_NAMES = {
    "1127": ("BORDER", "base"), "1128": ("BORDER2", "half"), "1129": ("BORDERX2", "double"), "1130": ("CENTER2", "half"), "1131": ("CENTERX2", "double"),
    "1132": ("DASHDOT", "base"), "1133": ("DASHDOT2", "half"), "1134": ("DASHDOTX2", "double"), "1135": ("DASHED", "base"), "1136": ("DASHED2", "half"),
    "1137": ("DASHEDX2", "double"), "1138": ("DIVIDE2", "half"), "1139": ("DIVIDEX2", "double"), "1140": ("DOT", "base"), "1141": ("DOT2", "half"),
    "1142": ("DOTX2", "double"), "1143": ("HIDDEN", "base"), "1144": ("HIDDEN2", "half"), "1145": ("HIDDENX2", "double"), "1146": ("PHANTOM", "base"),
    "1147": ("PHANTOM2", "half"), "1148": ("PHANTOMX2", "double"),
}
BASES = {
    "BORDER": "0.5, -0.25, 0.5, -0.25, 0, -0.25", "CENTER": "1.25, -0.25, 0.25, -0.25", "DASHDOT": "0.5, -0.25, 0, -0.25", "DASHED": "0.5, -0.25",
    "DIVIDE": "0.5, -0.25, 0, -0.25, 0, -0.25", "DOT": "0.05, -0.25", "HIDDEN": "0.25, -0.125", "PHANTOM": "1.25, -0.25, 0.25, -0.25, 0.25, -0.25",
}


def lt_def(name, kind):
    base = name if kind == "base" else (name[:-2] if kind == "double" else name[:-1])
    if kind == "base":
        what = "the linetype named %s with the pattern %s (dash, space, 0 for a dot, in drawing units; our own numbers, chosen so that the layout has its dash first and at least one space)" % (name, BASES[base])
        factor = "its pattern unchanged"
    elif kind == "half":
        what = "the linetype named %s, the half-size variant of %s: its pattern is every length of %s (%s) times 0.5" % (name, base, base, BASES[base])
        factor = "every length halved"
    else:
        what = "the linetype named %s, the double-size variant of %s: its pattern is every length of %s (%s) times 2" % (name, base, base, BASES[base])
        factor = "every length doubled"
    return {
        "name": "linetype %s" % name,
        "statement": "Dino 8 holds %s; the name is found without regard to letter case, a name with anything else added, removed or padded (another suffix, a blank, tab, carriage return, form feed, NUL or U+00A0, an empty base) is not found; laid out along a straight line of any positive length with any positive global scale it gives the dashes, gaps and dots of a line whose pattern has %s at that scale (whole repeats that fit, then one closing dash flush with the end, a line shorter than one repeat and the closing dash drawn as one dash; both sides of the exact repeat lengths checked; a line within 1e-12 below one repeat plus the opening dash counts as reaching it, the number of whole repeats is taken with an allowance of 1e-9 of a repeat, and two dashes less than 1e-12 apart join into one), and a line length or scale that is zero, negative, not a number or infinite refuses the layout. The pattern numbers are Dino 8's own; equality of lengths with the reference application is not claimed." % (what, factor),
        "clauses": {
            "c1": "the name is found in any mix of upper and lower case letters and is reported with its variant factor (1, 0.5 or 2)",
            "c2": "the pattern returned for the name is the base pattern with every length times the factor (the declared numbers, in order)",
            "c3": "names with another suffix, extra characters, blank, tab, CR, FF, NUL or U+00A0 padding, an empty base or an unknown base are not found",
            "c4": "the layout along a line of several lengths and global scales has the dashes, gaps and dots of the scaled pattern, as worked out exactly with fractions, within 1e-9 (the layout routine itself is also checked on patterns outside the table, with two dashes in a row, dots inside a pattern, several repeats and the call without the scale argument; dashes less than 1e-12 apart join, 1e-10 apart do not)",
            "c5": "at the exact length of one, two and three whole repeats plus the opening dash, one millionth below and one millionth above, and at both sides of the two tolerance edges (1e-12 below one repeat plus the opening dash, including the exact double of that edge, and 1e-9 of a repeat in the repeat count), the number of repeats is right",
            "c6": "a line length or global scale of zero, negative, not a number or infinite, an unknown name, and patterns that are empty, start with a space or a dot, or have no space refuse the layout"},
        "rest": "the pattern numbers of the reference application's linetype of this name and equality of drawn dashes with it, the library file it is stored in and the way it follows the drawing's unit system",
    }


for num, (name, kind) in LT_NAMES.items():
    DEFS[num] = lt_def(name, kind)


def row_id(num):
    return P + num


def sources():
    return {P + n: d for n, d in DEFS.items()}
