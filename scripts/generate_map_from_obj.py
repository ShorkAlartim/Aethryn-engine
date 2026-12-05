#!/usr/bin/env python3
"""Build the FPS scene from games/fps/map/map.obj.

Map settings live in games/fps/map/map.json. Generated colliders are stored
in games/fps/map/map.colliders.json and can be edited by hand when
collision.auto_generate is false.

Box-like objects become oriented box (OBB) colliders; all other shapes get
an exact triangle-mesh collider built from their own geometry, so arbitrary
sizes and proportions are supported. Visual geometry is split by material
so each material keeps its colour.
"""

from __future__ import annotations

import json
import math
import re
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAP_DIR = ROOT / "games" / "fps" / "map"
MAP_FILE = MAP_DIR / "map.obj"
MAP_CONFIG_FILE = MAP_DIR / "map.json"
MAP_PARTS_FILE = MAP_DIR / "map_parts.ae"
MAP_COLLIDERS_AE = MAP_DIR / "map_colliders.ae"
PARTS_DIR = ROOT / "games" / "fps" / "assets" / "map_parts"
GAME_FILE = ROOT / "games" / "fps" / "game.ae"

MATERIAL_FACTOR = 0.88
MAP_SCALE = 2.0


def fmt(value: float) -> str:
    text = f"{value:.4f}".rstrip("0").rstrip(".")
    return text if text not in {"", "-0"} else "0"


def rgb(color: tuple[float, float, float]) -> str:
    return f"rgb({color[0]:.3f}, {color[1]:.3f}, {color[2]:.3f})"


def parse_obj(path: Path):
    vertices: list[tuple[float, float, float]] = []
    materials: dict[str, tuple[int, int, int, int]] = {}
    objects: list[dict] = []
    faces: list[tuple[list[int], str]] = []
    current_object: dict | None = None
    current_material = "default"
    object_start = 0

    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        tag = parts[0]
        if tag == "m" and len(parts) >= 6:
            materials[parts[1]] = (
                int(parts[2]),
                int(parts[3]),
                int(parts[4]),
                int(parts[5]),
            )
        elif tag == "v" and len(parts) >= 4:
            vertices.append((float(parts[1]), float(parts[2]), float(parts[3])))
        elif tag == "o":
            if current_object is not None:
                current_object["vertex_end"] = len(vertices)
            current_object = {
                "name": " ".join(parts[1:]) or f"Object{len(objects)}",
                "vertex_start": len(vertices),
                "vertex_end": len(vertices),
                "faces": 0,
                "face_indices": [],
            }
            objects.append(current_object)
            object_start = len(vertices)
        elif tag == "usemtl" and len(parts) >= 2:
            current_material = parts[1].replace("Material.", "")
        elif tag == "f" and len(parts) >= 4:
            indices: list[int] = []
            for token in parts[1:]:
                raw = token.split("/")[0]
                try:
                    value = int(raw)
                except ValueError:
                    continue
                indices.append(value - 1 if value > 0 else len(vertices) + value)
            if len(indices) >= 3:
                faces.append((indices, current_material))
                if current_object is not None:
                    current_object["faces"] += 1
                    current_object["face_indices"].append(indices)
        elif tag == "g":
            # Groups inside objects do not affect geometry; the active material
            # is tracked by usemtl.
            pass

    if current_object is not None:
        current_object["vertex_end"] = len(vertices)
    return vertices, materials, objects, faces


def material_color(materials, material_id: str):
    raw = materials.get(material_id)
    if raw is None:
        return (0.72, 0.63, 0.48)
    r, g, b, a = raw
    factor = MATERIAL_FACTOR
    if a < 255:
        factor *= 0.78
    return (r / 255.0 * factor, g / 255.0 * factor, b / 255.0 * factor)


def write_parts(vertices, materials, faces):
    PARTS_DIR.mkdir(parents=True, exist_ok=True)
    by_material: dict[str, list[list[int]]] = defaultdict(list)
    for indices, material in faces:
        by_material[material].append(indices)

    written = []
    for material, material_faces in sorted(by_material.items()):
        used = sorted({index for face in material_faces for index in face})
        remap = {old: new + 1 for new, old in enumerate(used)}
        safe = re.sub(r"[^A-Za-z0-9_.-]", "_", material) or "default"
        path = PARTS_DIR / f"map_{safe}.obj"
        with path.open("w", encoding="utf-8") as out:
            out.write(f"# AETHRYN map material {material}\n")
            for old in used:
                x, y, z = vertices[old]
                out.write(f"v {x:.5f} {y:.5f} {z:.5f}\n")
            for face in material_faces:
                out.write("f " + " ".join(str(remap[index]) for index in face) + "\n")
        written.append((material, path, material_color(materials, material)))
    return written


def object_bounds(vertices, objects):
    result = []
    for index, obj in enumerate(objects):
        start = obj["vertex_start"]
        end = obj.get("vertex_end", len(vertices))
        points = vertices[start:end]
        if not points or obj["faces"] == 0:
            continue
        xs = [p[0] for p in points]
        ys = [p[1] for p in points]
        zs = [p[2] for p in points]
        result.append(
            (
                obj["name"],
                min(xs),
                max(xs),
                min(ys),
                max(ys),
                min(zs),
                max(zs),
                obj,
            )
        )
    return result


def vec_sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def vec_dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def vec_cross(a, b):
    return (a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def vec_normalize(v):
    length = math.sqrt(vec_dot(v, v))
    if length < 1e-9:
        return (1.0, 0.0, 0.0)
    return (v[0] / length, v[1] / length, v[2] / length)


def power_eigenvector(matrix, seed):
    v = vec_normalize(seed)
    for _ in range(80):
        nv = (
            matrix[0][0] * v[0] + matrix[0][1] * v[1] + matrix[0][2] * v[2],
            matrix[1][0] * v[0] + matrix[1][1] * v[1] + matrix[1][2] * v[2],
            matrix[2][0] * v[0] + matrix[2][1] * v[1] + matrix[2][2] * v[2],
        )
        v = vec_normalize(nv)
    value = vec_dot(v, (
        matrix[0][0] * v[0] + matrix[0][1] * v[1] + matrix[0][2] * v[2],
        matrix[1][0] * v[0] + matrix[1][1] * v[1] + matrix[1][2] * v[2],
        matrix[2][0] * v[0] + matrix[2][1] * v[1] + matrix[2][2] * v[2],
    ))
    return v, value


def object_obb(points):
    if len(points) < 4:
        return None
    mean = (
        sum(p[0] for p in points) / len(points),
        sum(p[1] for p in points) / len(points),
        sum(p[2] for p in points) / len(points),
    )
    matrix = [[0.0, 0.0, 0.0] for _ in range(3)]
    for p in points:
        d = vec_sub(p, mean)
        for i in range(3):
            for j in range(3):
                matrix[i][j] += d[i] * d[j]
    inv = 1.0 / len(points)
    for i in range(3):
        for j in range(3):
            matrix[i][j] *= inv

    axis0, value0 = power_eigenvector(matrix, (1.0, 0.3, 0.1))
    deflated = [[matrix[i][j] - value0 * axis0[i] * axis0[j] for j in range(3)] for i in range(3)]
    axis1, value1 = power_eigenvector(deflated, (0.2, 1.0, 0.4))
    axis1 = vec_normalize((axis1[0] - axis0[0] * vec_dot(axis1, axis0),
                           axis1[1] - axis0[1] * vec_dot(axis1, axis0),
                           axis1[2] - axis0[2] * vec_dot(axis1, axis0)))
    axis2 = vec_normalize(vec_cross(axis0, axis1))
    axes = [axis0, axis1, axis2]

    projections = [[vec_dot(p, axis) for p in points] for axis in axes]
    minimum = [min(values) for values in projections]
    maximum = [max(values) for values in projections]
    center = [0.0, 0.0, 0.0]
    for a in range(3):
        mid = (minimum[a] + maximum[a]) * 0.5
        center[0] += axes[a][0] * mid
        center[1] += axes[a][1] * mid
        center[2] += axes[a][2] * mid
    half = [(maximum[a] - minimum[a]) * 0.5 for a in range(3)]
    return tuple(center), tuple(axes), tuple(half)


def mesh_volume(vertices, face_indices, start_index):
    volume = 0.0
    for face in face_indices:
        if len(face) < 3:
            continue
        a = vertices[face[0]]
        for i in range(1, len(face) - 1):
            b = vertices[face[i]]
            c = vertices[face[i + 1]]
            volume += vec_dot(a, vec_cross(b, c)) / 6.0
    return abs(volume)


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _length(a):
    return math.sqrt(_dot(a, a))


def _normalize(a):
    length = _length(a)
    return (a[0] / length, a[1] / length, a[2] / length) if length > 1e-12 else (0.0, 0.0, 0.0)


def convex_hull_triangles(points):
    unique = []
    for point in points:
        if not any(_dot(_sub(point, other), _sub(point, other)) < 1e-12 for other in unique):
            unique.append(point)
    count = len(unique)
    if count < 4:
        return []

    def extreme(axis):
        low = min(range(count), key=lambda i: unique[i][axis])
        high = max(range(count), key=lambda i: unique[i][axis])
        return low, high

    i0 = i1 = i2 = i3 = -1
    best = 1e-12
    for axis in range(3):
        low, high = extreme(axis)
        distance = _length(_sub(unique[high], unique[low]))
        if distance > best:
            best = distance
            i0, i1 = low, high
    if i0 < 0:
        return []

    direction = _normalize(_sub(unique[i1], unique[i0]))
    best = 1e-12
    for index in range(count):
        offset = _sub(unique[index], unique[i0])
        projection = _dot(offset, direction)
        perpendicular = _sub(offset, (direction[0] * projection, direction[1] * projection, direction[2] * projection))
        distance = _length(perpendicular)
        if distance > best:
            best = distance
            i2 = index
    if i2 < 0:
        return []

    plane_normal = _normalize(_cross(_sub(unique[i1], unique[i0]), _sub(unique[i2], unique[i0])))
    best = 1e-12
    for index in range(count):
        distance = abs(_dot(_sub(unique[index], unique[i0]), plane_normal))
        if distance > best:
            best = distance
            i3 = index
    if i3 < 0:
        return []

    interior = (
        (unique[i0][0] + unique[i1][0] + unique[i2][0] + unique[i3][0]) * 0.25,
        (unique[i0][1] + unique[i1][1] + unique[i2][1] + unique[i3][1]) * 0.25,
        (unique[i0][2] + unique[i1][2] + unique[i2][2] + unique[i3][2]) * 0.25,
    )

    faces = [(i0, i1, i2), (i0, i3, i1), (i1, i3, i2), (i2, i3, i0)]

    def face_normal(face):
        return _normalize(_cross(_sub(unique[face[1]], unique[face[0]]),
                                 _sub(unique[face[2]], unique[face[0]])))

    def orient(face):
        if _dot(face_normal(face), _sub(interior, unique[face[0]])) > 0.0:
            return (face[0], face[2], face[1])
        return face

    faces = [orient(face) for face in faces]
    initial = {i0, i1, i2, i3}

    for index in range(count):
        if index in initial:
            continue
        visible = [fi for fi, face in enumerate(faces)
                   if _dot(face_normal(face), _sub(unique[index], unique[face[0]])) > 1e-6]
        if not visible:
            continue
        edges = {}
        for fi in visible:
            a, b, c = faces[fi]
            for edge in ((a, b), (b, c), (c, a)):
                key = tuple(sorted(edge))
                edges[key] = edges.get(key, 0) + 1
        horizon = [edge for edge, amount in edges.items() if amount == 1]
        faces = [face for fi, face in enumerate(faces) if fi not in visible]
        for a, b in horizon:
            faces.append(orient((a, b, index)))

    return [(unique[a], unique[b], unique[c]) for a, b, c in faces]


def write_collision_mesh(vertices, obj, index):
    directory = ROOT / "games" / "fps" / "assets" / "map_collision"
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / f"MapObj{index:03d}.obj"
    points = [vertices[vertex] for face in obj.get("face_indices", []) for vertex in face]
    triangles = convex_hull_triangles(points)
    if not triangles:
        triangles = [[vertices[vertex] for vertex in face[:3]] for face in obj.get("face_indices", [])]
    with path.open("w", encoding="utf-8") as out:
        for triangle in triangles:
            for point in triangle:
                out.write(f"v {point[0]:.6f} {point[1]:.6f} {point[2]:.6f}\n")
        for triangle_index in range(len(triangles)):
            base = triangle_index * 3 + 1
            out.write(f"f {base} {base + 1} {base + 2}\n")
    return path


def config_path(value: str) -> Path:
    path = Path(value)
    return path if path.is_absolute() else MAP_DIR / path


def load_map_config() -> dict:
    config = {}
    if MAP_CONFIG_FILE.exists():
        config = json.loads(MAP_CONFIG_FILE.read_text(encoding="utf-8"))
    config.setdefault("version", 1)
    config.setdefault("map_file", "map.obj")
    config.setdefault("scale", MAP_SCALE)
    config.setdefault("exclude_materials", [])
    config.setdefault("exclude_objects", [])
    collision = config.setdefault("collision", {})
    collision.setdefault("file", "map.colliders.json")
    collision.setdefault("auto_generate", False)
    collision.setdefault("obb_ratio_min", 0.97)
    collision.setdefault("obb_ratio_max", 1.03)
    return config


def load_colliders(config: dict):
    path = config_path(config["collision"]["file"])
    if not path.exists():
        return None
    return json.loads(path.read_text(encoding="utf-8"))


def save_colliders(config: dict, data: dict) -> None:
    path = config_path(config["collision"]["file"])
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def filter_faces(faces, objects, config: dict):
    excluded_materials = {str(value) for value in config.get("exclude_materials", [])}
    excluded_objects = set(config.get("exclude_objects", []))
    excluded_faces = set()
    for obj in objects:
        if obj["name"] in excluded_objects:
            for face in obj.get("face_indices", []):
                excluded_faces.add(tuple(face))

    result = []
    for indices, material in faces:
        if str(material) in excluded_materials:
            continue
        if tuple(indices) in excluded_faces:
            continue
        result.append((indices, material))
    return result


def _number(value) -> float:
    return round(float(value), 6)


def build_colliders(vertices, objects, config: dict) -> dict:
    collision = config["collision"]
    obb_min = float(collision["obb_ratio_min"])
    obb_max = float(collision["obb_ratio_max"])
    excluded_objects = set(config.get("exclude_objects", []))
    friction = collision.get("friction")
    side_friction = collision.get("side_friction")

    colliders = []
    obb_index = 0
    mesh_index = 0
    for obj_index, obj in enumerate(objects):
        if obj["name"] in excluded_objects:
            continue
        start_index = obj["vertex_start"]
        end_index = obj.get("vertex_end", len(vertices))
        points = vertices[start_index:end_index]
        if len(points) < 4 or not obj.get("face_indices"):
            continue
        obb = object_obb(points)
        volume = mesh_volume(vertices, obj.get("face_indices", []), start_index)
        obb_volume = 8.0 * obb[2][0] * obb[2][1] * obb[2][2] if obb else 0.0
        ratio = volume / max(1e-9, obb_volume)

        if obb is not None and obb_min <= ratio <= obb_max:
            center, axes, half = obb
            collider = {
                "name": f"MapObb{obb_index:03d}",
                "object": obj["name"],
                "type": "obb",
                "position": [_number(center[0]), _number(center[1]), _number(center[2])],
                "size": [_number(half[0] * 2.0), _number(half[1] * 2.0), _number(half[2] * 2.0)],
                "axis_x": [_number(axes[0][0]), _number(axes[0][1]), _number(axes[0][2])],
                "axis_y": [_number(axes[1][0]), _number(axes[1][1]), _number(axes[1][2])],
                "axis_z": [_number(axes[2][0]), _number(axes[2][1]), _number(axes[2][2])],
            }
            if friction is not None:
                collider["friction"] = friction
            if side_friction is not None:
                collider["side_friction"] = side_friction
            colliders.append(collider)
            obb_index += 1
            continue

        path = write_collision_mesh(vertices, obj, obj_index)
        relative = path.relative_to(ROOT / "games" / "fps").as_posix()
        colliders.append({
            "name": f"MapHull{mesh_index:03d}",
            "object": obj["name"],
            "type": "hull",
            "asset": relative,
            "friction": 0.0 if friction is None else friction,
            "side_friction": 0.0 if side_friction is None else side_friction,
        })
        mesh_index += 1

    bounds = object_bounds(vertices, objects)
    xs0 = min(b[1] for b in bounds)
    xs1 = max(b[2] for b in bounds)
    ys0 = min(b[3] for b in bounds)
    ys1 = max(b[4] for b in bounds)
    zs0 = min(b[5] for b in bounds)
    zs1 = max(b[6] for b in bounds)
    wall_height = (ys1 - ys0) + 6.0
    wall_y = (ys0 + ys1) * 0.5
    wall_x0 = xs0 - 0.6
    wall_x1 = xs1 + 0.6
    wall_z0 = zs0 - 0.6
    wall_z1 = zs1 + 0.6
    borders = [
        ("MapBorderN", (wall_x0 + wall_x1) * 0.5, wall_y, wall_z0, wall_x1 - wall_x0, wall_height, 0.5),
        ("MapBorderS", (wall_x0 + wall_x1) * 0.5, wall_y, wall_z1, wall_x1 - wall_x0, wall_height, 0.5),
        ("MapBorderW", wall_x0, wall_y, (wall_z0 + wall_z1) * 0.5, 0.5, wall_height, wall_z1 - wall_z0),
        ("MapBorderE", wall_x1, wall_y, (wall_z0 + wall_z1) * 0.5, 0.5, wall_height, wall_z1 - wall_z0),
    ]
    for name, x, y, z, sx, sy, sz in borders:
        colliders.append({
            "name": name,
            "type": "box",
            "position": [_number(x), _number(y), _number(z)],
            "scale": [_number(sx), _number(sy), _number(sz)],
            "size": [1.0, 1.0, 1.0],
            "friction": 0.0 if friction is None else friction,
            "side_friction": 0.0 if side_friction is None else side_friction,
        })

    return {
        "version": 1,
        "scale": config["scale"],
        "obb_ratio_min": obb_min,
        "obb_ratio_max": obb_max,
        "colliders": colliders,
    }


def collider_scene_lines(collider: dict):
    name = collider["name"]
    kind = collider["type"]
    lines = [f"entity {name} {{"]

    if kind == "obb":
        position = collider["position"]
        size = collider["size"]
        lines.append(
            f"    Transform {{ position: vec3({fmt(position[0])}, {fmt(position[1])}, {fmt(position[2])}) }}"
        )
        parts = [
            'shape: "obb"',
            f"size: vec3({fmt(size[0])}, {fmt(size[1])}, {fmt(size[2])})",
        ]
        for key in ("axis_x", "axis_y", "axis_z"):
            axis = collider[key]
            parts.append(f"{key}: vec3({fmt(axis[0])}, {fmt(axis[1])}, {fmt(axis[2])})")
        if "friction" in collider:
            parts.append(f"friction: {fmt(collider['friction'])}")
        if "side_friction" in collider:
            parts.append(f"side_friction: {fmt(collider['side_friction'])}")
        lines.append("    Collider { " + ", ".join(parts) + " }")
    elif kind == "hull":
        lines.append("    Transform { position: vec3(0, 0, 0), scale: vec3(1, 1, 1) }")
        parts = ['shape: "hull"', f'asset: "{collider["asset"]}"']
        if "friction" in collider:
            parts.append(f"friction: {fmt(collider['friction'])}")
        if "side_friction" in collider:
            parts.append(f"side_friction: {fmt(collider['side_friction'])}")
        lines.append("    Collider { " + ", ".join(parts) + " }")
    elif kind == "box":
        position = collider["position"]
        scale = collider["scale"]
        size = collider.get("size", [1.0, 1.0, 1.0])
        lines.append(
            f"    Transform {{ position: vec3({fmt(position[0])}, {fmt(position[1])}, {fmt(position[2])}), "
            f"scale: vec3({fmt(scale[0])}, {fmt(scale[1])}, {fmt(scale[2])}) }}"
        )
        parts = [
            'shape: "box"',
            f"size: vec3({fmt(size[0])}, {fmt(size[1])}, {fmt(size[2])})",
        ]
        if "friction" in collider:
            parts.append(f"friction: {fmt(collider['friction'])}")
        if "side_friction" in collider:
            parts.append(f"side_friction: {fmt(collider['side_friction'])}")
        lines.append("    Collider { " + ", ".join(parts) + " }")
    else:
        lines.append("    Collider { shape: \"box\", size: vec3(1, 1, 1) }")

    lines.append("}")
    return lines


def build_scene(vertices, materials, faces, objects, config: dict, colliders: dict):
    parts = write_parts(vertices, materials, faces)

    configured_spawn = config.get("spawn")
    if configured_spawn:
        spawn = tuple(configured_spawn)
    else:
        bounds = object_bounds(vertices, objects)
        base = max(bounds, key=lambda b: (b[2] - b[1]) * (b[6] - b[5]))
        spawn = (0.0, base[4] + 0.9, 0.0)

    lines = []
    lines.append("scene Arena {")
    lines.append("    camera: Camera {")
    lines.append(f"        position: vec3({fmt(spawn[0])}, {fmt(spawn[1] + 1.5)}, {fmt(spawn[2])})")
    lines.append(f"        look_at: vec3({fmt(spawn[0])}, {fmt(spawn[1] + 0.55)}, {fmt(spawn[2] - 10.0)})")
    lines.append("        fov: 72")
    lines.append("        near: 0.08")
    lines.append("        far: 340")
    lines.append("    }")
    lines.append("    light: DirectionalLight {")
    lines.append("        direction: vec3(-0.42, -1.0, -0.28)")
    lines.append("        color: rgb(1.0, 0.95, 0.84)")
    lines.append("        intensity: 1.20")
    lines.append("    }")

    part_lines = []
    for index, (material, path, color) in enumerate(parts):
        relative = path.relative_to(ROOT / "games" / "fps").as_posix()
        part_lines.append(f"entity MapPart{index:03d} {{")
        part_lines.append("    Transform { position: vec3(0, 0, 0), scale: vec3(1, 1, 1) }")
        part_lines.append(f'    Model {{ path: "{relative}", color: {rgb(color)} }}')
        part_lines.append("}")
    if part_lines:
        MAP_PARTS_FILE.write_text("\n".join(part_lines) + "\n", encoding="utf-8")
        lines.append('    include "map/map_parts.ae"')

    collider_lines = []
    for collider in colliders.get("colliders", []):
        collider_lines.extend(collider_scene_lines(collider))
    if collider_lines:
        MAP_COLLIDERS_AE.write_text("\n".join(collider_lines) + "\n", encoding="utf-8")
        lines.append('    include "map/map_colliders.ae"')

    lines.append("    entity Player {")
    lines.append(
        f"        Transform {{ position: vec3({fmt(spawn[0])}, {fmt(spawn[1])}, {fmt(spawn[2])}), "
        "scale: vec3(0.8, 1.8, 0.8) }"
    )
    lines.append('        Rigidbody { type: "dynamic", mass: 80.0, restitution: 0.0, friction: 0.9, damping: 0.0 }')
    lines.append('        Collider { shape: "box", size: vec3(1, 1, 1) }')
    lines.append("    }")
    lines.append("    entity Weapon {")
    lines.append("        Transform { position: vec3(0, 0, 0), scale: vec3(1.0, 1.0, 1.0) }")
    lines.append('        Model { path: "assets/models/pistol.obj", color: rgb(0.58, 0.60, 0.68), visible: true }')
    lines.append("    }")
    lines.append("}")

    return "\n".join(lines) + "\n", spawn


def main() -> None:
    config = load_map_config()
    map_file = config_path(config["map_file"])
    scale = float(config["scale"])

    vertices, materials, objects, faces = parse_obj(map_file)
    vertices = [(x * scale, y * scale, z * scale) for x, y, z in vertices]

    filtered_faces = filter_faces(faces, objects, config)
    colliders_path = config_path(config["collision"]["file"])
    if config["collision"]["auto_generate"] or not colliders_path.exists():
        colliders = build_colliders(vertices, objects, config)
        save_colliders(config, colliders)
        collider_state = "regenerated"
    else:
        colliders = load_colliders(config)
        if colliders is None:
            colliders = build_colliders(vertices, objects, config)
            save_colliders(config, colliders)
            collider_state = "regenerated"
        else:
            collider_state = "loaded"
            saved_scale = float(colliders.get("scale", scale))
            if abs(saved_scale - scale) > 1e-9:
                print(f"warning: collider scale {saved_scale} != map scale {scale}; set auto_generate true")

    excluded_objects = set(config.get("exclude_objects", []))
    if excluded_objects:
        colliders["colliders"] = [
            collider for collider in colliders.get("colliders", [])
            if collider.get("object") not in excluded_objects
        ]

    scene, spawn = build_scene(vertices, materials, filtered_faces, objects, config, colliders)
    spawn = tuple(config.get("spawn", spawn))
    bounds = object_bounds(vertices, objects)
    min_y = min(b[3] for b in bounds)
    fall_limit = config.get("fall_limit", min_y - 2.0)

    source = GAME_FILE.read_text(encoding="utf-8")
    start = source.index("scene Arena {")
    end = source.index("\nvar yaw = 0.0", start)
    source = source[:start] + scene + source[end + 1 :]
    source = re.sub(
        r"var playerSpawn = vec3\([^)]*\)",
        f"var playerSpawn = vec3({fmt(spawn[0])}, {fmt(spawn[1])}, {fmt(spawn[2])})",
        source,
        count=1,
    )
    source = re.sub(
        r"var fallLimit = [-0-9.]+",
        f"var fallLimit = {fmt(fall_limit)}",
        source,
        count=1,
    )
    GAME_FILE.write_text(source, encoding="utf-8")

    counts = {"obb": 0, "hull": 0, "box": 0}
    for collider in colliders.get("colliders", []):
        counts[collider["type"]] = counts.get(collider["type"], 0) + 1
    print(f"map: {len(objects)} objects, {len(faces)} faces")
    print(f"scale: {scale}")
    print(f"spawn: {spawn}")
    print(f"colliders: {counts['obb']} obb, {counts['hull']} hull, {counts['box']} box ({collider_state})")
    print(f"wrote {GAME_FILE.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
