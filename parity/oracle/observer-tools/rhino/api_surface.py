#! python3
# Public API surface of the Rhino assemblies loaded in this session (metadata only: public type and member NAMES and signatures). Own code.
import json, re, System
from System.Reflection import BindingFlags

OUT = r"C:\Dino8Observer\fresh\out\api_surface.jsonl"
asms = [a for a in System.AppDomain.CurrentDomain.GetAssemblies() if re.match(r"^(Rhino|Eto|Grasshopper|GH_)", a.GetName().Name)]
n_types = n_members = 0
FLAGS = BindingFlags.Public | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly


def tn(t):
    try:
        return t.ToString()
    except Exception:
        return "?"


with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write(json.dumps({"assemblies": [{"name": a.GetName().Name, "version": str(a.GetName().Version)} for a in asms]}) + "\n")
    for a in asms:
        try:
            types = a.GetExportedTypes()
        except Exception as e:
            f.write(json.dumps({"asm": a.GetName().Name, "error": type(e).__name__}) + "\n")
            continue
        for t in types:
            n_types += 1
            kind = "enum" if t.IsEnum else "interface" if t.IsInterface else "struct" if (t.IsValueType) else "delegate" if t.BaseType is not None and t.BaseType.FullName == "System.MulticastDelegate" else "class"
            rec = {"asm": a.GetName().Name, "type": t.FullName, "kind": kind, "base": tn(t.BaseType) if t.BaseType is not None else None, "abstract": bool(t.IsAbstract), "sealed": bool(t.IsSealed)}
            mem = []
            try:
                if t.IsEnum:
                    mem = [{"n": n, "v": int(System.Convert.ToInt64(System.Enum.Parse(t, n)))} for n in System.Enum.GetNames(t)]
                else:
                    for m in t.GetMembers(FLAGS):
                        mt = m.MemberType.ToString()
                        if mt in ("Method",) and (m.IsSpecialName):
                            continue
                        d = {"n": m.Name, "k": mt[0]}
                        if mt == "Method":
                            d["p"] = [tn(p.ParameterType) + " " + p.Name for p in m.GetParameters()]
                            d["r"] = tn(m.ReturnType)
                            d["s"] = 1 if m.IsStatic else 0
                        elif mt == "Constructor":
                            d["p"] = [tn(p.ParameterType) + " " + p.Name for p in m.GetParameters()]
                        elif mt == "Property":
                            d["r"] = tn(m.PropertyType)
                            d["w"] = 1 if m.CanWrite else 0
                        elif mt == "Field":
                            d["r"] = tn(m.FieldType)
                        elif mt == "Event":
                            d["r"] = tn(m.EventHandlerType)
                        mem.append(d)
            except Exception as e:
                rec["err"] = type(e).__name__
            n_members += len(mem)
            rec["m"] = mem
            f.write(json.dumps(rec, separators=(",", ":")) + "\n")
print("api surface: %d assemblies, %d types, %d members" % (len(asms), n_types, n_members))
