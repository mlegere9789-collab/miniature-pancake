# Coverage: Enscape 4.18.0.1529 (generated 2026-12-30)

**0 of 263 cases observed.** Enscape has no public API; the kit exports images through the normal export and measures statistics. It is blocked on answers only the owner can give (OBSERVER_START.md section 1): whether the Enscape licence covers the Rhino plug-in on this computer, the GPU model and driver, whether the Observer may click through Enscape's export dialog, and the name of the export command. Nothing was run and no image was made.

Facts gathered without asking: GPUs are an NVIDIA GeForce RTX 5090 Laptop GPU (driver 32.0.15.7705) and an AMD Radeon 890M iGPU (driver 32.0.13050.18). Rhino lists 11 Enscape commands (Start, About, Feedback, Material Editor, Material Library, Asset Library Browser, General Settings, Uploads Manager, User Area, camera sync toggle, live updates toggle); none exports an image, so image export goes through Enscape's own render window, which has no public scripting. The kit also needs per-scene settings (sun date and time, exposure, light intensity, photometric file) entered in that window by hand, so this family cannot be run unattended whatever the permissions.

| family | cases |
|---|---|
| bloom | 5 |
| camera_fov | 28 |
| camera_ortho | 4 |
| colour_bleeding | 3 |
| corner_occlusion | 1 |
| exposure_ramp | 7 |
| fresnel_angle | 20 |
| light_inverse_square | 28 |
| material_albedo | 9 |
| material_emissive | 6 |
| material_glass_ior | 15 |
| material_metallic | 5 |
| material_roughness | 6 |
| photometric_plane | 16 |
| shadow_penumbra | 16 |
| sky_sun | 75 |
| spot_cone | 6 |
| vignette | 3 |
| white_furnace | 10 |
