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

## Limits, stated plainly
* No Enscape setting was varied beyond field of view and exposure: time of day, sky presets, materials (glass, emissive, roughness), lights, depth of field, effects, and resolution/quality are not yet measured. The digests list them (ranges and defaults) so case requests can target them.
* Two passes, three frames per case; the second pass repeated the first exactly within the check, but it is one machine, one GPU and one sun position (Enscape's default).
* Cloud-linked features (asset library page, AI enhancer, scene upload, notifications, Veras) were not touched; the asset library page failed to load locally and the others need a vendor sign-in.
* Enscape's code was not examined (decision D2 stands); "how it is coded" is covered by observed behaviour only.
* Rhino and Enscape were restarted several times during the session; the open document is an unsaved scratch model.
