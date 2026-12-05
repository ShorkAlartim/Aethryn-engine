#!/usr/bin/env python3
"""Generate low-poly OBJ assets for the FPS example."""

from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "games" / "fps" / "assets" / "models"
OUT.mkdir(parents=True, exist_ok=True)


class Obj:
    def __init__(self):
        self.verts = []
        self.faces = []

    def box(self, center, size):
        cx, cy, cz = center
        sx, sy, sz = (s / 2 for s in size)
        base = len(self.verts) + 1
        points = [
            (cx - sx, cy - sy, cz - sz),
            (cx + sx, cy - sy, cz - sz),
            (cx + sx, cy + sy, cz - sz),
            (cx - sx, cy + sy, cz - sz),
            (cx - sx, cy - sy, cz + sz),
            (cx + sx, cy - sy, cz + sz),
            (cx + sx, cy + sy, cz + sz),
            (cx - sx, cy + sy, cz + sz),
        ]
        self.verts.extend(points)
        for face in [
            (4, 5, 6, 7),  # +Z
            (1, 0, 3, 2),  # -Z
            (5, 1, 2, 6),  # +X
            (0, 4, 7, 3),  # -X
            (7, 6, 2, 3),  # +Y
            (0, 1, 5, 4),  # -Y
        ]:
            self.faces.append(tuple(base + i for i in face))

    def write(self, name):
        path = OUT / name
        with path.open("w", encoding="utf-8") as f:
            f.write(f"# AETHRYN low-poly model: {name}\n")
            for x, y, z in self.verts:
                f.write(f"v {x:.5f} {y:.5f} {z:.5f}\n")
            for face in self.faces:
                f.write("f " + " ".join(str(i) for i in face) + "\n")
        print(path)


def pistol():
    o = Obj()
    o.box((0, 0.05, 0.22), (0.16, 0.10, 0.42))
    o.box((0, 0.06, 0.52), (0.08, 0.08, 0.20))
    o.box((0, -0.14, 0.10), (0.12, 0.28, 0.15))
    o.box((0, -0.01, 0.18), (0.14, 0.04, 0.12))
    o.write("pistol.obj")


def rifle():
    o = Obj()
    o.box((0, 0.05, 0.20), (0.18, 0.14, 0.50))
    o.box((0, 0.08, 0.67), (0.07, 0.07, 0.46))
    o.box((0, -0.02, -0.18), (0.14, 0.12, 0.34))
    o.box((0, -0.18, 0.20), (0.12, 0.28, 0.12))
    o.box((0, -0.14, 0.08), (0.10, 0.22, 0.12))
    o.box((0, 0.16, 0.32), (0.04, 0.06, 0.12))
    o.write("rifle.obj")


def shotgun():
    o = Obj()
    o.box((0, 0.05, 0.18), (0.18, 0.14, 0.42))
    o.box((0, 0.09, 0.76), (0.08, 0.08, 0.64))
    o.box((0, 0.00, 0.54), (0.14, 0.10, 0.26))
    o.box((0, -0.02, -0.20), (0.14, 0.12, 0.34))
    o.box((0, -0.14, 0.10), (0.10, 0.22, 0.12))
    o.write("shotgun.obj")


def awp():
    o = Obj()
    o.box((0, 0.05, 0.20), (0.18, 0.14, 0.55))
    o.box((0, 0.09, 0.88), (0.07, 0.07, 0.75))
    o.box((0, -0.02, -0.25), (0.16, 0.12, 0.40))
    o.box((0, -0.16, 0.22), (0.10, 0.22, 0.12))
    o.box((0, -0.14, 0.08), (0.10, 0.22, 0.12))
    o.box((0, 0.22, 0.25), (0.10, 0.10, 0.45))
    o.box((0, 0.22, 0.48), (0.12, 0.12, 0.04))
    o.box((0, 0.22, 0.02), (0.12, 0.12, 0.04))
    o.box((-0.07, -0.10, 0.78), (0.04, 0.30, 0.04))
    o.box((0.07, -0.10, 0.78), (0.04, 0.30, 0.04))
    o.write("awp.obj")


def player():
    o = Obj()
    # Feet at y=0, head at y~1.8. The model faces -Z.
    o.box((-0.16, 0.38, 0.0), (0.24, 0.76, 0.28))
    o.box((0.16, 0.38, 0.0), (0.24, 0.76, 0.28))
    o.box((0.0, 1.12, 0.0), (0.56, 0.62, 0.30))
    o.box((0.0, 1.62, 0.0), (0.34, 0.32, 0.32))
    o.box((-0.36, 1.12, 0.0), (0.16, 0.58, 0.22))
    o.box((0.36, 1.12, 0.0), (0.16, 0.58, 0.22))
    o.box((0.0, 1.14, 0.20), (0.36, 0.42, 0.16))
    o.write("player.obj")


def health():
    o = Obj()
    o.box((0, 0, 0), (0.80, 0.28, 0.22))
    o.box((0, 0, 0), (0.28, 0.80, 0.22))
    o.box((0, 0, 0), (0.32, 0.32, 0.30))
    o.write("health.obj")


def ammo():
    o = Obj()
    o.box((0, -0.06, 0), (0.70, 0.34, 0.50))
    o.box((0, 0.16, 0), (0.75, 0.08, 0.55))
    o.box((-0.20, 0.27, 0), (0.10, 0.16, 0.10))
    o.box((0.00, 0.27, 0), (0.10, 0.16, 0.10))
    o.box((0.20, 0.27, 0), (0.10, 0.16, 0.10))
    o.write("ammo.obj")


def ramp():
    o = Obj()
    # Low edge at z=+0.5, high edge at z=-0.5. Y is centered (-0.5..0.5).
    o.verts = [
        (-0.5, -0.5, 0.5),
        (0.5, -0.5, 0.5),
        (-0.5, -0.5, -0.5),
        (0.5, -0.5, -0.5),
        (-0.5, 0.5, -0.5),
        (0.5, 0.5, -0.5),
    ]
    o.faces = [
        (1, 2, 4, 3),      # bottom
        (1, 5, 6, 2),      # sloped top
        (1, 3, 5),         # left side
        (2, 6, 4),         # right side
        (3, 4, 6, 5),      # back vertical face
    ]
    o.write("ramp.obj")


def bulge_cube():
    o = Obj()
    o.box((0, -0.35, 0), (0.80, 0.30, 0.80))
    o.box((0, 0.00, 0), (1.20, 0.40, 1.20))
    o.box((0, 0.35, 0), (0.80, 0.30, 0.80))
    o.write("bulge_cube.obj")


if __name__ == "__main__":
    pistol()
    rifle()
    shotgun()
    awp()
    player()
    health()
    ammo()
    ramp()
    bulge_cube()
