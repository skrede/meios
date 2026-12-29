"""The text of an SDF model whose structure is known, with numbers and spellings that are drawn."""

MODEL = "__model__"
QUARTER = 1.5707963267948966


def spelled(*values):
    return " ".join(map(repr, values))


def element(tag, /, *content, **attributes):
    written = "".join(' {}="{}"'.format(*one) for one in attributes.items() if one[1] is not None)
    return "<{0}{1}>{2}</{0}>".format(tag, written, "".join(content))


class writer:
    def __init__(self, draw, held, steep):
        self.draw, self.held, self.steep = draw, held, steep

    def turn(self):
        kind = self.draw.one(("radians", "degrees", "quaternion"))
        if kind == "quaternion":
            return self.draw.direction(4), {"rotation_format": "quat_xyzw"}
        quarter = 90.0 if kind == "degrees" else QUARTER
        roll, pitch, yaw = (quarter * self.draw.real(-2.0, 2.0) for _ in range(3))
        if self.steep:
            pitch = self.draw.one((-quarter, quarter)) * self.draw.real(1.0 - 5e-8, 1.0 + 5e-8)
        named = {"rotation_format": "euler_rpy"} if self.draw.often(0.3) else {}
        return (roll, pitch, yaw), {**named, **({"degrees": "true"} if kind == "degrees" else {})}

    def pose(self, default, frames):
        if default not in frames or self.draw.often(0.6):
            return self.placed(self.draw.one(frames))
        return "" if self.draw.often(0.3) else self.placed()

    def placed(self, frame=None):
        turn, attributes = self.turn()
        shift = [self.draw.real(-2.0, 2.0) for _ in range(3)]
        return element("pose", spelled(*shift, *turn), relative_to=frame, **attributes)

    def maybe(self, name, *values):
        value = self.draw.one((None, *values))
        return "" if value is None else element(name, value if isinstance(value, str) else spelled(value))

    def inertial(self):
        a, b, c = (self.draw.real(0.1, 1.0) for _ in range(3))
        moments = (("ixx", b + c), ("iyy", a + c), ("izz", a + b), ("ixy", 0.0), ("ixz", 0.0), ("iyz", 0.0))
        tensor = element("inertia", *(element(name, spelled(value)) for name, value in moments))
        return element("inertial", self.placed(), element("mass", spelled(self.draw.real(0.1, 9.0))), tensor)

    def shape(self):
        size = [self.draw.real(0.1, 1.0) for _ in range(3)]
        shapes = (element("box", element("size", spelled(*size))), element("sphere", element("radius", spelled(size[0]))),
                  element("cylinder", element("radius", spelled(size[0])), element("length", spelled(size[1]))))
        return element("geometry", self.draw.one(shapes))

    def link(self, name):
        frames = [MODEL, *self.held.order]
        shapes = [element(kind, self.pose(name, frames), self.shape(), name="{}_{}".format(kind, at))
                  for kind in ("visual", "collision") for at in range(self.draw.count(0, 2))]
        inertial = self.inertial() if self.draw.often(0.7) else ""
        return element("link", self.pose(MODEL, self.held.below(name)), inertial, *shapes, name=name)

    def frame(self, name):
        end = self.held.ends[name]
        return element("frame", self.pose(end or MODEL, self.held.below(name)), name=name, attached_to=end)

    def mimic(self, name):
        leaders = [one for one, kind in self.held.types.items() if kind not in ("fixed", "ball") and one != name]
        if not leaders or self.draw.often(0.7):
            return ""
        terms = (element(one, spelled(self.draw.real(-2.0, 2.0))) for one in ("multiplier", "offset", "reference"))
        return element("mimic", *terms, joint=self.draw.one(leaders))

    def axis(self, name):
        real = self.draw.real
        limit = element("limit", self.maybe("lower", real(-3.0, 0.0), "-inf"), self.maybe("upper", real(0.0, 3.0), "inf"),
                        self.maybe("effort", real(0.0, 90.0), "inf", "-1"),
                        self.maybe("velocity", real(0.0, 9.0), "inf", "-1"))
        terms = ("damping", "friction", "spring_reference", "spring_stiffness")
        dynamics = element("dynamics", *(element(one, spelled(real(0.0, 5.0))) for one in terms))
        frame = self.draw.one([MODEL, *self.held.order]) if self.draw.often(0.5) else None
        return element("axis", element("xyz", spelled(*self.draw.direction(3)), expressed_in=frame),
                       *(one for one in (limit, dynamics) if self.draw.often(0.7)), self.mimic(name))

    def joint(self, name):
        (parent, child), kind = self.held.ends[name], self.held.types[name]
        return element("joint", element("parent", parent), element("child", child),
                       "" if kind in ("fixed", "ball") else self.axis(name),
                       self.pose(child, self.held.below(name)), name=name, type=kind)

    def model(self, name):
        parts = [getattr(self, one.split("_")[0])(one) for one in self.held.order]
        placed = [self.placed()] if self.draw.often(0.7) else []
        return element("model", "\n", *(one + "\n" for one in placed + parts), name=name,
                       canonical_link=self.held.canonical)
