#!/usr/bin/env python3
"""The rows of the CENSUS4 batch: rewritten statements, acceptance corpus, clauses, remainder rows.  Shared by apply_register_census4.py and make_manifest_census4.py.
Python 3.9, standard library only."""

DATA = "fam_blender_census4_tests.cpp with data/fam_blender_census4_data.h (gen_blender_census4.py)"
T = "extra::BlenderCensus4"
P = "D8-BLENDER-CENSUS-"
S = "D8-BLENDER-SPLITB-"


def row(num, rem, test, statement, corpus, threshold, clauses, remainder_text, note, tol_class="TOLERANCE", extra_tests=()):
    return {"id": P + num, "remainder": S + rem, "test": T + test, "tests": [T + test] + [T + t for t in extra_tests], "statement": statement, "corpus": DATA + ": " + corpus,
            "tolerance": {"class": tol_class, "threshold": threshold}, "clauses": clauses, "remainder_text": remainder_text, "note": note}


SIZE_CORPUS = ("64 cases (common sizes at 25, 50, 75, 100, 150 and 200 percent; sizes of 1 pixel; half-way cases such as 3 at 50 percent, 1200 at 0.125 percent and the values 1199 and 1201 either side of it; "
               "a percentage so small that the size would round to 0; the largest base 65536 and 65537, 0 and a negative base; the top percentage 10000, 10000.5 and the values one step either side of 10000; the smallest positive percentage; percentages of 0, -0, negative, "
               "not-a-number and infinite; 24 seeded cases) against exact rational arithmetic; every case is checked once as a width and once, paired with another case, as a height")
SIZE_TOL = "pixel counts equal exactly (integers); refusals give 0"
SIZE_REM = ("The part of the statement of {pid} that the size test leaves unpinned: how the number is entered and shown in the output panel, the shared custom resolution presets, how the "
            "percentage interacts with a render region and with border cropping, and the memory limit on very large sizes.")

ROWS = [
    row("0828", "5001", "ResolutionScale",
        "The kernel gives the width in pixels of the output image as the stated width scaled by the output percentage: max(1, floor(width x percentage / 100 + 1/2)) for a width of 1 to 65536 "
        "pixels and a percentage above 0 and up to 10000; a width outside that range, or a percentage that is zero, negative, above 10000, infinite or not a number, gives no size (0).",
        SIZE_CORPUS, SIZE_TOL,
        ["scaled width is max(1, floor(w x p / 100 + 1/2)) inside the accepted ranges", "half rounds up and just below half rounds down; a result under one pixel becomes one pixel",
         "width outside 1..65536 and percentage outside (0, 10000] or not finite give 0, checked either side of every limit"],
        SIZE_REM.format(pid="D8-BLENDER-CENSUS-0828"),
        "narrowed to the width arithmetic (ScaledSize); panel entry, presets, render region and memory limits are in D8-BLENDER-SPLITB-5001.", extra_tests=()),
    row("0829", "5002", "ResolutionScale",
        "The kernel gives the height in pixels of the output image as the stated height scaled by the output percentage: max(1, floor(height x percentage / 100 + 1/2)) for a height of 1 to 65536 "
        "pixels and a percentage above 0 and up to 10000; a height outside that range, or a percentage that is zero, negative, above 10000, infinite or not a number, gives no size (0).",
        SIZE_CORPUS, SIZE_TOL,
        ["scaled height is max(1, floor(h x p / 100 + 1/2)) inside the accepted ranges", "half rounds up and just below half rounds down; a result under one pixel becomes one pixel",
         "height outside 1..65536 and percentage outside (0, 10000] or not finite give 0, checked either side of every limit"],
        SIZE_REM.format(pid="D8-BLENDER-CENSUS-0829"),
        "narrowed to the height arithmetic (ScaledSize); panel entry, presets, render region and memory limits are in D8-BLENDER-SPLITB-5002."),
    row("0830", "5003", "ResolutionScale",
        "The kernel accepts an output percentage above 0 and up to 10000 (inclusive) and scales both image sides by it with half-up rounding and a floor of one pixel; 0, a negative percentage "
        "(including negative zero), anything above 10000 (10000.5 already), infinity and not-a-number are refused.",
        SIZE_CORPUS, SIZE_TOL,
        ["percentage 10000 accepted and 10000.5 refused, a tiny positive percentage accepted", "0, negative zero, negative, infinite and not-a-number percentages refused",
         "100 percent keeps the size, 50 halves it and 200 doubles it, with half-up rounding and a floor of one pixel"],
        SIZE_REM.format(pid="D8-BLENDER-CENSUS-0830"),
        "narrowed to the percentage range and rounding rule (ScaledSize); panel entry, presets, render region and memory limits are in D8-BLENDER-SPLITB-5003."),
    row("0831", "5004", "PixelAspect",
        "The kernel takes the horizontal pixel-shape number as part of the shape of a pixel: a pixel is (x / y) times as wide as it is tall, and a picture of w by h such pixels is displayed "
        "(w / h) x (x / y) times as wide as tall; a horizontal number below 1 or above 200, zero, negative, infinite or not a number gives no ratio (0).",
        "17 cases for the pixel ratio (with the horizontal number varied: square, 2 to 1, 4 to 3, 54 to 59, the limits 1 and 200 and the values just under and over them, one floating-point step under 1 and over 200, 0, negative, infinite and not a number) "
        "and 13 display cases (square, wide and tall pixels, a side of 0, 1 and negative, refused aspects) against exact rational ratios",
        "ratios within 1e-13 relative; refusals are exactly 0",
        ["pixel ratio equals x / y for x and y inside 1..200", "x below 1 or above 200 or not finite is refused, checked just inside and just outside both limits",
         "displayed picture ratio is (w / h) x (x / y); a side under 1 pixel or a refused aspect gives 0"],
        "The part of the statement of D8-BLENDER-CENSUS-0831 that the ratio test leaves unpinned: the aspect presets (square, wide-screen, video standards), the way the viewport and the "
        "image editor draw a stretched pixel and how the number is entered in the panel.",
        "narrowed to the pixel ratio and displayed ratio (PixelAspectRatio, DisplayAspect); presets and display drawing are in D8-BLENDER-SPLITB-5004.", extra_tests=()),
    row("0832", "5005", "PixelAspect",
        "The kernel takes the vertical pixel-shape number as part of the shape of a pixel: a pixel is (x / y) times as wide as it is tall, so a larger vertical number makes pixels narrower; "
        "a vertical number below 1 or above 200, zero, negative, infinite or not a number gives no ratio (0).",
        "15 cases for the pixel ratio (with the vertical number varied: 1, 2, 4 and 59 against fixed horizontal numbers, the limits 1 and 200 and the values just under and over them, one floating-point step under 1 and over 200, 0, negative, infinite and not "
        "a number) and 13 display cases against exact rational ratios",
        "ratios within 1e-13 relative; refusals are exactly 0",
        ["pixel ratio equals x / y and falls as y rises", "y below 1 or above 200 or not finite is refused, checked just inside and just outside both limits",
         "displayed picture ratio shrinks with y: (w / h) x (x / y)"],
        "The part of the statement of D8-BLENDER-CENSUS-0832 that the ratio test leaves unpinned: the aspect presets, the drawing of stretched pixels in the viewport and image editor, and entry in the panel.",
        "narrowed to the pixel ratio and displayed ratio (PixelAspectRatio, DisplayAspect); presets and display drawing are in D8-BLENDER-SPLITB-5005."),
]

FR_CORPUS = ("33 ranges (1 to 10 by 1, steps that land on the end, one short of it and two short, single frames, steps larger than, equal to and one more than the range, negative ranges, a range starting at 0, "
             "start after end, steps of 0 and -1, the limits -1000000 and 1000000 and one beyond each, count-only checks over the whole 2000001-frame span with six steps, and the lists of 250-frame ranges "
             "at steps 2, 24 and 25) against Python range() and exact integer division")
FR_TOL = "frame counts and lists equal exactly (integers); refusals give an empty list and count 0"
FR_REM = ("The part of the statement of {pid} that the range test leaves unpinned: entry in the panel and the timeline, the link to the scene's preview range, "
          "frame numbers in file names (see the placeholder and overwrite rows) and the behaviour of animation playback over the range.")

ROWS += [
    row("0835", "5006", "FrameRangeStepping",
        "The kernel starts the list of frames to render at the first frame: start, start + step, start + 2 x step and so on up to the end, for a first frame from -1000000 and not after the last frame; "
        "a first frame after the last one, or below -1000000, gives no frames.",
        FR_CORPUS, FR_TOL,
        ["first frame is the first listed frame, negative and zero starts included, a single frame range gives that frame", "start after end gives no frames, one frame after already refused",
         "start -1000000 accepted and -1000001 refused"],
        FR_REM.format(pid="D8-BLENDER-CENSUS-0835"),
        "narrowed to the list of frames (FrameList, FrameCount); panel entry, preview range and playback are in D8-BLENDER-SPLITB-5006."),
    row("0836", "5007", "FrameRangeStepping",
        "The kernel includes the last frame in the list when the step reaches it exactly and otherwise ends at the last listed frame not after it: (end - start) / step + 1 frames (integer division); "
        "a last frame above 1000000 gives no frames.",
        FR_CORPUS, FR_TOL,
        ["end is included when (end - start) is a multiple of the step, and the last frame stays below the end otherwise", "count is (end - start) / step + 1 in integer division, also over the full 2000001-frame span",
         "end 1000000 accepted and 1000001 refused"],
        FR_REM.format(pid="D8-BLENDER-CENSUS-0836"),
        "narrowed to the list of frames (FrameList, FrameCount); panel entry, preview range and playback are in D8-BLENDER-SPLITB-5007."),
    row("0837", "5008", "FrameRangeStepping",
        "The kernel renders every step-th frame of the range, the step being a whole number of at least 1: a step of 0 or below is refused with no frames, a step larger than the range leaves "
        "only the first frame, and a step equal to the span of the range (end - start) gives the first and the last frame.",
        FR_CORPUS, FR_TOL,
        ["step 1 lists every frame, step n lists every n-th starting at the first", "step 0 and negative steps are refused, on single-frame ranges too",
         "a step above the span leaves the first frame; a step equal to the span lists the first and last frame"],
        FR_REM.format(pid="D8-BLENDER-CENSUS-0837"),
        "narrowed to the stepping rule (FrameList, FrameCount); panel entry, preview range and playback are in D8-BLENDER-SPLITB-5008."),
    row("0838", "5009", "FrameRateTime",
        "The kernel converts between frames and seconds at a frame rate given as a rate (1 to 1000) and a base (0.01 to 120): a frame lasts base / rate seconds, frame f starts at "
        "f x base / rate seconds, and a time belongs to frame floor(seconds x rate / base + 1e-9), so a time within a billionth of a frame below a frame boundary counts as that frame; "
        "a rate or base outside its range, infinite or not a number, a non-finite time or a frame beyond +-1000000 is refused.",
        "30 frame-to-seconds cases (24, 25, 30 over 1.001, 12 and 60 rates, negative and zero frames, the limits of rate and base and the values just outside, one floating-point step outside each limit, zero, negative, infinite and "
        "not-a-number rate or base) and 33 seconds-to-frame cases (exact boundaries, one thousandth of a frame below a boundary, 0.2, 0.5, 0.9, 1.1 and 2 nanoframes below a boundary, 0.9 and 1.1 nanoframes below boundaries at 24 and 25 fps and below a negative boundary, the frame limits and one beyond, "
        "non-finite times) against exact rational arithmetic, plus a round trip of frames -2000 to 2000 at four rates",
        "seconds within 1e-13 relative; frames equal exactly; refusals are NaN (seconds) or not-ok (frames)",
        ["frame to seconds is f x base / rate for a rate in 1..1000 and a base in 0.01..120, refused outside them", "seconds to frame is floor(s x rate / base + 1e-9), refused for non-finite times and frames beyond +-1000000, "
         "both sides of the 1e-9 snap",
         "limits of rate and base checked just inside and outside; a frame converted to seconds and back returns the same frame at 24, 25, 30/1.001 and 60"],
        "The part of the statement of D8-BLENDER-CENSUS-0838 that the conversion test leaves unpinned: the list of named frame-rate presets, the entry of a custom rate in the panel, "
        "audio synchronisation, drop-frame timecode and how a changed rate retimes existing animation.",
        "narrowed to the frame/time arithmetic (FrameSeconds, FrameAtSeconds); presets, timecode and retiming are in D8-BLENDER-SPLITB-5009."),
]

ROWS += [
    row("0760", "5010", "DisplayGamma",
        "The kernel applies a display gamma g by raising each colour channel above 0 to the power 1 / g (channels at or below 0 stay as they are); a gamma that is not finite or not above 0 "
        "leaves the colour unchanged.",
        "14 colours (gamma 1, 2, 0.5, 1.8, 2.2, 2.4, 10, 0.001 and 1e-9; HDR values; zero and negative channels) and refused gammas 0, -2.2, not a number and infinity against python pow(v, 1/g)",
        "channels within 1e-12 relative",
        ["each channel above 0 becomes v ^ (1 / g), gamma 1 changes nothing", "channels at or below 0 are left as they are", "gamma 0, negative, infinite or not a number leaves all channels unchanged"],
        "The part of the statement of D8-BLENDER-CENSUS-0760 that the power-law test leaves unpinned: how the gamma setting is combined with the view transform and the look, "
        "its interaction with the exposure, the display-device presets and the panel entry.",
        "narrowed to the power law (DisplayGamma); view transform, look and presets are in D8-BLENDER-SPLITB-5010."),
    row("0759", "5011", "ExposureStops",
        "The kernel scales every colour channel by two to the power of the exposure given in stops: 0 stops changes nothing, +1 doubles, -1 halves and fractional stops scale by 2^s; "
        "negative channel values scale the same way.",
        "10 colours (0, +-1, 0.5, -3.25, 10, -10, 1/3 and 2 stops; HDR values; negative channels) against python 2.0 ** s",
        "channels within 1e-12 relative",
        ["factor 2^s on every channel for whole and fractional s", "0 stops is the identity, negative channels scale like positive ones"],
        "The part of the statement of D8-BLENDER-CENSUS-0759 that the scaling test leaves unpinned: the order of the exposure against the view transform and the look, the display "
        "response, the panel range of the control and its animation.",
        "narrowed to the exposure scale (Exposure); order against the view transform and the panel are in D8-BLENDER-SPLITB-5011."),
    row("0461", "5012", "GammaNode",
        "The kernel's gamma node raises each colour channel above 0 to the given power (gamma 1 changes nothing, 2 squares, 0.5 takes the square root, 0 gives 1, a negative gamma inverts "
        "positive channels); channels at or below 0 are left unchanged.",
        "12 colours (powers 1, 2, 0.5, 2.2, 0, -1, 1.5, 3, 0.45 and 2.4; HDR values; zero and negative channels) against python v ** g",
        "channels within 1e-12 relative",
        ["each channel above 0 becomes v ^ gamma for any real gamma", "channels at or below 0 are unchanged", "gamma 1 is the identity and gamma 0 gives 1 for positive channels"],
        "The part of the statement of D8-BLENDER-CENSUS-0461 that the power test leaves unpinned: the node's image and mask inputs, the per-pixel factor of its second input, "
        "alpha handling and the node-editor presentation.",
        "narrowed to the channel power (Gamma); node inputs, masks and alpha are in D8-BLENDER-SPLITB-5012."),
    row("0480", "5013", "InvertColour",
        "The kernel's invert node blends a colour with its complement: the result is colour x (1 - f) + (1 - colour) x f per channel, so f = 0 keeps the colour, f = 1 gives the complement, "
        "f = 0.5 gives mid grey and values outside 0..1 for f or the colour follow the same line.",
        "11 colours with factors 0, 0.25, 0.5, 0.75, 1, 1.5, 2 and -0.5, negative and HDR channels, white and black against the formula",
        "channels within 1e-12 relative",
        ["f = 0 keeps, f = 1 complements, f = 0.5 gives 0.5 for every channel", "the blend is linear in f, also for f outside 0..1 and channels outside 0..1"],
        "The part of the statement of D8-BLENDER-CENSUS-0480 that the blend test leaves unpinned: the alpha channel, the per-pixel factor input of the texture node and the node preview.",
        "narrowed to the colour blend (InvertColor); alpha and the node preview are in D8-BLENDER-SPLITB-5013."),
    row("0499", "5014", "RgbToBw",
        "The kernel turns a colour into grey with the luminance weights 0.2126, 0.7152 and 0.0722 of the Rec. 709 primaries: grey = 0.2126 r + 0.7152 g + 0.0722 b.",
        "13 colours (black, white, each primary, mid grey, mixed and HDR colours, a negative channel, seeded values) against the weighted sum",
        "value within 1e-13 relative",
        ["each primary contributes its own weight, so a swapped weight or colour order is seen", "black gives 0, white gives 1 and the weights are linear for HDR and negative channels"],
        "The part of the statement of D8-BLENDER-CENSUS-0499 that the weighting test leaves unpinned: the alpha output, the treatment of other working colour spaces and the node's single-channel output type.",
        "narrowed to the luminance weights (RgbToBw); alpha and other colour spaces are in D8-BLENDER-SPLITB-5014."),
    row("0481", "5015", "MixColours",
        "The kernel mixes two colours per channel with a factor f in eight blend modes: mix a(1-f)+bf; multiply a(1-f)+abf; screen a(1-f)+(1-(1-a)(1-b))f; overlay (a under 0.5: 2ab, otherwise "
        "1-2(1-a)(1-b)) blended in by f; add a+fb; subtract a-fb; difference a(1-f)+|a-b|f; divide a(1-f)+(a/b)f, which leaves a alone where b is 0; an optional clamp limits the result to 0..1, "
        "and no clamp is the default.",
        "248 mixes (eight modes; f = 0 and 1 on two colour pairs, f = 0.35, -0.5 and 1.5 on six colour pairs including HDR channels, negative channels of the second colour and a first colour of 0 against negative second channels; clamped at f = 1 and 1.5 and unclamped; divide by zero, overlay just under, at and just over a = 0.5, "
        "calls with the clamp argument left out) against the formulas written out in the generator",
        "channels within 1e-12 relative",
        ["the eight blend formulas for any f, also outside 0..1", "divide by 0 leaves the base channel; overlay switches at a = 0.5 with both sides tested",
         "the clamp limits to 0..1 and is off by default"],
        "The part of the statement of D8-BLENDER-CENSUS-0481 that the blend test leaves unpinned: the darken and lighten modes (whose formula needs a decision), the remaining modes "
        "(dodge, burn, hue, saturation, colour, value, soft light, linear light), the alpha channel and the node's per-pixel factor input.",
        "narrowed to eight blend formulas (MixColors); darken, lighten and the other modes are in D8-BLENDER-SPLITB-5015."),
    row("0479", "5016", "HueSaturation",
        "The kernel shifts the hue, saturation and value of a colour in the hue/saturation/value model and blends the result with the input by a factor: the hue is rotated by (hue - 0.5) of a turn "
        "(0.5 means no shift, results wrap), saturation is multiplied and then limited to 0..1, value is multiplied, the result is mixed with the input by the factor and negative channels are raised to 0; "
        "the conversions to and from hue/saturation/value follow the usual hexagonal model (hue 0 red, 1/3 green, 2/3 blue).",
        "22 colour to hue/saturation/value cases (primaries, secondaries, ties between channels, grey, black, HDR, every sextant), 19 hue/saturation/value to colour cases (every sextant, hues of 1, 1.25, -0.25 "
        "and a hair below 0, zero saturation, HDR value) and 21 node cases (hue shifts, saturation limit, value, factors 0 to 1.5 and -1) against python colorsys and the stated formula",
        "channels within 1e-12 relative",
        ["rgb to hue/saturation/value follows the hexagonal model, ties and grey included", "hue/saturation/value to rgb follows it too, hue wrapping every whole turn",
         "hue rotates by (hue - 0.5) of a turn and wraps, saturation scales and stays within 0..1, value scales", "the factor blends result and input (0 keeps the input) and negative results are raised to 0"],
        "The part of the statement of D8-BLENDER-CENSUS-0479 that the hue/saturation/value test leaves unpinned: the alpha channel, the node's per-pixel factor input, "
        "preservation of luminance and the display of the node in the editor.",
        "narrowed to the HSV shift (RgbToHsv, HsvToRgb, HueSaturationValue); alpha and the node preview are in D8-BLENDER-SPLITB-5016."),
    row("0467", "5017", "MapRange",
        "The kernel remaps a number from a source range to a target range: f = (v - from_min) / (from_max - from_min), result = to_min + f x (to_max - to_min); a source range of zero width gives 0 "
        "(before the clamp); stepped mode uses floor(f x (steps + 1)) / steps (0 for steps of 0 or less); smooth and smoother step clamp f to 0..1 and apply 3f^2 - 2f^3 or 6f^5 - 15f^4 + 10f^3; "
        "the optional clamp limits the result between the two target values whichever is larger.",
        "104 cases (the four modes over 26 inputs each: midpoints, ends, outside the source range with and without the clamp, a reversed source and a reversed target, a source of zero width, "
        "steps 0, -2, 1, 3, 5 and 10) against the formulas in python",
        "result within 1e-12 relative",
        ["linear remap for ordinary, shifted and reversed ranges", "zero-width source range gives 0, and the clamp then pulls it into the target", "the clamp limits to the target interval in either direction",
         "stepped, smooth and smoother step formulas with step counts of 0 or less handled"],
        "The part of the statement of D8-BLENDER-CENSUS-0467 that the remap test leaves unpinned: the vector form of the node, the per-pixel input sockets, "
        "how the stepped mode behaves at a factor above 1 in other tools and the node-editor presentation.",
        "narrowed to the number remap (MapRange); vector form and sockets are in D8-BLENDER-SPLITB-5017."),
    row("0469", "5018", "MathArithmetic",
        "The kernel's number-math node computes the arithmetic, power, root and comparison operations: add, subtract, multiply, divide (0 when dividing by 0), multiply-add, power (a negative base "
        "only for exponents whose fractional part is below 0.001 or above 0.999, using the nearest whole exponent, otherwise 0), logarithm (0 unless both inputs are above 0), square root and its "
        "inverse (0 below 0, and 0 for the inverse at 0), absolute value, exponential, minimum, maximum, less than, greater than, sign, and compare within a tolerance that is at least 1e-5.",
        "101 cases for the 17 operations (including divide by zero, 0 to the power of 0, negative bases with exponents just either side of the 0.001 and 0.999 limits, logarithms with a base of 0 or negative and with an infinite number, "
        "the edge of the compare tolerance on both sides with and without a tolerance input, and calls with the later inputs left out) against python math",
        "result within 1e-12 relative",
        ["add, subtract, multiply, divide with the 0 result for a zero divisor and multiply-add", "power incl. the negative-base exponent rule on both sides of 0.001 and 0.999; logarithm, roots and exponential with their 0 results",
         "minimum, maximum, less than, greater than and sign at their boundaries", "compare is true when |a - b| <= max(c, 1e-5), boundaries both sides; inputs left out default to 0"],
        "The part of the statement of D8-BLENDER-CENSUS-0469 that the arithmetic test leaves unpinned: the clamp option of the node, per-pixel images as inputs, "
        "the rounding, modulo, wrap and angle operations (see the sibling row) and the node's presentation.",
        "narrowed to the arithmetic operations (MathNode); clamp option and image inputs are in D8-BLENDER-SPLITB-5018."),
    row("0498", "5019", "MathRounding",
        "The kernel's number-math node computes the rounding, modulo, wrapping, snapping and angle operations: round half up (floor(a + 1/2)), floor, ceiling, truncate, fraction a - floor(a), "
        "truncated modulo (sign of a) and floored modulo (sign of b) with 0 for a zero divisor, wrap of a into [c, b), snap to a multiple of b (floor(a / b) x b, 0 for b = 0), ping-pong of period 2b "
        "between 0 and b, sine, cosine, tangent, two-argument arctangent and the degree/radian conversions.",
        "95 cases for 16 operations (negative inputs, half-way values, zero divisors, negative divisors and snap steps, empty wrap ranges (5 with maximum 2 and minimum 2, and a negative one), reversed wrap ranges, ping-pong with 0 and negative extent, "
        "angles at multiples of pi/4) against python math",
        "result within 1e-12 relative",
        ["round (half up), floor, ceiling, truncate and fraction for negative and positive inputs", "truncated and floored modulo with their zero-divisor and negative-divisor results",
         "wrap, snap and ping-pong including their degenerate extents", "sine, cosine, tangent, arctangent of two numbers and the angle conversions"],
        "The part of the statement of D8-BLENDER-CENSUS-0498 that the rounding test leaves unpinned: the clamp option, inputs as images or fields, the arithmetic operations (see the sibling row) "
        "and the node's presentation.",
        "narrowed to the rounding and angle operations (MathNode); clamp option and image inputs are in D8-BLENDER-SPLITB-5019."),
    row("0465", "5020", "ColorRampLinear",
        "The kernel maps a number to a colour with a list of colour stops by linear interpolation: below the first stop and above the last stop the end colours hold, between two stops the colour "
        "is the blend by (x - p0) / (p1 - p0), a number exactly at a stop gives that stop's colour, stops at the same position make a jump, and an empty list gives black.",
        "the 96 linear cases of the 288 ramp cases (three, four, two and one-stop ramps, ramps with two stops at the same position in the middle, at the front and at the back; 15 positions from -1 to 1.5 for each ramp except 10 of them for the one-stop and the middle-duplicate ramps; an empty ramp) against a ramp evaluator in python; the slot after the last stop holds not-a-number so that a read past the end shows",
        "channels within 1e-12 relative",
        ["end colours hold outside the stops", "blend by (x - p0) / (p1 - p0) between neighbouring stops and the stop colour exactly at a stop", "duplicate positions jump and an empty or one-stop ramp is handled"],
        "The part of the statement of D8-BLENDER-CENSUS-0465 that the linear test leaves unpinned: the colour-space and hue-based interpolation modes, alpha, stop editing in the panel, "
        "the node's presentation and a position that is not a number (a one-stop ramp then reads past its list of stops, so it is outside the claim).",
        "narrowed to linear interpolation on sorted stops (ColorRamp); other interpolation spaces and editing are in D8-BLENDER-SPLITB-5020."),
    row("0496", "5021", "ColorRampConstantEase",
        "The kernel maps a number to a colour with a list of sorted colour stops either by holding the colour of the lower stop (constant) or by easing between neighbouring stops with 3t^2 - 2t^3; "
        "outside the stops the end colours hold, stops at the same position make a jump and an empty list gives black.",
        "the 192 constant and ease cases of the 288 ramp cases (three, four, two and one-stop ramps, ramps with two stops at the same position in the middle, at the front and at the back; 15 positions from -1 to 1.5 for each ramp except 10 of them for the one-stop and the middle-duplicate ramps; an empty ramp) against a ramp evaluator in python",
        "channels within 1e-12 relative",
        ["constant interpolation holds the lower stop's colour up to the next stop and takes the next stop's colour exactly at it", "ease interpolation blends with 3t^2 - 2t^3 between neighbouring stops",
         "end colours hold, duplicate positions jump, empty ramps give black"],
        "The part of the statement of D8-BLENDER-CENSUS-0496 that the constant and ease test leaves unpinned: the spline and colour-space interpolation modes, alpha, stop editing in the panel, "
        "the node's presentation and a position that is not a number (a one-stop ramp then reads past its list of stops, so it is outside the claim).",
        "narrowed to constant and ease interpolation on sorted stops (ColorRamp); other modes and editing are in D8-BLENDER-SPLITB-5021."),
    row("0486", "5022", "GradientBlend",
        "The kernel's gradient texture gives a value in 0..1 from a position: linear x; quadratic max(x, 0)^2; easing 3x^2 - 2x^3 of x limited to 0..1; diagonal (x + y)/2; spherical max(1 - |p|, 0); "
        "quadratic sphere the square of that; radial atan2(y, x) / 2pi + 0.5; every result is limited to 0..1.",
        "126 positions (18 per type: the origin, the axes, diagonals, negative and out-of-range positions, points either side of the branch cut of the angle, the unit sphere) against the formulas in python",
        "value within 1e-12 relative",
        ["linear, quadratic, easing and diagonal formulas with the limit to 0..1", "spherical and quadratic sphere with the length of the 3D position", "radial angle with both sides of the cut, every result limited to 0..1"],
        "The part of the statement of D8-BLENDER-CENSUS-0486 that the formula test leaves unpinned: the texture's flip and axis options, its colour output and the connection to the "
        "texture-coordinate inputs and the node preview.",
        "narrowed to the seven gradient formulas (GradientTexture); options and outputs are in D8-BLENDER-SPLITB-5022."),
    row("0468", "5023", "MapValue",
        "The kernel's map-value node computes (v + offset) x size, then raises the result to the minimum when that limit is enabled and then lowers it to the maximum when that limit is "
        "enabled; the limits can be switched on separately and when crossed the maximum decides.",
        "20 cases (identity, offset before size, negative and zero size, fractional values, each limit alone, both limits at, below, above and inside, equal values at the limits, crossed limits with "
        "one or both enabled) against the formula in python",
        "result within 1e-13 relative",
        ["the result is (v + offset) x size", "the minimum and maximum act only when enabled, equal values stay and the order is minimum then maximum"],
        "The part of the statement of D8-BLENDER-CENSUS-0468 that the arithmetic test leaves unpinned: the per-pixel image inputs and the node's presentation.",
        "narrowed to the scalar formula (MapValue); image inputs are in D8-BLENDER-SPLITB-5023."),
]

ROWS += [
    row("0891", "5024", "MistPassLinear",
        "The kernel gives the mist pass value of a surface at a distance z from the camera with linear falloff as 1 - clamp((z - start) / depth, 0, 1): 1 up to the start distance, "
        "falling evenly to 0 at start + depth and staying 0 beyond; a depth of 0 or below, a start below 0, a non-finite start or depth, or a distance that is not a number gives no value (not a number); an infinite distance is clamped like any distance beyond the ends of the range, giving 0 for plus infinity and 1 for minus infinity.",
        "24 distances for the linear falloff (before, at, just past, a quarter, halfway, three quarters, just before and at the end, beyond, negative, tiny depth, small start, refused start and depth, a start just under 0, a depth of 1e-300, "
        "non-finite distances) against the formula",
        "value within 1e-13 relative; refusals are not a number; infinite distances give exactly 0 and 1",
        ["value 1 at and before the start, 0 at and beyond start + depth, evenly falling between", "start below 0, depth at or below 0, a non-finite start or depth and a distance that is not a number are refused", "plus infinity distance gives 0 and minus infinity gives 1"],
        "The part of the statement of D8-BLENDER-CENSUS-0891 that the linear test leaves unpinned: the pass as an image output, its storage precision and its use in the compositor.",
        "narrowed to the linear mist value (MistValue); the pass output is in D8-BLENDER-SPLITB-5024.", extra_tests=()),
    row("0948", "5025", "MistWorldFalloff",
        "The kernel's world mist takes a start distance (0 or more), a depth (above 0) and a falloff curve: with t = clamp((z - start) / depth, 0, 1) the value is 1 - t^2 (quadratic), 1 - t (linear) "
        "or 1 - sqrt(t) (inverse quadratic); settings with a depth of 0 or below, a negative start or a non-finite value are refused.",
        "48 cases for the quadratic and inverse quadratic falloffs (same 24 distances as for the linear one) plus the refused-settings checks of the helper at 0 and 1e-300 depth against the formulas",
        "value within 1e-13 relative; refusals are not a number",
        ["quadratic falloff 1 - t^2 and inverse quadratic falloff 1 - sqrt(t)", "t is clamped, so the value is 1 up to the start and 0 from start + depth on", "refused settings give not a number",
         "start 0 and a tiny depth are accepted, depth 0 and a negative start are refused"],
        "The part of the statement of D8-BLENDER-CENSUS-0948 that the falloff test leaves unpinned: the viewport display of the mist limits, the camera's mist display option, "
        "the colour of the mist and the interaction with volumes.",
        "narrowed to the quadratic and inverse quadratic mist curves and the settings limits (MistValue, ValidMist); viewport display and volumes are in D8-BLENDER-SPLITB-5025."),
    row("0721", "5026", "ShutterLength",
        "The kernel's motion blur shutter is a number from 0 to 10 of frames: the span of time that is open for a frame is that long wherever it sits; a negative shutter, above 10, "
        "infinite or not a number, or a frame that is not finite, is refused.",
        "54 cases (three positions times 18: half, full, zero, quarter, long, the limit 10, 10.0625 and one floating-point step over 10, negative, -1e-5, negative frame, fractional frame, non-finite shutter and frame, 1e-9) "
        "against t1 - t0 = shutter",
        "span length within 1e-12 relative; refusals not ok",
        ["the open span lasts exactly shutter frames in all three positions", "shutter 0 gives an empty span, 10 is accepted and 10.0625 is refused", "negative or non-finite shutter and frame are refused"],
        "The part of the statement of D8-BLENDER-CENSUS-0721 that the span test leaves unpinned: the shutter curve, the rolling shutter and the way the span is used by each render engine.",
        "narrowed to the length of the open span (ShutterInterval); the curve and rolling shutter are in D8-BLENDER-SPLITB-5026."),
    row("0720", "5027", "ShutterPlacement",
        "The kernel places the open shutter span around the frame time: at the start [frame, frame + shutter], centred [frame - shutter/2, frame + shutter/2] or at the end [frame - shutter, frame].",
        "54 cases (three positions times 18 shutters and frames, see the shutter length row) against the three interval formulas",
        "span ends within 1e-13 relative",
        ["start, centre and end placement of the span for whole, negative and fractional frames", "a refused shutter or frame gives no span"],
        "The part of the statement of D8-BLENDER-CENSUS-0720 that the placement test leaves unpinned: the panel presentation and the use of the span by the render engines and the viewport.",
        "narrowed to the placement of the span (ShutterInterval); panel and engine use are in D8-BLENDER-SPLITB-5027."),
    row("0725", "5028", "ShutterSteps",
        "The kernel takes the motion blur steps (1 to 256) as the number of sample times across the open shutter span: the midpoints of that many equal parts, t0 + (i + 1/2) x (t1 - t0) / steps; "
        "0, a negative number, more than 256 or a refused span gives no samples.",
        "13 cases (1, 2 and 7 steps at the start position, 3 and 8 steps at the centre, 4 and 5 steps at the end, a zero-length span with 3 steps, 0 and -3 steps, 256 and 257 steps, a refused shutter, seven steps with a negative frame) against the midpoint formula",
        "sample times within 1e-12 relative; counts equal",
        ["steps midpoints evenly spaced across the span", "a zero-length span puts every sample at one time", "steps 0, negative or above 256 and refused spans give no samples, 256 is accepted"],
        "The part of the statement of D8-BLENDER-CENSUS-0725 that the midpoint test leaves unpinned: weighting of the samples by the shutter curve, the interplay with sub-frame sampling in the render "
        "engines and the panel limits.",
        "narrowed to the sample times (ShutterSamples); weighting and engine interplay are in D8-BLENDER-SPLITB-5028."),
    row("0696", "5029", "ClampLight",
        "The kernel limits the direct light of a sample by scaling the colour so that its largest channel equals the direct clamp value when it is above it (ratios between channels kept); a clamp "
        "of 0, below 0 or not a number switches the clamp off, and the direct clamp does not change the indirect light.",
        "16 single-sample cases (limit off at 0, negative and not a number, below, at and just over the limit, each channel as the largest, a tie, negative channels, tiny and huge limits) and 10 direct plus "
        "indirect cases against the scaling formula",
        "channels within 1e-13 relative",
        ["largest channel scaled to the limit above it, the other channels in proportion, nothing at or below the limit", "limit 0, negative or not a number is off",
         "the direct limit leaves the indirect light alone, the two parts are added"],
        "The part of the statement of D8-BLENDER-CENSUS-0696 that the clamp test leaves unpinned: where in the render engine the clamp is applied per sample, its interplay with denoising "
        "and with the caustic settings, and the panel limits.",
        "narrowed to the sample scaling law and the direct/indirect split (ClampSample, ClampedLight); engine placement and denoising are in D8-BLENDER-SPLITB-5029."),
    row("0697", "5030", "ClampLight",
        "The kernel limits the indirect light of a sample by scaling the colour so that its largest channel equals the indirect clamp value when it is above it (ratios between channels kept); "
        "a clamp of 0, below 0 or not a number switches it off, and the indirect clamp does not change the direct light.",
        "16 single-sample cases and 10 direct plus indirect cases (see the direct clamp row) against the scaling formula",
        "channels within 1e-13 relative",
        ["largest channel scaled to the limit above it, the other channels in proportion, nothing at or below the limit", "limit 0, negative or not a number is off",
         "the indirect limit leaves the direct light alone, the two parts are added"],
        "The part of the statement of D8-BLENDER-CENSUS-0697 that the clamp test leaves unpinned: where in the render engine the clamp is applied per sample, its interplay with denoising "
        "and with the caustic settings, and the panel limits.",
        "narrowed to the sample scaling law and the direct/indirect split (ClampSample, ClampedLight); engine placement and denoising are in D8-BLENDER-SPLITB-5030."),
]

# sanity: the number of clause tags in the test file must match; make_manifest checks it
