# Survivors of the colornodes gate (seed 23, commit b8597edb, 1532 mutants of dino8-kernel/src/colornodes_sq29.cpp, 1512 killed, 13 survived, 7 did not compile)

All 13 are equivalent mutants; none is undefined behaviour (every index in the claimed code that a mutant could push out of range goes through at(), so such a mutant throws and is killed).

| lines (gate file numbering) | mutation | why it cannot change any result |
|---|---|---|
| 124 | flat weight 1.0 -> 2.0 | the weights are divided by their own sum afterwards; n twos sum to exactly 2n and 2/(2n) equals 1/n bit for bit (scaling by a power of two is exact) |
| 124 | flat weight 1.0 -> -1.0 | sum and every weight change sign together; (-1)/(-n) equals 1/n bit for bit |
| 126 | sum += v -> sum -= v | every normalised weight is negated, on both axes (one function builds both), and (-a)(-b) equals ab bit for bit |
| 174, 183 | sample x + k -> x - k (and y) | the window k = -r..r and its weights are symmetric, so the same samples meet the same weights; only the order of the additions changes (a few ulp, far below the 1e-12 tolerance) |
| 199 (two) | half size sizeX / 2.0 -> sizeX / -2.0 | the ellipse test squares (lx / hx) and (ly / hy); a negated divisor gives a negated quotient with the same square, exact in IEEE |
| 318 (two) | window y + j -> y - j, x + i -> x - i | the window -d..d is symmetric, so the set of pixels whose maximum or minimum is taken is the same; max and min are exact |
| 348 | gy += ... -> gy -= ... | only gx^2 + gy^2 is used for the gradient kinds (the square is sign-blind), and gy is unused for the others |
| 500 | burn guard b <= 0 -> b < 0 | at b = 0 with a < 1 (a >= 1 returned earlier) the other branch computes 1 - min(1, (1 - a) / 0) = 1 - min(1, +inf) = 0, the guarded value; the divisor is +0 and the numerator positive |
| 502 | soft light b <= 0.5 -> b < 0.5 | at b = 0.5 the first branch is a - 0 * a * (1 - a) = a and the second a + 0 * (d - a) = a: equal bit for bit |
| 503 | soft light a <= 0.25 -> a < 0.25 | at a = 0.25 the polynomial ((16a - 12)a + 4)a = ((-8)(0.25) + 4)(0.25) = 0.5 and sqrt(0.25) = 0.5 are both exact |
