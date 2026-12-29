"""Places in space, and how far two quantities of a comparison lie apart. A place is a rotation matrix and a position."""
import math

TOLERANCE = 1e-9
UNTURNED = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
IDENTITY = (UNTURNED, (0.0, 0.0, 0.0))


def transposed(turn):
    return tuple(zip(*turn))


def dot(one, other):
    return sum(a * b for a, b in zip(one, other))


def turned(turn, vector):
    return tuple(dot(row, vector) for row in turn)


def product(outer, inner):
    return transposed(tuple(turned(outer, column) for column in transposed(inner)))


def composed(outer, inner):
    shift = turned(outer[0], inner[1])
    return product(outer[0], inner[0]), tuple(one + other for one, other in zip(outer[1], shift))


def inverse(place):
    back = transposed(place[0])
    return back, tuple(-one for one in turned(back, place[1]))


# Rz(yaw) * Ry(pitch) * Rx(roll), as URDF and SDF both have it.
def from_angles(roll, pitch, yaw):
    (sr, cr), (sp, cp), (sy, cy) = ((math.sin(angle), math.cos(angle)) for angle in (roll, pitch, yaw))
    return ((cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr),
            (sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr),
            (-sp, cp * sr, cp * cr))


# Of any length but zero.
def from_quaternion(w, x, y, z):
    s = 2.0 / dot((w, x, y, z), (w, x, y, z))
    return ((1.0 - s * (y * y + z * z), s * (x * y - w * z), s * (x * z + w * y)),
            (s * (x * y + w * z), 1.0 - s * (x * x + z * z), s * (y * z - w * x)),
            (s * (x * z - w * y), s * (y * z + w * x), 1.0 - s * (x * x + y * y)))


# From the antisymmetric part as well as the trace: the arc cosine alone loses half the digits near zero.
def angle_between(one, other):
    d = product(transposed(one), other)
    sine = 0.5 * math.hypot(d[2][1] - d[1][2], d[0][2] - d[2][0], d[1][0] - d[0][1])
    return math.atan2(sine, 0.5 * (d[0][0] + d[1][1] + d[2][2] - 1.0))


def measured(ours, theirs):
    if isinstance(theirs, float):
        return (0.0 if ours == theirs else abs(ours - theirs)), max(1.0, abs(theirs))
    if isinstance(theirs[0], tuple):
        return angle_between(ours, theirs), 1.0
    return math.dist(ours, theirs), max(1.0, math.hypot(*theirs))


def gap(ours, theirs):
    """None where the two agree, else what lies between them."""
    if type(ours) is not type(theirs):
        return "of another kind"
    if isinstance(theirs, str):
        return None if ours == theirs else "another text"
    if isinstance(theirs, frozenset):
        return None if ours & theirs else "neither"
    apart, scale = measured(ours, theirs)
    # Written this way round, so that nan and an infinite distance do not agree.
    if math.isfinite(apart) and apart <= TOLERANCE * scale:
        return None
    return "{:.3g}".format(apart)
