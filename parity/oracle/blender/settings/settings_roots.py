"""Root-object resolver shared by generator and runner (own code)."""
import bpy

ROOTS = ["scene", "render", "image_settings", "ffmpeg", "bake", "cycles", "cycles_curves", "eevee", "view_settings",
         "display_settings", "sequencer_colorspace", "unit_settings", "tool_settings", "world", "camera",
         "light:POINT", "light:SUN", "light:SPOT", "light:AREA", "material", "view_layer", "display", "grease_pencil_settings",
         "safe_areas", "cycles_view_layer"]

def root(name):
    s = bpy.context.scene
    if name == "scene": return s
    if name == "render": return s.render
    if name == "image_settings": return s.render.image_settings
    if name == "ffmpeg": return s.render.ffmpeg
    if name == "bake": return s.render.bake
    if name == "cycles": return s.cycles
    if name == "cycles_curves": return s.cycles_curves
    if name == "eevee": return s.eevee
    if name == "view_settings": return s.view_settings
    if name == "display_settings": return s.display_settings
    if name == "sequencer_colorspace": return s.sequencer_colorspace_settings
    if name == "unit_settings": return s.unit_settings
    if name == "tool_settings": return s.tool_settings
    if name == "world":
        w = bpy.data.worlds.new("W"); s.world = w; return w
    if name == "camera": return bpy.data.cameras.new("C")
    if name.startswith("light:"): return bpy.data.lights.new("L", name.split(":")[1])
    if name == "material": return bpy.data.materials.new("M")
    if name == "view_layer": return s.view_layers[0] if len(s.view_layers) else s.view_layers.new("VL")
    if name == "display": return s.display
    if name == "grease_pencil_settings": return s.grease_pencil_settings
    if name == "safe_areas": return s.safe_areas
    if name == "cycles_view_layer": return (s.view_layers[0] if len(s.view_layers) else s.view_layers.new("VL")).cycles
    raise KeyError(name)

def safe_root(name):
    try: return root(name)
    except Exception: return None
