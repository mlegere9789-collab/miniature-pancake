// SQ22 r4 repair test for the signature check of dino8-app/src/io/DigitalSignature.cpp (row D8-AUTOCAD-CMDLINE-0201). The oracle is the standard (RFC 8017, section 9.2): a PKCS#1 v1.5 SHA-256 signature needs a
// modulus of at least 19 + 32 + 11 = 62 bytes, so a 480-bit key cannot sign or verify and a 512-bit one can; the report texts are the ones the check documents.
#include <filesystem>
#include <fstream>
#include <string>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "io/DigitalSignature.h"

namespace {
namespace fs = std::filesystem;
using namespace dino8::app;

void Write(const fs::path& p, const std::string& t) {
  std::ofstream f(p, std::ios::binary);
  f << t;
}
bool Starts(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

}  // namespace

// Hand sequence. A 512-bit key signs a file: the signature has 128 hex digits (a 64-byte modulus), checks out against the key's public half and the sidecar written beside the file reads back Verified with a signer
// fingerprint of 64 hex digits; after one more byte is appended to the file the check reports "Signature does not match this file/key"; a signature that is not hex reports "Malformed signature (not hex)" and one that
// equals the modulus reports "Malformed signature (>= modulus)". A 480-bit key (60 bytes, below the 62 the encoding needs) cannot sign (empty result, the error says "too small") and a signature checked against its
// public key is refused for the same reason. Reading a sidecar: no sidecar file reports "Could not read"; text with none of the three fields, a last field name without a colon, a last value without its opening or closing quote and a missing field report
// "Corrupt signature file"; the three fields n, e and signature are all needed.
D8_EXTRA_TEST(Sq22R4CadSignatureSmallKeysSidecarReportsAndMalformedFields) {
  const fs::path dir = fs::temp_directory_path() / "dino8_sq22_r4_sig";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const std::string file = (dir / "tool.lsp").string();
  Write(file, "(defun c:signed () 1)\n");
  const RsaPrivateKey key = GenerateRsaKeyPair(512);
  std::string err;
  const std::string sig = SignFileHash(file, key, err);
  d8test::Check(sig.size() == 128 && err.empty() && VerifyFileSignature(file, sig, key.pub, err), "a 512-bit key signs: 128 hex digits, verifies against its public half");
  d8test::Check(WriteSignatureSidecar(file, key, err) && fs::exists(file + ".sig"), "the sidecar is written beside the file");
  std::string signer;
  d8test::Check(VerifySignatureSidecar(file, "", signer, err) && signer.size() == 64, "the sidecar verifies and reports a 64-digit signer fingerprint");
  Write(file, "(defun c:signed () 1)\nx");
  err.clear();
  d8test::Check(!VerifySignatureSidecar(file, "", signer, err) && err == "Signature does not match this file/key", "an edited file is reported as not matching");
  Write(file, "(defun c:signed () 1)\n");
  err.clear();
  d8test::Check(!VerifyFileSignature(file, "zz", key.pub, err) && err == "Malformed signature (not hex)", "a signature that is not hex is malformed");
  err.clear();
  d8test::Check(!VerifyFileSignature(file, key.pub.n_hex, key.pub, err) && err == "Malformed signature (>= modulus)", "a signature equal to the modulus is malformed");

  const RsaPrivateKey small = GenerateRsaKeyPair(480);
  err.clear();
  d8test::Check(SignFileHash(file, small, err).empty() && err.find("too small") != std::string::npos, "a 480-bit key cannot sign (modulus too small)");
  err.clear();
  d8test::Check(!VerifyFileSignature(file, "05", small.pub, err) && err.find("too small") != std::string::npos, "a signature against a 480-bit key is refused (modulus too small)");
  err.clear();
  d8test::Check(!WriteSignatureSidecar(file, small, err) && err.find("too small") != std::string::npos, "no sidecar for a key that is too small");

  fs::remove(file + ".sig");
  err.clear();
  d8test::Check(!VerifySignatureSidecar(file, "", signer, err) && Starts(err, "Could not read"), "no sidecar file: could not read");
  const char* bad[] = {"{}",
                       "{\"e\": \"10001\", \"signature\": \"05\", \"n\"}",
                       "{\"e\": \"10001\", \"signature\": \"05\", \"n\": \"abc",
                       "{\"e\": \"10001\", \"signature\": \"05\", \"n\": abc",
                       "{\"n\": \"abc\", \"e\": \"10001\"}",
                       "{\"e\": \"10001\", \"signature\": \"05\"}",
                       "{\"n\": \"abc\", \"signature\": \"05\"}"};
  bool all = true;
  for (const char* t : bad) {
    Write(file + ".sig", t);
    err.clear();
    all = all && !VerifySignatureSidecar(file, "", signer, err) && Starts(err, "Corrupt signature file");
  }
  d8test::Check(all, "damaged sidecars (no fields, a last field without a colon or without its closing quote, a missing field) are corrupt");
  fs::remove_all(dir);
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
