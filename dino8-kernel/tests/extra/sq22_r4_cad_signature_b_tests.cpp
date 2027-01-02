// SQ22 r4 second repair test for dino8-app/src/io/DigitalSignature.cpp (row D8-AUTOCAD-CMDLINE-0201). The oracle is RFC 8017 (RSASSA-PKCS1-v1_5): a signature has exactly as many octets as the
// modulus, the octet length of a modulus being ceil(bits / 8), which is ceil(hex digits / 2) for a hex text without leading zeros.
#include <filesystem>
#include <fstream>
#include <string>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "io/DigitalSignature.h"

namespace {
namespace fs2 = std::filesystem;
using namespace dino8::app;
}  // namespace

// A 506-bit modulus has 127 hex digits (505 or 506 bits), an odd number: its octet length is 64 (ceil(127 / 2)), so the signature is 128 hex digits long and verifies (a floor of the
// length would give 63 octets and a signature that cannot be right). A sidecar written by hand with the modulus field first, directly after the opening brace, and the fields in the order n,
// e, signature reads like any other (the field is found whatever its position in the text). A file that does not exist cannot be verified against any signature.
D8_EXTRA_TEST(Sq22R4CadSignatureOddHexModulusAndCompactSidecar) {
  const fs2::path dir = fs2::temp_directory_path() / "dino8_sq22_r4_sig_b";
  fs2::remove_all(dir);
  fs2::create_directories(dir);
  const std::string file = (dir / "tool.lsp").string();
  {
    std::ofstream f(file, std::ios::binary);
    f << "(defun c:signed () 2)\n";
  }
  RsaPrivateKey key;
  for (int tries = 0; tries < 20; ++tries) {
    key = GenerateRsaKeyPair(506);
    if (key.pub.n_hex.size() % 2 == 1) break;
  }
  std::string err;
  const std::string sig = SignFileHash(file, key, err);
  const size_t octets = (key.pub.n_hex.size() + 1) / 2;
  d8test::Check(sig.size() == 2 * octets && octets == 64 && VerifyFileSignature(file, sig, key.pub, err), "a 506-bit key signs with 128 hex digits and the signature verifies");
  const std::string compact = "{\"n\":\"" + key.pub.n_hex + "\",\"e\":\"" + key.pub.e_hex + "\",\"signature\":\"" + sig + "\"}";
  {
    std::ofstream f(file + ".sig", std::ios::binary);
    f << compact;
  }
  std::string signer;
  err.clear();
  d8test::Check(VerifySignatureSidecar(file, "", signer, err) && signer.size() == 64, "a sidecar that starts with the n field reads and verifies");
  err.clear();
  d8test::Check(!VerifyFileSignature((dir / "missing.lsp").string(), sig, key.pub, err) && !err.empty(), "a file that does not exist is not verified");
  fs2::remove_all(dir);
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
