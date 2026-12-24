// SQ18 r3 test repair: the texture level of a pixel whose footprint is given by the derivatives of the texture coordinates scales the u derivatives by the texture WIDTH and the
// v derivatives by the texture HEIGHT, for the screen-x derivatives and for the screen-y derivatives alike (OpenGL section 8.14.1): level = log2(max(|(du/dx w, dv/dx h)|, |(du/dy w,
// dv/dy h)|)), limited to [0, levels - 1].
//
// Oracle: on a 512 x 128 texture a footprint that covers 8 texels along v only is 8/128 of the v range per pixel, i.e. rho = 8 texels per pixel, level log2 8 = 3; the same
// along u is 8/512. A mixed footprint with 3/512 along u and 4/128 along v on the y derivative is (3, 4) texels: rho 5, level log2 5 = 2.321928.
#include <cmath>

#include "dino8/kernel/outscape_world.h"
#include "test_registry.h"

namespace os = dino8::kernel::outscape;

namespace {
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq18R3MipLevelScalesEachDerivativeByItsOwnTextureSide) {
  d8test::Check(Near(os::MipLevel(0.0, 0.0, 0.0, 8.0 / 128.0, 512, 128), 3.0, 1e-12), "dv/dy of 8/128 on a 512 x 128 texture is 8 texels: level 3");
  d8test::Check(Near(os::MipLevel(0.0, 0.0, 8.0 / 512.0, 0.0, 512, 128), 3.0, 1e-12), "du/dy of 8/512 on a 512 x 128 texture is 8 texels: level 3");
  d8test::Check(Near(os::MipLevel(0.0, 8.0 / 128.0, 0.0, 0.0, 512, 128), 3.0, 1e-12), "dv/dx of 8/128 on a 512 x 128 texture is 8 texels: level 3");
  d8test::Check(Near(os::MipLevel(8.0 / 512.0, 0.0, 0.0, 0.0, 512, 128), 3.0, 1e-12), "du/dx of 8/512 on a 512 x 128 texture is 8 texels: level 3");
  d8test::Check(Near(os::MipLevel(0.0, 0.0, 3.0 / 512.0, 4.0 / 128.0, 512, 128), std::log2(5.0), 1e-12), "a y footprint of 3 texels along u and 4 along v is 5 texels: level log2 5");
  d8test::Check(Near(os::MipLevel(0.0, 0.0, 4.0 / 128.0, 3.0 / 512.0, 128, 512), std::log2(5.0), 1e-12), "the same on a 128 x 512 texture with the roles of the sides swapped");
  d8test::Check(Near(os::MipLevel(3.0 / 512.0, 4.0 / 128.0, 0.0, 0.0, 512, 128), std::log2(5.0), 1e-12), "an x footprint of 3 and 4 texels: level log2 5");
}
