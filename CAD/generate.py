"""Generate the MC02 air-mouse housing and two switch levers. Dimensions in mm."""

from pathlib import Path
import json
import math

import cadquery as cq


HERE = Path(__file__).resolve().parent
OUT = HERE / "output"
BOARD = json.loads((HERE / "board_geometry.json").read_text())
BOARD_X = 31.0
AUX_FACE = 17.0
MAIN_FACE = AUX_FACE + BOARD["aux_thickness_mm"] + BOARD["mating_gap_mm"]
CAP_Z = AUX_FACE - BOARD["switch_height_mm"]
CASE_TOP = 31.0
FLOOR = 2.8
TRIGGER_WIDTH = 3.6
LEVER_LOADING_OFFSET = 9.0
PIVOT_Z = 6.4
SOLID_CLEARANCE = 0.04
SWITCH_X = BOARD_X + BOARD["switch_centres_mm"]["SW1"][0]
PIVOT_X = SWITCH_X + 9.0
BUTTON_Y = {name: -v[1] for name, v in BOARD["switch_centres_mm"].items()}
BOARD_MOUNTS = [(BOARD_X+x, -y) for x, y in BOARD["mount_centres_mm"]]
COVER_MOUNTS = [(4, -19), (4, 19), (100, -19), (100, 19)]
GRIP_MOUNTS = [(14, -8), (14, 8), (33, -8), (33, 8)]


def block(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1-x0, y1-y0, z1-z0, centered=(True, True, False)).translate(
        ((x0+x1)/2, (y0+y1)/2, z0)
    )


def rounded_block(x0, x1, y0, y1, z0, z1, radius):
    return block(x0, x1, y0, y1, z0, z1).edges("|Z").fillet(radius)


def vertical_hole(x, y, z, radius, height):
    return cq.Workplane("XY").workplane(offset=z).center(x, y).circle(radius).extrude(height)


def transverse_hole(x, z, radius, length, y=0.0):
    return cq.Workplane("XZ", origin=(x, y, z)).circle(radius).extrude(length/2, both=True)


def side_shape(xz, width, y=0.0):
    return cq.Workplane("XZ", origin=(0, y, 0)).polyline(xz).close().extrude(width/2, both=True)


def motor_connector_envelopes(clearance):
    for low, high in BOARD["motor_connector_bboxes_main_origin_mm"]:
        yield block(BOARD_X+low[0]-clearance, BOARD_X+high[0]+clearance,
                    -high[1]-clearance, -low[1]+clearance,
                    MAIN_FACE-high[2]-clearance, MAIN_FACE-low[2]+clearance)


def paddle_y_bounds(y):
    side = -1 if y < 0 else 1
    return sorted((side * 13.8, y - side * 1.25))


def tray():
    shell = rounded_block(-2, 106, -26, 26, 0, CASE_TOP, 7)
    shell = shell.cut(rounded_block(0.6, 103.4, -23.4, 23.4, FLOOR, CASE_TOP+0.2, 4.4))
    for x, y in COVER_MOUNTS:
        shell = shell.union(vertical_hole(x, y, FLOOR-0.02, 3.6, CASE_TOP-FLOOR+0.02))
        shell = shell.cut(vertical_hole(x, y, CASE_TOP-10, 1.3, 10.2))
    for x, y in BOARD_MOUNTS:
        shell = shell.union(vertical_hole(x, y, FLOOR-0.02, 3.15, AUX_FACE-FLOOR+0.02))
        shell = shell.cut(vertical_hole(x, y, -1, 1.16, AUX_FACE+2))
    # The two connectors on the motor-port end overhang the rear PCB support posts.
    for connector in motor_connector_envelopes(.55):
        shell = shell.cut(connector)
    for x, y in GRIP_MOUNTS:
        shell = shell.cut(vertical_hole(x, y, -1, 1.65, 6))

    usb_min, usb_max = BOARD["usb_type_c_bbox_main_origin_mm"]
    usb_x0, usb_x1 = BOARD_X + usb_min[0], BOARD_X + usb_max[0]
    shell = shell.cut(block(usb_x0-2.5, usb_x1+2.5, -27, -18,
                            MAIN_FACE-usb_max[2]-2.0, MAIN_FACE-usb_min[2]+2.0))

    # One removable common pivot pin with separate moving levers.
    for y in (-7.8, 7.8):
        shell = shell.union(block(PIVOT_X-3.7, PIVOT_X+3.7, y-1.6, y+1.6, FLOOR-0.02, 10.4))
    shell = shell.cut(transverse_hole(PIVOT_X, PIVOT_Z, 1.1, 21))
    shell = shell.cut(transverse_hole(PIVOT_X, PIVOT_Z, 2.2, 7, -24.5))
    for y in BUTTON_Y.values():
        # Drop the wide paddle through the rear opening, then slide the lever onto the pivot.
        load_x = PIVOT_X - LEVER_LOADING_OFFSET
        shell = shell.cut(block(load_x-2.8, PIVOT_X+2.67, y-2.2, y+2.2, -0.2, 5.2))
        paddle_y0, paddle_y1 = paddle_y_bounds(y)
        shell = shell.cut(block(load_x-1.45, load_x+4.75, paddle_y0-.45, paddle_y1+.45,
                                -0.2, FLOOR+.2))
        # The forward edge of the slot stops the lever on its return stroke.
        # One rigid press stop and one lower seat for an elastomer return pad per lever.
        shell = shell.union(block(PIVOT_X+5.2, PIVOT_X+7.3, y-1.5, y+1.5, FLOOR-0.03, PIVOT_Z-0.90))
        shell = shell.union(block(PIVOT_X+7.25, PIVOT_X+10, y-1.4, y+1.4, FLOOR-0.03, PIVOT_Z-2.04))
    return shell.clean()


def cover():
    lid = rounded_block(-2, 106, -26, 26, CASE_TOP, CASE_TOP+2.7, 7)
    for x, y in COVER_MOUNTS:
        lid = lid.cut(vertical_hole(x, y, CASE_TOP-1, 1.65, 5))
    arrow = (cq.Workplane("XY").workplane(offset=CASE_TOP+2.1)
             .polyline([(55, -1.6), (79, -1.6), (79, -5), (94, 0),
                        (79, 5), (79, 1.6), (55, 1.6)])
             .close().extrude(0.8))
    lid = lid.cut(arrow)
    return lid.clean()


def grip():
    handle = side_shape(
        [(7, 0), (41, 0), (41, -5.5), (32, -12), (26, -27), (19, -60),
         (14, -68), (-6, -68), (-12, -63), (-10, -50), (0, -15)],
        30,
    )
    bracket = side_shape([(34, -0.3), (79, -0.3), (79, -7), (72, -29),
                          (43, -32), (31, -18)], 29)
    opening = side_shape([(41, -2), (74, -2), (73, -8), (68, -25),
                          (45, -27), (37, -16)], 32)
    handle = handle.union(bracket).cut(opening)
    # Opening in the guard roof for the two moving paddles.
    handle = handle.cut(block(PIVOT_X-5, PIVOT_X+6.6, -15, 15, -5.0, 1.0))
    for x, y in GRIP_MOUNTS:
        handle = handle.cut(vertical_hole(x, y, -13, 1.32, 14))
    return handle.clean()


def lever(y, primary):
    arm = side_shape([(PIVOT_X-10.8, CAP_Z-2.7), (PIVOT_X-7.8, CAP_Z-1.25),
                      (PIVOT_X+2.6, PIVOT_Z+1.9), (PIVOT_X+2.8, PIVOT_Z-1.8),
                      (PIVOT_X-2.9, PIVOT_Z-1.4), (PIVOT_X-10.6, CAP_Z-3.8)],
                     TRIGGER_WIDTH, y)
    arm = arm.union(transverse_hole(PIVOT_X, PIVOT_Z, 3.0, TRIGGER_WIDTH, y))
    arm = arm.union(vertical_hole(SWITCH_X, y, CAP_Z-2.95, 1.6, 2.80))
    arm = arm.union(block(PIVOT_X+2.3, PIVOT_X+9.7, y-1.15, y+1.15,
                          PIVOT_Z-0.55, PIVOT_Z+1.1))
    lower_z = -18.0 if primary else -13.0
    arm = arm.union(side_shape([(PIVOT_X-2.5, 6.6), (PIVOT_X+2.55, 6.5),
                                (PIVOT_X+2.4, -1.0), (PIVOT_X+3.9, lower_z+1.4),
                                (PIVOT_X+0.8, lower_z+0.2), (PIVOT_X-1.2, lower_z+3.4)],
                               TRIGGER_WIDTH, y))
    paddle_y0, paddle_y1 = paddle_y_bounds(y)
    arm = arm.union(rounded_block(PIVOT_X-1.0, PIVOT_X+4.3, paddle_y0,
                                  paddle_y1, lower_z, lower_z+4.8, 0.9))
    arm = arm.cut(transverse_hole(PIVOT_X, PIVOT_Z, 1.1, 18, y))
    arm = arm.cut(vertical_hole(SWITCH_X, y, CAP_Z-5, 0.83, 5.2))
    return arm.clean()


def pcb_references():
    # Flip both PCBs about their common X axis so the switches face the paddles.
    aux_outline = [(BOARD_X+x, -y) for x, y in BOARD["aux_outline_mm"]]
    aux = cq.Workplane("XY").workplane(offset=AUX_FACE).polyline(aux_outline).close().extrude(
        BOARD["aux_thickness_mm"]
    )
    main = rounded_block(BOARD_X, BOARD_X+56, -20, 20, MAIN_FACE,
                         MAIN_FACE+BOARD["main_thickness_mm"], 1.5)
    for x, y in BOARD_MOUNTS:
        cut = vertical_hole(x, y, AUX_FACE-1, 1.20, 12)
        aux, main = aux.cut(cut), main.cut(cut)
    ref = {"MC02 PCB": main, "ARBATOS PCB": aux}
    for name, y in BUTTON_Y.items():
        ref[name] = block(SWITCH_X-3, SWITCH_X+3, y-3, y+3, AUX_FACE-3.7, AUX_FACE).union(
            vertical_hole(SWITCH_X, y, CAP_Z, 1.55, 1.30)
        )
    return ref


def usb_reference():
    low, high = BOARD["usb_type_c_bbox_main_origin_mm"]
    x0, x1 = BOARD_X+low[0], BOARD_X+high[0]
    y0, y1 = -high[1], -low[1]
    z0, z1 = MAIN_FACE-high[2], MAIN_FACE-low[2]
    connector = block(x0, x1, y0, y1, z0, z1).edges("|Y").fillet(1.5)
    port = block(x0+.40, x1-.40, y0-.1, y0+2.7, z0+.4, z1-.4).edges("|Y").fillet(1.15)
    return connector.cut(port)


def intersection_volume(a, b):
    return sum(s.Volume() for s in a.intersect(b).solids().vals())


def print_pose(part):
    bounds = part.val().BoundingBox()
    return part.translate((-bounds.xmin, -bounds.ymin, -bounds.zmin))


def render_view(parts, colors, azimuth, *, size=(756, 587), elevation=22, scale=4.65,
                centre=(47, 0, -16), background=(238, 244, 247)):
    import numpy as np
    from PIL import Image

    # Orthographic projection and a depth buffer keep the internals behind the closed lid.
    width, height = size
    pixels = np.full((height, width, 3), background, dtype=np.uint8)
    depth = np.full((height, width), -np.inf)
    az, el = math.radians(azimuth), math.radians(elevation)
    view = np.array((math.cos(el)*math.cos(az), math.cos(el)*math.sin(az), math.sin(el)))
    right = np.array((-math.sin(az), math.cos(az), 0.0))
    up = np.cross(view, right)
    basis = np.column_stack((right, -up, view))
    light = np.array((-.30, -.38, .86))
    for name, part in parts.items():
        vertices, faces = part.val().tessellate(.18)
        xyz = np.array([v.toTuple() for v in vertices])
        projected = (xyz - np.array(centre)) @ basis
        projected[:, :2] = projected[:, :2] * scale + (width/2, height/2)
        faces = np.array(faces)
        triangles = xyz[faces]
        normals = np.cross(triangles[:,1]-triangles[:,0], triangles[:,2]-triangles[:,0])
        diffuse = (normals @ light) / np.maximum(np.linalg.norm(normals, axis=1), 1e-9)
        shade = .52 + .48 * np.clip(diffuse, 0, 1)
        rgb = np.round(shade[:, None] * colors[name]).astype(np.uint8)
        for (p, q, r), color in zip(projected[faces], rgb):
            minimum = np.maximum(np.floor(np.minimum(np.minimum(p, q), r)[:2]).astype(int), 0)
            maximum = np.minimum(np.ceil(np.maximum(np.maximum(p, q), r)[:2]).astype(int), (width, height))
            x0, y0 = minimum
            x1, y1 = maximum
            ax, ay, az_ = q-p
            bx, by, bz = r-p
            determinant = ax*by - ay*bx
            if x1 <= x0 or y1 <= y0 or abs(determinant) < 1e-6:
                continue
            y, x = np.ogrid[y0:y1, x0:x1]
            dx, dy = x+.5-p[0], y+.5-p[1]
            u = (by*dx-bx*dy) / determinant
            v = (ax*dy-ay*dx) / determinant
            z = p[2] + u*az_ + v*bz
            window = depth[y0:y1, x0:x1]
            visible = (u >= -1e-7) & (v >= -1e-7) & (u+v <= 1+1e-7) & (z > window)
            window[visible] = z[visible]
            pixels[y0:y1, x0:x1][visible] = color
    return Image.fromarray(pixels)


PREVIEW_COLORS = {
    "lower_housing": (56, 190, 197), "top_cover": (102, 223, 218), "handgrip": (72, 103, 123),
    "trigger_left": (255, 133, 55), "trigger_right": (254, 194, 62),
    "MC02 PCB": (66, 151, 107), "ARBATOS PCB": (103, 171, 120),
    "SW1": (87, 112, 128), "SW2": (87, 112, 128),
    "USB-C": (218, 226, 230),
}


def render(parts, boards):
    from PIL import Image, ImageDraw, ImageFont

    connector = usb_reference()
    open_shell = parts["lower_housing"].cut(block(-4, 108, -28, -5.6, FLOOR, CASE_TOP+1))
    cutaway = {**parts, **boards, "lower_housing": open_shell, "USB-C": connector}
    del cutaway["top_cover"]
    full_view = render_view({**parts, "USB-C": connector}, PREVIEW_COLORS, -75)
    cut_view = render_view(cutaway, PREVIEW_COLORS, -47)
    canvas = Image.new("RGB", (1512, 722), "#eef4f7")
    canvas.paste(full_view, (0, 96))
    canvas.paste(cut_view, (756, 96))
    draw = ImageDraw.Draw(canvas)
    draw.text((48, 25), "MC02 USB AIR MOUSE", font=ImageFont.load_default(32), fill="#203744")
    draw.text((48, 69), "DM-MC02 + ARBATOS V1.3", font=ImageFont.load_default(19), fill="#466273")
    draw.text((378, 654), "Complete housing", anchor="mt", font=ImageFont.load_default(22), fill="#203744")
    draw.text((1134, 642), "Cutaway", anchor="mt", font=ImageFont.load_default(22), fill="#203744")
    for x, name, label in [(904, "trigger_left", "SW1 / Left click"),
                           (1136, "trigger_right", "SW2 / Right click")]:
        draw.rounded_rectangle((x, 676, x+18, 694), radius=4, fill=PREVIEW_COLORS[name])
        draw.text((x+27, 674), label, font=ImageFont.load_default(17), fill="#203744")
    canvas.save(OUT/"preview.png")


def main():
    OUT.mkdir(exist_ok=True)
    parts = {"lower_housing": tray(), "top_cover": cover(), "handgrip": grip(),
             "trigger_left": lever(BUTTON_Y["SW1"], True),
             "trigger_right": lever(BUTTON_Y["SW2"], False)}
    boards = pcb_references()
    for name, shape in parts.items():
        assert shape.val().isValid() and len(shape.solids().vals()) == 1, name
    left, right = parts["trigger_left"], parts["trigger_right"]
    lower = parts["lower_housing"]
    assert intersection_volume(left, right) < SOLID_CLEARANCE
    assert intersection_volume(parts["lower_housing"], boards["MC02 PCB"]) < SOLID_CLEARANCE
    assert intersection_volume(parts["lower_housing"], boards["ARBATOS PCB"]) < SOLID_CLEARANCE
    for connector in motor_connector_envelopes(.5):
        assert intersection_volume(parts["lower_housing"], connector) < .001
    usb_min, usb_max = BOARD["usb_type_c_bbox_main_origin_mm"]
    plug = block(BOARD_X+usb_min[0]-1.5, BOARD_X+usb_max[0]+1.5, -27, -19.7,
                 MAIN_FACE-usb_max[2]-1.4, MAIN_FACE-usb_min[2]+1.4)
    assert intersection_volume(plug, parts["lower_housing"]) < .001
    active_angles = (-2, 0, 1.35, 2.7)
    axis_start = (PIVOT_X, 0, PIVOT_Z)
    axis_end = (PIVOT_X, 1, PIVOT_Z)
    loading_poses = [(-LEVER_LOADING_OFFSET, 0, height) for height in range(0, 25, 2)]
    loading_poses += [(LEVER_LOADING_OFFSET * (step/9 - 1), 0, 0) for step in range(10)]
    for trigger, other in ((left, right), (right, left)):
        for pose in loading_poses:
            inserted = trigger.translate(pose)
            for obstacle in (lower, other):
                assert intersection_volume(inserted, obstacle) < .001, pose
        for angle in active_angles:
            moved = trigger.rotate(axis_start, axis_end, angle)
            for obstacle in (parts["lower_housing"], parts["handgrip"], other):
                assert intersection_volume(moved, obstacle) < .001, angle
        for stop_angle in (-3.0, 3.2):
            moved = trigger.rotate(axis_start, axis_end, stop_angle)
            assert intersection_volume(moved, parts["lower_housing"]) > SOLID_CLEARANCE, stop_angle
    axle = transverse_hole(PIVOT_X, PIVOT_Z, 1.0, 20)
    for shift in (-31, -22, -15, -7, 0):
        for obstacle in (lower, left, right):
            assert intersection_volume(axle.translate((0, shift, 0)), obstacle) < .001, shift
    angle = math.radians(active_angles[-1])
    lift = (PIVOT_X-SWITCH_X)*math.sin(angle)-(CAP_Z-.15-PIVOT_Z)*(1-math.cos(angle))
    assert .25 < lift-.15 < .32
    checks = {"switch_pitch_mm": abs(BUTTON_Y["SW1"]-BUTTON_Y["SW2"]),
              "checked_lever_angles_deg": active_angles,
              "lever_loading_offset_mm": LEVER_LOADING_OFFSET,
              "lever_loading_poses_checked_per_side": len(loading_poses),
              "nominal_switch_compression_mm": round(lift-.15,3),
              "motor_connector_clearance_mm": .55, "parts": {}}
    assembly = cq.Assembly(name="MC02_air_mouse")
    for name, shape in parts.items():
        assembly.add(shape, name=name, color=cq.Color(*(c/255 for c in PREVIEW_COLORS[name])))
        printable = shape
        if name == "top_cover":
            printable = printable.rotate((0,0,0),(1,0,0),180)
        elif name == "trigger_left":
            printable = printable.rotate((0,0,0),(1,0,0),-90)
        elif name in ("handgrip", "trigger_right"):
            printable = printable.rotate((0,0,0),(1,0,0),90)
        cq.exporters.export(print_pose(printable), str(OUT/f"{name}.stl"), tolerance=.08)
        bounds = shape.val().BoundingBox()
        checks["parts"][name] = {"volume_mm3": round(shape.val().Volume(),2),
                                 "assembly_bounds_mm": [round(v,2) for v in (
                                     bounds.xmin,bounds.xmax,bounds.ymin,bounds.ymax,
                                     bounds.zmin,bounds.zmax)]}
    assembly.export(str(OUT/"shell_assembly.step"))
    (OUT/"geometry_checks.json").write_text(json.dumps(checks,indent=2),encoding="utf-8")
    render(parts,boards)
    print(f"{len(parts)} solid parts, PCB clearance, lever insertion, axle and working travel verified")


if __name__ == "__main__":
    main()
