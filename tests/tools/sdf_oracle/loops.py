"""Where the loops of a model are cut: which joints close one, and whether the others make trees of the links."""
from environment import fail

SOUND = "sound"


def closing(records):
    """The names of the joints that the dump marks, for each of which it has to have one loop."""
    marked = sorted(values[0] for kind, values in records if kind == "joint" and values[-1])
    named = sorted(values[0] for kind, values in records if kind == "loop")
    if marked != named:
        fail("the dump marks the joints {} as closing a loop, and has loops for {}", marked, named)
    return frozenset(marked)


def root(held, link):
    """The link that the tree of this one hangs from, or None where the joints lead round in a ring."""
    for _ in range(len(held) + 1):
        if link not in held:
            return link
        link = held[link]
    return None


def cut(joints, closed):
    """SOUND, or what is wrong if the joints named in `closed` hold no link. Each joint is its name, its parent and its child."""
    held = {}
    for name, parent, child in joints:
        if name not in closed:
            if child in held:
                return "the link {!r} has two parents".format(child)
            held[child] = parent
    for link in held:
        if root(held, link) is None:
            return "a ring is left at the link {!r}".format(link)
    for name, parent, child in joints:
        if name in closed and root(held, parent) != root(held, child):
            return "the ends of the joint {!r} are in two trees".format(name)
    return SOUND


def without_places(found):
    return {name: value for name, value in found.items() if not name.endswith((" position", " rotation"))}
