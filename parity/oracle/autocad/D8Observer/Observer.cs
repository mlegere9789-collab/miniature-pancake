// AutoCAD observer (public managed API only; our own code). Run through the core console:  accoreconsole.exe /i blank.dwg /s run.scr  with run.scr = NETLOAD then D8RUN.
// Reads D8_CASES, writes golden jsonl to D8_OUT. STATUS: written 2026-12-30, never compiled or run (AutoCAD not installed on the Observer machine).
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using Autodesk.AutoCAD.ApplicationServices;
using Autodesk.AutoCAD.DatabaseServices;
using Autodesk.AutoCAD.Geometry;
using Autodesk.AutoCAD.Runtime;

[assembly: CommandClass(typeof(D8Observer.Cmds))]
namespace D8Observer
{
    public class Cmds
    {
        static double D(JsonElement a, string k) { return a.GetProperty(k).GetDouble(); }
        static double ToMm(string u) { switch (u) { case "inches": return 25.4; case "feet": return 304.8; case "mm": return 1; case "cm": return 10; case "m": return 1000; } throw new ArgumentException("unit"); }

        [CommandMethod("D8RUN")]
        public void Run()
        {
            var cases = File.ReadAllLines(Environment.GetEnvironmentVariable("D8_CASES")).Where(l => l.Trim().Length > 0).Select(l => JsonDocument.Parse(l).RootElement).ToList();
            string build = Application.Version.ToString();
            using (var w = new StreamWriter(Environment.GetEnvironmentVariable("D8_OUT"), false, new UTF8Encoding(false)))
            {
                foreach (var c in cases)
                {
                    var rec = new Dictionary<string, object>();
                    rec["id"] = c.GetProperty("id").GetString(); rec["build"] = build; rec["tolerance"] = Tolerance.Global.EqualPoint;
                    try { rec["out"] = Exec(c.GetProperty("op").GetString(), c.GetProperty("args")); rec["ok"] = true; }
                    catch (System.Exception ex) { rec["ok"] = false; rec["error"] = ex.GetType().Name; rec["out"] = new Dictionary<string, object>(); }
                    w.WriteLine(JsonSerializer.Serialize(rec)); w.Flush();
                }
            }
        }

        static Dictionary<string, object> Ext(Entity e) { var x = e.GeometricExtents; return new Dictionary<string, object> { { "ext", new[] { x.MinPoint.X, x.MinPoint.Y, x.MinPoint.Z, x.MaxPoint.X, x.MaxPoint.Y, x.MaxPoint.Z } } }; }

        static Dictionary<string, object> Exec(string op, JsonElement a)
        {
            var o = new Dictionary<string, object>();
            switch (op)
            {
                case "convert_length": o["value"] = D(a, "value") * ToMm(a.GetProperty("from").GetString()) / ToMm(a.GetProperty("to").GetString()); return o;
                case "circle": { var c = new Circle(Point3d.Origin, Vector3d.ZAxis, D(a, "r")); o["length"] = c.Circumference; o["area"] = c.Area; return Merge(o, Ext(c)); }
                case "arc": { var r = D(a, "r"); var c = new Arc(Point3d.Origin, r, D(a, "a0") * Math.PI / 180, D(a, "a1") * Math.PI / 180); o["length"] = c.Length; return Merge(o, Ext(c)); }
                case "ellipse": { double A = D(a, "a"), B = D(a, "b"); var e = new Ellipse(Point3d.Origin, Vector3d.ZAxis, new Vector3d(A, 0, 0), B / A, 0, 2 * Math.PI); o["length"] = e.GetDistanceAtParameter(e.EndParam); o["area"] = e.Area; return Merge(o, Ext(e)); }
                case "polyline_bulge":
                {
                    var pts = a.GetProperty("pts").EnumerateArray().Select(p => new Point2d(p[0].GetDouble(), p[1].GetDouble())).ToList();
                    var pl = new Polyline(); for (int i = 0; i < pts.Count; i++) pl.AddVertexAt(i, pts[i], i == 0 ? D(a, "bulge_first") : 0, 0, 0);
                    pl.Closed = a.GetProperty("closed").GetBoolean(); o["length"] = pl.Length; o["area"] = pl.Area; return Merge(o, Ext(pl));
                }
                case "polyline_poly":
                {
                    int n = (int)D(a, "n"); double r = D(a, "r"); var pl = new Polyline();
                    for (int i = 0; i < n; i++) pl.AddVertexAt(i, new Point2d(r * Math.Cos(2 * Math.PI * i / n), r * Math.Sin(2 * Math.PI * i / n)), 0, 0, 0);
                    pl.Closed = true; o["length"] = pl.Length; o["area"] = pl.Area; return Merge(o, Ext(pl));
                }
                case "offset_polyline":
                {
                    var pts = a.GetProperty("pts").EnumerateArray().Select(p => new Point2d(p[0].GetDouble(), p[1].GetDouble())).ToList();
                    var pl = new Polyline(); for (int i = 0; i < pts.Count; i++) pl.AddVertexAt(i, pts[i], 0, 0, 0);
                    pl.Closed = a.GetProperty("closed").GetBoolean();
                    try { var res = pl.GetOffsetCurves(D(a, "d")); var p2 = res.Count > 0 ? res[0] as Polyline : null; o["refused"] = false; o["verts"] = p2 == null ? 0 : p2.NumberOfVertices; o["area"] = p2 == null ? 0.0 : p2.Area; o["length"] = p2 == null ? 0.0 : p2.Length; }
                    catch (Autodesk.AutoCAD.Runtime.Exception) { o["refused"] = true; o["verts"] = 0; o["area"] = 0.0; o["length"] = 0.0; }
                    return o;
                }
                case "region_boolean":
                {
                    Region R(double dx, double dy) { var pl = new Polyline(); var pts = a.GetProperty("a").EnumerateArray().ToList(); for (int i = 0; i < pts.Count; i++) pl.AddVertexAt(i, new Point2d(pts[i][0].GetDouble() + dx, pts[i][1].GetDouble() + dy), 0, 0, 0); pl.Closed = true; var col = new DBObjectCollection { pl }; return (Region)Region.CreateFromCurves(col)[0]; }
                    var off = a.GetProperty("b_offset"); var ra = R(0, 0); var rb = R(off[0].GetDouble(), off[1].GetDouble());
                    try
                    {
                        string op2 = a.GetProperty("op").GetString();
                        ra.BooleanOperation(op2 == "union" ? BooleanOperationType.BoolUnite : op2 == "subtract" ? BooleanOperationType.BoolSubtract : BooleanOperationType.BoolIntersect, rb);
                        o["refused"] = false; o["area"] = ra.IsNull ? 0.0 : ra.Area; o["regions"] = ra.IsNull ? 0 : 1;
                    }
                    catch (Autodesk.AutoCAD.Runtime.Exception) { o["refused"] = true; o["area"] = 0.0; o["regions"] = 0; }
                    return o;
                }
                case "solid_box": case "solid_sphere": case "solid_cylinder": case "solid_cone": case "solid_torus": case "solid_boolean_box_sphere": case "solid_boolean_box_box":
                {
                    var s = new Solid3d();
                    if (op == "solid_box") s.CreateBox(D(a, "dx"), D(a, "dy"), D(a, "dz"));
                    else if (op == "solid_sphere") s.CreateSphere(D(a, "r"));
                    else if (op == "solid_cylinder") s.CreateFrustum(D(a, "h"), D(a, "r"), D(a, "r"), D(a, "r"));
                    else if (op == "solid_cone") s.CreateFrustum(D(a, "h"), D(a, "r"), D(a, "r"), 0);
                    else if (op == "solid_torus") s.CreateTorus(D(a, "R"), D(a, "r"));
                    else
                    {
                        s.CreateBox(4, 4, 4); var b = new Solid3d();
                        if (op == "solid_boolean_box_sphere") { b.CreateSphere(1.5); b.TransformBy(Matrix3d.Displacement(new Vector3d(D(a, "off"), 0, 0))); }
                        else { b.CreateBox(4, 4, 4); b.TransformBy(Matrix3d.Displacement(new Vector3d(D(a, "off"), D(a, "off") / 2, 0))); }
                        string op2 = a.GetProperty("op").GetString();
                        try { s.BooleanOperation(op2 == "union" ? BooleanOperationType.BoolUnite : op2 == "subtract" ? BooleanOperationType.BoolSubtract : BooleanOperationType.BoolIntersect, b); o["refused"] = false; }
                        catch (Autodesk.AutoCAD.Runtime.Exception) { o["refused"] = true; }
                    }
                    var mp = s.MassProperties; o["volume"] = mp.Volume; o["cx"] = mp.Centroid.X; o["cy"] = mp.Centroid.Y; o["cz"] = mp.Centroid.Z;
                    o["ixx"] = mp.MomentsOfInertia.X; o["iyy"] = mp.MomentsOfInertia.Y; o["izz"] = mp.MomentsOfInertia.Z;
                    return o;
                }
            }
            throw new NotSupportedException("UnknownOp");
        }

        static Dictionary<string, object> Merge(Dictionary<string, object> a, Dictionary<string, object> b) { foreach (var kv in b) a[kv.Key] = kv.Value; return a; }
    }
}
