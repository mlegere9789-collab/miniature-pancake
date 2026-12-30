"""Deterministic case generator for the objects family (BLENDER-OBJS-nnnn)."""
import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
from d8common import write_cases

CASES = []
def add(op, **args):
    CASES.append({"id": "BLENDER-OBJS-%04d" % (len(CASES) + 1), "family": "objects", "op": op, "args": args})

INTERPS = ["CONSTANT","LINEAR","BEZIER","SINE","QUAD","CUBIC","QUART","QUINT","EXPO","CIRC","BACK","BOUNCE","ELASTIC"]
EASINGS = ["AUTO","EASE_IN","EASE_OUT","EASE_IN_OUT"]
FR = [-2, 0, 1, 2.5, 5, 7.5, 9, 10, 12]

# 1 interpolation x easing x value range x extrapolation
for it in INTERPS:
    for ez in EASINGS:
        for (v0, v1) in [(0, 1), (2, -3), (0, 1e6), (-1e-4, 1e-4)]:
            for ex in ["CONSTANT", "LINEAR"]:
                if (v1 in (1e6,) or abs(v1) < 1e-3) and ex == "LINEAR" and ez != "AUTO": continue
                add("fc_eval", interp=it, easing=ez, v0=v0, v1=v1, f0=0, f1=10, extrap=ex, frames=FR)
# degenerate key spacing
for it in ["LINEAR","BEZIER","QUAD","ELASTIC","BOUNCE","BACK"]:
    for (f0, f1) in [(0, 0.001), (5, 5), (0, 1000), (-10, 10), (0, 1e5)]:
        add("fc_eval", interp=it, easing="EASE_IN_OUT", v0=0, v1=1, f0=f0, f1=f1, extrap="CONSTANT", frames=[f0 - 1, f0, (f0 + f1) / 2, f1, f1 + 1])
# back / elastic params
for ez in EASINGS[1:]:
    for b in [-2, 0, 0.5, 1.70158, 5, 100]:
        add("fc_eval", interp="BACK", easing=ez, v0=0, v1=1, f0=0, f1=10, extrap="CONSTANT", frames=FR, back=b)
    for (a, p) in [(0, 0.5), (0.1, 0.1), (1, 1), (1, 4), (10, 0.3), (-1, 0.3), (1, 0)]:
        add("fc_eval", interp="ELASTIC", easing=ez, v0=0, v1=1, f0=0, f1=10, extrap="CONSTANT", frames=FR, amplitude=a, period=p)

# 2 bezier handle types
HT = ["AUTO","AUTO_CLAMPED","VECTOR","ALIGNED","FREE"]
SHAPES = {"mono": [[0,0],[10,1],[20,2]], "peak": [[0,0],[10,5],[20,0]], "flat": [[0,1],[10,1],[20,1]],
          "step": [[0,0],[1,10],[20,10]], "neg": [[0,-4],[10,-4],[20,3]], "big": [[0,0],[10,1e5],[20,-1e5]]}
for nm, pts in SHAPES.items():
    for h1 in HT:
        for h2 in HT:
            add("fc_handles", pts=pts, h_first=h1, h_other=h2, frames=[0,2,5,8,10,12,15,18,20,25], extrap="LINEAR")
# extrapolation sweep, 3 keys
for ex in ["CONSTANT","LINEAR"]:
    for it in ["LINEAR","BEZIER","CONSTANT"]:
        for h in HT:
            add("fc_extrap", pts=SHAPES["peak"], interp=it, handle=h, extrap=ex, frames=[-100,-10,-1,0,20,21,30,200])

# 3 fcurve modifiers
BASE = [[0,0],[10,1],[20,0.5]]
FRM = [-5, 0, 3, 10, 15, 20, 25, 33, 47.5, 100]
for mb in ["NONE","REPEAT","REPEAT_OFFSET","MIRROR"]:
    for ma in ["NONE","REPEAT","REPEAT_OFFSET","MIRROR"]:
        for (cb, ca) in [(0, 0), (1, 2), (3, 0)]:
            add("fc_mod", mod="CYCLES", props={"mode_before": mb, "mode_after": ma, "cycles_before": cb, "cycles_after": ca}, pts=BASE, frames=FRM)
for mode in ["POLYNOMIAL","POLYNOMIAL_FACTORISED"]:
    for co in [[0,1],[1,0,0],[0,0,1],[2,-1,0.5],[0,0,0,1],[1,2,3,4],[0,1e3],[0,1e-3,1e-3],[5],[1,1,1,1,1]]:
        for add_ in [False, True]:
            add("fc_mod", mod="GENERATOR", props={"mode": mode, "poly_order": len(co)-1, "use_additive": add_}, coef=co, pts=BASE, frames=FRM)
for (rng, ex) in [(("lo",-1),("hi",1)), (("lo",0),("hi",0))]:
    pass
for ref in [0, 0.5]:
    for rg in [1, 0.25, 4]:
        for pts_env in [[[0,-1,1],[20,-0.5,0.5]], [[0,0,0],[20,2,3]], [[5,0,1],[15,1,2],[25,-1,0]]]:
            add("fc_mod", mod="ENVELOPE", props={"reference_value": ref, "default_min": -rg, "default_max": rg}, env=pts_env, pts=BASE, frames=FRM)
for st in [(0.0,1.0),(0.5,3),(1,1)]:
    for dep in [0.0, 1.0, 0.3, -0.5]:
        for md in ["REPLACE","ADD","SUBTRACT","MULTIPLY"]:
            add("fc_mod", mod="NOISE", props={"scale": st[1]*5, "strength": st[0]+1, "phase": 0.7, "offset": 0.0, "depth": 2 if dep>=0.3 else 0, "blend_type": md}, pts=BASE, frames=FRM)
for (mn, mx) in [(-1,1),(0.2,0.4),(0,0),(0.5,-0.5)]:
    for flags in [(True,True),(True,False),(False,True),(False,False)]:
        add("fc_mod", mod="LIMITS", props={"min_x": 3, "max_x": 12, "min_y": mn, "max_y": mx, "use_min_x": flags[0], "use_max_x": flags[1], "use_min_y": flags[0], "use_max_y": flags[1]}, pts=BASE, frames=FRM)
for sz in [1, 2.5, 5, 0.1]:
    for off in [0, 1.3]:
        for ds in [True, False]:
            add("fc_mod", mod="STEPPED", props={"frame_step": sz, "frame_offset": off, "use_frame_start": ds, "frame_start": 4, "use_frame_end": ds, "frame_end": 30}, pts=BASE, frames=FRM)
# modifier influence
for inf in [0, 0.25, 1]:
    for rf in [(0, 10), (5, 5)]:
        add("fc_mod", mod="GENERATOR", props={"poly_order": 1, "use_influence": True, "influence": inf, "use_restricted_range": True, "frame_start": rf[0], "frame_end": rf[1], "blend_in": 2.0, "blend_out": 2.0}, coef=[1, 2], pts=BASE, frames=FRM)

# 4 keyframe_insert on animatable properties
PROPS = {"location": 3, "rotation_euler": 3, "rotation_quaternion": 4, "rotation_axis_angle": 4, "scale": 3,
         "delta_location": 3, "delta_rotation_euler": 3, "delta_rotation_quaternion": 4, "delta_scale": 3,
         "empty_display_size": 1, "hide_viewport": 1, "hide_render": 1, "hide_select": 1, "pass_index": 1, "color": 4,
         "show_name": 1, "show_axis": 1, "show_in_front": 1, "visible_camera": 1, "visible_shadow": 1}
VALS = [0.0, 1.5, -2.25, 1e3, 1e-6]
for p, n in PROPS.items():
    for v in VALS[:3] + ([1e6] if p in ("location","scale") else []):
        for idx in [-1] + (list(range(n)) if n > 1 else []):
            if idx >= 1 and v != 1.5: continue
            add("kf_insert", prop=p, value=v, index=idx, frame=12, type="KEYFRAME")
for ktype in ["KEYFRAME","BREAKDOWN","MOVING_HOLD","EXTREME","JITTER","GENERATED"]:
    add("kf_insert", prop="location", value=2.0, index=-1, frame=3, type=ktype)
for fr in [-100, 0, 0.5, 1e5]:
    add("kf_insert", prop="scale", value=2.0, index=-1, frame=fr, type="KEYFRAME")
add("kf_insert_multi", prop="location", frames=[1, 1, 1], values=[1, 2, 3])
add("kf_insert_multi", prop="location", frames=[1, 5, 3], values=[1, 2, 3])
add("kf_insert_multi", prop="location", frames=[3, 2, 1, 0], values=[1, 2, 3, 4])
add("kf_insert_multi", prop="rotation_euler", frames=[1, 2, 3], values=[0, 3.2, 6.4])

# 5 constraints
T_ROT = [[0,0,0],[90,0,0],[0,45,30],[10,20,30]]
def tgt(l=(1,2,3), r=(0,0,0), s=(1,1,1)): return {"loc": list(l), "rot": list(r), "scale": list(s)}
OWN = tgt((0.5,-1,2), (15,25,35), (1,1,1))
AXES = {"X":0,"Y":1,"Z":2}
def con(ty, props=None, owner=None, target=None, kind="empty", sub=None, **kw):
    add("constraint", ctype=ty, props=props or {}, owner=owner or OWN, target=target if target is not None else tgt(), tkind=kind, **kw)
TG = [tgt((1,2,3)), tgt((-4,0,7),(30,60,90),(2,2,2)), tgt((0,0,0)), tgt((1e3,-1e3,1e3),(0,0,0),(1e3,1,1)), tgt((1e6,0,0)), tgt((1e-5,1e-5,0)), tgt((1,2,3),(0,0,0),(-1,1,1)), tgt((1,2,3),(0,0,0),(0,0,0))]
for t in TG:
    for sp in ["WORLD","LOCAL"]:
        for infl in [1.0, 0.5, 0.0]:
            con("COPY_LOCATION", {"target_space": sp, "owner_space": sp, "influence": infl}, target=t)
for ax in [(True,True,True),(True,False,True),(False,False,False)]:
    for ofs in [False, True]:
        for inv in [False, True]:
            con("COPY_LOCATION", {"use_x": ax[0], "use_y": ax[1], "use_z": ax[2], "use_offset": ofs, "invert_x": inv, "invert_y": inv}, target=TG[1])
for t in TG[:4]:
    for order in ["XYZ","ZYX","YZX","ZXY","AUTO"]:
        for mix in ["REPLACE","ADD","BEFORE","AFTER","OFFSET"]:
            con("COPY_ROTATION", {"euler_order": order, "mix_mode": mix}, target=t if t is not TG[3] else tgt((1,1,1),(120,-45,200)))
for t in TG[:2]:
    for use in [(True,True,True),(True,False,False)]:
        for inv in [False, True]:
            con("COPY_ROTATION", {"use_x": use[0], "use_y": use[1], "use_z": use[2], "invert_x": inv, "invert_z": inv}, target=t)
for t in [tgt(s=(2,3,4)), tgt(s=(1e3,1e-3,1)), tgt(s=(-1,2,0)), tgt(s=(1,1,1))]:
    for flags in [(False,False,False),(True,False,False),(False,True,False),(False,False,True)]:
        for pw in [1.0, 2.0, 0.5]:
            con("COPY_SCALE", {"use_offset": flags[0], "use_add": flags[1], "use_make_uniform": flags[2], "power": pw}, owner=tgt((0,0,0),(0,0,0),(2,0.5,3)), target=t)
for t in TG[:3] + [TG[6]]:
    for mix in ["REPLACE","BEFORE_FULL","BEFORE","BEFORE_SPLIT","AFTER_FULL","AFTER","AFTER_SPLIT"]:
        con("COPY_TRANSFORMS", {"mix_mode": mix}, target=tgt(t["loc"], (20,40,60), (2,1,1)))
# limits
for lo, hi in [(-1,1),(0,0),(2,-2),(-1e6,1e6),(1,1)]:
    for loc in [(5,-5,0.5),(0,0,0),(1e3,-1e3,2)]:
        con("LIMIT_LOCATION", {"use_min_x": True, "use_max_x": True, "use_min_y": True, "use_max_y": True, "use_min_z": True, "use_max_z": True, "min_x": lo, "max_x": hi, "min_y": lo, "max_y": hi, "min_z": lo, "max_z": hi, "owner_space": "WORLD"}, owner=tgt(loc))
for sp in ["WORLD","LOCAL"]:
    for lim in [(-30,30),(0,0),(-180,180),(10,-10)]:
        for rot in [(15,70,-100),(0,0,0),(200,10,10)]:
            con("LIMIT_ROTATION", {"use_limit_x": True, "use_limit_y": True, "use_limit_z": True, "min_x": math.radians(lim[0]), "max_x": math.radians(lim[1]), "min_y": math.radians(lim[0]), "max_y": math.radians(lim[1]), "min_z": math.radians(lim[0]), "max_z": math.radians(lim[1]), "owner_space": sp}, owner=tgt((0,0,0), rot))
for lo, hi in [(0.5,2),(1,1),(0,0),(-1,1),(1e-3,1e3)]:
    for sc in [(3,0.1,1),(1,1,1),(-2,2,0)]:
        con("LIMIT_SCALE", {"use_min_x": True, "use_max_x": True, "use_min_y": True, "use_max_y": True, "use_min_z": True, "use_max_z": True, "min_x": lo, "max_x": hi, "min_y": lo, "max_y": hi, "min_z": lo, "max_z": hi, "owner_space": "WORLD"}, owner=tgt((0,0,0),(0,0,0),sc))
for d in [0, 1, 3.7416574, 100, 1e-6]:
    for mode in ["LIMITDIST_INSIDE","LIMITDIST_OUTSIDE","LIMITDIST_ONSURFACE"]:
        for t in [tgt((3,0,0)), tgt((0.1,0,0)), tgt((0,0,0))]:
            con("LIMIT_DISTANCE", {"distance": d, "limit_mode": mode}, owner=tgt((0,0,0)), target=t)
# tracking
for tr in ["TRACK_X","TRACK_Y","TRACK_Z","TRACK_NEGATIVE_X","TRACK_NEGATIVE_Y","TRACK_NEGATIVE_Z"]:
    for up in ["UP_X","UP_Y","UP_Z"]:
        if tr[-1] == up[-1]: continue
        for t in [tgt((1,2,3)), tgt((0,0,5)), tgt((0,0,0)), tgt((1e6,1,1))]:
            con("TRACK_TO", {"track_axis": tr, "up_axis": up, "use_target_z": False}, target=t)
con("TRACK_TO", {"track_axis": "TRACK_Y", "up_axis": "UP_Z", "use_target_z": True}, target=tgt((0,0,5),(30,0,45)))
for tr in ["TRACK_X","TRACK_Y","TRACK_Z","TRACK_NEGATIVE_X","TRACK_NEGATIVE_Y","TRACK_NEGATIVE_Z"]:
    for t in [tgt((1,2,3)), tgt((0,0,5)), tgt((0.5,-1,2)), tgt((-1e3,1e3,1))]:
        con("DAMPED_TRACK", {"track_axis": tr}, target=t)
for lk in ["LOCK_X","LOCK_Y","LOCK_Z"]:
    for tr in ["TRACK_X","TRACK_Y","TRACK_Z","TRACK_NEGATIVE_Z"]:
        if tr[-1] == lk[-1]: continue
        for t in [tgt((1,2,3)), tgt((0,0,5)), tgt((4,-1,0.2))]:
            for infl in [1.0, 0.5]:
                con("LOCKED_TRACK", {"lock_axis": lk, "track_axis": tr, "influence": infl}, target=t)
# child of
for t in [tgt((1,2,3),(0,0,0),(1,1,1)), tgt((0,0,0),(0,0,90),(2,2,2)), tgt((5,5,5),(30,40,50),(1,2,3)), tgt((1,1,1),(0,0,0),(0,1,1)), tgt((1e3,0,0),(0,0,10),(1e2,1e2,1e2))]:
    for fl in [(True,True,True,True,True,True,True,True,True), (True,False,True,False,False,False,False,False,False), (False,)*9, (False,False,False,True,True,True,False,False,False), (False,)*6+(True,True,True)]:
        con("CHILD_OF", {"use_location_x": fl[0], "use_location_y": fl[1], "use_location_z": fl[2], "use_rotation_x": fl[3], "use_rotation_y": fl[4], "use_rotation_z": fl[5], "use_scale_x": fl[6], "use_scale_y": fl[7], "use_scale_z": fl[8]}, target=t)
    con("CHILD_OF", {"set_inverse_pending": True}, target=t)
    con("CHILD_OF", {"inverse_matrix_from_target": True}, target=t)
# floor
for off in [0, 0.5, -1, 1e3]:
    for fp in ["FLOOR_Z","FLOOR_Y","FLOOR_X","FLOOR_NEGATIVE_Z"]:
        for use_rot in [False, True]:
            for o in [tgt((0,0,-3)), tgt((0,0,3)), tgt((1,1,1),(30,0,0))]:
                con("FLOOR", {"offset": off, "floor_location": fp, "use_rotation": use_rot}, owner=o, target=tgt((0,0,0.25),(0,20,0)))
# stretch to
for rest in [0, 1, 2.5]:
    for vm in ["VOLUME_XZX","VOLUME_X","VOLUME_Z","NO_VOLUME"]:
        for pl in ["PLANE_X","PLANE_Z"]:
            for vol in [0.0, 1.0, 3.0]:
                if vm != "NO_VOLUME" and vol == 3.0: pass
                con("STRETCH_TO", {"rest_length": rest, "volume": vm, "keep_axis": pl, "bulge": vol if vol else 1.0}, owner=tgt((0,0,0)), target=tgt((0,3,4)))
# transform
for mapto in ["LOCATION","ROTATION","SCALE"]:
    for fr in ["LOCATION","ROTATION","SCALE"]:
        for mode in ["EULER","SWING_TWIST"] if fr == "ROTATION" else ["EULER"]:
            for rng in [(0,1),(-5,5),(0,0)]:
                con("TRANSFORM", {"map_from": fr, "map_to": mapto, "from_min_x": rng[0], "from_max_x": rng[1], "to_min_x": 1, "to_max_x": 3, "to_min_y": 2, "to_max_y": 4, "map_to_x_from": "X", "map_to_y_from": "X", "from_min_x_rot": math.radians(rng[0]*10), "from_max_x_rot": math.radians(rng[1]*10), "from_min_x_scale": rng[0], "from_max_x_scale": rng[1], "to_min_x_rot": 0, "to_max_x_rot": 1.0, "to_min_x_scale": 1, "to_max_x_scale": 2, "use_motion_extrapolate": True}, target=tgt((0.5,0,0),(0,0,18),(1.5,1,1)))
# maintain volume
for mode in ["STRICT","UNIFORM","SINGLE_AXIS"]:
    for ax in ["SAMEVOL_X","SAMEVOL_Y","SAMEVOL_Z"]:
        for vol in [1, 2, 0.5, 1e3]:
            for sc in [(2,1,1),(0.5,3,2),(1,1,1),(0,1,1)]:
                con("MAINTAIN_VOLUME", {"mode": mode, "free_axis": ax, "volume": vol, "owner_space": "LOCAL"}, owner=tgt((0,0,0),(0,0,0),sc), target=None)
# clamp to
for ax in ["CLAMPTO_AUTO","CLAMPTO_X","CLAMPTO_Y","CLAMPTO_Z"]:
    for cy in [False, True]:
        for o in [(0.5,1,0),(5,5,5),(-3,0,0),(1e3,1e3,1e3)]:
            con("CLAMP_TO", {"main_axis": ax, "use_cyclic": cy}, owner=tgt(o), target=tgt((0,0,0)), kind="curve")
# shrinkwrap
for st in ["NEAREST_SURFACE","PROJECT","NEAREST_VERTEX","TARGET_PROJECT"]:
    for dist in [0, 0.3, -0.3]:
        for o in [(3,0.2,0.1),(0.1,0.1,0.1),(0,0,5),(1e3,0,0)]:
            extra = {"project_axis": "NEG_Z"} if st in ("PROJECT",) else {}
            con("SHRINKWRAP", dict(shrinkwrap_type=st, distance=dist, **extra), owner=tgt(o), target=tgt((0,0,0),(0,0,0),(1,1,1)), kind="cube")
for dist in [0, 0.2]:
    for sm in ["INSIDE","OUTSIDE","ON_SURFACE","OUTSIDE_SURFACE","ABOVE_SURFACE"]:
        con("SHRINKWRAP", {"shrinkwrap_type": "NEAREST_SURFACE", "distance": dist, "wrap_mode": sm}, owner=tgt((2,0.3,0.2)), target=tgt(), kind="cube")
# stacking: two constraints
for a, b in [("COPY_LOCATION","TRACK_TO"),("TRACK_TO","COPY_LOCATION"),("COPY_ROTATION","LIMIT_ROTATION"),("COPY_SCALE","COPY_LOCATION")]:
    for infl in [1.0, 0.5]:
        add("constraint_stack", types=[a, b], infl=infl, owner=OWN, target=tgt((2,3,4),(10,20,30),(2,2,2)))

# 6 rotation maths
ORD = ["XYZ","XZY","YXZ","YZX","ZXY","ZYX"]
ANG = [(0,0,0),(30,45,60),(90,0,0),(0,90,0),(0,0,90),(10,90,20),(-170,-80,175),(360,720,-360),(1e3,-1e3,5e2),(180,180,180),(1e-5,1e-5,1e-5),(0,-90,0)]
for o in ORD:
    for a in ANG:
        add("euler_conv", order=o, deg=list(a))
for o in ORD:
    for a in ANG[:8]:
        add("euler_to_order", order=o, deg=list(a), to=ORD[(ORD.index(o) + 3) % 6])
for q in [(1,0,0,0),(0,1,0,0),(0,0,1,0),(0,0,0,1),(0.5,0.5,0.5,0.5),(2,0,0,0),(0,0,0,0),(1,1,1,1),(-1,0,0,0),(1e3,1e3,0,0),(0.9238795,0,0,0.3826834),(1e-8,0,0,1e-8)]:
    add("quat_conv", q=list(q))
for q in [(1,0,0,0),(0.9238795,0.3826834,0,0),(0,0,0,1),(0.5,0.5,0.5,0.5)]:
    for q2 in [(1,0,0,0),(0,1,0,0),(0.7071068,0,0.7071068,0),(-1,0,0,0)]:
        for t in [0, 0.25, 0.5, 0.75, 1]:
            add("quat_ops", a=list(q), b=list(q2), t=t)
for ax in [(1,0,0),(0,1,0),(0,0,1),(1,1,1),(0,0,0),(1e3,0,0),(-1,2,-3)]:
    for ang in [0, 0.5, math.pi, -math.pi, 7, 1e3, 1e-7]:
        add("axis_angle", axis=list(ax), angle=ang)
for ro in ["XYZ","ZYX","QUATERNION","AXIS_ANGLE","YXZ"]:
    for loc, sc in [((1,2,3),(1,1,1)),((0,0,0),(2,3,4)),((1e6,0,0),(1e-3,1e-3,1e-3))]:
        add("rotmode", rmode=ro, vals=[0.7, 0.2, -0.4, 0.3], loc=loc, scale=sc)
for loc in [(0,0,0),(1,2,3),(1e6,-1e6,1e6),(1e-6,0,0)]:
    for rot in [(0,0,0),(30,45,60),(180,0,0),(0,90,0)]:
        for sc in [(1,1,1),(2,3,4),(-1,1,1),(1,1,0),(1e3,1e3,1e3),(1e-6,1e-6,1e-6),(-1,-1,-1)]:
            add("matrix_compose", loc=list(loc), deg=list(rot), scale=list(sc), order="XYZ")
for o in ORD[1:]:
    add("matrix_compose", loc=[1,2,3], deg=[20,50,80], scale=[1,2,3], order=o)

# 7 parenting
for pt in [tgt((1,2,3)), tgt((0,0,0),(0,0,90),(2,2,2)), tgt((5,0,0),(30,40,50),(1,2,3)), tgt((0,0,0),(0,0,0),(0,1,1)), tgt((1e4,0,0),(0,0,0),(1e3,1e3,1e3))]:
    for ch in [tgt((1,0,0)), tgt((0,1,2),(0,0,45),(1,1,1)), tgt((0,0,0),(0,0,0),(-1,1,1))]:
        for mode in ["none", "inverse", "keep_world_after"]:
            add("parent", parent=pt, child=ch, mode=mode)
for pt in [tgt((1,2,3),(10,20,30),(2,2,2)), tgt((0,0,0),(0,0,90),(1,1,1))]:
    for k in [True, False]:
        for ty in ["OBJECT"]:
            add("parent_op", parent=pt, child=tgt((1,1,1),(0,0,30)), keep=k, ptype=ty)
for sp in [True, False]:
    add("parent_clear", parent=tgt((3,0,0),(0,0,90),(2,2,2)), child=tgt((1,0,0)), clear="CLEAR_KEEP_TRANSFORM")
    add("parent_clear", parent=tgt((3,0,0),(0,0,90),(2,2,2)), child=tgt((1,0,0)), clear="CLEAR")
    add("parent_clear", parent=tgt((3,0,0),(0,0,90),(2,2,2)), child=tgt((1,0,0)), clear="CLEAR_INVERSE")

# 8 apply transforms, join, duplicate, origin
for t in [tgt((1,2,3),(0,0,0),(1,1,1)), tgt((0,0,0),(0,0,90),(1,1,1)), tgt((0,0,0),(0,0,0),(2,3,4)), tgt((1,2,3),(10,20,30),(2,3,4)), tgt((0,0,0),(0,0,0),(-1,1,1)), tgt((0,0,0),(0,0,0),(1e3,1e3,1e3)), tgt((0,0,0),(0,0,0),(1e-4,1e-4,1e-4)), tgt((1e6,0,0),(0,0,0),(1,1,1))]:
    for fl in [(1,1,1),(1,0,0),(0,1,0),(0,0,1),(1,1,0),(0,0,0)]:
        add("apply_transform", t=t, loc=bool(fl[0]), rot=bool(fl[1]), scale=bool(fl[2]), mesh="cube")
for n in [1,2,3,5]:
    for off in [(2,0,0),(0,0,0),(1e3,0,0)]:
        for kind in ["cube","tri","plane"]:
            add("join", n=n, off=list(off), kind=kind, rot=[0,0,30])
for n in [1,2,3,10]:
    for linked in [False, True]:
        for kind in ["cube","empty"]:
            add("duplicate", n=n, linked=linked, kind=kind, move=[1,0,0])
for ty in ["ORIGIN_GEOMETRY","ORIGIN_CURSOR","ORIGIN_CENTER_OF_MASS","ORIGIN_CENTER_OF_VOLUME","GEOMETRY_ORIGIN"]:
    for center in ["MEDIAN","BOUNDS"]:
        for cur in [(0,0,0),(5,5,5),(-1e3,0,0)]:
            for o in [tgt((1,2,3)), tgt((0,0,0),(0,0,45),(2,1,1))]:
                add("origin_set", otype=ty, center=center, cursor=list(cur), t=o, offset=[0.7,0.3,-0.2])

# 9 drivers
for vt in ["SINGLE_PROP","TRANSFORMS","ROTATION_DIFF","LOC_DIFF","CONTEXT_PROP"]:
    for dt in ["SUM","AVERAGE","MIN","MAX"]:
        for srcv in [0, 2.5, -4, 1e3]:
            if vt == "CONTEXT_PROP": continue
            add("driver", vtype=vt, dtype=dt, src=srcv, nvars=2 if vt != "SINGLE_PROP" else 1)
for tt in ["LOC_X","LOC_Y","LOC_Z","ROT_X","ROT_Y","ROT_Z","SCALE_X","SCALE_Y","SCALE_Z","SCALE_AVG"]:
    for sp in ["WORLD_SPACE","TRANSFORM_SPACE","LOCAL_SPACE"]:
        add("driver_transform", ttype=tt, space=sp, src=tgt((1,2,3),(10,20,30),(2,3,4)), parent=tgt((5,0,0),(0,0,90),(1,1,1)))
for k in [0, 1, 2, 3]:
    add("driver_curve", pts=[[0,0],[1,10],[2,5],[3,0]], x=[-1,0,0.5,1,1.5,2,3,10], dtype="SUM")
add("driver_count_vars", n=0)
for dt in ["SUM","AVERAGE","MIN","MAX"]:
    add("driver_count_vars", n=0, dtype=dt)
    add("driver_count_vars", n=3, dtype=dt)

# 10 NLA
for bt in ["REPLACE","COMBINE","ADD","SUBTRACT","MULTIPLY"]:
    for infl in [1.0, 0.5, 0.0]:
        for sc_rep in [(1,1),(2,1),(1,3),(0.5,2)]:
            add("nla", blend=bt, influence=infl, scale=sc_rep[0], repeat=sc_rep[1], frames=[0,1,3,5,8,10,15], base=2.0, strip_start=1, extrap="HOLD")
for ex in ["NOTHING","HOLD","HOLD_FORWARD"]:
    for st in [1, 20, -5]:
        add("nla", blend="REPLACE", influence=1.0, scale=1, repeat=1, frames=[-10,0,5,10,25,50], base=0.0, strip_start=st, extrap=ex)
for bt in ["REPLACE","COMBINE","ADD"]:
    for ib in [(0,0),(3,3),(5,5),(2,0)]:
        add("nla", blend=bt, influence=1.0, scale=1, repeat=1, frames=[1,2,3,5,8,9,10,11], base=1.0, strip_start=1, extrap="HOLD", blend_in=ib[0], blend_out=ib[1])
for rv in [False, True]:
    for mute in [False, True]:
        add("nla", blend="REPLACE", influence=1.0, scale=1, repeat=1, frames=[1,5,10], base=0.0, strip_start=1, extrap="HOLD", reverse=rv, mute=mute)
for (b1, b2) in [("REPLACE","ADD"),("REPLACE","COMBINE"),("ADD","ADD"),("REPLACE","MULTIPLY"),("REPLACE","SUBTRACT")]:
    for infl in [1.0, 0.5]:
        add("nla_two", b1=b1, b2=b2, infl2=infl, frames=[1,5,10,12])

# 11 armature
CHAINS = [[(0,0,1)], [(0,0,1),(0,0,1)], [(0,0,1),(0,1,0),(1,0,0)], [(0,0,2),(0,0,0.5),(0,0,1e3)]]
for ch in CHAINS:
    for rot in [(0,0,0),(0,45,0),(90,0,0),(30,40,50)]:
        for which in [0, -1]:
            for rm in ["XYZ","QUATERNION"]:
                add("armature", chain=[list(c) for c in ch], rot=list(rot), which=which, rmode=rm, arm_loc=[1,2,3], arm_rot=[0,0,90])
for sc in [(2,2,2),(1,3,1),(0,1,1)]:
    for loc in [(0,0,0),(1,0,0),(0,1e3,0)]:
        add("armature", chain=[[0,0,1],[0,0,1]], rot=[0,0,0], which=0, rmode="XYZ", arm_loc=[0,0,0], arm_rot=[0,0,0], pscale=list(sc), ploc=list(loc))
for inherit in [(True,True),(False,True),(True,False),(False,False)]:
    for scm in ["FULL","FIX_SHEAR","ALIGNED","AVERAGE","NONE","NONE_LEGACY"]:
        add("armature", chain=[[0,0,1],[0,0,1]], rot=[0,0,30], which=0, rmode="XYZ", arm_loc=[0,0,0], arm_rot=[0,0,0], pscale=[2,2,2], inh_rot=inherit[0], inh_scale=scm, connected=inherit[1])
for ik in [1, 2]:
    for tgtpos in [(0,1,1),(0,0,2),(0,0,10),(0,2,0)]:
        add("armature_ik", chain_len=ik, target=list(tgtpos), nb=3)

# 12 shape keys
for n_keys in [1, 2, 3]:
    for val in [0, 0.5, 1, -0.5, 1.5, 100]:
        for rel in [False, True]:
            add("shape_key", n=n_keys, val=val, rel_to_first=rel, smin=-1, smax=1)
for (smin, smax) in [(-2,2),(0,0.5),(-10,10),(0.5,0.4)]:
    for val in [-3, 0.7, 3]:
        add("shape_key", n=1, val=val, rel_to_first=False, smin=smin, smax=smax)
for vg_w in [0, 0.25, 1, 2]:
    for val in [0.5, 1]:
        add("shape_key", n=1, val=val, rel_to_first=False, smin=0, smax=1, vgw=vg_w)
for ik in [False, True]:
    for val in [0, 0.3, 1]:
        add("shape_key_interp", interp="KEY_LINEAR", n=3, vals=[val, 0.5, 0.5], absolute=ik, evals=[0, 10, 20, 15, -5, 30])
for it in ["KEY_LINEAR","KEY_CARDINAL","KEY_CATMULL_ROM","KEY_BSPLINE"]:
    for ev in [0, 5, 10, 15, 20, 25, 35, 45]:
        add("shape_key_interp", interp=it, n=4, vals=[0,0,0,0], absolute=True, evals=[ev])

# 13 vertex groups
for mode in ["REPLACE","ADD","SUBTRACT"]:
    for w0 in [0, 0.3, 1]:
        for w1 in [0, 0.5, 1, 2, -1, 1e3]:
            add("vgroup", mode=mode, w0=w0, w1=w1)
for n in [1, 3, 8]:
    add("vgroup_multi", n=n, weights=[0.1*(i+1) for i in range(n)])
add("vgroup_multi", n=0, weights=[])
for w in [0, 0.5, 1]:
    for md in ["MASK_VG"]:
        add("vgroup_mask", w=w, invert=False)
        add("vgroup_mask", w=w, invert=True)
for w in [0.2, 0.5, 0.9]:
    add("vgroup_ops", kind="normalize", w=w)
    add("vgroup_ops", kind="invert", w=w)
    add("vgroup_ops", kind="clean", w=w)
    add("vgroup_ops", kind="levels", w=w)

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cases_objects.jsonl")
    print(write_cases(out, CASES))
