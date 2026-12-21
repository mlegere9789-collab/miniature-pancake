#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Link paths: how a file stores the location of another file it refers to (a linked model, a texture, a library folder) so that the reference
// survives when the files move. Everything here is lexical (no file system is read) except RepairLinkPath.
//
// Notation. A path uses "/" as separator; "\" is read as "/". A path is absolute when it starts with "/" (root "/"), with "//server/share" (root
// "//server/share") or with a drive letter, a colon and a slash ("C:/dir", root "C:"; "C:dir" is a relative path; the letter is compared without regard to case, everything else with it).
// NormalizeLinkPath drops "." parts and empty parts, resolves "name/.." and keeps a ".." that has nothing to cancel in a relative path (in an
// absolute path a ".." at the root is dropped). An empty relative result is ".". Absolute results never end with "/" except the bare root "/".
std::string NormalizeLinkPath(const std::string& path);
bool IsAbsoluteLinkPath(const std::string& path);

// The path of `target` seen from the folder that holds `host_file`: the shortest "../" climb to the common folder, then the way down ("x.rvt",
// "sub/x.rvt", "../x.rvt", "../../a/b.png"; "." when the target is that folder itself). Both paths must be absolute and on the same root; otherwise it
// returns false with a message (a relative path cannot cross to another drive or share).
bool MakeLinkRelative(const std::string& host_file, const std::string& target, std::string& out, std::string* error = nullptr);

// The absolute normalised path that `relative` names when the host file is `host_file`; an absolute `relative` is only normalised. `host_file` must be absolute.
std::string ResolveLinkPath(const std::string& host_file, const std::string& relative, std::string* error = nullptr);

// The "blend-relative" spelling: the relative path with the prefix "//" ("//textures/a.png", "//../shared/b.png"). ToBlendRelative fails like MakeLinkRelative.
// FromBlendRelative resolves such a text for `host_file`; text without the prefix "//" followed by a non-"/" character is returned only normalised.
bool ToBlendRelative(const std::string& host_file, const std::string& target, std::string& out, std::string* error = nullptr);
std::string FromBlendRelative(const std::string& host_file, const std::string& text, std::string* error = nullptr);

// Re-pointing. When the file or folder named by `relative` (seen from `host_file`) exists nothing changes (status Found). Otherwise the folder tree under
// `search_root` is walked, at most `max_depth` levels deep (the root itself is level 0; symbolic links are not followed), for entries (files or
// folders) with the same last path part as the link. Each candidate scores the number of trailing parts of the link (not counting "." and "..") that it
// shares, counting from the end; the best score alone wins (status Moved, `relative` becomes the new relative path from the host file). Two best candidates of
// equal score give status Ambiguous (sorted candidates, `relative` unchanged), none gives status Missing. A single best candidate on another root than the host
// file (so that no relative path to it exists) is listed in `candidates` and the status is Missing. A `max_depth` below 1 or an empty `search_root` finds nothing.
enum class LinkStatus { Found, Moved, Ambiguous, Missing };
struct LinkRepair {
  LinkStatus status = LinkStatus::Missing;
  std::string relative;
  std::vector<std::string> candidates;  // absolute normalised paths, sorted, for Ambiguous (and the single winner for Moved)
};
LinkRepair RepairLinkPath(const std::string& host_file, const std::string& relative, const std::string& search_root, int max_depth);

// One project setting that holds several library paths: each is repaired on its own (same order as the input).
std::vector<LinkRepair> RepairLinkPaths(const std::string& host_file, const std::vector<std::string>& relatives, const std::string& search_root, int max_depth);

}  // namespace dino8::kernel
