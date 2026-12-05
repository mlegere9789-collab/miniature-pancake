#!/usr/bin/env python3
"""Turn gaps.jsonl into Register rows parity/register/revit/CENSUS.jsonl."""
import json, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
NOUNS_S = {"settings", "options", "utilities", "status", "stairs", "identifiers", "ribbon", "series"}
SUP = {
    "node": "Provide the node with the same name, ports, lacing and replication behaviour, and return inspectable values with a clear message instead of a silent null.",
    "component": "Expose an equivalent typed and documented scripting object with stable names across releases and safe batch edits without transaction pitfalls.",
    "command": "Match the Revit behaviour with a live preview before commit and clean undo, and explain precisely why a pick or placement fails instead of a generic error.",
    "tool": "Match the Revit behaviour with a live preview before commit and clean undo, and explain precisely why a pick or placement fails instead of a generic error.",
    "setting": "Offer the same setting with a searchable, scoped (project, template, user) and diffable definition so it survives template changes and is easy to audit.",
    "feature": "Match the capability and make it discoverable and scriptable, with consistent results across views, sheets and linked models.",
    "modifier": "Match the control and show its effect live on the model, with a consistent behaviour across element types.",
    "operator": "Support the same operator semantics inside Dino 8 scripts, including list-aware application and clear type errors.",
    "editor": "Match the editor and keep it responsive on large models with undo that spans the whole session.",
    "constraint": "Match the constraint and show the state of every lock graphically so broken constraints are visible before they fail.",
}
FAC_SUFFIX = {
    "bim-struct-mep": " Keep connected systems consistent after edits.",
    "collab-cloud": " Keep synchronisation fast and free of conflicts.",
    "interop-migration": " Keep round trips lossless and report the mapping.",
    "performance": " Keep the operation interactive on very large models.",
}


def verb_phrase(note):
    w = note.split()[0].lower()
    return w.endswith("s") and w not in NOUNS_S


def main():
    gaps = [json.loads(l) for l in open(os.path.join(HERE, "gaps.jsonl"), encoding="utf-8") if l.strip()]
    gaps = [g for g in gaps if not g["note"].startswith("uncertain")]
    out = os.path.join(ROOT, "parity", "register", "revit", "CENSUS.jsonl")
    with open(out, "w", encoding="utf-8") as f:
        for n, g in enumerate(gaps, 1):
            rid = f"D8-REVIT-CENSUS-{n:04d}"
            note = g["note"].rstrip(".")
            cat = re.sub(r"\s*@[a-z0-9\-]+$", "", g["category"])
            label = g["name"] if len(g["name"].split()) > 1 or "." in g["name"] else f"{g['name']} (Revit: {cat})"
            stmt = f"Dino 8 provides {label}, which {note}." if verb_phrase(note) else f"Dino 8 provides {label}, i.e. {note}."
            row = {
                "id": rid, "program": ["revit"], "statement": stmt,
                "source": {"kind": g["kind"], "ref": g["name"], "doc": "recalled from memory; census agent, needs Observer confirmation"},
                "tier_now": "None", "target": "Strong",
                "superiority": SUP.get(g["kind"], SUP["feature"]) + FAC_SUFFIX.get(g["factory"], ""),
                "acceptance": [{"test_id": f"T-{rid}", "corpus": "golden/revit/census-sample", "tolerance": {"class": "BEHAVIOURAL"}}],
                "budget_ref": None, "factory": g["factory"], "domain": "CENSUS", "alias_of": None, "status": "open", "evidence": None,
                "notes": f"CENSUS: recalled from memory, not from vendor text; needs Observer enumeration. Category: {cat}. class=BEHAVIOURAL.",
            }
            f.write(json.dumps(row, ensure_ascii=False) + "\n")
    print(len(gaps), "rows ->", out)


if __name__ == "__main__":
    main()
