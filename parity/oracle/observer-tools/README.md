# Observer tooling (dirty side), published so the numbers can be reproduced

These are the scripts that produced the `fresh/` golden files. They use only Rhino's public command runner and RhinoCommon, Win32 window calls and our own fixtures.
Not included: the Enscape window-automation and assembly scripts (they name Enscape's internal control identifiers, which the clean-room rules keep out of the repo). `enscape/case_server.py` builds our scenes in Rhino; the analysis is `parity/oracle/enscape/analyse_enscape.py`.
Paths are the Observer machine's (`C:\Dino8Observer\...`). Run order for Rhino: `run_generic.ps1` starts supervised Rhino instances (isolated settings scheme, crash and hang recovery); `assemble.py` merges the outputs into `rhino/fresh/`.
