#!/usr/bin/env python3
"""Applies the bimnext rows to the Register: narrowed statement, acceptance (registered test id, corpus, tolerance), one 'P2 bimnext' notes line, and
appends one open remainder row per narrowed row (D8-REVIT-SPLITB-4601.., D8-FORMA-SPLITB-4601) to the SPLIT.jsonl of the program.  Idempotent.
Also writes tools/xo/family_harness/bimnext_rows.json (consumed by make_manifest_bimnext.py).  Run from anywhere; then normalize_register.py and
validate_register.py --strict."""
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
T = "tests/extra/sq29_bimnext_tests.cpp"
NOTE = "P2 bimnext 2026-12-24: table-driven test (" + T + ", tables from tools/xo/family_harness/gen_bimnext.py); statement narrowed to the cases the table pins; "
ROWS = [
    {
        "id": "D8-REVIT-SPLIT-0065", "file": "revit", "remainder": "D8-REVIT-SPLITB-4601", "test": "extra::Sq29BimNextAsdCombinations",
        "statement": "The allowable-stress-design basic load combinations of ASCE 7-16 section 2.4.1 (D; D+L; D+(Lr or S or R); D+0.75L+0.75(Lr or S or R); D+(0.6W or 0.7E); D+0.75L+0.45W+0.75(Lr or S or R); D+0.75L+0.525E+0.75S; 0.6D+0.6W; 0.6D+0.7E) are generated from the set of available load cases: each or-group gives one combination per alternative in the order Lr, S, R and W, E, a combination is generated only when every case it names is available, nothing is generated without a dead load case, an identical combination is not repeated, and the names and factors are those of the standard (sixteen combinations when D, L, Lr, S, R, W and E are all available).",
        "corpus": "Fourteen subsets of the seven load cases D, L, Lr, S, R, W, E (all seven, D alone, D+L, D+Lr, D+L+S+W, D+W+E, no dead load, the empty set, D+L+Lr+S+R, D+E+S, D+L+E+S, D+L+W+R, D+S+R, D+L+W+E); expected names and (case, factor) terms expanded in the generator from the nine combination lines of the standard typed there, with itertools.product over the or-groups.",
        "tolerance": {"class": "EXACT", "threshold": "names equal as text; factors within 1e-14"},
        "notes": "the combination lines are typed from the published section of the standard (the same list the EN and LRFD generators of the parent are checked against); regions other than the US and EU, other codes, choosing the generator from a region and code, and the bulk add to a project table stay outside the claim.",
        "clauses": [("c1", "all seven cases give sixteen combinations named and ordered as the nine lines of the standard"),
                    ("c2", "the combinations present are exactly those whose every case is available, in order, for every subset in the table"),
                    ("c3", "every term carries its case and the factor of the standard, and or-groups expand into one combination per alternative"),
                    ("c4", "without a dead load case nothing is generated"),
                    ("c5", "a combination whose name was already generated is not repeated, a different factor is a different combination")],
        "rem": "regions other than the US and EU, design codes other than ASCE 7-16 ASD (the same table in other codes, serviceability, accidental and seismic-overstrength combinations), choosing the generator from a region and design code, and adding the generated set in bulk to a project load-combination table",
    },
    {
        "id": "D8-REVIT-SPLIT-0071", "file": "revit", "remainder": "D8-REVIT-SPLITB-4602", "test": "extra::Sq29BimNextCircuitWireFromRating",
        "statement": "A circuit wire size is chosen from the circuit rating: the load current is the apparent power over the voltage on one phase and over sqrt(3) times the line voltage on three phases, the size is the first of the ascending conductor areas whose voltage drop (2 I rho L / A on one phase, sqrt(3) I rho L / A on three) is at most the limit, the limit is 3 percent when none is given and the given limit otherwise (a drop exactly at the limit passes, a drop above the limit by less than a rounding slack of 1e-12 percent still passes, a limit lower by more than the slack takes the next size), and the reported drop in volts and percent are those of the chosen size; no size that fits, a rating or voltage that is not positive, a negative run length, or a phase count other than 1 and 3 gives no choice.",
        "corpus": "Eighteen circuits (4600 VA, 2300 VA and 0.1 VA on 230 V; 11000 VA and 20000 VA on 400 V three phase; run lengths 0 to 5000 m; copper 1.724e-8 ohm m; nine sizes 1.5 to 50 mm2) with the default limit, limits of 1, 5 and 10 percent, a dyadic boundary case (1280 VA, 128 V, 20 m, rho/A = 2^-7, limit exactly 2.44140625 percent, 1e-7 below and above it, 5e-13 and 2e-12 below it), a 0.5 V supply and a three-phase limit 0.01 percent above and below a size; seven refusals; expected sizes from first-fit arithmetic in the generator.",
        "tolerance": {"class": "NUMERIC", "threshold": "relative 1e-12 on current, drop volts and drop percent; index exact"},
        "notes": "the conductor table, the run length and the resistivity are inputs; ampacity and temperature rating are not checked.",
        "clauses": [("c1", "the load current is S/V on one phase and S/(sqrt(3) V) on three phases"),
                    ("c2", "with no limit given the first size within 3 percent is chosen, with its drop in volts and percent"),
                    ("c3", "a given limit replaces the default, a drop exactly at the limit passes, a drop within the 1e-12 percent rounding slack above the limit still passes, a limit lower by more than the slack takes the next size"),
                    ("c4", "a rating or voltage that is not positive, a negative run length or a phase count other than 1 or 3 gives no choice")],
        "rem": "deriving the load current from the connected loads and power factor of a circuit in a model, taking the run length from the circuit path, conductor ampacity and temperature rating checks, other conductor materials from a table, and applying the chosen size to the circuit in the model",
    },
    {
        "id": "D8-REVIT-SPLIT-0072", "file": "revit", "remainder": "D8-REVIT-SPLITB-4603", "test": "extra::Sq29BimNextDuctWrapAndFittings",
        "statement": "Insulation (outside) and lining (inside) of a rectangular, round or flat oval duct give the outer size, the clear size, the clear air area, the cross-section area of the layer, its volume for the run length, its mass from the density, the flat resistance thickness over conductivity and, for round ducts only, the cylindrical resistance ln(r2/r1)/(2 pi k) per metre; a lining as thick as half the short side or more, a size, thickness or conductivity that is not positive, a negative density and a negative length are refused with a reason; insulation on an elbow of bend radius R through an angle has the volume of the annulus swept along the arc and on a reducer the annulus integrated along the axis, and a bend that overlaps itself, a non-positive angle, thickness or diameter, or a non-positive reducer length is refused.",
        "corpus": "Thirty-two wrap cases (rectangular, round and flat oval ducts, insulation and lining, sizes 0.3 to 1.2 m, thicknesses 0.025 to 0.5 m, lengths 0 to 10 m, conductivities 0.032 to 0.045, a lining of 0.199 m on a 0.4 m short side accepted and 0.2 m refused for a wide, a tall and a tall oval duct (0.149 and 0.15 m on 0.3 m), 15 refusals), thirteen elbows (a bend radius equal to and just above D/2 + t) and nine reducers; expected values from the rectangle and circle areas, a Simpson integral of the stadium width, a Simpson integral of dr/(2 pi k r), a midpoint double integral over the annulus cross-section weighted by (R + rho cos psi), and a Simpson integral of the annulus along the axis.",
        "tolerance": {"class": "NUMERIC", "threshold": "relative 1e-9 on every value"},
        "notes": "shape-specific resistance of oval ducts, insulation of fittings other than elbows and reducers and the schedule view stay outside the claim.",
        "clauses": [("c1", "rectangular duct insulation and lining: sizes, areas, volume, mass, flat resistance"),
                    ("c2", "round duct insulation and lining including the cylindrical resistance per metre"),
                    ("c3", "flat oval duct insulation and lining (stadium areas, either orientation of the given sizes)"),
                    ("c4", "refusals: lining at least half the short side (the width of a tall duct as well as the height of a wide one), non-positive size, thickness or conductivity, negative density or length"),
                    ("c5", "elbow insulation volume and its refusals (bend overlapping itself, non-positive angle, thickness or diameter)"),
                    ("c6", "reducer insulation volume and its refusals")],
        "rem": "insulation or lining of rectangular, tee and branch fittings, layers made of several materials, the thermal resistance of oval ducts, the schedule view and its formatting, and applying insulation to the elements of a model",
    },
    {
        "id": "D8-REVIT-SPLIT-0068", "file": "revit", "remainder": "D8-REVIT-SPLITB-4604", "test": "extra::Sq29BimNextPipeSizeDarcy",
        "statement": "A pipe size is chosen from the flow with a Darcy-Weisbach friction criterion (gradient f/D x rho V^2/2 in Pa per metre, f = 64/Re below Re 2300 and Colebrook-White above, at a given roughness), a velocity criterion, or both combined with and or or: the smallest listed inside diameter that satisfies the active criteria is chosen whatever the order of the list, a limit 0.01 percent above the value of a size accepts it and 0.01 percent below takes the next size, a velocity above its limit by less than 1e-12 m/s or a gradient above its limit by less than 1e-9 Pa/m still passes (rounding slack), the and/or choice matters only when both criteria are active, of equal diameters the earlier one is returned, and with no active criterion the smallest positive diameter is chosen; sanitary piping, a flow that is not positive, an empty list and a list without a qualifying size give -1, and non-positive diameters in the list are skipped.",
        "corpus": "Twenty Darcy friction factors (Re from 0 to 1e7, relative roughness 0 to 0.05), nine velocity and gradient cases (water 998.2 kg/m3 and 1.002e-3 Pa s, a glycol-like fluid 1050 and 4e-3, roughness 0, 1.5e-6, 4.5e-5 and 2.6e-4 m, laminar and turbulent) and 39 selections over nine diameters 16 to 100 mm (criteria alone and combined, reversed list, no criterion, nothing qualifying, sanitary, non-positive flow, empty list, non-positive entries, four limit pairs 0.01 percent either side of two sizes, four slack pairs, a single criterion with or logic, equal diameters); expected gradients from a Colebrook-White solution by bisection in the generator.",
        "tolerance": {"class": "NUMERIC", "threshold": "relative 1e-9 on gradient, 1e-12 on velocity; index exact"},
        "notes": "the Hazen-Williams chooser of the parent is untouched; fixtures, system flow and applying the size to model sections stay outside the claim.",
        "clauses": [("c1", "velocity and Darcy-Weisbach gradient in Pa per metre, laminar and Colebrook-White"),
                    ("c2", "the smallest listed diameter meeting the active criteria is chosen: velocity only, friction only, and, or, either list order, limits just above and below a size, no criterion"),
                    ("c3", "sanitary piping and a flow that is not positive give -1"),
                    ("c4", "an empty list, a list without a qualifying size, and non-positive diameters give -1 or are skipped")],
        "rem": "the Hazen-Williams or other friction models inside this chooser, fluid and roughness tables, system flow from fixture units, the sizing method of sanitary systems, and applying the chosen size to selected pipe sections of a model",
    },
    {
        "id": "D8-REVIT-SPLIT-0069", "file": "revit", "remainder": "D8-REVIT-SPLITB-4605", "test": "extra::Sq29BimNextPipeSlopeSelectedSegments",
        "statement": "For a pipe network without loops, a slope applied through a chosen subset of its segments from a reference node gives every node joined to the reference through chosen segments the elevation z_ref + slope x (plan length of the path along chosen segments), while the reference and every node not joined through chosen segments keep their elevation; a negative or zero slope is allowed, an empty subset changes nothing, and a reference outside the network leaves every elevation unchanged.",
        "corpus": "Twenty-seven cases on a five-node chain, a six-node branched network, an oblique 3-4-5 chain, a chain of segments of 0.5 m and a chain with nodes coincident in plan at other elevations (full, partial, middle-excluded, empty and single-segment subsets, references at either end and inside, slopes 0.02, 0.005, 0.03, -0.01, -0.015 and 0, references -1 and 5 out of range); expected elevations from a depth-first walk over the chosen segments in the generator.",
        "tolerance": {"class": "NUMERIC", "threshold": "absolute and relative 1e-12 on elevations; unchanged nodes exactly equal"},
        "notes": "networks with loops are outside the claim (the walk assigns the first path it meets).",
        "clauses": [("c1", "nodes joined to the reference through selected segments follow z_ref + slope x plan path length"),
                    ("c2", "nodes not joined through selected segments keep their elevation exactly"),
                    ("c3", "a reference outside the network leaves every elevation unchanged"),
                    ("c4", "the reference keeps its own elevation")],
        "rem": "networks with loops, fittings and vertical risers adjusting to the slope, picking the segment subset and the reference in the interface, and a slope applied to a selected subset when a selected segment is not connected to the reference",
    },
    {
        "id": "D8-REVIT-SPLIT-0061", "file": "revit", "remainder": "D8-REVIT-SPLITB-4606", "test": "extra::Sq29BimNextMemberLineLoadAxes",
        "statement": "A uniform line load on a straight member rising at 0 to 90 degrees from the horizontal, acting downward or along the member's left normal and given per metre of member length or per metre of its horizontal projection, has the resultant intensity x length (or x length x cos of the angle for the projected basis); a downward load has the components -F sin(a) along the member (low end to high end) and -F cos(a) along the left normal, a load along the normal has no axial component and all of F on the normal, and a negative intensity or length or an angle outside 0 to 90 degrees gives a zero result with ok false.",
        "corpus": "Thirty-seven cases: intensity 2.5 and length 4 at 0, 15, 30, 45, 60, 75 and 90 degrees in all four combinations of direction and basis, plus zero intensity, zero length, 37.5 and 22.5 degree cases with other values and five refusals (the 28 axis cases are 7 angles x 2 directions x 2 bases); expected components from unit vectors u = (cos a, sin a), n = (-sin a, cos a) and dot products in the generator.",
        "tolerance": {"class": "NUMERIC", "threshold": "relative 1e-12 with an absolute floor of 1e-12 of the resultant"},
        "notes": "loads out of the member's vertical plane, area loads on panels and their projection onto curved panels, and applying loads to model objects stay outside the claim.",
        "clauses": [("c1", "the resultant is intensity x member length, or x its horizontal projection"),
                    ("c2", "a downward load splits into -F sin(a) along the member and -F cos(a) along its left normal"),
                    ("c3", "a load along the member normal has no axial part and all of it on the normal"),
                    ("c4", "a negative intensity or length or an angle outside 0 to 90 degrees gives a zero result")],
        "rem": "applying line and area loads to members and panels as model objects, orientation of area loads on panels in local axes, projection onto curved panels, and loads that act out of the member's vertical plane",
    },
    {
        "id": "D8-FORMA-SPLIT-0017", "file": "forma", "remainder": "D8-FORMA-SPLITB-4601", "test": "extra::Sq29BimNextCarbonPerStage",
        "statement": "The embodied carbon breakdown by life-cycle stage gives for each stage the sum over the items of quantity times that stage's emission factor (negative credits included), for the stages present in the factors of the materials used; limiting the calculation to a list of stages gives only those stages and their total, a stage no factor carries gives nothing, a material without a factor adds nothing and is reported once, and the factor of a material is the user entry of the region, else the user entry for all regions, else the built-in entry of the region, else the built-in entry for all regions.",
        "corpus": "Four materials with authored factors over the stages A1A3, A4, A5, B4, C1C4 and D (concrete, rebar, timber, glazing), ten items (two on concrete, two on timber, four without a factor on two materials, each used twice), seven stage filters (none, A1A3, A1A3+D, C1C4+D+A4, B4, an unknown stage, a known and an unknown stage), and the 16 subsets of four concrete factors (built-in and user, global and EU) added in either order and queried for EU and US; expected sums from plain arithmetic in the generator.",
        "tolerance": {"class": "NUMERIC", "threshold": "relative 1e-12 with an absolute floor of 1e-9 kgCO2e"},
        "notes": "the authored factors are test data, not a database; the dashboard opening and the drawing of highlighted hot spots stay outside the claim.",
        "clauses": [("c1", "each stage holds the sum of quantity x that stage's factor over the items, credits included"),
                    ("c2", "a list of stages limits the breakdown to those stages, a stage no factor carries gives nothing"),
                    ("c3", "the total is the sum of the stages kept"),
                    ("c4", "a material without a factor adds nothing and is reported once, however many items use it, in sorted order"),
                    ("c5", "the factor lookup order is user entry of the region, user entry for all regions, built-in of the region, built-in for all regions, whatever order the entries were added in"),
                    ("c6", "the groupings by material, system and element hold the same kept-stage sums")],
        "rem": "opening the carbon dashboard and drawing the highlighted hot spots on it, and the per-stage presentation (labels and colours) of the breakdown",
    },
]


def main():
    by_file = {}
    for r in ROWS:
        by_file.setdefault(r["file"], []).append(r)
    out_rows = []
    for fn, rows in by_file.items():
        path = os.path.join(ROOT, "parity", "register", fn, "SPLIT.jsonl")
        text = open(path, encoding="utf-8", newline="").read()
        lines = text.split("\n")
        new_lines = []
        have = {}
        for ln in lines:
            if ln.strip():
                d = json.loads(ln)
                have[d["id"]] = d
        for ln in lines:
            if not ln.strip():
                new_lines.append(ln)
                continue
            d = json.loads(ln)
            r = next((x for x in rows if x["id"] == d["id"]), None)
            if r:
                d["statement"] = r["statement"]
                d["acceptance"] = [{"test_id": r["test"], "corpus": r["corpus"], "tolerance": r["tolerance"]}]
                old = (d.get("notes") or "").strip()
                if "P2 bimnext" in old:
                    old = old[:old.index("P2 bimnext")].strip()
                d["notes"] = (old + " " if old else "") + NOTE + r["notes"]
                ln = json.dumps(d, ensure_ascii=False)
            new_lines.append(ln)
        add = []
        for r in rows:
            if r["remainder"] in have:
                continue
            p = have[r["id"]]
            suf = r["id"].rsplit("-", 1)[1]
            nid = r["remainder"]
            add.append({
                "id": nid, "program": p["program"],
                "statement": "Everything in the statement of %s that its test does not pin: %s." % (r["id"], r["rem"]),
                "source": p["source"], "tier_now": "None", "target": p["target"], "superiority": p.get("superiority", "Same."),
                "acceptance": [{"test_id": "T-" + nid, "corpus": "to be set by the squad from the parent row statement and notes",
                                "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
                "budget_ref": None, "factory": p["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
                "notes": "SPLIT 2026-12-24 by P2 bimnext: parent %s is narrowed to the behaviour its test pins; the remainder named here is open." % r["id"]})
        if add:
            while new_lines and not new_lines[-1].strip():
                new_lines.pop()
            new_lines += [json.dumps(x, ensure_ascii=False) for x in add]
            new_lines.append("")
        open(path, "w", encoding="utf-8", newline="").write("\n".join(new_lines))
    for r in ROWS:
        out_rows.append({"id": r["id"], "test": r["test"], "remainder": r["remainder"], "clauses": [{"id": c, "text": t} for c, t in r["clauses"]]})
    json.dump(out_rows, open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimnext_rows.json"), "w", encoding="utf-8"), indent=1)
    print("rows %d" % len(ROWS))


main()
