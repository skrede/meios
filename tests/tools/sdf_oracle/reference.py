"""What libsdformat resolves for a document, as the quantities that records.py makes of the records of meios.

Runs in the environment of environment.py alone.
"""
import sys
import importlib.util
from pathlib import Path

import loops
import placement
from environment import fail, installed, recorded
from records import placed

LOOPS = {"fixed": "fixed", "revolute": "hinge", "continuous": "hinge", "prismatic": "slider", "ball": "ball"}


def imported():
    if "sdformat" not in sys.modules:
        prefix = Path(sys.prefix)
        held = recorded(prefix / "conda-meta")
        spec = importlib.util.find_spec("sdformat")
        installed(Path(spec.origin), prefix, held["sdformat-python"]["files"])
    import sdformat
    return sdformat


def loaded(path):
    """The model and None, or None and what the library says against the document."""
    sdformat = imported()
    root = sdformat.Root()
    try:
        root.load(str(path))
    except sdformat.SDFErrorsException as error:
        return None, "{}: {}".format(error.errors[0].code().name, error.errors[0].message())
    if root.model() is None:
        return None, "no model"
    # The model is a view into its root, which has to outlive it.
    return (root, root.model()), None


def place_of(pose):
    turn = pose.rot()
    return placement.from_quaternion(turn.w(), turn.x(), turn.y(), turn.z()), tuple(pose.pos())


def each(owner, kind):
    return [getattr(owner, kind + "_by_index")(at) for at in range(getattr(owner, kind + "_count")())]


class trees:
    def __init__(self, model, closed):
        joints = [(one.name(), one.resolve_parent_link(), one.resolve_child_link()) for one in each(model, "joint")]
        unknown = closed.difference(name for name, *_ in joints)
        if unknown:
            fail("libsdformat has no joint of the names {}, which close loops in the dump", sorted(unknown))
        self.model = model
        self.cut = loops.cut(joints, closed)
        self.held = {child: parent for name, parent, child in joints if self.cut == loops.SOUND and name not in closed}

    def root(self, link):
        return loops.root(self.held, link)

    def in_world(self, item):
        return placement.composed(place_of(self.model.raw_pose()), place_of(item.semantic_pose().resolve("__model__")))

    # The library has no link for the world, so a tree that hangs from it goes through the pose of the model.
    def place(self, item, link):
        root = self.root(link)
        if root != "world":
            return place_of(item.semantic_pose().resolve(root))
        return self.in_world(item)

    def model_frame(self, link):
        root = self.root(link)
        if root == "world":
            return place_of(self.model.raw_pose())
        return placement.inverse(place_of(self.model.link_by_name(root).semantic_pose().resolve("__model__")))


def axis_quantities(name, axis):
    mimic = axis.mimic()
    found = {name + " axis": tuple(axis.resolve_xyz()), name + " lower": axis.lower(), name + " upper": axis.upper(),
             name + " effort": axis.effort(), name + " velocity": axis.max_velocity(),
             name + " damping": axis.damping(), name + " friction": axis.friction(),
             name + " spring_stiffness": axis.spring_stiffness(), name + " spring_reference": axis.spring_reference()}
    if mimic is not None:
        found.update({name + " mimic": mimic.joint(), name + " multiplier": mimic.multiplier(),
                      name + " offset": mimic.offset() - mimic.multiplier() * mimic.reference()})
    return found


def joint_quantities(joint, tree):
    name, kind, child = "joint " + joint.name(), joint.type().name.lower(), joint.resolve_child_link()
    found = {name + " type": kind, name + " parent": joint.resolve_parent_link(), name + " child": child}
    found.update(placed(name, tree.place(joint, child)))
    if joint.axis(0) is not None:
        if kind in ("fixed", "ball"):
            found[name + " unused axis"] = "written"
        else:
            found.update(axis_quantities(name, joint.axis(0)))
    if joint.axis(1) is not None:
        found[name + " second axis"] = "written"
    return found


def loop_quantities(joint, tree):
    name, kind, child = "loop " + joint.name(), LOOPS[joint.type().name.lower()], joint.resolve_child_link()
    axis = tuple(joint.axis(0).resolve_xyz()) if kind in ("hinge", "slider") else (0.0, 0.0, 0.0)
    place = tree.place(joint, child)
    return {name + " kind": kind, name + " parent": joint.resolve_parent_link(), name + " child": child, name + " axis": axis,
            **placed(name + " by parent", place), **placed(name + " by child", place)}


# The shapes meios has a record for.
def recorded_shape(item):
    shape = item.geometry()
    kind = shape.type().name
    return kind in ("BOX", "SPHERE", "CYLINDER") or kind == "MESH" and not shape.mesh_shape().submesh()


# The library does not tell an inertial that is not written from one written with its defaults.
def is_default(inertial):
    mass = inertial.mass_matrix()
    return (mass.mass() == 1.0 and tuple(mass.diagonal_moments()) == (1.0, 1.0, 1.0)
            and tuple(mass.off_diagonal_moments()) == (0.0, 0.0, 0.0) and place_of(inertial.pose()) == placement.IDENTITY)


def link_quantities(link, tree):
    name, inertial = link.name(), link.inertial()
    place = placement.composed(tree.place(link, name), place_of(inertial.pose()))
    found = {"inertial {} written".format(name): frozenset(["yes", "no"] if is_default(inertial) else ["yes"])}
    found.update(placed("inertial " + name, place))
    for kind in ("visual", "collision"):
        for at, item in enumerate(filter(recorded_shape, each(link, kind))):
            found.update(placed("{} {} {}".format(kind, name, at), tree.place(item, name)))
    return found


def frame_quantities(name, kind, body, place):
    return {"frame {} kind".format(name): kind, "frame {} body".format(name): body, **placed("frame " + name, place)}


# The library has no opinion on which joint closes a loop, so the names of those joints are given. It judges the cut they make.
def quantities(held, closed):
    model = held[1]
    tree = trees(model, closed)
    canonical = model.canonical_link_and_relative_name()[1]
    found = {"cut": tree.cut, **frame_quantities("__model__", "model", canonical, tree.model_frame(canonical))}
    for link in each(model, "link"):
        found.update(link_quantities(link, tree))
        found.update(frame_quantities(link.name(), "link", link.name(), tree.place(link, link.name())))
        if tree.root(link.name()) == link.name():
            found.update(placed("floating root " + link.name(), tree.in_world(link)))
    for joint in each(model, "joint"):
        body = joint.resolve_child_link()
        found.update(joint_quantities(joint, tree))
        if joint.name() in closed:
            found.update(loop_quantities(joint, tree))
        found.update(frame_quantities(joint.name(), "joint", body, tree.place(joint, body)))
    for frame in each(model, "frame"):
        body = frame.resolve_attached_to_body()
        found.update(frame_quantities(frame.name(), "explicit_frame", body, tree.place(frame, body)))
    return found if tree.cut == loops.SOUND else loops.without_places(found)
