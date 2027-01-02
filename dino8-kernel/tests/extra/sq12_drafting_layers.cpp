// SQ12 drafting: the layer overrides of a reference drawing and VISRETAIN (D8-AUTOCAD-LAYER-0025), kernel header cad2d_sq12_layers.h and the
// variable table of cad2d_sysvars.h. Expected values are worked out by hand in the comment above the test; none is read back from the code
// under test.
#include <map>
#include <string>

#include "dino8/kernel/cad2d_sq12_layers.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace s12 = dino8::kernel::cad2d::sq12;
using s12::LayerOverride;
using s12::LayerProps;

LayerProps P(bool vis, const char* color, const char* lt, int lw, const char* ps, const char* desc) {
  LayerProps p;
  p.visible = vis;
  p.color = color;
  p.linetype = lt;
  p.lineweight = lw;
  p.plotstyle = ps;
  p.description = desc;
  return p;
}
bool Is(const s12::XrefLayers& x, const char* layer, bool vis, const char* color, const char* lt, int lw, const char* ps, const char* desc) {
  LayerProps e;
  if (!x.Effective(layer, e)) return false;
  return e.visible == vis && e.color == color && e.linetype == lt && e.lineweight == lw && e.plotstyle == ps && e.description == desc;
}

// D8-AUTOCAD-LAYER-0025 (narrowed): the five properties of a layer from a reference drawing (visibility, colour, linetype, lineweight, plot style)
// can be overridden in the host; with VISRETAIN 1 the overrides are stored in the host drawing and stay when the reference is reloaded, with 0 they
// are not stored and a reload takes every property from the reference again; layer descriptions are kept. VISRETAIN accepts 0 and 1.
// Reference version 1: WALL (visible, colour 1, CONTINUOUS, lineweight 25, "Normal", description "xref walls"), DOOR (colour 3, lineweight 18).
// Host overrides WALL: colour 5, visible off, lineweight 50 -> WALL shows colour 5, off, 50, linetype CONTINUOUS and plot style Normal from the
// reference. Reference version 2: WALL has colour 2, linetype HIDDEN, lineweight 30, plot style "Dark"; DOOR is gone; WINDOW is new.
//  VISRETAIN 1 after the reload: WALL colour 5 (override), off (override), lineweight 50 (override), linetype HIDDEN and plot style Dark (from the reference).
//  VISRETAIN 0 after the reload: WALL colour 2, visible, lineweight 30, HIDDEN, Dark: all from the reference.
//  DOOR is gone in both cases and its override does not come back when a version 3 has a DOOR again; WINDOW has the reference's values.
// The description set in the host ("Walls (host)") stays through the reload in both cases; a layer without one shows the reference's description.
D8_EXTRA_TEST(Sq12DraftingXrefLayerOverrides) {
  const std::map<std::string, LayerProps> v1 = {{"WALL", P(true, "1", "CONTINUOUS", 25, "Normal", "xref walls")}, {"DOOR", P(true, "3", "CONTINUOUS", 18, "Normal", "xref doors")}};
  const std::map<std::string, LayerProps> v2 = {{"WALL", P(true, "2", "HIDDEN", 30, "Dark", "walls v2")}, {"WINDOW", P(true, "4", "CONTINUOUS", 13, "Normal", "windows")}};
  const std::map<std::string, LayerProps> v3 = {{"WALL", P(true, "2", "HIDDEN", 30, "Dark", "walls v2")}, {"DOOR", P(true, "6", "CONTINUOUS", 18, "Normal", "doors v3")}};

  c2::sv::Store s(false);
  d8test::Check(s.SetText("VISRETAIN", "0") == c2::sv::Res::Ok && s.SetText("VISRETAIN", "1") == c2::sv::Res::Ok && s.SetText("VISRETAIN", "2") != c2::sv::Res::Ok && s.SetText("VISRETAIN", "-1") != c2::sv::Res::Ok && s.SetText("VISRETAIN", "yes") != c2::sv::Res::Ok && s.Num("VISRETAIN") == 1,
                "VISRETAIN accepts 0 and 1 only");
  for (int retain = 1; retain >= 0; --retain) {
    s.SetText("VISRETAIN", retain ? "1" : "0");
    s12::XrefLayers x;
    x.Attach(v1);
    d8test::Check(Is(x, "WALL", true, "1", "CONTINUOUS", 25, "Normal", "xref walls") && Is(x, "DOOR", true, "3", "CONTINUOUS", 18, "Normal", "xref doors"), "attached: every layer shows the reference's values");
    LayerOverride o;
    o.color = "5";
    o.visible = false;
    o.lineweight = 50;
    d8test::Check(x.SetOverride("WALL", o) && !x.SetOverride("NOSUCH", o), "overriding a layer the reference has works, one it does not have is refused");
    LayerOverride od;
    od.color = "9";
    d8test::Check(x.SetOverride("DOOR", od) && Is(x, "DOOR", true, "9", "CONTINUOUS", 18, "Normal", "xref doors"), "DOOR is overridden to colour 9 as well (it disappears with version 2)");
    d8test::Check(Is(x, "WALL", false, "5", "CONTINUOUS", 50, "Normal", "xref walls") && Is(x, "DOOR", true, "9", "CONTINUOUS", 18, "Normal", "xref doors"), "WALL shows the overrides, its other properties and the other layer are unchanged");
    d8test::Check(x.SetDescription("WALL", "Walls (host)") && !x.SetDescription("NOSUCH", "x") && Is(x, "WALL", false, "5", "CONTINUOUS", 50, "Normal", "Walls (host)"), "a description set in the host shows");
    const std::map<std::string, LayerOverride> rec = x.HostRecord(s);
    d8test::Check(retain ? (rec.size() == 2 && rec.count("DOOR") && rec.at("DOOR").color == "9" && rec.count("WALL") && rec.at("WALL").color == "5" && rec.at("WALL").lineweight == 50 && rec.at("WALL").visible == false && !rec.at("WALL").linetype) : rec.empty(),
                  retain ? "VISRETAIN 1: the host drawing stores the overrides" : "VISRETAIN 0: the host drawing stores no overrides");
    const std::map<std::string, std::string> desc = x.HostDescriptions();
    d8test::Check(desc.size() == 1 && desc.at("WALL") == "Walls (host)", "the description is stored in either case");
    // the reference file changes on disk
    x.Reload(v2, s);
    if (retain) {
      d8test::Check(Is(x, "WALL", false, "5", "HIDDEN", 50, "Dark", "Walls (host)"), "VISRETAIN 1 after the reload: colour, visibility and lineweight stay as overridden, linetype and plot style follow the reference");
    } else {
      d8test::Check(Is(x, "WALL", true, "2", "HIDDEN", 30, "Dark", "Walls (host)"), "VISRETAIN 0 after the reload: everything from the reference, the host description kept");
    }
    LayerProps gone;
    d8test::Check(!x.Effective("DOOR", gone) && Is(x, "WINDOW", true, "4", "CONTINUOUS", 13, "Normal", "windows"), "DOOR is gone, WINDOW has the reference's values and its description");
    x.Reload(v3, s);
    d8test::Check(Is(x, "DOOR", true, "6", "CONTINUOUS", 18, "Normal", "doors v3"), "a DOOR that is back has no override from before");
    d8test::Check(!x.Effective("WINDOW", gone) && (retain ? Is(x, "WALL", false, "5", "HIDDEN", 50, "Dark", "Walls (host)") : Is(x, "WALL", true, "2", "HIDDEN", 30, "Dark", "Walls (host)")), "WINDOW is gone again and WALL is as after the first reload");
  }
  // every one of the five properties can be overridden on its own
  s.SetText("VISRETAIN", "1");
  {
    struct One { const char* what; LayerOverride o; bool vis; const char* color; const char* lt; int lw; const char* ps; };
    One ones[5];
    ones[0] = {"visibility", {}, false, "1", "CONTINUOUS", 25, "Normal"};
    ones[0].o.visible = false;
    ones[1] = {"colour", {}, true, "9", "CONTINUOUS", 25, "Normal"};
    ones[1].o.color = "9";
    ones[2] = {"linetype", {}, true, "1", "DASHED", 25, "Normal"};
    ones[2].o.linetype = "DASHED";
    ones[3] = {"lineweight", {}, true, "1", "CONTINUOUS", 70, "Normal"};
    ones[3].o.lineweight = 70;
    ones[4] = {"plot style", {}, true, "1", "CONTINUOUS", 25, "Gray"};
    ones[4].o.plotstyle = "Gray";
    for (const One& one : ones) {
      s12::XrefLayers x;
      x.Attach(v1);
      x.SetOverride("WALL", one.o);
      d8test::Check(Is(x, "WALL", one.vis, one.color, one.lt, one.lw, one.ps, "xref walls") && Is(x, "DOOR", true, "3", "CONTINUOUS", 18, "Normal", "xref doors"), (std::string("only the ") + one.what + " of WALL is overridden").c_str());
      x.Reload(v1, s);
      d8test::Check(Is(x, "WALL", one.vis, one.color, one.lt, one.lw, one.ps, "xref walls"), (std::string("the ") + one.what + " override survives a reload with VISRETAIN 1").c_str());
    }
  }
  // a second override of the same property replaces the first, an override of another property adds to it
  {
    s12::XrefLayers x;
    x.Attach(v1);
    LayerOverride a, b;
    a.color = "5";
    a.lineweight = 40;
    b.color = "6";
    b.linetype = "DASHED";
    x.SetOverride("WALL", a);
    x.SetOverride("WALL", b);
    d8test::Check(Is(x, "WALL", true, "6", "DASHED", 40, "Normal", "xref walls"), "a later colour replaces the earlier one, the linetype override is added and the earlier lineweight override stays");
  }
  // restoring what the host drawing stored
  {
    s12::XrefLayers x;
    x.Attach(v1);
    LayerOverride o;
    o.color = "5";
    x.SetOverride("DOOR", o);
    x.SetDescription("DOOR", "Doors (host)");
    s.SetText("VISRETAIN", "1");
    const std::map<std::string, LayerOverride> rec = x.HostRecord(s);
    const std::map<std::string, std::string> desc = x.HostDescriptions();
    s12::XrefLayers y;
    y.Attach(v1);
    y.RestoreHost(rec);
    y.RestoreDescriptions(desc);
    d8test::Check(Is(y, "DOOR", true, "5", "CONTINUOUS", 18, "Normal", "Doors (host)") && Is(y, "WALL", true, "1", "CONTINUOUS", 25, "Normal", "xref walls"), "reopening the host drawing with VISRETAIN 1 brings the override and description back");
    s.SetText("VISRETAIN", "0");
    s12::XrefLayers z;
    z.Attach(v1);
    z.RestoreHost(x.HostRecord(s));
    z.RestoreDescriptions(x.HostDescriptions());
    d8test::Check(Is(z, "DOOR", true, "3", "CONTINUOUS", 18, "Normal", "Doors (host)"), "with VISRETAIN 0 only the description comes back");
    // records for layers the reference no longer has are ignored
    s12::XrefLayers w;
    w.Attach(v2);
    w.RestoreHost(rec);
    w.RestoreDescriptions(desc);
    LayerProps none;
    d8test::Check(!w.Effective("DOOR", none) && Is(w, "WALL", true, "2", "HIDDEN", 30, "Dark", "walls v2"), "a stored override of a layer that is not in the reference is ignored");
    LayerOverride empty;
    std::map<std::string, LayerOverride> er = {{"WALL", empty}, {"NOSUCH", LayerOverride()}};
    er["NOSUCH"].color = "1";
    w.RestoreHost(er);
    s.SetText("VISRETAIN", "1");
    d8test::Check(Is(w, "WALL", true, "2", "HIDDEN", 30, "Dark", "walls v2") && w.HostRecord(s).empty(), "an empty record and a record for a layer that is not there are not kept");
  }
  // restoring a record replaces what was overridden before; restoring each single property
  {
    s.SetText("VISRETAIN", "1");
    s12::XrefLayers x;
    x.Attach(v1);
    LayerOverride o;
    o.color = "5";
    x.SetOverride("WALL", o);
    x.SetDescription("WALL", "host");
    LayerOverride only_door;
    only_door.color = "8";
    x.RestoreHost({{"DOOR", only_door}});
    x.RestoreDescriptions({});
    d8test::Check(Is(x, "WALL", true, "1", "CONTINUOUS", 25, "Normal", "xref walls") && Is(x, "DOOR", true, "8", "CONTINUOUS", 18, "Normal", "xref doors"), "a restored record replaces the earlier overrides and descriptions");
    struct One { LayerOverride o; bool vis; const char* color; const char* lt; int lw; const char* ps; };
    One ones[5];
    ones[0].o.visible = false; ones[0].vis = false; ones[0].color = "1"; ones[0].lt = "CONTINUOUS"; ones[0].lw = 25; ones[0].ps = "Normal";
    ones[1].o.color = "9"; ones[1].vis = true; ones[1].color = "9"; ones[1].lt = "CONTINUOUS"; ones[1].lw = 25; ones[1].ps = "Normal";
    ones[2].o.linetype = "DASHED"; ones[2].vis = true; ones[2].color = "1"; ones[2].lt = "DASHED"; ones[2].lw = 25; ones[2].ps = "Normal";
    ones[3].o.lineweight = 70; ones[3].vis = true; ones[3].color = "1"; ones[3].lt = "CONTINUOUS"; ones[3].lw = 70; ones[3].ps = "Normal";
    ones[4].o.plotstyle = "Gray"; ones[4].vis = true; ones[4].color = "1"; ones[4].lt = "CONTINUOUS"; ones[4].lw = 25; ones[4].ps = "Gray";
    for (const One& one : ones) {
      s12::XrefLayers y;
      y.Attach(v1);
      y.RestoreHost({{"WALL", one.o}});
      d8test::Check(Is(y, "WALL", one.vis, one.color, one.lt, one.lw, one.ps, "xref walls") && y.HostRecord(s).size() == 1, "a stored record with one property is restored and kept");
    }
    // attaching another reference drops overrides and descriptions
    s12::XrefLayers z;
    z.Attach(v1);
    z.SetOverride("WALL", o);
    z.SetDescription("WALL", "host");
    z.Attach(v2);
    d8test::Check(Is(z, "WALL", true, "2", "HIDDEN", 30, "Dark", "walls v2") && z.HostRecord(s).empty() && z.HostDescriptions().empty(), "attaching a reference starts without overrides and descriptions");
  }
}

}  // namespace
