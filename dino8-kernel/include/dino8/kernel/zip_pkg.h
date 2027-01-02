#pragma once

#include <string>
#include <vector>

namespace dino8::kernel::zip {

// A small ZIP package layer (PKWARE APPNOTE: local file headers, central directory, end of central directory record; stored and deflate entries,
// CRC-32 checked) for file formats that are zip containers of named parts (BCF, ifcZIP). Not handled: ZIP64, encryption, multi-disk archives,
// entries with a data descriptor and no sizes in the central directory (the central directory is authoritative).
struct Part {
  std::string name;  // path inside the archive, '/' separated, relative, UTF-8
  std::string data;
};

// A safe part name: non-empty, no leading or trailing '/', no empty, "." or ".." segment, no backslash, no control character.
bool IsSafePartName(const std::string& name);

// Writes the parts in the given order (each deflated, or stored when that is not smaller or when `compress` is off). Fails for an unsafe or repeated
// name, a part of 4 GiB or more, or an unwritable path.
bool WriteArchive(const std::string& path, const std::vector<Part>& parts, bool compress, std::string* error = nullptr);

// Reads every file entry (directory entries, names ending in '/', are skipped) in central directory order. Fails for a missing end record, a bad
// signature, an unsupported method or flag, a CRC or size mismatch, an unsafe or repeated name, or an entry that points outside the file.
bool ReadArchive(const std::string& path, std::vector<Part>& parts, std::string* error = nullptr);

}  // namespace dino8::kernel::zip
