// Observer add-in for Revit (public API only; our own code). Reads D8_CASES (jsonl), runs each case in a template-free project inside a transaction that is
// rolled back, writes golden jsonl to D8_OUT (numbers, counts, flags; error = exception type name), then closes Revit. Runs once, on the first Idling event.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using Autodesk.Revit.ApplicationServices;
using Autodesk.Revit.Attributes;
using Autodesk.Revit.DB;
using Autodesk.Revit.DB.Architecture;
using Autodesk.Revit.UI;
using Autodesk.Revit.UI.Events;

namespace D8Observer
{
    [Transaction(TransactionMode.Manual)]
    public class App : IExternalApplication
    {
        public Result OnStartup(UIControlledApplication a)
        {
            if (!string.IsNullOrEmpty(Environment.GetEnvironmentVariable("D8_CASES")))
                a.Idling += OnIdling;
            return Result.Succeeded;
        }

        public Result OnShutdown(UIControlledApplication a) { return Result.Succeeded; }

        static bool done;

        void OnIdling(object sender, IdlingEventArgs e)
        {
            if (done) return;
            done = true;
            var uiapp = sender as UIApplication;
            try { Runner.Run(uiapp.Application); }
            catch (Exception ex) { File.WriteAllText(Environment.GetEnvironmentVariable("D8_OUT") + ".fatal", ex.GetType().Name + ": " + ex.Message); }
            Environment.Exit(0);
        }
    }

    static class Runner
    {
        const double FT = 1.0 / 0.3048;
        static double M(double m) { return m * FT; }
        static readonly CultureInfo Inv = CultureInfo.InvariantCulture;

        static ForgeTypeId Unit(string n)
        {
            switch (n)
            {
                case "meters": return UnitTypeId.Meters;
                case "millimeters": return UnitTypeId.Millimeters;
                case "centimeters": return UnitTypeId.Centimeters;
                case "inches": return UnitTypeId.Inches;
                case "feet": return UnitTypeId.Feet;
                case "squareMeters": return UnitTypeId.SquareMeters;
                case "squareFeet": return UnitTypeId.SquareFeet;
                case "cubicMeters": return UnitTypeId.CubicMeters;
                case "cubicFeet": return UnitTypeId.CubicFeet;
                case "degrees": return UnitTypeId.Degrees;
                case "radians": return UnitTypeId.Radians;
            }
            throw new ArgumentException("unit");
        }

        public static void Run(Autodesk.Revit.ApplicationServices.Application app)
        {
            var cases = File.ReadAllLines(Environment.GetEnvironmentVariable("D8_CASES")).Where(l => l.Trim().Length > 0).Select(l => JsonDocument.Parse(l).RootElement).ToList();
            string only = Environment.GetEnvironmentVariable("D8_ONLY");
            int limit = int.TryParse(Environment.GetEnvironmentVariable("D8_LIMIT"), out var lim) ? lim : 0;
            if (!string.IsNullOrEmpty(only)) cases = cases.Where(c => c.GetProperty("id").GetString().StartsWith(only)).ToList();
            if (limit > 0) cases = cases.Take(limit).ToList();
            string build = app.VersionNumber + "." + app.VersionBuild;
            var doc = app.NewProjectDocument(UnitSystem.Metric);
            Level level;
            using (var t = new Transaction(doc, "lvl")) { t.Start(); level = Level.Create(doc, 0); t.Commit(); }
            using (var w = new StreamWriter(Environment.GetEnvironmentVariable("D8_OUT"), false, new UTF8Encoding(false)))
            {
                foreach (var c in cases)
                {
                    var sw = System.Diagnostics.Stopwatch.StartNew();
                    var rec = new Dictionary<string, object>();
                    rec["id"] = c.GetProperty("id").GetString();
                    rec["build"] = build;
                    rec["tolerance"] = app.VertexTolerance;
                    Dictionary<string, object> outd = null;
                    string err = null;
                    using (var t = new Transaction(doc, "case"))
                    {
                        try
                        {
                            t.Start();
                            outd = Exec(app, doc, level, c.GetProperty("op").GetString(), c.GetProperty("args"));
                        }
                        catch (Exception ex) { err = ex.GetType().Name; }
                        finally { if (t.HasStarted()) t.RollBack(); }
                    }
                    rec["ok"] = err == null;
                    if (err != null) { rec["error"] = err; rec["out"] = new Dictionary<string, object>(); }
                    else rec["out"] = outd;
                    rec["ms"] = sw.ElapsedMilliseconds;
                    w.WriteLine(JsonSerializer.Serialize(rec));
                    w.Flush();
                }
            }
        }

        static double D(JsonElement a, string k) { return a.GetProperty(k).GetDouble(); }

        static Wall MakeWall(Document doc, Level lv, Curve c, double hM)
        {
            var typeId = doc.GetDefaultElementTypeId(ElementTypeGroup.WallType);
            if (typeId == ElementId.InvalidElementId) throw new InvalidOperationException("NoWallType");
            var wall = Wall.Create(doc, c, typeId, lv.Id, M(hM), 0, false, false);
            return wall;
        }

        static void WallStats(Document doc, Wall w, Dictionary<string, object> o, bool add)
        {
            doc.Regenerate();
            double area = w.get_Parameter(BuiltInParameter.HOST_AREA_COMPUTED).AsDouble();
            double vol = w.get_Parameter(BuiltInParameter.HOST_VOLUME_COMPUTED).AsDouble();
            int faces = 0, edges = 0; double sv = 0;
            var ge = w.get_Geometry(new Options { DetailLevel = ViewDetailLevel.Fine });
            foreach (var g in ge) { var s = g as Solid; if (s != null && s.Volume > 1e-12) { faces += s.Faces.Size; edges += s.Edges.Size; sv += s.Volume; } }
            Acc(o, "area_sqft_total", area, add); Acc(o, "volume_cuft_total", vol, add); Acc(o, "solid_volume_cuft_total", sv, add); Acc(o, "faces_total", faces, add);
        }

        static void Acc(Dictionary<string, object> o, string k, double v, bool add)
        {
            o[k] = add && o.ContainsKey(k) ? Convert.ToDouble(o[k]) + v : v;
        }

        static Dictionary<string, object> Exec(Autodesk.Revit.ApplicationServices.Application app, Document doc, Level lv, string op, JsonElement a)
        {
            var o = new Dictionary<string, object>();
            switch (op)
            {
                case "convert":
                    o["value"] = UnitUtils.Convert(D(a, "value"), Unit(a.GetProperty("from").GetString()), Unit(a.GetProperty("to").GetString()));
                    return o;
                case "format_roundtrip":
                {
                    var units = doc.GetUnits();
                    var fo = new FormatOptions(UnitTypeId.Meters);
                    fo.Accuracy = Math.Pow(10, -(int)D(a, "accuracy"));
                    units.SetFormatOptions(SpecTypeId.Length, fo);
                    double ft = M(D(a, "value_m"));
                    string s = UnitFormatUtils.Format(units, SpecTypeId.Length, ft, false);
                    double back;
                    bool ok = UnitFormatUtils.TryParse(units, SpecTypeId.Length, s, out back);
                    o["roundtrip_ft"] = ok ? back : -1.0;
                    o["str_len"] = s.Length;
                    return o;
                }
                case "read_tolerances":
                    o["short_curve_tol_ft"] = app.ShortCurveTolerance; o["vertex_tol_ft"] = app.VertexTolerance; o["angle_tol_rad"] = app.AngleTolerance;
                    return o;
                case "wall_straight":
                case "wall_straight_angle":
                case "wall_arc":
                {
                    Curve c;
                    double h = D(a, "height_m");
                    if (op == "wall_arc")
                    {
                        double R = M(D(a, "radius_m")), sw = D(a, "sweep_deg") * Math.PI / 180.0;
                        c = Arc.Create(new XYZ(R, 0, 0), new XYZ(R * Math.Cos(sw), R * Math.Sin(sw), 0), new XYZ(R * Math.Cos(sw / 2), R * Math.Sin(sw / 2), 0));
                    }
                    else
                    {
                        double ang = op == "wall_straight" ? 0 : D(a, "angle_deg") * Math.PI / 180.0;
                        double L = M(D(a, "length_m"));
                        c = Line.CreateBound(XYZ.Zero, new XYZ(L * Math.Cos(ang), L * Math.Sin(ang), 0));
                    }
                    var w = MakeWall(doc, lv, c, h);
                    doc.Regenerate();
                    o["length_ft"] = c.Length;
                    o["height_ft"] = w.get_Parameter(BuiltInParameter.WALL_USER_HEIGHT_PARAM).AsDouble();
                    o["area_sqft"] = w.get_Parameter(BuiltInParameter.HOST_AREA_COMPUTED).AsDouble();
                    o["volume_cuft"] = w.get_Parameter(BuiltInParameter.HOST_VOLUME_COMPUTED).AsDouble();
                    int faces = 0, edges = 0; double sv = 0;
                    foreach (var g in w.get_Geometry(new Options { DetailLevel = ViewDetailLevel.Fine })) { var s = g as Solid; if (s != null && s.Volume > 1e-12) { faces += s.Faces.Size; edges += s.Edges.Size; sv += s.Volume; } }
                    o["faces"] = faces; o["edges"] = edges; o["solid_volume_cuft"] = sv;
                    return o;
                }
                case "walls_room_rect":
                case "walls_corner":
                case "walls_t_junction":
                case "walls_cross":
                {
                    double h = D(a, "height_m");
                    var lines = new List<Line>();
                    if (op == "walls_room_rect")
                    {
                        double w = M(D(a, "w_m")), hh = M(D(a, "h_m"));
                        var p = new[] { new XYZ(0, 0, 0), new XYZ(w, 0, 0), new XYZ(w, hh, 0), new XYZ(0, hh, 0) };
                        for (int i = 0; i < 4; i++) lines.Add(Line.CreateBound(p[i], p[(i + 1) % 4]));
                    }
                    else if (op == "walls_corner")
                    {
                        double A = M(D(a, "a_m")), B = M(D(a, "b_m")), ang = D(a, "angle_deg") * Math.PI / 180.0;
                        var p1 = new XYZ(A, 0, 0);
                        lines.Add(Line.CreateBound(XYZ.Zero, p1)); lines.Add(Line.CreateBound(p1, p1 + new XYZ(B * Math.Cos(ang), B * Math.Sin(ang), 0)));
                    }
                    else if (op == "walls_t_junction")
                    {
                        double A = M(D(a, "a_m")), B = M(D(a, "b_m"));
                        lines.Add(Line.CreateBound(XYZ.Zero, new XYZ(A, 0, 0))); lines.Add(Line.CreateBound(new XYZ(A / 2, 0, 0), new XYZ(A / 2, B, 0)));
                    }
                    else
                    {
                        double A = M(D(a, "a_m")), B = M(D(a, "b_m"));
                        lines.Add(Line.CreateBound(new XYZ(-A / 2, 0, 0), new XYZ(A / 2, 0, 0))); lines.Add(Line.CreateBound(new XYZ(0, -B / 2, 0), new XYZ(0, B / 2, 0)));
                    }
                    var walls = lines.Select(l => MakeWall(doc, lv, l, h)).ToList();
                    doc.Regenerate();
                    o["walls"] = walls.Count;
                    bool first = true;
                    foreach (var w in walls) { WallStats(doc, w, o, !first); first = false; }
                    return o;
                }
                case "floor_poly":
                {
                    var pts = a.GetProperty("poly_m").EnumerateArray().Select(p => new XYZ(M(p[0].GetDouble()), M(p[1].GetDouble()), 0)).ToList();
                    var loop = new CurveLoop();
                    for (int i = 0; i < pts.Count; i++) loop.Append(Line.CreateBound(pts[i], pts[(i + 1) % pts.Count]));
                    var typeId = doc.GetDefaultElementTypeId(ElementTypeGroup.FloorType);
                    if (typeId == ElementId.InvalidElementId) throw new InvalidOperationException("NoFloorType");
                    var f = Floor.Create(doc, new List<CurveLoop> { loop }, typeId, lv.Id);
                    doc.Regenerate();
                    o["area_sqft"] = f.get_Parameter(BuiltInParameter.HOST_AREA_COMPUTED).AsDouble();
                    o["volume_cuft"] = f.get_Parameter(BuiltInParameter.HOST_VOLUME_COMPUTED).AsDouble();
                    o["perimeter_ft"] = f.get_Parameter(BuiltInParameter.HOST_PERIMETER_COMPUTED).AsDouble();
                    int faces = 0, edges = 0;
                    foreach (var g in f.get_Geometry(new Options { DetailLevel = ViewDetailLevel.Fine })) { var s = g as Solid; if (s != null && s.Volume > 1e-12) { faces += s.Faces.Size; edges += s.Edges.Size; } }
                    o["faces"] = faces; o["edges"] = edges;
                    return o;
                }
                case "room_in_walls":
                {
                    double w = M(D(a, "w_m")), hh = M(D(a, "h_m")), h = D(a, "height_m");
                    var p = new[] { new XYZ(0, 0, 0), new XYZ(w, 0, 0), new XYZ(w, hh, 0), new XYZ(0, hh, 0) };
                    for (int i = 0; i < 4; i++) MakeWall(doc, lv, Line.CreateBound(p[i], p[(i + 1) % 4]), h);
                    doc.Regenerate();
                    var room = doc.Create.NewRoom(lv, new UV(w / 2, hh / 2));
                    doc.Regenerate();
                    o["area_sqft"] = room.Area; o["perimeter_ft"] = room.Perimeter;
                    var vp = room.get_Parameter(BuiltInParameter.ROOM_VOLUME);
                    o["volume_cuft"] = vp != null ? vp.AsDouble() : 0.0;
                    o["count"] = 1;
                    return o;
                }
            }
            throw new NotSupportedException("UnknownOp");
        }
    }
}
