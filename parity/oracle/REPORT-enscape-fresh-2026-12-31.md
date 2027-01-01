# Enscape 4.18.0.1529 inside Rhino 8 (2026-12-31), fresh observation, Observer side

Host: Rhino 8.36.26296.17001 (Educational). GPU: NVIDIA GeForce RTX 5090 Laptop GPU (also recorded in every golden record). Started from scratch; the earlier session's Enscape data was not used.
Files: `parity/oracle/enscape/fresh/`. Statistics, counts and enumerations only. Control labels, internal control identifiers, window titles, asset names, screenshots and all frames stay on this machine.

## What was measured
| Area | Method | Result |
|---|---|---|
| Our own render scenes | 10 analytic scenes built by script in Rhino (grey albedo ramp x2 orders, coloured tiles, stripe wall at lens 20/35/50, sky at three pitches, post with shadow); Enscape restarted per scene (it reads the Rhino camera at start), 3 frames exported per case through its normal image export as OpenEXR (linear float), two full passes | `golden_pass1.jsonl`, `golden_pass2.jsonl`: 10 of 10 cases measured in both passes (30 frames each). Determinism check: 10 cases, 0 flagged values (tolerance 1% plus four times the run spread) |
| Control response | One frame per setting on the stripe wall and the ramp: horizontal field-of-view slider at 40, 90, 140; exposure slider at 0, 25, 50, 75, 100; auto-exposure on | `golden_control_response.jsonl`: 9 records |
| Workspace modes | All 9 workspace modes selected and their controls read through the accessibility interface | `ui_modes_digest.jsonl`: element counts by type per mode |
| Visual Settings | All 5 tabs (rendering, image, atmosphere, sky, capture) read: every slider's default, minimum, maximum and step; checkbox defaults; dropdown item counts | `ui_visual_settings_digest.jsonl`: values are numbers only |
| Rhino-side commands | The plug-in registers 11 commands in Rhino's command list (identifiers) | `rhino_plugin_commands.json` |

## Findings (own words, each backed by records)
* **Radiance response to albedo is linear.** On the grey ramp, measured linear luminance divided by linear albedo is 3.14 to 3.28 for the eight lighter tiles and 4.16 for the darkest tile (ambient light raises the dark end). Pass 1 and pass 2 agree to 1e-4; frame-to-frame spread of tile means is at most 3.5e-4 (`ENS-ALB-0001`).
* **Field of view:** Enscape ignores Rhino's lens length. All three lens settings (20, 35, 50 mm) rendered a 90 degree horizontal field of view (`ENS-CAM-0001..3`). Enscape's own field-of-view slider (range 10 to 140) is exactly the horizontal angle in degrees: 40, 90 and 140 measured as 39.97, 90.00 and 139.94 (`ENS-CTL-FOV*`).
* **Exported EXR is independent of exposure.** Exposure slider 0, 25, 50, 75 and auto-exposure gave identical tile luminances (differences below 1e-3). So the exposure control affects display only, not the linear export. Anomaly, not explained: at slider 100 the two brightest tiles read 1.50 instead of 1.91 and 2.48 (`ENS-CTL-EXP100`); treat slider 100 as unverified.
* **Camera:** Enscape takes its starting camera from Rhino's perspective view when it starts; it does not follow later camera changes made by script, by a standard Rhino view command, or by moving inside Enscape (Rhino's camera is not updated either), even with view synchronisation reported on. Every scene therefore needs an Enscape restart. A camera exactly perpendicular to the ground works.
* **Defaults reset at each start:** auto-exposure is on and the Output tab values return to defaults (EXR format, resolution and folder settings did not persist); the image export always opens a Save dialog.
* **Export:** OpenEXR frames are 1920 x 1080 half-float RGB in the default window size, independent of the HD setting on the Output tab.
* **Shadow and sky records** (`ENS-SHD-0001`, `ENS-SKY-0001..3`) carry the measured shadow extent and row luminance profiles; the sun direction was not varied, so no time-of-day curve yet.

## Addendum: setting-by-setting response (68 frames, `golden_setting_response.jsonl`, cases in `ax_cases.jsonl`)
One frame per setting value on the post-and-shadow scene, one control changed at a time from Enscape's defaults, compared with a default-settings baseline frame taken with the same camera (`vs_baseline`: global mean linear ratio per channel, mean absolute difference, share of pixels changed by more than 1%).
* **No effect on the exported EXR (ratio 1.000, at most 0.04% of pixels differ):** every Image-tab control (auto contrast, highlights, shadows, saturation, colour temperature, motion blur, lens flare, bloom, vignette, chromatic aberration), night-sky brightness, artificial-light brightness (no artificial lights in the scene), ambient brightness, fog height, sky rotation, contrail amount, and the sky sources other than preset 7. These are display-side post effects or had nothing to act on in this scene.
* **Sun brightness is linear:** mean scene luminance relative to default is 0.224 at slider 0, 1.000 at the default 80, 2.166 at 200, 5.082 at 500, i.e. 0.224 + 0.0097 x slider (a constant sky floor plus sun term).
* **Clouds:** density 100 or variety 0 lower the mean to about 0.19 of default; density 0 gives 0.96; variety 100 gives 0.99; cirrus 0 gives 0.89 and cirrus 100 gives 1.08.
* **Time of day** (Enscape's `i` key, render view focused; frames after 10, 16, 22, 28 presses): mean luminance falls to 0.952, 0.900, 0.833, 0.775 of the start, and the shadow turns (every frame changed). The first two attempts at this series were discarded because the view did not have key focus.
* **Fog intensity 100** lowers the red and green means slightly (0.992, 0.997) and changes 10% of pixels; fog intensity 0 and fog height had no measurable effect here.
* **Shadow sharpness** 0 and 100 change about 1% of pixels (soft/hard edges only).
* **Render style and projection change the image completely:** style modes 1 to 5 give mean ratios 2.16, 1.6, 3.47, 0.96, 0.96; two-point projection 0.77; orthographic 9.45 (different view); outlines 100 gives 0.77; depth of field 50 and 100 change 4% of pixels.
* Not held constant: some sweeps ran with the style/projection left at default by an explicit reset before each step; the first attempt at the style series was interrupted and repeated, so STYLE-4 was exported after a retry.

## Addendum 2: materials and lights (`golden_materials_lights.jsonl`, cases `ENS-MAT-0001`, `ENS-LGT-0000..0003`)
* **Materials** (six thin tiles over black and white stripes, our own Rhino material settings): glass (transparency 0.9, index 1.5) shows the stripes through it (ROI spread 1.74 against 0.08 for matte); an emissive tile renders flat and self-lit (0.54, spread 0.005); reflectivity 1.0 and shine 255 change the tile mean only a few percent in this view (0.89 and 0.77 against 0.81 for matte).
* **Point light:** with sun brightness 0 the ground is flat at 0.175 (sky floor). A point light 3 m above the ground adds a radial falloff whose centre-to-edge ratio matches inverse-square with cosine (measured 5.16, expected 5.3 for the rings seen). **Rhino's light intensity value 1.0 and 0.5 rendered identically**, so Enscape does not use it (`ENS-LGT-0001` against `0002`).
* **Spot light** (Rhino spot angle 30 degrees): a hard-edged bright disc, centre about 1.68 against 0.93 for the point light, with its edge at a ground radius of about 1.7 m, so the value behaves as the half-angle.
* Not done: rectangular lights, IES files, colour temperature of lights, material roughness and bump maps, glass index sweep.

## Limits, stated plainly
* No Enscape setting was varied beyond field of view and exposure: time of day, sky presets, materials (glass, emissive, roughness), lights, depth of field, effects, and resolution/quality are not yet measured. The digests list them (ranges and defaults) so case requests can target them.
* Two passes, three frames per case; the second pass repeated the first exactly within the check, but it is one machine, one GPU and one sun position (Enscape's default).
* Cloud-linked features (asset library page, AI enhancer, scene upload, notifications, Veras) were not touched; the asset library page failed to load locally and the others need a vendor sign-in.
* Enscape's code was not examined (decision D2 stands); "how it is coded" is covered by observed behaviour only.
* Rhino and Enscape were restarted several times during the session; the open document is an unsaved scratch model.
