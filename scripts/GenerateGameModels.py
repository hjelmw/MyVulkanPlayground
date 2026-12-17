"""
Generates the low poly models of the dogfighting game into assets/models/game/ (.obj + .mtl, no textures).
The engine's OBJ loader takes the color from the material (Kd) so every model is a handful of materials.
Faces are grouped by material because the loader builds one mesh per material in the order it finds them.

Usage: python scripts/GenerateGameModels.py
Axes: the nose of everything that flies points down -Z, +Y is up, +X is the right wing.
"""

import math
import os

OUTPUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "models", "game")


def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2])
def normalize(a):
    l = length(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-9 else (0.0, 1.0, 0.0)


class Mesh:
    """Triangles with a material each. Flat shaded unless a smooth normal is given per vertex."""

    def __init__(self):
        self.triangles = []  # (material, [(position, normal) * 3])

    def tri(self, material, a, b, c, na=None, nb=None, nc=None):
        flat = normalize(cross(sub(b, a), sub(c, a)))
        self.triangles.append((material, [(a, na or flat), (b, nb or flat), (c, nc or flat)]))

    def quad(self, material, a, b, c, d):
        # Counter clockwise when seen from the outside
        self.tri(material, a, b, c)
        self.tri(material, a, c, d)

    def box(self, material, center, half):
        cx, cy, cz = center
        hx, hy, hz = half
        p = lambda sx, sy, sz: (cx + sx * hx, cy + sy * hy, cz + sz * hz)
        self.quad(material, p(1, -1, -1), p(1, 1, -1), p(1, 1, 1), p(1, -1, 1))       # +X
        self.quad(material, p(-1, -1, 1), p(-1, 1, 1), p(-1, 1, -1), p(-1, -1, -1))   # -X
        self.quad(material, p(-1, 1, -1), p(-1, 1, 1), p(1, 1, 1), p(1, 1, -1))       # +Y
        self.quad(material, p(-1, -1, 1), p(-1, -1, -1), p(1, -1, -1), p(1, -1, 1))   # -Y
        self.quad(material, p(-1, -1, 1), p(1, -1, 1), p(1, 1, 1), p(-1, 1, 1))       # +Z
        self.quad(material, p(1, -1, -1), p(-1, -1, -1), p(-1, 1, -1), p(1, 1, -1))   # -Z

    def loft(self, material, rings, close_ends=True):
        """rings: list of (z, half_width, half_height), four sided cross sections from the nose (-Z) to the tail (+Z)"""
        corners = lambda r: [(-r[1], -r[2], r[0]), (r[1], -r[2], r[0]), (r[1], r[2], r[0]), (-r[1], r[2], r[0])]
        for i in range(len(rings) - 1):
            a, b = corners(rings[i]), corners(rings[i + 1])
            for k in range(4):
                n = (k + 1) % 4
                # Winding of the sides so the normals point away from the center for rings going toward +Z
                self.quad(material, a[k], a[n], b[n], b[k])
        if close_ends:
            a = corners(rings[0])
            self.quad(material, a[3], a[2], a[1], a[0])
            b = corners(rings[-1])
            self.quad(material, b[0], b[1], b[2], b[3])

    def ellipsoid(self, material_for_band, center, radii, slices=20, stacks=12):
        """Smooth shaded ellipsoid whose long axis is Z. material_for_band(stack_index) picks the material of every ring of faces"""
        cx, cy, cz = center
        rx, ry, rz = radii

        def point(stack, slice_):
            phi = math.pi * stack / stacks           # 0 at the nose (-Z), pi at the tail
            theta = 2.0 * math.pi * slice_ / slices
            x = math.sin(phi) * math.cos(theta)
            y = math.sin(phi) * math.sin(theta)
            z = -math.cos(phi)
            position = (cx + x * rx, cy + y * ry, cz + z * rz)
            normal = normalize((x / rx, y / ry, z / rz))
            return position, normal

        for stack in range(stacks):
            for slice_ in range(slices):
                p00, n00 = point(stack, slice_)
                p01, n01 = point(stack, slice_ + 1)
                p10, n10 = point(stack + 1, slice_)
                p11, n11 = point(stack + 1, slice_ + 1)
                material = material_for_band(stack)
                if stack > 0:
                    self.tri(material, p00, p01, p10, n00, n01, n10)
                if stack < stacks - 1:
                    self.tri(material, p01, p11, p10, n01, n11, n10)

    def pyramid(self, material, base_center, tip, half_base, axis_u, axis_v):
        """Four sided spike, used for the mine"""
        corners = []
        for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            corners.append(tuple(base_center[i] + axis_u[i] * su * half_base + axis_v[i] * sv * half_base for i in range(3)))
        # The sides are counter clockwise from the outside only if u x v points toward the tip, otherwise walk the base the other way
        outward = sub(tip, base_center)
        if sum(c * o for c, o in zip(cross(axis_u, axis_v), outward)) < 0:
            corners.reverse()
        for k in range(4):
            self.tri(material, corners[k], corners[(k + 1) % 4], tip)

    def octahedron(self, material, radii):
        rx, ry, rz = radii
        top, bottom = (0, ry, 0), (0, -ry, 0)
        ring = [(rx, 0, 0), (0, 0, rz), (-rx, 0, 0), (0, 0, -rz)]
        for k in range(4):
            self.tri(material, ring[k], top, ring[(k + 1) % 4])
            self.tri(material, ring[(k + 1) % 4], bottom, ring[k])

    def write(self, name, materials):
        """materials: dict name -> (r, g, b). Faces are written grouped by material in the order of the dict"""
        with open(os.path.join(OUTPUT_DIR, name + ".mtl"), "w") as mtl:
            for material, (r, g, b) in materials.items():
                mtl.write("newmtl %s\nNs 16.0\nKa 0.0 0.0 0.0\nKd %.3f %.3f %.3f\nKs 0.1 0.1 0.1\nd 1.0\nillum 2\n\n" % (material, r, g, b))

        with open(os.path.join(OUTPUT_DIR, name + ".obj"), "w") as obj:
            obj.write("# Generated by scripts/GenerateGameModels.py\nmtllib %s.mtl\no %s\n" % (name, name))
            position_index, normal_index = {}, {}
            positions, normals = [], []
            for _, vertices in self.triangles:
                for position, normal in vertices:
                    key = tuple(round(c, 4) for c in position)
                    if key not in position_index:
                        position_index[key] = len(positions) + 1
                        positions.append(key)
                    key = tuple(round(c, 4) for c in normal)
                    if key not in normal_index:
                        normal_index[key] = len(normals) + 1
                        normals.append(key)
            for p in positions: obj.write("v %.4f %.4f %.4f\n" % p)
            for n in normals: obj.write("vn %.4f %.4f %.4f\n" % n)
            for material in materials:
                obj.write("usemtl %s\n" % material)
                for tri_material, vertices in self.triangles:
                    if tri_material != material:
                        continue
                    refs = []
                    for position, normal in vertices:
                        pi = position_index[tuple(round(c, 4) for c in position)]
                        ni = normal_index[tuple(round(c, 4) for c in normal)]
                        refs.append("%d//%d" % (pi, ni))
                    obj.write("f %s %s %s\n" % tuple(refs))


def biplane(name, body, wing, trim):
    """Old school propeller biplane. Wingspan 90, length 66, nose at -Z. The propeller is a separate model so it can spin"""
    m = Mesh()
    # Fuselage, tapering to the tail
    m.loft("Body", [(-24, 6.0, 6.0), (-8, 7.5, 8.0), (14, 6.0, 6.5), (36, 1.5, 2.5)])
    # Engine cowling and cockpit
    m.loft("Trim", [(-33, 7.4, 7.4), (-24, 8.0, 8.0)])
    m.box("Trim", (0, 8.2, -2), (3.2, 1.8, 4.5))
    # Two wings and the struts between them
    m.box("Wing", (0, -5.5, -6), (45, 0.9, 7.5))
    m.box("Wing", (0, 9.5, -8), (45, 0.9, 7.5))
    for x in (-34, -17, 17, 34):
        m.box("Trim", (x, 2.0, -7), (0.5, 7.5, 0.5))
    # Tail
    m.box("Wing", (0, 1.5, 31), (15, 0.7, 5))
    m.box("Body", (0, 7.0, 32), (0.7, 6.5, 5))
    # Landing gear
    for x in (-8, 8):
        m.box("Trim", (x, -11, -10), (0.6, 5, 0.6))
        m.box("Trim", (x, -16, -10), (2.4, 2.4, 1.2))
    m.write(name, {"Body": body, "Wing": wing, "Trim": trim})


def propeller(name):
    m = Mesh()
    m.box("Blade", (0, 0, 0), (1.6, 17, 0.5))
    m.box("Hub", (0, 0, 0.5), (2.6, 2.6, 2.6))
    m.write(name, {"Blade": (0.25, 0.17, 0.1), "Hub": (0.15, 0.15, 0.15)})


def zeppelin(name):
    """Length 1400 (nose at -Z), thickness 340. The stern (+Z) is the part that faces the player"""
    m = Mesh()
    stripe = lambda stack: "Stripe" if stack in (3, 8) else "Hull"
    m.ellipsoid(stripe, (0, 0, 0), (170, 170, 700), slices=24, stacks=14)
    # Cruciform tail fins
    m.box("Fin", (0, 0, 560), (6, 250, 90))
    m.box("Fin", (0, 0, 560), (250, 6, 90))
    # Gondola and engine pods
    m.box("Gondola", (0, -190, -60), (28, 22, 110))
    for x in (-130, 130):
        m.box("Gondola", (x, -90, 330), (22, 22, 42))
    m.write(name, {"Hull": (0.62, 0.64, 0.68), "Stripe": (0.7, 0.12, 0.1), "Fin": (0.45, 0.47, 0.5), "Gondola": (0.22, 0.2, 0.18)})


def bullet(name, color):
    m = Mesh()
    m.octahedron("Core", (4.0, 4.0, 38.0))
    m.write(name, {"Core": color})


def mine(name):
    m = Mesh()
    m.octahedron("Body", (30, 30, 30))
    m.box("Body", (0, 0, 0), (22, 22, 22))
    for axis in range(3):
        for sign in (-1, 1):
            direction = [0, 0, 0]
            direction[axis] = sign
            u, v = [(0, 1, 0), (0, 0, 1)] if axis == 0 else ([(1, 0, 0), (0, 0, 1)] if axis == 1 else [(1, 0, 0), (0, 1, 0)])
            m.pyramid("Spike", tuple(d * 24 for d in direction), tuple(d * 52 for d in direction), 7, u, v)
    m.write(name, {"Body": (0.07, 0.07, 0.08), "Spike": (0.85, 0.1, 0.08)})


def crate(name):
    """Double damage pickup, a gold octahedron"""
    m = Mesh()
    m.octahedron("Gold", (32, 46, 32))
    m.box("Ring", (0, 0, 0), (40, 4, 40))
    m.write(name, {"Gold": (1.0, 0.78, 0.15), "Ring": (0.95, 0.95, 0.9)})


def blast(name):
    m = Mesh()
    m.ellipsoid(lambda stack: "Fire", (0, 0, 0), (1, 1, 1), slices=14, stacks=10)
    m.write(name, {"Fire": (1.0, 0.45, 0.08)})


def main():
    os.makedirs(OUTPUT_DIR, exist_ok=True)
    biplane("PlayerPlane", body=(0.12, 0.3, 0.7), wing=(0.9, 0.82, 0.55), trim=(0.12, 0.12, 0.14))
    biplane("EnemyPlane",  body=(0.72, 0.1, 0.08), wing=(0.55, 0.12, 0.1), trim=(0.1, 0.1, 0.1))
    propeller("Propeller")
    zeppelin("Zeppelin")
    bullet("PlayerBullet", (1.0, 0.92, 0.25))
    bullet("EnemyBullet", (1.0, 0.22, 0.08))
    mine("Mine")
    crate("PowerCrate")
    blast("Blast")
    print("Wrote models to", os.path.normpath(OUTPUT_DIR))


if __name__ == "__main__":
    main()
