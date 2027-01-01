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
* **Export:** OpenEXR frames are half-float RGB. The size follows the Output-tab resolution setting: Full HD (the default after every start) gives 1920 x 1080, HD gives 1280 x 720, Ultra HD gives 3840 x 2160 (`ENS-RES-HD`, `ENS-RES-UHD`). Settings return to defaults after each Enscape start unless set again. (An earlier note here said the setting had no effect; that was wrong: every earlier frame was taken right after a start, i.e. at the Full HD default.)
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

## Addendum 2 (corrected): materials, lights, PBR materials, rendering quality, extra channels
`golden_materials_lights.jsonl` (14 records: `ENS-MAT-0001`, `ENS-LGT-0000..0006`, `ENS-PBR-0001..0002`, `ENS-QUAL-*`, `ENS-CH-0001`; cases in `cases.jsonl` and `qual_cases.jsonl`).
**Correction:** an earlier version of this addendum (lights and PBR frames) was wrong: the scene builder did not remove the previous case's light, so several light scenes contained leftover lights (which is why "intensity 1.0 and 0.5 rendered identically"). The builder now purges light objects and logs the count; the whole light series was re-exported and replaced. The corrected findings:
* **Point light, Rhino intensity 1.0:** adds a radial falloff (ring luminance 0.929 at the centre to 0.320 at the edge over a 0.175 floor with the sun at 0) that matches inverse-square with cosine for a light 3 m up (measured ratio of added light centre to edge 5.2, expected 5.3).
* **Point light, Rhino intensity 0.5: nothing is rendered** (flat 0.175, identical to no light). Rhino's intensity value therefore gates the light rather than scaling it; values between 0.5 and 1.0 were not tried.
* **Spot light:** the Rhino spot angle is the half-angle. Disc radius on the ground at 3 m height: 15 degrees gives about 0.8 m, 30 degrees about 1.5 m, 45 degrees about 2.9 m (`ENS-LGT-0005`, `0003`, `0006`), each with a soft edge of roughly 0.4 m; centre brightness equals the point light's (0.929), so the cone does not concentrate light.
* **Rectangular light** (2 m square, 3 m up, pointing down): much weaker and flatter: 0.276 at the centre to 0.194 at the edge (`ENS-LGT-0004`).
* **Materials (legacy Rhino material fields):** glass (transparency 0.9) shows the stripes behind it (ROI spread 1.47 against 0.07 for matte); an emissive tile renders flat and self-lit (0.538); reflectivity 1.0 and shine 255 change the tile mean only a few percent in this view.
* **Rhino PBR materials (`ENS-PBR-0001`):** roughness 0, 0.25, 0.5, 0.75, 1.0 give tile luminance 0.671, 0.683, 0.701, 0.736, 0.736 (brighter and saturating above 0.75); metallic 1.0 with roughness 0.2 renders dark (0.096).
* **PBR glass (`ENS-PBR-0002`):** opacity 0.1 with index of refraction 1.0, 1.33, 1.5, 2.0, 2.5 gives the same tile luminance (1.44, differences below 0.3%): the index had no visible effect in this view. Opacity 0.5 gives 1.89 (less see-through).
* **Rendering quality** (ramp scene, two frames each): Draft renders about 9% darker than Medium, High and Ultra in the mid and light tiles (ratios 0.91 to 0.92, e.g. tile 5: 0.642 against 0.702); Medium, High and Ultra agree within 1%. Within-tile noise falls from Medium to Ultra (tile spread 0.0026 against 0.0004 on one tile).
* **Extra channels:** turning on the object-id, material-id, depth and alpha export writes four separate 8-bit PNG files next to the EXR (the EXR itself stays RGB only). With our ground slab and nine tiles the object-id image holds 58 distinct colours and the material-id image 59 (edges included); the depth image is 254 to 255 on the 20 m default range at 10 m camera distance; the alpha mask is fully opaque.

## Addendum 3: how Rhino lights become Enscape lights, and the EXR scale
Read from Enscape's own Light Management editor for lights we created in Rhino (`ENS-LGT-MAP` record, cases `ENS-LGT-0007..0009`):
* Rhino light intensity I becomes a luminous intensity of **10^(6 x I) candela, capped at 1,000,000 cd**: 0.25 gives 31 cd, 0.5 gives 999 cd, 0.75 gives 31,623 cd, 1.0 gives 999,999 cd, 2.0 gives 1,000,000 cd. A point light at 0.5 exists in Enscape (listed, source radius 0 m) but adds nothing visible at 3 m (about 111 lux).
* A Rhino spot light of 30 degrees becomes a 60 degree beam (Rhino's angle is the half-angle); its cd equals the point light's at the same intensity.
* Enscape's light editor (double-click a light in Light Management) has: enable light, visible in reflections, intensity slider (log scale, 1 to 1,000,000 cd), light source radius, colour preset, name; lights created from CAD are read-only until a light preset other than "CAD Defaults" is selected.
* **Absolute scale of the EXR:** with a 1,000,000 cd point light 3 m above a grey-128 ground (linear albedo 0.2159), the added pixel value at the centre is 0.755; the Lambert luminance there is (10^6 / 9 lux) x 0.2159 / pi = 7,636 cd/m2. So **one EXR unit is about 10,000 cd/m2** (ratio 9.9e-5). Added light scales linearly with candela (31,623 cd added 0.0235, 3.1% of the 1,000,000 cd value, expected 3.16%).

## Addendum 4: workspace modes exercised by hand
* **View Management:** the Create View panel shows what a view stores: a name, a linked visual preset, a linked light preset (none = follows the CAD defaults), the camera position and orientation, and an optional sun position. For our top-down scene at Rhino (0, -0.05, 8) it read **position X 0, Y 8.0, Z 0.05, pitch -89.642 degrees, yaw 0**: Enscape uses a Y-up frame, (x, y, z)_enscape = (x, z, -y)_rhino, and the camera is exactly the Rhino one (a 0.05 m offset at 8 m is 0.358 degrees off vertical, matching the pitch). The default sun read azimuth 196.1 to 198.3 degrees and altitude 59.8 to 56.8 degrees in two sessions (it follows the clock, not a fixed value).
* **Light Management:** lists every Rhino light with its Rhino object id as the name; double-click opens the editor described in addendum 3.
* **Video Editor:** keyframe paths: add keyframe (K), preview (P), new path (N), delete (Del); a timeline with tracks for timestamp, time of day, focal point and field of view; options for ease in/out and camera shake; needs two keyframes before a path exists.
* **Site Context:** needs a location and downloads map data from a vendor service; not run.
* **BIM, Asset Placement, Collaboration, Building Performance:** opened and read; Asset Placement's library page does not load here (local service refused), the others need BIM data or a vendor sign-in.

## Limits, stated plainly
* Not measured yet: IES light files (Rhino lights cannot carry them), light colour temperature and colour, bump and displacement maps, panorama and video export, and the cloud-linked features.
* Two passes, three frames per case; the second pass repeated the first exactly within the check, but it is one machine, one GPU and one sun position (Enscape's default).
* Cloud-linked features (asset library page, AI enhancer, scene upload, notifications, Veras) were not touched; the asset library page failed to load locally and the others need a vendor sign-in.
* Enscape's code was not examined (decision D2 stands); "how it is coded" is covered by observed behaviour only.
* Rhino and Enscape were restarted several times during the session; the open document is an unsaved scratch model.
