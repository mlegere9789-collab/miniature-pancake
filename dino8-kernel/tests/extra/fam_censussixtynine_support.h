// Shared checks of the census69 family: a script interpreter over the three models and one runner that compares every step with the wanted
// result written by the Python oracle (tools/xo/family_harness/gen_censussixtynine.py). Nothing here computes an expectation.
#pragma once

#include <string>
#include <vector>

#include "dino8/kernel/collab_session_model.h"
#include "data/fam_censussixtynine_data.h"
#include "fam_censussixtynine_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censussixtynine {

namespace cs = dino8::kernel::collabsession;

struct Rig {
  cs::Worksharing w;
  cs::EditSession e;
  cs::ProjectStore p;
};

inline std::vector<std::string> Split(const std::string& cmd) {
  std::vector<std::string> v;
  std::string cur;
  for (char c : cmd) {
    if (c == '|') {
      v.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  v.push_back(cur);
  for (std::string& f : v)
    for (char& c : f)
      if (c == '\x1e') c = '|';
  return v;
}

inline bool Exec(Rig& r, const std::string& cmd, std::string& out) {
  const std::vector<std::string> a = Split(cmd);
  const std::string& op = a[0];
  auto arg = [&](size_t i) -> std::string { return i < a.size() ? a[i] : std::string(); };
  auto whole = [&](size_t i, int& n) {
    if (cs::ParseWhole(arg(i), n)) return true;
    out = "number expected";
    return false;
  };
  int n = 0, m = 0;
  bool b = false;
  // worksharing
  if (op == "enable") return r.w.Enable(arg(1), arg(2), out);
  if (op == "central") return out = r.w.Central(), true;
  if (op == "saveascentral") return r.w.SaveAsCentral(arg(1), out);
  if (op == "workset") return r.w.AddWorkset(arg(1), out);
  if (op == "active") return r.w.SetActive(arg(1), out);
  if (op == "worksets") return out = r.w.Worksets(), true;
  if (op == "gray") return r.w.SetGray(arg(1) == "on"), out = "ok", true;
  if (op == "addelem") return whole(1, n) && r.w.AddElement(n, arg(2), out);
  if (op == "grayed") return whole(1, n) && (out = r.w.Grayed(n) ? "true" : "false", true);
  if (op == "elemws") return whole(1, n) && r.w.ElementWorkset(n, out);
  if (op == "local") return r.w.CreateLocal(arg(1), out);
  if (op == "locals") return out = r.w.Locals(), true;
  if (op == "base") return r.w.Base(arg(1), out);
  if (op == "editable") return whole(2, n) && r.w.MakeEditable(arg(1), n, out);
  if (op == "owner") return whole(1, n) && (out = r.w.Owner(n), true);
  if (op == "owned") return out = r.w.Owned(arg(1)), true;
  if (op == "edit") return whole(2, n) && whole(3, m) && r.w.Edit(arg(1), n, m, out);
  if (op == "lvalue") return whole(2, n) && r.w.LocalValue(arg(1), n, out);
  if (op == "value") return whole(1, n) && r.w.CentralValue(n, out);
  if (op == "relinquish") return whole(2, n) && r.w.Relinquish(arg(1), n, out);
  if (op == "relall") return r.w.RelinquishAllMine(arg(1), out);
  if (op == "request") return whole(2, n) && r.w.PlaceRequest(arg(1), n, out);
  if (op == "requests") return out = r.w.Requests(arg(1)), true;
  if (op == "grant") return whole(2, n) && r.w.Grant(arg(1), n, arg(3), out);
  if (op == "deny") return whole(2, n) && r.w.Deny(arg(1), n, arg(3), out);
  if (op == "syncsettings") return r.w.SetSyncSettings(arg(1), arg(2) == "on", out);
  if (op == "sync") return r.w.SyncNow(arg(1), out);
  if (op == "syncwith") return r.w.SyncWith(arg(1), arg(2), arg(3) == "on", out);
  if (op == "revision") return out = std::to_string(r.w.Revision()), true;
  if (op == "history") return out = r.w.History(), true;
  if (op == "restore") return whole(1, n) && r.w.RestoreBackup(n, out);
  if (op == "detach") {
    cs::Worksharing next;
    b = r.w.Detach(arg(1), arg(2), next, out);
    if (b) r.w = next;
    return b;
  }
  if (op == "describe") return out = r.w.Describe(), true;
  if (op == "open") return r.w.Open(arg(1), arg(2), out);
  if (op == "openlist") return out = r.w.OpenList(), true;
  if (op == "closefile") return r.w.CloseFile(), out = "closed", true;
  if (op == "savereminder") return whole(1, n) && r.w.SetSaveReminder(n, out);
  if (op == "syncreminder") return whole(1, n) && r.w.SetSyncReminder(n, out);
  if (op == "savedue") return whole(1, n) && (out = r.w.SaveDue(n) ? "true" : "false", true);
  if (op == "syncdue") return whole(1, n) && (out = r.w.SyncDue(n) ? "true" : "false", true);
  if (op == "display") return r.w.SetDisplay(arg(1), out);
  if (op == "colour") return r.w.SetColour(arg(1), arg(2), out);
  if (op == "ecolour") return whole(1, n) && r.w.ElementColour(n, arg(2), out);
  // edit session
  if (op == "addbox") return r.e.AddBox(arg(1), arg(2), arg(3), arg(4), arg(5), arg(6), out);
  if (op == "addbase") return r.e.AddBase(arg(1), arg(2), arg(3), arg(4), arg(5), arg(6), out);
  if (op == "proposal") return r.e.AddProposal(arg(1), out);
  if (op == "use") return whole(1, n) && r.e.Use(n, out);
  if (op == "select") return whole(1, n) && r.e.Select(n, out);
  if (op == "toggle") return whole(1, n) && r.e.Toggle(n, out);
  if (op == "clearsel") return r.e.ClearSelection(), out = "ok", true;
  if (op == "selected") return out = r.e.Selected(), true;
  if (op == "set") return r.e.SetAttr(arg(1), arg(2), out);
  if (op == "move") return r.e.Move(arg(1), arg(2), out);
  if (op == "movesnap") return r.e.MoveSnap(arg(1), arg(2), arg(3), out);
  if (op == "rotate") return r.e.Rotate(arg(1), out);
  if (op == "movev") return whole(1, n) && whole(2, m) && r.e.MoveVertex(n, m, arg(3), arg(4), out);
  if (op == "copy") return r.e.Copy(out);
  if (op == "paste") return whole(1, n) && r.e.Paste(n, out);
  if (op == "delete") return r.e.Delete(out);
  if (op == "demolish") return whole(1, n) && r.e.Demolish(n, out);
  if (op == "visible") return out = r.e.Visible(), true;
  if (op == "total") return out = r.e.Total(), true;
  if (op == "get") return whole(1, n) && r.e.Get(n, arg(2), out);
  if (op == "undo") return r.e.Undo(out);
  if (op == "redo") return r.e.Redo(out);
  if (op == "depth") return out = r.e.Depth(), true;
  if (op == "dim") return cs::EditSession::Dimension(arg(1), out);
  if (op == "polar") return cs::EditSession::Polar(arg(1), arg(2), arg(3), arg(4), out);
  if (op == "calibrate") return r.e.Calibrate(arg(1), arg(2), out);
  if (op == "scale") return out = r.e.Scale(), true;
  if (op == "dist") return r.e.Dist(arg(1), arg(2), arg(3), arg(4), out);
  if (op == "parea") return r.e.PolyArea(arg(1), out);
  if (op == "angle") return r.e.Angle(arg(1), out);
  // project store
  if (op == "addhub") return r.p.AddHub(arg(1), out);
  if (op == "createproject") return r.p.CreateProject(arg(1), arg(2), arg(3), out);
  if (op == "openproject") return r.p.OpenProject(arg(1), out);
  if (op == "recent") return out = r.p.Recent(), true;
  if (op == "current") return out = r.p.Current(), true;
  if (op == "pinfo") return out = r.p.ProjectInfo(arg(1)), true;
  if (op == "addsite") return r.p.AddSite(arg(1), arg(2), arg(3), arg(4), out);
  if (op == "quicksite") return r.p.QuickSite(arg(1), arg(2), arg(3), out);
  if (op == "sites") return out = r.p.ListSites(arg(1)), true;
  if (op == "opensite") return r.p.OpenSite(arg(1), out);
  if (op == "editsite") return r.p.EditSite(arg(1), arg(2), out);
  if (op == "siteproposal") return r.p.AddSiteProposal(arg(1), arg(2), out);
  if (op == "siteproposals") return r.p.Proposals(arg(1), out);
  if (op == "deletesite") return r.p.DeleteSite(arg(1), arg(2), arg(3), out);
  if (op == "bin") return out = r.p.Bin(arg(1)), true;
  if (op == "recover") return r.p.Recover(arg(1), arg(2), out);
  if (op == "publish") return r.p.Publish(arg(1), arg(2), out);
  if (op == "sheets") return out = r.p.Sheets(), true;
  if (op == "sheetver") return r.p.SheetVersion(arg(1), arg(2), out);
  if (op == "issueset") return r.p.IssueSet(arg(1), out);
  if (op == "setcontents") return r.p.SetContents(arg(1), out);
  if (op == "issue") return r.p.CreateIssue(arg(1), arg(2), arg(3), arg(4), arg(5), out);
  if (op == "reopen") return r.p.Reopen(arg(1), out);
  if (op == "attach") return r.p.Attach(arg(1), arg(2), arg(3), out);
  if (op == "attachments") return r.p.Attachments(arg(1), out);
  if (op == "ilog") return r.p.IssueLog(arg(1), out);
  if (op == "node") return whole(1, n) && whole(2, m) && r.p.AddNode(n, m, arg(3), out);
  if (op == "tree") return out = r.p.Tree(), true;
  if (op == "isolate") return whole(1, n) && r.p.Isolate(n, out);
  if (op == "unisolate") return r.p.Unisolate(), out = "ok", true;
  if (op == "shown") return out = r.p.Shown(), true;
  out = "unknown command " + op;
  return false;
}

inline const Scenario& ScenarioFor(const char* id) {
  for (const Scenario& s : k_scenarios)
    if (std::string(s.id) == id) return s;
  d8test::Check(false, (std::string("scenario ") + id + " exists").c_str());
  return k_scenarios.front();
}

// Runs one scenario on fresh models; every step must succeed or be refused as the oracle says, with exactly the wanted text.
inline void Run(const char* row, const char* clause, const char* scenario) {
  const Scenario& sc = ScenarioFor(scenario);
  Rig rig;
  int n = 0;
  for (const Step& s : sc.steps) {
    std::string out;
    const bool ok = Exec(rig, s.cmd, out);
    const std::string label = std::string(clause) + " " + scenario + " step " + std::to_string(n++);
    d8test::Check(ok == s.ok, famh::Where(row, label.c_str(), (std::string(s.cmd) + " " + (s.ok ? "succeeds" : "is refused") + ", got '" + out + "'").c_str()).c_str());
    d8test::Check(out == s.want, famh::Where(row, label.c_str(), (std::string(s.cmd) + " gives '" + s.want + "', got '" + out + "'").c_str()).c_str());
  }
}

}  // namespace fam_censussixtynine
