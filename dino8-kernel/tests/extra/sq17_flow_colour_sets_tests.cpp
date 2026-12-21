// Squad "flow", wave 17: colour splitting (Split ARGB, Split AHSL), tree merging (Merge 3, Merge 8), Sort List and a signed angle about an axis.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again.
// Every expected value is a hand-worked closed form (written next to it) or a published conversion applied by hand; nothing is read back from the component.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

Value Col(double r, double g, double b, double a = 1) { return Value::ColourV(Colour{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b), static_cast<float>(a)}); }
bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
constexpr double kPi = 3.14159265358979323846;

Tree TreeOf(const std::vector<std::pair<std::vector<int>, std::vector<std::string>>>& bs) {
  Tree t;
  for (const auto& b : bs)
    for (const std::string& s : b.second) t.Add(T(s), b.first);
  return t;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0008 Split ARGB (Display > Colour): split a colour into alpha, red, green and blue channels.
// Clauses: (1) the ports: Colour in; Alpha, Red, Green, Blue out, all numbers, in Display > Colour; (2) each channel is the stored fraction times 255 rounded to the nearest whole number, halves away from zero:
// red (1,0,0,1) -> A 255, R 255, G 0, B 0; (0.5 -> 127.5 -> 128; the float just below one half, 0.49999997 -> 127.49999 -> 127; 0.25 -> 63.75 -> 64; 0.75 -> 191.25 -> 191);
// (3) a colour made from whole channels k / 255 splits back into k for every k in 0..255, in every channel (256 colours, the round trip, exact);
// (4) channels outside 0..1 are clamped first (-0.5 -> 0, 1.5 -> 255, alpha 2 -> 255, alpha -1 -> 0); (5) a channel that is not a number and an input that is not a colour are flagged with no output;
// (6) the default input is opaque black: 255, 0, 0, 0; (7) the numbers are whole numbers (no fraction) and the result is the same after the .dflow save and load; (8) a list of colours gives lists in order.
D8_EXTRA_TEST(Sq17FlowSplitArgbGivesTheWholeNumberChannels) {
  Chk(InPalette("Split ARGB", "Display", "Colour"), "Split ARGB is in the palette under Display > Colour");
  Chk(Palette("Split ARGB") && PortSignature(Palette("Split ARGB")->inputs) == "Colour:Colour:item" &&
          PortSignature(Palette("Split ARGB")->outputs) == "Alpha:Number:item, Red:Number:item, Green:Number:item, Blue:Number:item",
      "Split ARGB: the ports, in order, with their kinds");
  struct Row { const char* name; double r, g, b, a; double wa, wr, wg, wb; };
  const Row rows[] = {
      {"red", 1, 0, 0, 1, 255, 255, 0, 0},
      {"green", 0, 1, 0, 1, 255, 0, 255, 0},
      {"blue", 0, 0, 1, 1, 255, 0, 0, 255},
      {"black transparent", 0, 0, 0, 0, 0, 0, 0, 0},
      {"half in every channel", 0.5, 0.5, 0.5, 0.5, 128, 128, 128, 128},
      {"quarter and three quarters", 0.25, 0.75, 0.25, 0.75, 191, 64, 191, 64},
      {"just below one half", 0.49999997, 0.49999997, 0.49999997, 0.49999997, 127, 127, 127, 127},
      {"above range", 1.5, -0.5, 2, 2, 255, 255, 0, 255},
      {"below range alpha", 0.5, 0.5, 0.5, -1, 0, 128, 128, 128},
      {"mixed", 1, 0.25, 0.5, 0.75, 191, 255, 64, 128},
  };
  for (const Row& w : rows) {
    Rig r("Split ARGB");
    if (!r.node) { Chk(false, "Split ARGB can be added to a graph"); return; }
    r.Set(0, Col(w.r, w.g, w.b, w.a));
    BothWays(r, std::string("Split ARGB ") + w.name, [&](Rig& x, const std::string& what) {
      const double want[4] = {w.wa, w.wr, w.wg, w.wb};
      const char* names[4] = {"Alpha", "Red", "Green", "Blue"};
      for (int i = 0; i < 4; ++i) {
        const Value v = x.Item(i);
        Chk(v.kind == Kind::Number && v.num == want[i], what + ": " + names[i] + " " + std::to_string(want[i]) + " (got " + std::to_string(v.num) + ")");
      }
    });
  }
  {
    // (3) every whole channel k / 255 comes back as k, in each of the four channels
    std::vector<Value> cols;
    for (int k = 0; k < 256; ++k) cols.push_back(Col(k / 255.0, (255 - k) / 255.0, (k * 7 % 256) / 255.0, (k * 13 % 256) / 255.0));
    Rig r("Split ARGB");
    r.FeedList(0, cols);
    r.Solve();
    int bad = 0;
    bool sized = r.Items(0).size() == 256 && r.Items(1).size() == 256 && r.Items(2).size() == 256 && r.Items(3).size() == 256;
    for (int k = 0; sized && k < 256; ++k) {
      const size_t i = static_cast<size_t>(k);
      if (r.Num(0, i) != (k * 13 % 256) || r.Num(1, i) != k || r.Num(2, i) != (255 - k) || r.Num(3, i) != (k * 7 % 256)) ++bad;
    }
    Chk(sized && bad == 0, "256 colours of whole channels k / 255 split back into k (alpha 13k mod 256, red k, green 255 - k, blue 7k mod 256) (" + std::to_string(bad) + " differ)");
  }
  {
    Rig d("Split ARGB");
    d.Solve();
    Chk(d.node->error.empty() && d.Num(0) == 255 && d.Num(1) == 0 && d.Num(2) == 0 && d.Num(3) == 0, "the default colour is opaque black: 255, 0, 0, 0");
    Rig l("Split ARGB");
    l.FeedList(0, {Col(1, 0, 0), Col(0, 1, 0), Col(0, 0, 1, 0.5)});
    l.Solve();
    Chk(SameNums(l.Numbers(0), {255, 255, 128}, 0) && SameNums(l.Numbers(1), {255, 0, 0}, 0) && SameNums(l.Numbers(2), {0, 255, 0}, 0) && SameNums(l.Numbers(3), {0, 0, 255}, 0),
        "a list of red, green and half-transparent blue gives four channel lists in order (alpha 255, 255, 128)");
  }
  for (int ch = 0; ch < 4; ++ch) {
    double c4[4] = {0.5, 0.5, 0.5, 0.5};
    c4[ch] = std::nan("");
    Rig r("Split ARGB");
    r.Set(0, Col(c4[0], c4[1], c4[2], c4[3]));
    r.Solve();
    Chk(Flagged(r), "a not-a-number in channel " + std::to_string(ch) + " is flagged, no output");
  }
  {
    Rig r("Split ARGB");
    r.Set(0, T("abc"));
    r.Solve();
    Chk(Flagged(r), "text that is not a colour is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0007 Split AHSL (Display > Colour): split a colour into alpha, hue, saturation and lightness (each 0 to 1).
// Clauses: (1) ports: Colour in; Alpha, Hue, Saturation, Lightness out, numbers, Display > Colour; (2) the standard HSL conversion (L = (max + min) / 2, S = (max - min) / (1 - |2L - 1|), hue = wheel position / 360 degrees),
// worked by hand for red (0, 1, 1/2), yellow (1/6, 1, 1/2), green (1/3, 1, 1/2), cyan (1/2, 1, 1/2), blue (2/3, 1, 1/2), magenta (5/6, 1, 1/2), white (0, 0, 1), black (0, 0, 0), mid grey (0, 0, 1/2),
// (0.5, 0.25, 0.75) -> (3/4, 1/2, 1/2), (0.75, 0.5, 0.25) -> (1/12, 1/2, 1/2), (0.25, 0, 0) -> (0, 1, 1/8), (1, 0.75, 0.75) -> (0, 1, 7/8), (1, 0, 0.5) -> (11/12, 1, 1/2), (0.25, 1, 0.5) -> (7/18, 1, 5/8), (0, 0.5, 1) -> (7/12, 1, 1/2);
// (3) alpha is the colour's opacity, clamped to 0..1; channels outside 0..1 are clamped first; (4) a grey has hue 0 and saturation 0; (5) the node undoes Colour HSL on a grid (to 1e-6, single-precision channels);
// (6) not-a-number and a non-colour are flagged; (7) the default input is opaque black (1, 0, 0, 0); (8) the same after .dflow save and load; exact to 1e-12 for the hand-worked colours.
D8_EXTRA_TEST(Sq17FlowSplitAhslIsTheStandardHslConversion) {
  Chk(InPalette("Split AHSL", "Display", "Colour"), "Split AHSL is in the palette under Display > Colour");
  Chk(Palette("Split AHSL") && PortSignature(Palette("Split AHSL")->inputs) == "Colour:Colour:item" &&
          PortSignature(Palette("Split AHSL")->outputs) == "Alpha:Number:item, Hue:Number:item, Saturation:Number:item, Lightness:Number:item",
      "Split AHSL: the ports, in order, with their kinds");
  struct Row { const char* name; double r, g, b, a; double wa, wh, ws, wl; };
  const Row rows[] = {
      {"red", 1, 0, 0, 1, 1, 0, 1, 0.5},
      {"yellow", 1, 1, 0, 1, 1, 1.0 / 6, 1, 0.5},
      {"green", 0, 1, 0, 1, 1, 1.0 / 3, 1, 0.5},
      {"cyan", 0, 1, 1, 1, 1, 0.5, 1, 0.5},
      {"blue", 0, 0, 1, 1, 1, 2.0 / 3, 1, 0.5},
      {"magenta", 1, 0, 1, 1, 1, 5.0 / 6, 1, 0.5},
      {"white", 1, 1, 1, 1, 1, 0, 0, 1},
      {"black", 0, 0, 0, 1, 1, 0, 0, 0},
      {"mid grey", 0.5, 0.5, 0.5, 1, 1, 0, 0, 0.5},
      {"violet", 0.5, 0.25, 0.75, 1, 1, 0.75, 0.5, 0.5},
      {"orange-ish", 0.75, 0.5, 0.25, 1, 1, 1.0 / 12, 0.5, 0.5},
      {"dark red", 0.25, 0, 0, 1, 1, 0, 1, 0.125},
      {"light red", 1, 0.75, 0.75, 1, 1, 0, 1, 0.875},
      {"rose (hue wraps below 0)", 1, 0, 0.5, 1, 1, 11.0 / 12, 1, 0.5},
      {"spring", 0.25, 1, 0.5, 1, 1, 7.0 / 18, 1, 0.625},
      {"azure", 0, 0.5, 1, 1, 1, 7.0 / 12, 1, 0.5},
      {"alpha kept", 1, 0, 0, 0.25, 0.25, 0, 1, 0.5},
      {"above range clamps to white", 2, 3, 1.5, 1, 1, 0, 0, 1},
      {"below range clamps to black", -1, -2, -0.5, 1, 1, 0, 0, 0},
      {"clamped red", 1.5, -0.5, 0, 1, 1, 0, 1, 0.5},
      {"alpha above range", 1, 0, 0, 2, 1, 0, 1, 0.5},
      {"alpha below range", 1, 0, 0, -1, 0, 0, 1, 0.5},
  };
  for (const Row& w : rows) {
    Rig r("Split AHSL");
    if (!r.node) { Chk(false, "Split AHSL can be added to a graph"); return; }
    r.Set(0, Col(w.r, w.g, w.b, w.a));
    BothWays(r, std::string("Split AHSL ") + w.name, [&](Rig& x, const std::string& what) {
      const double want[4] = {w.wa, w.wh, w.ws, w.wl};
      const char* names[4] = {"Alpha", "Hue", "Saturation", "Lightness"};
      for (int i = 0; i < 4; ++i) {
        const Value v = x.Item(i);
        Chk(v.kind == Kind::Number && Near(v.num, want[i], 1e-12), what + ": " + names[i] + " " + std::to_string(want[i]) + " (got " + std::to_string(v.num) + ")");
      }
    });
  }
  {
    // (5) the round trip with Colour HSL on a grid of hue, saturation and lightness whose chroma is at least 1/4
    std::vector<Value> cols;
    std::vector<std::vector<double>> hsl;
    for (int hi = 0; hi < 12; ++hi)
      for (double s : {0.5, 0.75, 1.0})
        for (double l : {0.375, 0.5, 0.625}) {
          Rig mk("Colour HSL");
          mk.Set(0, N(hi / 12.0)); mk.Set(1, N(s)); mk.Set(2, N(l)); mk.Set(3, N(1));
          mk.Solve();
          cols.push_back(mk.Item(0));
          hsl.push_back({hi / 12.0, s, l});
        }
    Rig r("Split AHSL");
    r.FeedList(0, cols);
    r.Solve();
    int bad = 0;
    const bool sized = r.Items(1).size() == cols.size();
    for (size_t i = 0; sized && i < cols.size(); ++i)
      if (!Near(r.Num(1, i), hsl[i][0], 1e-6) || !Near(r.Num(2, i), hsl[i][1], 1e-6) || !Near(r.Num(3, i), hsl[i][2], 1e-6)) ++bad;
    Chk(sized && bad == 0, "108 colours made by Colour HSL split back into their hue, saturation and lightness within 1e-6 (" + std::to_string(bad) + " differ)");
  }
  {
    Rig d("Split AHSL");
    d.Solve();
    Chk(d.node->error.empty() && d.Num(0) == 1 && d.Num(1) == 0 && d.Num(2) == 0 && d.Num(3) == 0, "the default colour is opaque black: alpha 1, hue 0, saturation 0, lightness 0");
    Rig l("Split AHSL");
    l.FeedList(0, {Col(1, 0, 0), Col(0, 0, 1), Col(1, 1, 1)});
    l.Solve();
    Chk(SameNums(l.Numbers(1), {0, 2.0 / 3, 0}, 1e-12) && SameNums(l.Numbers(2), {1, 1, 0}, 1e-12) && SameNums(l.Numbers(3), {0.5, 0.5, 1}, 1e-12), "a list of red, blue and white gives hue, saturation, lightness lists in order");
  }
  for (int ch = 0; ch < 4; ++ch) {
    double c4[4] = {0.5, 0.25, 0.5, 0.5};
    c4[ch] = std::nan("");
    Rig r("Split AHSL");
    r.Set(0, Col(c4[0], c4[1], c4[2], c4[3]));
    r.Solve();
    Chk(Flagged(r), "a not-a-number in channel " + std::to_string(ch) + " is flagged, no output");
  }
  {
    Rig r("Split AHSL");
    r.Set(0, T("abc"));
    r.Solve();
    Chk(Flagged(r), "text that is not a colour is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0090 Merge 3 (Sets > Tree): merge three inputs into one list or tree.
// Clauses: (1) three optional tree inputs A, B, C (kind any), one output Result, in Sets > Tree; (2) lists: A = [a1, a2], B = [b1], C = [c1, c2, c3] give [a1, a2, b1, c1, c2, c3] in one branch {0}; the order of the wires matters
// (A = [b1], B = [a1] gives [b1, a1]); (3) trees: branches with the same path are joined, A's items first: A {0}[a], {1}[b]; B {1}[c], {2}[d]; C {0}[e] give {0}[a,e];{1}[b,c];{2}[d] (branches in the order their paths first appear);
// deeper paths {0;1} and {0;0} stay apart; (4) an unconnected input adds nothing (only A and C connected: A then C; only C connected: C); nothing connected gives nothing; (5) items keep their kind (numbers, text, points) and are not changed; a branch with no items adds nothing and does not stop the merge of the branches and inputs after it ({0}[a], an empty {1}, {2}[b] on A, an empty branch on B, {2}[c] and {3}[d] on C give {0}[a];{2}[b,c];{3}[d]);
// (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq17FlowMerge3JoinsListsAndTreesByPath) {
  Chk(InPalette("Merge 3", "Sets", "Tree"), "Merge 3 is in the palette under Sets > Tree");
  Chk(Palette("Merge 3") && PortSignature(Palette("Merge 3")->inputs) == "A:Any:tree, B:Any:tree, C:Any:tree" && PortSignature(Palette("Merge 3")->outputs) == "Result:Any:item", "Merge 3: the ports, in order, with their kinds");
  {
    Rig r("Merge 3");
    if (!r.node) { Chk(false, "Merge 3 can be added to a graph"); return; }
    r.Feed(0, TreeOf({{{0}, {"a1", "a2"}}}));
    r.Feed(1, TreeOf({{{0}, {"b1"}}}));
    r.Feed(2, TreeOf({{{0}, {"c1", "c2", "c3"}}}));
    BothWays(r, "Merge 3 of three lists", [&](Rig& x, const std::string& what) { Chk(Dump(x.Out(0)) == "{0}[a1,a2,b1,c1,c2,c3]", what + ": {0}[a1,a2,b1,c1,c2,c3] (got " + Dump(x.Out(0)) + ")"); });
  }
  {
    Rig r("Merge 3");
    r.Feed(0, TreeOf({{{0}, {"b1"}}}));
    r.Feed(1, TreeOf({{{0}, {"a1"}}}));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[b1,a1]", "the input order, not the content, decides the order: A = [b1], B = [a1] gives [b1, a1] (got " + Dump(r.Out(0)) + ")");
  }
  {
    Rig r("Merge 3");
    r.Feed(0, TreeOf({{{0}, {"a"}}, {{1}, {"b"}}}));
    r.Feed(1, TreeOf({{{1}, {"c"}}, {{2}, {"d"}}}));
    r.Feed(2, TreeOf({{{0}, {"e"}}}));
    BothWays(r, "Merge 3 of three trees", [&](Rig& x, const std::string& what) { Chk(Dump(x.Out(0)) == "{0}[a,e];{1}[b,c];{2}[d]", what + ": {0}[a,e];{1}[b,c];{2}[d] (got " + Dump(x.Out(0)) + ")"); });
  }
  {
    Rig r("Merge 3");
    r.Feed(0, TreeOf({{{0, 1}, {"a"}}, {{0, 0}, {"b"}}}));
    r.Feed(1, TreeOf({{{0, 0}, {"c"}}, {{0}, {"d"}}}));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0;1}[a];{0;0}[b,c];{0}[d]", "deeper paths: {0;1}[a];{0;0}[b,c];{0}[d] (got " + Dump(r.Out(0)) + ")");
  }
  {
    Rig r("Merge 3");
    r.Feed(0, TreeOf({{{0}, {"a1", "a2"}}}));
    r.Feed(2, TreeOf({{{0}, {"c1"}}}));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[a1,a2,c1]", "only A and C connected: [a1, a2, c1] (got " + Dump(r.Out(0)) + ")");
    Rig q("Merge 3");
    q.Feed(2, TreeOf({{{0}, {"c1"}}}));
    q.Solve();
    Chk(Dump(q.Out(0)) == "{0}[c1]", "only C connected: [c1] (got " + Dump(q.Out(0)) + ")");
    Rig z("Merge 3");
    z.Solve();
    Chk(z.Out(0).ItemCount() == 0 && z.node->error.empty(), "nothing connected: no items, no error");
  }
  {
    // a branch with no items adds nothing and does not stop the later branches or inputs from being merged
    Tree a = TreeOf({{{0}, {"a"}}});
    a.branches.push_back(Branch{{1}, {}});
    a.Add(T("b"), {2});
    Tree e;
    e.branches.push_back(Branch{{0}, {}});
    Rig r("Merge 3");
    r.Feed(0, a);
    r.Feed(1, e);
    r.Feed(2, TreeOf({{{2}, {"c"}}, {{3}, {"d"}}}));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[a];{2}[b,c];{3}[d]", "empty branches add nothing and the merge goes on past them: {0}[a];{2}[b,c];{3}[d] (got " + Dump(r.Out(0)) + ")");
  }
  {
    Rig r("Merge 3");
    r.Feed(0, Tree::FromList({N(1.5), N(2)}));
    r.Feed(1, Tree::FromList({T("x"), P(1, 2, 3)}));
    r.Feed(2, Tree::FromList({B(true), V(0, 0, 1)}));
    r.Solve();
    const std::vector<Value> it = r.Items(0);
    Chk(it.size() == 6 && it[0].kind == Kind::Number && it[0].num == 1.5 && it[1].num == 2 && it[2].kind == Kind::Text && it[2].text == "x" && PointIs(it[3], 1, 2, 3) && it[4].kind == Kind::Boolean && it[4].num == 1 && it[5].kind == Kind::Vector && it[5].point.z == 1,
        "numbers, text, a point, a boolean and a vector keep their kind and value in input order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0091 Merge 8 (Sets > Tree): merge up to eight inputs.
// Clauses: (1) eight optional tree inputs A to H (kind any), one output Result, in Sets > Tree; (2) with one item on each of the eight inputs (item k on input k) the result is [1, 2, 3, 4, 5, 6, 7, 8] in order, so every input
// reaches its own place (a pair of inputs mixed up would show); (3) any subset merges in input order: only D, G and B connected give B, D, G; only H gives H; (4) trees: same-path branches join in input order, other paths appear in
// the order they first occur, across all eight inputs: A {0}[a]; C {1}[c]; E {0}[e],{2}[x]; H {1}[h] give {0}[a,e];{1}[c,h];{2}[x]; (5) nothing connected gives nothing; (5b) a branch with no items adds nothing and does not stop the merge of the branches and inputs after it; (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq17FlowMerge8JoinsUpToEightInputs) {
  Chk(InPalette("Merge 8", "Sets", "Tree"), "Merge 8 is in the palette under Sets > Tree");
  Chk(Palette("Merge 8") && PortSignature(Palette("Merge 8")->inputs) == "A:Any:tree, B:Any:tree, C:Any:tree, D:Any:tree, E:Any:tree, F:Any:tree, G:Any:tree, H:Any:tree" && PortSignature(Palette("Merge 8")->outputs) == "Result:Any:item",
      "Merge 8: the ports, in order, with their kinds");
  {
    Rig r("Merge 8");
    if (!r.node) { Chk(false, "Merge 8 can be added to a graph"); return; }
    for (int k = 0; k < 8; ++k) r.Feed(k, TreeOf({{{0}, {std::to_string(k + 1)}}}));
    BothWays(r, "Merge 8 of eight one-item lists", [&](Rig& x, const std::string& what) { Chk(Dump(x.Out(0)) == "{0}[1,2,3,4,5,6,7,8]", what + ": {0}[1,2,3,4,5,6,7,8] (got " + Dump(x.Out(0)) + ")"); });
  }
  {
    Rig r("Merge 8");
    r.Feed(3, TreeOf({{{0}, {"d1", "d2"}}}));
    r.Feed(6, TreeOf({{{0}, {"g1"}}}));
    r.Feed(1, TreeOf({{{0}, {"b1"}}}));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[b1,d1,d2,g1]", "only B, D and G connected: [b1, d1, d2, g1] (got " + Dump(r.Out(0)) + ")");
    Rig q("Merge 8");
    q.Feed(7, TreeOf({{{0}, {"h"}}}));
    q.Solve();
    Chk(Dump(q.Out(0)) == "{0}[h]", "only H connected: [h] (got " + Dump(q.Out(0)) + ")");
    Rig z("Merge 8");
    z.Solve();
    Chk(z.Out(0).ItemCount() == 0 && z.node->error.empty(), "nothing connected: no items, no error");
  }
  {
    // a branch with no items adds nothing and does not stop the later branches or inputs from being merged
    Tree a = TreeOf({{{0}, {"a"}}});
    a.branches.push_back(Branch{{1}, {}});
    a.Add(T("b"), {2});
    Tree e;
    e.branches.push_back(Branch{{0}, {}});
    Rig r("Merge 8");
    r.Feed(0, a);
    r.Feed(1, e);
    r.Feed(5, TreeOf({{{2}, {"c"}}, {{3}, {"d"}}}));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[a];{2}[b,c];{3}[d]", "empty branches add nothing and the merge goes on past them: {0}[a];{2}[b,c];{3}[d] (got " + Dump(r.Out(0)) + ")");
  }
  {
    Rig r("Merge 8");
    r.Feed(0, TreeOf({{{0}, {"a"}}}));
    r.Feed(2, TreeOf({{{1}, {"c"}}}));
    r.Feed(4, TreeOf({{{0}, {"e"}}, {{2}, {"x"}}}));
    r.Feed(7, TreeOf({{{1}, {"h"}}}));
    BothWays(r, "Merge 8 of four trees", [&](Rig& x, const std::string& what) { Chk(Dump(x.Out(0)) == "{0}[a,e];{1}[c,h];{2}[x]", what + ": {0}[a,e];{1}[c,h];{2}[x] (got " + Dump(x.Out(0)) + ")"); });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-GEONODE-0249 Sort List: order a list by its keys, carry the values along.
// Clauses: (1) ports: Keys (numbers, list), optional Values (any, list) in; Sorted Keys, Sorted Values out; (2) Keys come out ascending: [3, -1, 2.5, 0, -7.25] -> [-7.25, -1, 0, 2.5, 3], with -inf first and +inf last,
// duplicates kept; (3) Sorted Values holds the value that sat at each key's position: keys [3, 1, 2] with values [c, a, b] give [a, b, c]; (4) equal keys keep their input order (stable): 40 values whose keys are i mod 3 come out
// as the zeros in input order, then the ones, then the twos; (5) no Values gives sorted keys and no values; a Values list shorter than Keys carries the values that exist (keys [2, 1, 0] with values [x, y] give values [y, x]);
// (6) an empty list gives nothing; (7) a key that is not a number or is not-a-number is flagged with no output; (8) the same after .dflow save and load (this node has no typed settings).
D8_EXTRA_TEST(Sq17FlowSortListOrdersByKeyAndKeepsTies) {
  Chk(InPalette("Sort List", "Sets", "List"), "Sort List is in the palette under Sets > List");
  Chk(Palette("Sort List") && PortSignature(Palette("Sort List")->inputs) == "Keys:Number:list, Values:Any:list" && PortSignature(Palette("Sort List")->outputs) == "Sorted Keys:Number:item, Sorted Values:Any:item", "Sort List: the ports, in order, with their kinds");
  {
    Rig r("Sort List");
    if (!r.node) { Chk(false, "Sort List can be added to a graph"); return; }
    r.FeedNums(0, {3, -1, 2.5, 0, -7.25, 2.5});
    BothWays(r, "Sort List of six keys", [&](Rig& x, const std::string& what) { Chk(SameNums(x.Numbers(0), {-7.25, -1, 0, 2.5, 2.5, 3}, 0), what + ": -7.25, -1, 0, 2.5, 2.5, 3"); });
    Rig q("Sort List");
    q.FeedNums(0, {1, HUGE_VAL, -HUGE_VAL, 0});
    q.Solve();
    const std::vector<double> got = q.Numbers(0);
    Chk(got.size() == 4 && got[0] == -HUGE_VAL && got[1] == 0 && got[2] == 1 && got[3] == HUGE_VAL, "infinities sort to the ends: -inf, 0, 1, +inf");
  }
  {
    Rig r("Sort List");
    r.FeedNums(0, {3, 1, 2});
    r.FeedList(1, {T("c"), T("a"), T("b")});
    BothWays(r, "Sort List keys 3,1,2 with values c,a,b", [&](Rig& x, const std::string& what) { Chk(SameNums(x.Numbers(0), {1, 2, 3}, 0) && x.Texts(1) == std::vector<std::string>({"a", "b", "c"}), what + ": keys 1,2,3 values a,b,c"); });
  }
  {
    std::vector<double> keys;
    std::vector<Value> vals;
    for (int i = 0; i < 40; ++i) { keys.push_back(i % 3); vals.push_back(I(i)); }
    Rig r("Sort List");
    r.FeedNums(0, keys);
    r.FeedList(1, vals);
    r.Solve();
    std::vector<double> want;
    for (int k = 0; k < 3; ++k) for (int i = 0; i < 40; ++i) if (i % 3 == k) want.push_back(i);
    Chk(SameNums(r.Numbers(1), want, 0), "40 values with keys i mod 3: ties keep their input order (0, 3, 6, ... then 1, 4, 7, ... then 2, 5, 8, ...)");
    std::vector<double> wk;
    for (int k = 0; k < 3; ++k) for (int i = 0; i < 40; ++i) if (i % 3 == k) wk.push_back(k);
    Chk(SameNums(r.Numbers(0), wk, 0), "and the keys are 0 x14, 1 x13, 2 x13");
  }
  {
    Rig r("Sort List");
    r.FeedNums(0, {2, 0, 1});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0, 1, 2}, 0) && r.Items(1).empty() && r.node->error.empty(), "no values: sorted keys 0, 1, 2 and no values, no error");
    Rig s("Sort List");
    s.FeedNums(0, {2, 1, 0});
    s.FeedList(1, {T("x"), T("y")});
    s.Solve();
    Chk(s.Texts(1) == std::vector<std::string>({"y", "x"}), "keys 2,1,0 with two values x,y: the values that exist follow their keys: y, x");
    Rig e("Sort List");
    e.FeedNums(0, {});
    e.Solve();
    Chk(e.Items(0).empty() && e.node->error.empty(), "an empty list gives nothing and no error");
  }
  {
    Rig r("Sort List");
    r.FeedNums(0, {1, std::nan(""), 0});
    r.Solve();
    Chk(Flagged(r), "a not-a-number key is flagged, no output");
    Rig q("Sort List");
    q.FeedList(0, {N(1), T("abc")});
    q.Solve();
    Chk(Flagged(q), "a text key that is not a number is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1679 Vector.AngleAboutAxis: the signed angle from one vector to another about an axis.
// Clauses: (1) ports: A, B, Axis (vectors) in; Angle (radians), Degrees out, Vector > Vector; defaults A = X, B = Y, Axis = Z (result pi / 2); (2) about +Z: X to Y = +pi/2 (90), Y to X = -pi/2 (-90), X to -X = +pi (180, a half turn is
// +pi, never -pi), X to X = 0; X to (cos 30, sin 30, 0) * 3 = pi/6 (30), to 150 degrees = 5 pi / 6, to 210 degrees = -5 pi / 6 (-150), to 270 degrees = -pi/2; (3) the axis may be any length and sets the sense: axis (0, 0, 2) as +Z, (0, 0, -1)
// reverses the sign (X to Y = -pi/2); about +X, Y to Z = +pi/2; about the axis (1, 1, 1): X to Y = +2 pi / 3 (120 degrees: the rotation by 120 degrees about (1,1,1) takes X to Y); (4) components along the axis are ignored:
// A = (1, 0, 5), B = (0, 1, -3) about Z gives pi/2; (5) lengths do not matter: X * 0.001 to Y * 1000 gives pi/2; (6) a zero axis, a vector along the axis and a zero vector are flagged with no output, and so are a vector whose projection is 1e-13 long and an axis 1e-13 long, as are projections and an axis of exactly 1e-12 (no longer than 1e-12 is flagged), while projections and axes 1e-11 long still work; (7) the same after .dflow save and load; exact to 1e-12.
D8_EXTRA_TEST(Sq17FlowAngleAboutAxisIsSignedAndRightHanded) {
  Chk(InPalette("Angle About Axis", "Vector", "Vector"), "Angle About Axis is in the palette under Vector > Vector");
  Chk(Palette("Angle About Axis") && PortSignature(Palette("Angle About Axis")->inputs) == "A:Vector:item, B:Vector:item, Axis:Vector:item" && PortSignature(Palette("Angle About Axis")->outputs) == "Angle:Number:item, Degrees:Number:item", "Angle About Axis: the ports, in order, with their kinds");
  const double c30 = std::sqrt(3.0) / 2, s30 = 0.5;
  struct Row { const char* name; double ax, ay, az, bx, by, bz, nx, ny, nz; double wrad; };
  const Row rows[] = {
      {"X to Y about Z", 1, 0, 0, 0, 1, 0, 0, 0, 1, kPi / 2},
      {"Y to X about Z", 0, 1, 0, 1, 0, 0, 0, 0, 1, -kPi / 2},
      {"X to -X about Z (a half turn is +pi)", 1, 0, 0, -1, 0, 0, 0, 0, 1, kPi},
      {"-X to X about Z", -1, 0, 0, 1, 0, 0, 0, 0, 1, kPi},
      {"X to X", 1, 0, 0, 1, 0, 0, 0, 0, 1, 0},
      {"X to 30 degrees, longer", 1, 0, 0, 3 * c30, 3 * s30, 0, 0, 0, 1, kPi / 6},
      {"X to 150 degrees", 1, 0, 0, -c30, s30, 0, 0, 0, 1, 5 * kPi / 6},
      {"X to 210 degrees", 1, 0, 0, -c30, -s30, 0, 0, 0, 1, -5 * kPi / 6},
      {"X to 270 degrees", 1, 0, 0, 0, -1, 0, 0, 0, 1, -kPi / 2},
      {"axis of length 2", 1, 0, 0, 0, 1, 0, 0, 0, 2, kPi / 2},
      {"axis -Z reverses the sign", 1, 0, 0, 0, 1, 0, 0, 0, -1, -kPi / 2},
      {"Y to Z about X", 0, 1, 0, 0, 0, 1, 1, 0, 0, kPi / 2},
      {"X to Y about (1,1,1)", 1, 0, 0, 0, 1, 0, 1, 1, 1, 2 * kPi / 3},
      {"along-axis parts are ignored", 1, 0, 5, 0, 1, -3, 0, 0, 1, kPi / 2},
      {"lengths do not matter", 0.001, 0, 0, 0, 1000, 0, 0, 0, 1, kPi / 2},
      {"a projection of 1e-11 is still a direction", 1e-11, 0, 5, 0, 1, 0, 0, 0, 1, kPi / 2},
      {"an axis of length 1e-11 is still an axis (Y to Z about X)", 0, 1, 0, 0, 0, 1, 1e-11, 0, 0, kPi / 2},
  };
  for (const Row& w : rows) {
    Rig r("Angle About Axis");
    if (!r.node) { Chk(false, "Angle About Axis can be added to a graph"); return; }
    r.Set(0, V(w.ax, w.ay, w.az)); r.Set(1, V(w.bx, w.by, w.bz)); r.Set(2, V(w.nx, w.ny, w.nz));
    BothWays(r, std::string("Angle About Axis ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Item(0).kind == Kind::Number && Near(x.Num(0), w.wrad, 1e-12), what + ": " + std::to_string(w.wrad) + " rad (got " + std::to_string(x.Num(0)) + ")");
      Chk(Near(x.Num(1), w.wrad * 180.0 / kPi, 1e-10), what + ": " + std::to_string(w.wrad * 180.0 / kPi) + " degrees (got " + std::to_string(x.Num(1)) + ")");
    });
  }
  {
    Rig d("Angle About Axis");
    d.Solve();
    Chk(d.node->error.empty() && Near(d.Num(0), kPi / 2, 1e-12) && Near(d.Num(1), 90, 1e-10), "the defaults X, Y, Z give pi / 2 and 90 degrees");
  }
  struct Bad { const char* name; double ax, ay, az, bx, by, bz, nx, ny, nz; };
  const Bad bads[] = {
      {"zero axis", 1, 0, 0, 0, 1, 0, 0, 0, 0},
      {"A along the axis", 0, 0, 3, 0, 1, 0, 0, 0, 1},
      {"B along the axis", 1, 0, 0, 0, 0, -2, 0, 0, 1},
      {"zero A", 0, 0, 0, 0, 1, 0, 0, 0, 1},
      {"zero B", 1, 0, 0, 0, 0, 0, 0, 0, 1},
      {"A with a projection of 1e-13", 1e-13, 0, 5, 0, 1, 0, 0, 0, 1},
      {"B with a projection of 1e-13", 1, 0, 0, 0, 1e-13, -4, 0, 0, 1},
      {"axis of length 1e-13", 0, 1, 0, 0, 0, 1, 1e-13, 0, 0},
      {"A with a projection of exactly 1e-12", 1e-12, 0, 5, 0, 1, 0, 0, 0, 1},
      {"B with a projection of exactly 1e-12", 1, 0, 0, 1e-12, 0, -4, 0, 0, 1},
      {"axis of length exactly 1e-12", 0, 1, 0, 0, 0, 1, 1e-12, 0, 0},
  };
  for (const Bad& w : bads) {
    Rig r("Angle About Axis");
    r.Set(0, V(w.ax, w.ay, w.az)); r.Set(1, V(w.bx, w.by, w.bz)); r.Set(2, V(w.nx, w.ny, w.nz));
    r.Solve();
    Chk(Flagged(r) && r.Items(1).empty(), std::string("Angle About Axis ") + w.name + " is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0387 String (Blender Geometry > Input): a constant text.
// Clauses: (1) ports: String (text, default empty) in, String (text) out, Blender Geometry > Input; (2) the typed text comes out exactly, byte for byte, before and after the .dflow save and load: the empty text, "hello", "  padded  " (spaces kept),
// a tab and a line break, a quote and a backslash, a carriage return, a control character (code 1), UTF-8 text (a-umlaut, a check mark, Japanese), braces and brackets, a 20000 character text, and numbers written as text ("12", "0x10", "1e5", "nan")
// stay text and are not converted; (3) nothing typed gives the empty text with no error; (4) a list of texts gives a list in the same order; (5) a number, a point and a boolean put on the port are flagged with no output.
D8_EXTRA_TEST(Sq17FlowStringNodeKeepsTheTypedTextExactly) {
  Chk(InPalette("String", "Blender Geometry", "Input"), "String is in the palette under Blender Geometry > Input");
  Chk(Palette("String") && PortSignature(Palette("String")->inputs) == "String:Text:item" && PortSignature(Palette("String")->outputs) == "String:Text:item", "String: the ports, in order, with their kinds");
  const std::vector<std::string> texts = {"", "hello", "  padded  ", "tab\tand\nnewline", "quote \" and backslash \\", "cr\r\nlf", std::string("ctrl\x01end"), "\xC3\xA4 \xE2\x9C\x93 \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", "{0}[x]{{}}",
                                           std::string(20000, 'q'), "12", "0x10", "1e5", "nan", " 2.5 "};
  for (const std::string& t : texts) {
    Rig r("String");
    if (!r.node) { Chk(false, "String can be added to a graph"); return; }
    r.Set(0, T(t));
    BothWays(r, "String of " + std::to_string(t.size()) + " bytes starting " + (t.empty() ? std::string("(empty)") : std::to_string(static_cast<int>(static_cast<unsigned char>(t[0])))), [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Text && v.text == t, what + ": the text comes out exactly");
    });
  }
  {
    Rig d("String");
    d.Solve();
    Chk(d.node->error.empty() && d.Item(0).kind == Kind::Text && d.Item(0).text.empty(), "nothing typed: the empty text, no error");
    Rig l("String");
    l.FeedList(0, {T("b"), T("a"), T("a b"), T("")});
    l.Solve();
    Chk(l.Texts(0) == std::vector<std::string>({"b", "a", "a b", ""}), "a list of four texts comes out in the same order");
  }
  for (const Value& bad : {N(5), P(1, 2, 3), B(true)}) {
    Rig r("String");
    r.Set(0, bad);
    r.Solve();
    Chk(Flagged(r), "a value that is not text is flagged, no output");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
