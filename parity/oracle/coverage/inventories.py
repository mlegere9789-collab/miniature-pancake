"""Per-program inventories of tools and commands, names as identifiers only (no vendor text). Each item maps to the case family that observes it.
build_coverage.py joins these with golden files and sweep results into COVERAGE-<program>.md: status per item = observed / attempted-with-reason / blocked-with-reason / not-yet.
"""
SKETCHUP = {
    "draw": ["Line", "Freehand", "Arc", "2 Point Arc", "3 Point Arc", "Pie", "Rectangle", "Rotated Rectangle", "Circle", "Polygon"],
    "edit": ["Select", "Lasso Select", "Eraser", "Paint Bucket", "Move", "Rotate", "Scale", "Push/Pull", "Follow Me", "Offset"],
    "construction": ["Tape Measure", "Dimension", "Protractor", "Text", "Axes", "3D Text", "Section Plane"],
    "camera": ["Orbit", "Pan", "Zoom", "Zoom Window", "Previous View", "Next View", "Zoom Extents", "Position Camera", "Walk", "Look Around"],
    "solid_tools": ["Outer Shell", "Intersect", "Union", "Subtract", "Trim", "Split"],
    "sandbox": ["From Contours", "From Scratch", "Smoove", "Stamp", "Drape", "Add Detail", "Flip Edge"],
    "geometry_commands": ["Make Group", "Make Component", "Explode", "Intersect Faces with Model", "Intersect Faces with Selection", "Intersect Faces with Context",
                          "Flip Faces", "Reverse Faces", "Soften/Smooth Edges", "Hide", "Unhide", "Lock", "Unlock", "Weld Edges", "Reset Axes", "Align View", "Edit Component"],
    "units_formatting": ["Length parse", "Length format", "Angle format", "Area format", "Volume format"],
    "io_import": ["DWG", "DXF", "3DS", "DAE", "KMZ", "STL", "IFC", "OBJ", "SKP"],
    "io_export": ["DWG", "DXF", "3DS", "DAE", "FBX", "KMZ", "OBJ", "STL", "XSI", "VRML", "PDF", "PNG", "JPG", "TIF"],
    "dynamic_components": ["formula evaluation", "options", "attributes"],
}
REVIT = {
    "walls": ["straight", "arc", "joins corner", "joins T", "joins cross", "layers", "openings", "profile edit", "attach top/base", "stacked"],
    "floors_roofs_ceilings": ["floor by sketch", "slab edge", "roof by footprint", "roof by extrusion", "ceiling", "shape editing", "openings"],
    "stairs_ramps_railings": ["stairs by component", "stairs by sketch", "ramp", "railing"],
    "rooms_areas": ["room", "area", "room separation", "boundary", "computation height"],
    "hosted": ["door", "window", "curtain wall grid", "curtain wall panel", "mullion"],
    "family_geometry": ["extrusion", "blend", "revolve", "sweep", "swept blend", "void cut"],
    "parameters": ["formula", "units conversion", "shared parameters", "type parameters"],
    "geometry_queries": ["solids", "faces", "edges", "join geometry", "cut geometry"],
    "schedules": ["quantities", "rounding", "calculated values"],
    "phases_options": ["phase", "design option"],
    "interop": ["IFC export", "DWG export", "DXF export"],
    "structure_mep": ["structural column", "beam", "foundation", "analytical", "duct", "pipe", "cable tray"],
}
AUTOCAD = {
    "draw_2d": ["Line", "Polyline", "Circle", "Arc", "Ellipse", "Spline", "Rectangle", "Polygon", "Donut", "Point", "Hatch", "Region", "Boundary"],
    "modify_2d": ["Move", "Copy", "Rotate", "Scale", "Mirror", "Offset", "Trim", "Extend", "Fillet", "Chamfer", "Break", "Join", "Stretch", "Array", "Explode"],
    "solids_3d": ["Box", "Sphere", "Cylinder", "Cone", "Torus", "Wedge", "Pyramid", "Extrude", "Revolve", "Sweep", "Loft", "Union", "Subtract", "Intersect",
                  "Slice", "Section", "Shell", "Offset Face", "Thicken", "Fillet Edge", "Chamfer Edge", "Interfere", "Mass Properties"],
    "surfaces_meshes": ["Planar Surface", "Network Surface", "Blend", "Patch", "Offset Surface", "Mesh Box", "Mesh Smooth", "Convert to Solid"],
    "annotation": ["Dimension linear", "Dimension aligned", "Dimension angular", "Dimension radius", "Text", "Leader", "Table"],
    "blocks_xrefs_layouts": ["Block", "Attribute", "Xref", "Viewport", "Layout"],
    "files": ["DWG round trip", "DXF round trip"],
    "units_system": ["Unit conversion", "System variables"],
}
