#!/usr/bin/env python3
# gen_dui_tables.py -> src/dui_tables.h
#
# DUI Checkpoint template extraction (docs/DUI-CHECKPOINT-PREP.md).
# The two mined source scenes are filed read-only at
#   ~/workspace/lspdfr-nx/reference/pc-mods/DUICheckpoint/
#     project/DUI.Project/DUI.Project.xml   (Menyoo, Great Ocean Hwy)
#     DUI_Checkpoint_MapEditor.xml          (Map Editor, Route 68)
#
# Only the PROP arrangement is extracted (models + relative
# transforms), and only for props that exist in the Traffic
# Manager catalog (src/tm_tables.h): anything else is dropped and
# counted, per the TM conventions (drop + log). Scene peds and
# vehicles are dressing, never extracted — also counted.
#
# Frame: per template, an anchor (the kept props' centroid) and a
# scene heading (the prop line's PCA major axis, converted to the
# GTA heading convention fw = (sin h, cos h)); the sign is chosen
# so the source scene's traffic sits at +across. Each kept prop is
# stored as frame-local centimetres (along, across, dz) and a
# heading offset in tenths of a degree, so the runtime re-anchors
# the whole arrangement at the officer's own position + heading.
# The inspection point (where a detained car is sent) is a design
# constant per template, documented at its computation below and
# in TRAFFICMANAGER.md.
#
# Great Ocean Hwy rotation (2026-10-19, StarkillerVv's report:
# the scene "should be placed parallel to the road"): the Menyoo
# scene's cone line is a STOP line built across the highway — its
# PCA axis (133.4 deg) sits ~85 deg off the scene's own traffic
# axis (the 16 dressing vehicles' yaws: a doubled-angle mean of
# ~50 deg, refining to a perfectly coherent 12-vehicle stream at
# ~47 deg). The shipped template therefore rotates the whole
# arrangement about its anchor by the difference (delta, printed
# below), so the cone line runs parallel to the road and the
# frame's +across side is the travelled lane, exactly the frame
# semantics the runtime was built on. The rotation is rigid, so
# the frame-local values are the source arrangement's own; only
# the emitted scene heading moves, and the self-verify below
# checks the table against the ROTATED source positions. Route
# 68 was checked for the same class and is NOT rotated: its kept
# axes agree with each other (barrier line 143.4 deg, cone field
# 136.0) and its vehicle yaws carry no coherent traffic stream
# to convict a road bearing (two opposed staged rows facing
# +/-across, coherence ~0.5) — see docs/DUI-CHECKPOINT-PREP.md.
#
# The generator self-verifies: local -> world with the template's
# own source frame must reproduce every kept prop's original
# position within fixed-point rounding (2 cm / 0.1 deg).
import math
import os
import re
import sys
import xml.etree.ElementTree as ET

ROOT = os.path.expanduser("~/workspace/lspdfr-nx/reference/pc-mods/DUICheckpoint")
HERE = os.path.dirname(os.path.abspath(__file__))
TM_TABLES = os.path.join(HERE, "..", "src", "tm_tables.h")
OUT = os.path.join(HERE, "..", "src", "dui_tables.h")


def catalog_index():
    """model hash -> Traffic Manager catalog index, from tm_tables.h."""
    idx = {}
    pat = re.compile(r'\{\s*"[^"]+",\s*0x([0-9a-fA-F]+)u?\s*,')
    with open(TM_TABLES) as f:
        for line in f:
            m = pat.search(line)
            if m:
                idx[int(m.group(1), 16)] = len(idx)
    return idx


def norm180(d):
    while d > 180.0:
        d -= 360.0
    while d <= -180.0:
        d += 360.0
    return d


def pca_axis(points):
    """Major-axis unit vector (x, y) of the points' XY scatter."""
    n = len(points)
    mx = sum(p[0] for p in points) / n
    my = sum(p[1] for p in points) / n
    sxx = sum((p[0] - mx) ** 2 for p in points)
    syy = sum((p[1] - my) ** 2 for p in points)
    sxy = sum((p[0] - mx) * (p[1] - my) for p in points)
    ang = 0.5 * math.atan2(2 * sxy, sxx - syy)
    return (math.cos(ang), math.sin(ang))


def frame_for(anchor, axis, traffic_pts):
    """GTA heading for the axis sign that puts traffic at +across.

    fw = (sin h, cos h); right = (cos h, -sin h) in (x, y). The PCA
    axis (ax, ay) equals fw for h = atan2(ax, ay)."""
    for sign in (1.0, -1.0):
        fw = (axis[0] * sign, axis[1] * sign)
        h = math.degrees(math.atan2(fw[0], fw[1])) % 360.0
        rt = (fw[1], -fw[0])
        mean_across = sum((p[0] - anchor[0]) * rt[0] +
                          (p[1] - anchor[1]) * rt[1]
                          for p in traffic_pts) / max(1, len(traffic_pts))
        if mean_across > 0:
            return h
    # No traffic vote (should not happen for the shipped scenes):
    fw = axis
    return math.degrees(math.atan2(fw[0], fw[1])) % 360.0


def yaw_axis(yaws):
    """Undirected axis (deg, [0, 180)) of a set of GTA yaws: the
    doubled-angle circular mean, refined once by dropping the
    yaws more than 25 deg of axis distance off the first mean
    (dressing outliers — the stream itself is coherent)."""
    def mean_axis(ys):
        sx = sum(math.cos(math.radians(2 * y)) for y in ys)
        sy = sum(math.sin(math.radians(2 * y)) for y in ys)
        return 0.5 * math.degrees(math.atan2(sy, sx)) % 180.0

    def axis_dist(y, ax):
        d = abs((y - ax) % 180.0)
        return min(d, 180.0 - d)

    ax = mean_axis(yaws)
    keep = [y for y in yaws if axis_dist(y, ax) <= 25.0]
    return mean_axis(keep) if keep else ax


def rotate_xy(p, anchor, delta_deg):
    """Rotate (x, y) about the anchor by delta in heading space:
    a point at heading phi from the anchor moves to phi + delta,
    same radius (the GTA heading convention's rotation)."""
    dx, dy = p[0] - anchor[0], p[1] - anchor[1]
    r = math.hypot(dx, dy)
    if r == 0.0:
        return (p[0], p[1])
    phi = math.radians(math.degrees(math.atan2(dx, dy)) + delta_deg)
    return (anchor[0] + r * math.sin(phi),
            anchor[1] + r * math.cos(phi))


def to_local(p, anchor, heading_deg):
    h = math.radians(heading_deg)
    fw = (math.sin(h), math.cos(h))
    rt = (fw[1], -fw[0])
    dx, dy = p[0] - anchor[0], p[1] - anchor[1]
    return (dx * fw[0] + dy * fw[1], dx * rt[0] + dy * rt[1],
            p[2] - anchor[2])


def to_world(loc, anchor, heading_deg):
    h = math.radians(heading_deg)
    fw = (math.sin(h), math.cos(h))
    rt = (fw[1], -fw[0])
    return (anchor[0] + loc[0] * fw[0] + loc[1] * rt[0],
            anchor[1] + loc[0] * fw[1] + loc[1] * rt[1],
            anchor[2] + loc[2])


def menyoo(path):
    root = ET.parse(path).getroot()
    objs, peds, vehs = [], [], []
    for pl in root.iter("Placement"):
        t = int(pl.findtext("Type"))
        mh = int(pl.findtext("ModelHash"), 16)
        pr = pl.find("PositionRotation")
        rec = (mh, float(pr.findtext("X")), float(pr.findtext("Y")),
               float(pr.findtext("Z")), float(pr.findtext("Yaw")))
        (objs if t == 3 else peds if t == 1 else vehs).append(rec)
    return objs, peds, vehs


def mapeditor(path):
    root = ET.parse(path).getroot()
    props, peds, vehs = [], [], []
    for mo in root.iter("MapObject"):
        t = mo.findtext("Type")
        hh = int(mo.findtext("Hash")) & 0xFFFFFFFF
        pos, rot = mo.find("Position"), mo.find("Rotation")
        rec = (hh, float(pos.findtext("X")), float(pos.findtext("Y")),
               float(pos.findtext("Z")), float(rot.findtext("Z")))
        (props if t == "Prop" else vehs if t == "Vehicle"
         else peds).append(rec)
    return props, peds, vehs


def build_template(name, props, peds, vehs, cat, axis_pts, traffic_pts,
                   insp_mode, insp_models=None, road_yaws=None):
    kept = [p for p in props if p[0] in cat]
    dropped_props = len(props) - len(kept)
    # The frame anchor: normally the kept props' centroid. A
    # template with a stop line (insp_models) anchors on the
    # stop line's own props instead, so growing the kept set
    # (Route 68's cone field joining the catalog, 2026-10-19)
    # cannot move the frame the shipped layout was authored
    # in — anchor, heading vote and inspection point all stay
    # the stop line's.
    frame = [p for p in kept if insp_models and p[0] in insp_models]
    if not frame:
        frame = kept
    anchor = tuple(sum(p[i] for p in frame) / len(frame)
                   for i in (1, 2, 3))
    axis = pca_axis([(p[1], p[2]) for p in axis_pts])
    heading = frame_for(anchor, axis, [(p[1], p[2]) for p in traffic_pts])
    # Optional road-parallel rotation (Great Ocean Hwy, see the
    # header note): the shipped frame heading is the road's own
    # axis — from the source scene's traffic yaws, signed by the
    # same +across vote — and the arrangement is verified against
    # the source positions rotated by delta about the anchor.
    # The rotation is rigid, so the locals (computed in the PCA
    # frame above/below) carry over unchanged.
    out_heading = heading
    delta = 0.0
    if road_yaws:
        ax = yaw_axis(road_yaws)
        road_axis = (math.sin(math.radians(ax)),
                     math.cos(math.radians(ax)))
        road = frame_for(anchor, road_axis,
                         [(p[1], p[2]) for p in traffic_pts])
        delta = norm180(road - heading)
        out_heading = road
    locals_ = []
    for p in kept:
        al, ac, dz = to_local((p[1], p[2], p[3]), anchor, heading)
        wx, wy = rotate_xy((p[1], p[2]), anchor, delta)
        locals_.append((cat[p[0]], al, ac, dz, norm180(p[4] - heading),
                        (wx, wy, p[3]), p[4] + delta))
    # Inspection point (design constant): in the traffic lane,
    # +3.6 m across from the prop line's axis; along = the prop
    # line's midpoint (Menyoo) or just before the barrier cluster
    # (Route 68: the barriers are the stop line itself).
    alongs = [l[1] for l in locals_]
    if insp_mode == "midpoint":
        insp_along = (min(alongs) + max(alongs)) / 2.0
    else:  # "before": just before the stop line itself — the
        # frame subset when one is named, else the whole set.
        ref = [l[1] for l, p in zip(locals_, kept)
               if not insp_models or p[0] in insp_models]
        insp_along = min(ref) - 4.0
    insp_across = 3.6
    # Self-verify the round trip on the fixed-point values.
    worst = 0.0
    rows = []
    for (ci, al, ac, dz, yr, world, wyaw) in locals_:
        q = (round(al * 100), round(ac * 100), round(dz * 100),
             round(yr * 10))
        back = to_world((q[0] / 100.0, q[1] / 100.0, q[2] / 100.0),
                        anchor, out_heading)
        err = math.dist(back, world)
        worst = max(worst, err)
        back_yaw = norm180(out_heading + q[3] / 10.0)
        assert abs(norm180(back_yaw - wyaw)) <= 0.1001, (name, wyaw)
        rows.append((ci,) + q)
    assert worst <= 0.02, (name, worst)
    print("%s: kept=%d droppedProps=%d peds=%d vehs=%d anchor="
          "(%.2f, %.2f, %.2f) heading=%.1f%s insp=(%.2f, %.2f) "
          "roundtrip<=%.3f m" %
          (name, len(kept), dropped_props, len(peds), len(vehs),
           anchor[0], anchor[1], anchor[2], out_heading,
           (" (PCA %.1f, road rotation %+.1f)" % (heading, delta))
           if delta else "", insp_along, insp_across, worst))
    return {
        "name": name, "rows": rows, "anchor": anchor,
        "heading": out_heading, "insp": (round(insp_along * 100),
                                         round(insp_across * 100)),
        "droppedProps": dropped_props, "droppedPeds": len(peds),
        "droppedVehs": len(vehs),
    }


def main():
    cat = catalog_index()
    assert cat.get(0xC2339364) == 0, cat.get(0xC2339364)
    assert 0xF3C33285 in cat

    m_objs, m_peds, m_vehs = menyoo(
        os.path.join(ROOT, "project/DUI.Project/DUI.Project.xml"))
    e_props, e_peds, e_vehs = mapeditor(
        os.path.join(ROOT, "DUI_Checkpoint_MapEditor.xml"))

    # Great Ocean Hwy (Menyoo): the extracted arrangement is the
    # 25-cone line; the PCA frame comes from the cones themselves
    # and the traffic side from the scene's own vehicles — and
    # the shipped frame is then rotated onto the road's own axis
    # (the source scene's traffic yaws), because the authored
    # line is a stop line across the highway, not an edge line
    # along it (header note, 2026-10-19).
    cones = [p for p in m_objs if p[0] == 0xC2339364]
    t0 = build_template("Great Ocean Hwy", m_objs, m_peds, m_vehs, cat,
                        cones, m_vehs, "midpoint",
                        road_yaws=[v[4] for v in m_vehs])
    # Route 68 (Map Editor): the extracted arrangement is the
    # 3-barrier stop line plus the prop_mp_cone_04 field (34
    # cones; the model joined the TM catalog 2026-10-19, so
    # the field deploys too). The road axis comes from the cone
    # field; the frame stays the stop line's — the barriers
    # anchor it and the inspection point measures from them,
    # exactly as the shipped 3-prop layout did.
    e_cones = [p for p in e_props if p[0] == 0x05985D75]
    near_traffic = [v for v in e_vehs
                    if math.hypot(v[1] - 1173.20, v[2] - 1817.09) <= 60.0]
    t1 = build_template("Route 68", e_props, e_peds, e_vehs, cat,
                        e_cones, near_traffic, "before",
                        insp_models={0xF3C33285})

    lines = []
    lines.append("// Single-definition tables (inline) - see docs/TABLES.md.")
    lines.append("// dui_tables.h - GENERATED by tools/gen_dui_tables.py;")
    lines.append("// do not edit by hand. Sources: the two mined DUI")
    lines.append("// Checkpoint scenes (docs/DUI-CHECKPOINT-PREP.md),")
    lines.append("// filed read-only under pc-mods/DUICheckpoint/. Only")
    lines.append("// catalog props are extracted (Traffic Manager")
    lines.append("// conventions: non-catalog props drop + count; scene")
    lines.append("// peds/vehicles are dressing and are never placed).")
    lines.append("// Frame-local values are centimetres; heading")
    lines.append("// offsets are tenths of a degree, relative to the")
    lines.append("// template's scene heading. The runtime re-anchors at")
    lines.append("// the officer's position + heading. Great Ocean Hwy's")
    lines.append("// scene heading is its source scene rotated onto the")
    lines.append("// road's own axis (the generator's header note has the")
    lines.append("// evidence) — its locals are the rotated arrangement's.")
    lines.append("#pragma once")
    lines.append("#include <cstdint>")
    lines.append("")
    lines.append("struct DuiTemplateProp {")
    lines.append("    int32_t cat;    // Traffic Manager catalog index")
    lines.append("    int32_t along;  // cm along the scene heading")
    lines.append("    int32_t across; // cm right of the scene heading")
    lines.append("    int32_t dz;     // cm above the anchor")
    lines.append("    int32_t yaw10;  // heading offset, tenths of a degree")
    lines.append("};")
    lines.append("struct DuiTemplate {")
    lines.append("    const char* name;")
    lines.append("    float srcX, srcY, srcZ; // source-scene anchor")
    lines.append("    float srcHeading;       // source-scene heading, deg")
    lines.append("    int32_t inspAlong;      // inspection point, cm")
    lines.append("    int32_t inspAcross;     // inspection point, cm")
    lines.append("    int32_t propCount;")
    lines.append("    int32_t droppedProps;   // non-catalog props in source")
    lines.append("    int32_t droppedPeds;    // scene dressing, not placed")
    lines.append("    int32_t droppedVehs;    // scene dressing, not placed")
    lines.append("    const DuiTemplateProp* props;")
    lines.append("};")
    for i, t in enumerate((t0, t1)):
        lines.append("")
        lines.append("inline constexpr DuiTemplateProp kDuiTpl%dProps[%d] = {"
                     % (i, len(t["rows"])))
        for (ci, al, ac, dz, y10) in t["rows"]:
            lines.append("    {%d, %d, %d, %d, %d}," % (ci, al, ac, dz, y10))
        lines.append("};")
    lines.append("")
    lines.append("inline constexpr DuiTemplate kDuiTemplates[3] = {")
    for i, t in enumerate((t0, t1)):
        a = t["anchor"]
        lines.append('    {"%s", %.2ff, %.2ff, %.2ff, %.1ff, %d, %d, %d, '
                     '%d, %d, %d, kDuiTpl%dProps},' %
                     (t["name"], a[0], a[1], a[2], t["heading"],
                      t["insp"][0], t["insp"][1], len(t["rows"]),
                      t["droppedProps"], t["droppedPeds"],
                      t["droppedVehs"], i))
    lines.append('    {"Free placement", 0.0f, 0.0f, 0.0f, 0.0f, 600, 0, '
                 '0, 0, 0, 0, nullptr},')
    lines.append("};")
    lines.append("constexpr int32_t kDuiTemplateCount = 3;")
    lines.append("")
    with open(OUT, "w") as f:
        f.write("\n".join(lines))
    print("wrote", OUT)


if __name__ == "__main__":
    sys.exit(main())
