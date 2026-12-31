#! python3
# Observer tooling: list every Rhino command name (public RhinoCommon call) into a json file; identifiers only.
import json, os
import Rhino
names = sorted(set(Rhino.Commands.Command.GetCommandNames(True, False)))
with open(os.environ.get("D8_OUT", r"C:\Dino8Observer\work\rhino_commands.json"), "w", encoding="utf-8") as f:
    json.dump({"build": str(Rhino.RhinoApp.Version), "count": len(names), "names": names}, f)
print("commands:", len(names))
