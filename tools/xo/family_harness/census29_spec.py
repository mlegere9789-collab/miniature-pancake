#!/usr/bin/env python3
"""Spec table of the CENSUS29 batch: one declared property per Register row (names, kinds, ranges, choices, defaults are defined by Dino 8 here, in our own words).
Shared by gen_census29.py (kernel spec header + oracle probes) and the register tools.  Python 3.9, standard library only."""

# kind: b bool, i whole number lo..hi, f decimal number lo..hi, e one of choices, t text of at most hi bytes, v three decimals each lo..hi
# each entry: (row number, property name, setting title, path, kind, lo, hi, choices, default)
def B(n, name, title, path, d): return (n, name, title, path, "b", 0, 0, [], d)
def I(n, name, title, path, lo, hi, d): return (n, name, title, path, "i", lo, hi, [], d)
def Fl(n, name, title, path, lo, hi, d): return (n, name, title, path, "f", lo, hi, [], d)
def E(n, name, title, path, ch, d): return (n, name, title, path, "e", 0, 0, ch, d)
def T(n, name, title, path, mx, d): return (n, name, title, path, "t", 0, mx, [], d)
def V(n, name, title, path, lo, hi, d): return (n, name, title, path, "v", lo, hi, [], d)

SPEC = [
    E("0664", "render.engine", "Render Engine", "Render Properties/Render Engine", ["eevee", "cycles", "workbench"], "eevee"),
    E("0665", "render.device", "Device", "Render Properties/Render Engine", ["cpu", "gpu"], "cpu"),
    E("0666", "render.feature_set", "Feature Set", "Render Properties/Render Engine", ["supported", "experimental"], "supported"),
    Fl("0667", "sampling.viewport.noise_threshold", "Cycles Viewport Noise Threshold", "Render Properties/Cycles Sampling", 0, 1, "0.1"),
    I("0668", "sampling.viewport.max_samples", "Cycles Viewport Max Samples", "Render Properties/Cycles Sampling", 1, 65536, "32"),
    B("0670", "sampling.viewport.denoise", "Cycles Viewport Denoise", "Render Properties/Cycles Sampling", "true"),
    I("0672", "sampling.render.max_samples", "Cycles Render Max Samples", "Render Properties/Cycles Sampling", 1, 65536, "128"),
    Fl("0674", "sampling.time_limit", "Cycles Time Limit", "Render Properties/Cycles Sampling", 0, 86400, "0"),
    E("0676", "sampling.denoiser", "Cycles Denoiser", "Render Properties/Cycles Sampling", ["cpu_filter", "gpu_filter"], "cpu_filter"),
    E("0679", "sampling.denoise_quality", "Cycles Denoising Quality", "Render Properties/Cycles Sampling", ["fast", "balanced", "high"], "high"),
    E("0681", "sampling.pattern", "Cycles Sampling Pattern", "Render Properties/Cycles Sampling", ["sobol", "tabulated_sobol"], "tabulated_sobol"),
    I("0683", "sampling.seed", "Cycles Seed", "Render Properties/Cycles Sampling", 0, 2147483647, "0"),
    B("0684", "sampling.animated_seed", "Cycles Animated Seed", "Render Properties/Cycles Sampling", "false"),
    I("0689", "paths.min_bounces", "Cycles Min Light Bounces", "Render Properties/Cycles Sampling", 0, 1024, "0"),
    I("0690", "paths.max_total", "Cycles Max Bounces Total", "Render Properties/Cycles Light Paths", 0, 1024, "12"),
    V("0995", "light.color", "Light Color", "Light Properties", 0, 1, "1 1 1"),
    I("0694", "paths.max_volume", "Cycles Max Bounces Volume", "Render Properties/Cycles Light Paths", 0, 1024, "0"),
    Fl("0698", "paths.caustics_filter_glossy", "Cycles Caustics Filter Glossy", "Render Properties/Cycles Light Paths", 0, 10, "1"),
    B("0699", "paths.reflective_caustics", "Cycles Reflective Caustics", "Render Properties/Cycles Light Paths", "true"),
    E("0702", "paths.fast_gi_method", "Cycles Fast GI Method", "Render Properties/Cycles Light Paths", ["replace", "add"], "replace"),
    I("0706", "volumes.max_steps", "Cycles Volume Max Steps", "Render Properties/Cycles Volumes", 2, 65536, "1024"),
    E("0707", "curves.shape", "Cycles Curve Shape", "Render Properties/Cycles Curves", ["ribbon", "strand", "thick"], "thick"),
    I("0708", "curves.subdivisions", "Cycles Curve Subdivisions", "Render Properties/Cycles Curves", 0, 16, "2"),
    Fl("0710", "simplify.viewport.child_particles", "Simplify Viewport Child Particles", "Render Properties/Cycles Simplify", 0, 1, "1"),
    E("0711", "simplify.viewport.texture_limit", "Simplify Viewport Texture Limit", "Render Properties/Cycles Simplify",
      ["off", "s128", "s256", "s512", "s1024", "s2048", "s4096", "s8192"], "off"),
    E("0727", "film.pixel_filter", "Film Pixel Filter Type", "Render Properties/Cycles Film", ["box", "gaussian", "blackman_harris"], "gaussian"),
    Fl("0728", "film.filter_width", "Film Filter Width", "Render Properties/Cycles Film", "0.01", 10, "1.5"),
    B("0729", "film.transparent", "Film Transparent", "Render Properties/Cycles Film", "false"),
    Fl("0732", "film.overscan", "Film Overscan", "Render Properties/Cycles Film", 0, "0.5", "0"),
    E("0733", "performance.threads_mode", "Performance Threads Mode", "Render Properties/Cycles Performance", ["auto", "fixed"], "auto"),
    I("0734", "performance.threads", "Performance Threads", "Render Properties/Cycles Performance", 1, 1024, "4"),
    I("0735", "performance.tile_size", "Performance Tiles Size", "Render Properties/Cycles Performance", 8, 8192, "2048"),
    B("0736", "performance.persistent_data", "Performance Persistent Data", "Render Properties/Cycles Performance", "false"),
    I("0744", "bake.margin", "Bake Margin", "Render Properties/Cycles Bake", 0, 64, "16"),
    E("0745", "bake.margin_type", "Bake Margin Type", "Render Properties/Cycles Bake", ["adjacent_faces", "extend"], "adjacent_faces"),
    E("0750", "bake.target", "Bake Target", "Render Properties/Cycles Bake", ["image_textures", "vertex_colors"], "image_textures"),
    E("0757", "color.view_transform", "Color View Transform", "Render Properties/Cycles Color Management", ["standard", "filmic", "agx", "raw"], "standard"),
    E("0765", "eevee.raytracing_method", "EEVEE Raytracing Method", "Render Properties/EEVEE", ["probe", "screen"], "screen"),
    Fl("0767", "eevee.raytracing_max_roughness", "EEVEE Raytracing Max Roughness", "Render Properties/EEVEE", 0, 1, "0.5"),
    I("0774", "eevee.horizon_slices", "EEVEE Horizon Scan Slices", "Render Properties/EEVEE", 1, 16, "2"),
    E("0789", "eevee.motion_blur_position", "EEVEE Motion Blur Position", "Render Properties/EEVEE", ["start", "center", "end"], "center"),
    I("0796", "eevee.render_samples", "EEVEE Sampling Render", "Render Properties/EEVEE", 1, 65536, "64"),
    B("0841", "output.stereoscopy", "Stereoscopy", "Output Properties", "false"),
    T("0843", "output.path", "Output Path", "Output Properties", 260, "render_output"),
    E("0849", "output.file_format", "Output File Format", "Output Properties", ["png", "jpeg", "tiff", "exr", "bmp", "tga"], "png"),
    E("0850", "output.color_mode", "Output Color Mode", "Output Properties", ["bw", "rgb", "rgba"], "rgba"),
    I("0852", "output.compression", "Output Compression", "Output Properties", 0, 100, "15"),
    I("0859", "output.bitrate", "Output Bitrate", "Output Properties", 0, 100000, "6000"),
    T("0873", "metadata.note", "Metadata Note", "Output Properties", 1024, ""),
    Fl("0877", "post.dither", "Post Processing Dither", "Output Properties", 0, 2, "1"),
    I("0880", "viewlayer.samples", "View Layer Samples", "View Layer Properties", 0, 65536, "0"),
    E("0926", "scene.unit_system", "Scene Units System", "Scene Properties", ["metric", "imperial", "none"], "metric"),
    Fl("0927", "scene.unit_scale", "Scene Unit Scale", "Scene Properties", "0.001", 1000, "1"),
    E("0929", "scene.length_unit", "Scene Length Unit", "Scene Properties", ["mm", "cm", "m", "km", "in", "ft", "yd", "mi"], "m"),
    E("0930", "scene.mass_unit", "Scene Mass Unit", "Scene Properties", ["g", "kg", "t", "lb", "oz"], "kg"),
    E("0931", "scene.time_unit", "Scene Time Unit", "Scene Properties", ["ms", "s", "min", "h", "d"], "s"),
    E("0932", "scene.temperature_unit", "Scene Temperature Unit", "Scene Properties", ["K", "C", "F"], "C"),
    E("0933", "scene.rotation_unit", "Scene Rotation Unit", "Scene Properties", ["deg", "rad"], "deg"),
    V("0934", "scene.gravity", "Scene Gravity", "Scene Properties", -1000, 1000, "0 0 -9.81"),
    V("0961", "object.location", "Object Location", "Object Properties", -100000, 100000, "0 0 0"),
]
# row -> unit quantity for the conversion clause (the choices of the property are exactly the unit names of the quantity)
QUANTITY = {"0929": "length", "0930": "mass", "0931": "time", "0932": "temperature", "0933": "rotation"}
assert len(SPEC) == 60 and len({s[0] for s in SPEC}) == 60 and len({s[1] for s in SPEC}) == 60
