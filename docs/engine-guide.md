# Engine guide: `model_sink` → your own types

The engine tier gives up the intermediate `model`. Instead of receiving a container and copying out
of it, you declare a type that satisfies the `model_sink` concept and meios drives it directly: one
`on_robot` call, then an `on_material` per material, an `on_link` per link, an `on_joint` per joint,
and a final `finish()`. The resolved description lands in your own representation — a scene graph, a
solver's body list, a renderer's node table — with no `model` left over for you to free.

URDF has two entry points and the same sink serves both. `basic_parser<urdf_reader>::parse` drives a sink
straight from a buffer you already hold. `load_urdf_into` takes a path and runs the whole pipeline behind it —
file, xacro expansion, `package://` and `$(find)` resolution, diagnostics — then hands your sink the
result. `load_urdf_into` is the one you want, also for a document that is not on disk, which it [takes through
a source layer](#loading-a-document-that-is-not-on-disk). `parse` reads a buffer as plain URDF, with no
expansion.

SDF has the same two, in `meios/sdf.h` with the target `meios::sdf`. `load_sdf_into` takes a path and
`basic_parser<sdf_reader>::parse` text you hold, and both drive the sink you have for URDF. The
[SDF profile](sdf-profile.md#calling-the-reader) says how to call them and what is read. Each load function
refuses a document of the other format, with a message that names the function for it.

## Satisfying the concept

`model_sink` is a compile-time concept, not a base class to inherit. Any type with the five member
functions below satisfies it; the `static_assert` makes a wrong signature a build error rather than a
silent no-match. The records handed to each method — `robot_info`, `material`, `link`, `joint` — are
the resolved values, so your sink stores exactly the fields it cares about.

Alongside the model sink, a `log_sink_f` adapts a callable into the diagnostic channel. The channel
carries three call shapes — unlocated, located, and the typed four-argument form that also delivers
the `diagnostic_code` — so the callable is a small struct with one `operator()` per shape rather than
a single-shape lambda. The four-argument overload records the typed code straight into your own record
type, no string parsing.

<!-- meios:snippet name=custom-sink tu -->
```cpp
#include <meios/urdf.h>

#include <meios/sink/model_sink.h>

#include <meios/diagnostic/log_sink.h>

#include <string>
#include <vector>
#include <iostream>

struct scene_builder
{
    void on_robot(const meios::robot_info &robot) { name = robot.name; }
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &node) { bodies.push_back(node.name); }
    void on_joint(const meios::joint<double> &edge) { articulations.push_back(edge.name); }
    void finish() { built = true; }

    std::string name;
    std::vector<std::string> bodies;
    std::vector<std::string> articulations;
    bool built = false;
};

static_assert(meios::model_sink<scene_builder>);

struct diagnostic_record
{
    meios::level severity;
    meios::diagnostic_code code;
    std::string message;
};

struct diagnostic_collector
{
    std::vector<diagnostic_record> &journal;

    void operator()(meios::level lvl, const std::string &message)
    {
        journal.push_back(diagnostic_record{lvl, meios::diagnostic_code::unspecified, message});
    }

    void operator()(meios::level lvl, const meios::source_location &, const std::string &message)
    {
        journal.push_back(diagnostic_record{lvl, meios::diagnostic_code::unspecified, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &,
                    const std::string &message)
    {
        journal.push_back(diagnostic_record{lvl, code, message});
    }
};

int main()
{
    scene_builder scene;
    std::vector<diagnostic_record> journal;
    meios::log_sink_f capture{diagnostic_collector{journal}};

    meios::urdf_load_options opts;
    const meios::load_summary summary = meios::load_urdf_into("robot.urdf", opts, scene, capture);

    if (!scene.built)
    {
        std::cerr << "the load failed and the scene was left untouched\n";
        for (const meios::captured_diagnostic &record : summary.diagnostics)
            std::cerr << record.loc.file.string() << ':' << record.loc.line << ": "
                      << meios::to_string(record.code) << ": " << record.message << '\n';
        return 1;
    }

    std::cout << "sink '" << scene.name << "' collected " << scene.bodies.size() << " bodies and "
              << summary.diagnostics.size() << " diagnostics\n";
    if (!has(summary.claims, meios::completeness::deployment_complete))
        std::cout << "an asset or a material is missing, or a source layer failed on one\n";
}
```

The `log_sink` argument is optional: `load_urdf_into(path, opts, scene)` runs the same pipeline and only
withholds the live diagnostic stream, because the summary carries every diagnostic anyway.

Assets served by layers you build yourself, such as a directory of your own or a ROS package source,
reach `load_urdf_into` through a `source_stack` you hold and pass by reference, together with a
`capturing_log_sink`. Build every layer on that same capture, as with `load_urdf()`: a layer reports
through the sink it was constructed with, so its error refuses the load only when it lands there,
and a refused load leaves your sink untouched. The stack stays yours after the call; a temporary
`source_stack` is refused at compile time.

<!-- meios:snippet name=stack-sink tu needs=ros-package -->
```cpp
#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/ros/ros_package_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <vector>
#include <iostream>

struct body_list
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &node) { bodies.push_back(node.name); }
    void on_joint(const meios::joint<double> &) {}
    void finish() {}

    std::vector<std::string> bodies;
};

int main()
{
    meios::log_sink silent;
    meios::capturing_log_sink capture{silent};
    meios::source_stack sources{meios::directory_source{"assets", capture},
                                meios::ros_package_source::from_environment(capture)};

    body_list scene;
    const meios::load_summary summary =
        meios::load_urdf_into("robot.urdf.xacro", meios::urdf_load_options{}, sources, scene, capture);
    std::cout << scene.bodies.size() << " bodies, " << summary.diagnostics.size() << " diagnostics\n";
}
```

### Loading a document that is not on disk

`load_urdf` and `load_urdf_into` also take a `meios::served_reference`, a document named by its package and its path
in that package, in place of a path. The stack finds it, so a description your program generates or
receives loads from a `memory_source` without being written out first:

<!-- meios:snippet name=served-load tu -->
```cpp
#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <utility>
#include <iostream>

int main()
{
    const std::string description = "<robot name=\"arm\"><link name=\"base\"><visual><geometry>"
                                    "<mesh filename=\"../meshes/base.stl\"/>"
                                    "</geometry></visual></link></robot>";
    const std::string mesh_bytes = "solid base\nendsolid base\n";

    meios::log_sink silent;
    meios::capturing_log_sink capture{silent};
    meios::memory_source held{capture};
    held.add("arm_description", "urdf/arm.urdf", description);
    held.add("arm_description", "meshes/base.stl", mesh_bytes);
    meios::source_stack sources{std::move(held)};

    const meios::served_reference document{"arm_description", "urdf/arm.urdf"};
    const auto loaded = meios::load_urdf(document, meios::urdf_load_options{}, sources, capture);
    if (!loaded)
    {
        std::cerr << meios::to_string(loaded.error().loc) << ": " << loaded.error().message << '\n';
        return 1;
    }
    std::cout << loaded->robot.links.size() << " links\n";
}
```

The relative path `../meshes/base.stl` is asked of the layer that served the document, and of no other
layer. **Keep the stack for as long as you use the model.** A layer holding bytes writes each file it
serves to a temporary directory, which the model's resolved paths name and which goes away with the
layer. `load_urdf_into` takes the same reference and stack, followed by your sink, and `load_sdf` and
`load_sdf_into` take an SDF document in the same way. The rules, and one exception
for a relative `xacro.load_yaml`, are in
[asset resolution](asset-resolution.md#documents-a-source-layer-serves).

A description inside a zip archive loads the same way, with a `meios::zip_source` in the stack in place of
the `memory_source`. It has a [guide of its own](zip-source.md).

## Optional callbacks for the rest of the model

A model can hold more than robot, materials, links and joints. Four more streams reach a sink that
declares a callback for them:

| Callback | Record | Concept |
|---|---|---|
| `on_frame` | `meios::frame<double>` | `meios::takes_frames` |
| `on_extension` | `meios::extension` | `meios::takes_extensions` |
| `on_floating_root` | `meios::floating_root<double>` | `meios::takes_floating_roots` |
| `on_loop` | `meios::loop_constraint<double>` | `meios::takes_loops` |

A URDF load fills only the extensions. The SDF reader fills all four: those, the
[frames](#the-joints-and-frames-of-an-sdf-document), the [floating roots](#where-a-free-body-starts) and the
[loop constraints](sdf-profile.md#loops), one for each joint that closes a loop.

Each is optional. A sink declaring none of them still satisfies `model_sink`, compiles unchanged and
receives the five callbacks it has. The callbacks are found by name and parameter type at compile
time, so a misspelled one, such as `on_loops`, is simply not found. State the callbacks you rely on
with `static_assert(meios::takes_frames<my_sink>)`, which turns that mistake into a build error.

**A model with loops is delivered only to a sink that has `on_loop`.** Any other sink would take the joint that
closes a loop for an ordinary one, or lose it, and build another robot. So it is not called at all, and an
`undelivered_data` error says so. [Where a loop was cut](#where-a-loop-was-cut) has the details.

Nothing else a sink cannot take is dropped unnoticed either. Before the sink's `finish`, meios logs one
record with the code `undelivered_data` for each of the other three streams the sink has no callback for, giving the
count and the missing callback, for example "1 frame not delivered: the sink has no on_frame". The
record has no line and clears no claim. It is at `level::info`, except that lost floating roots are
[a warning](#where-a-free-body-starts). `load_urdf_into` and `load_sdf_into` send it to the log you pass and
append it to the summary's `diagnostics`, also when you pass no log.

To push a model you already hold into a sink, call `meios::replay_model(robot, sink, log)` rather
than looping over its records yourself. It calls `on_robot`, then each material, link and joint,
then the frames, extensions, floating roots and loop constraints for a sink that takes them, then
the undelivered report, then `finish`. Joints keep their stored order, except that every joint
closing a loop comes after all tree joints, so a sink building a tree has placed both links a
closing joint joins. `load_urdf_into`, `load_sdf_into`, `flatten` and the bundle writers replay through the
same order.

**`replay_model` returns `false` if it refused** a model with loops, and `true` if it drove the sink. So do the
forms of `meios::replay` in `meios/bundle/replay.h`, which take a `model<double>` or a `tree<double>`, with a log or
without. The forms without one report nowhere what the sink cannot take, so there the returned value alone
tells you of a refusal.

<!-- meios:snippet name=optional-callbacks tu -->
```cpp
#include <meios/urdf.h>
#include <meios/model.h>

#include <string>
#include <vector>
#include <iostream>

struct frame_aware_scene
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &node) { bodies.push_back(node.name); }
    void on_joint(const meios::joint<double> &) {}
    void on_frame(const meios::frame<double> &item) { frames.push_back(item.name); }
    void finish() {}

    std::vector<std::string> bodies;
    std::vector<std::string> frames;
};

static_assert(meios::model_sink<frame_aware_scene>);
static_assert(meios::takes_frames<frame_aware_scene>);
static_assert(!meios::takes_loops<frame_aware_scene>);

int main()
{
    meios::log_sink_s log{std::cerr};
    const auto loaded = meios::load_urdf("robot.urdf", meios::urdf_load_options{}, log);
    if (!loaded)
        return 1;

    frame_aware_scene scene;
    if (!meios::replay_model(loaded->robot, scene, log))
        return 1;
    std::cout << scene.bodies.size() << " bodies, " << scene.frames.size() << " frames\n";
}
```

### Where a free body starts

A link of an SDF model that no joint holds moves freely, as the base of a mobile robot does. It arrives
through `on_link` like any other, and after the joints, frames and extensions through `on_floating_root`,
which says where it starts:

<!-- meios:snippet name=floating-roots tu -->
```cpp
#include <meios/sdf.h>
#include <meios/model.h>

#include <map>
#include <string>
#include <iostream>

struct body
{
    meios::transform<double> start;
    bool floats = false;
};

struct scene
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &node) { bodies[node.name]; }
    void on_joint(const meios::joint<double> &edge) { bodies[edge.child].start = edge.origin; }
    void on_floating_root(const meios::floating_root<double> &item) { bodies[item.link] = {item.initial, true}; }
    void finish() { built = true; }

    std::map<std::string, body> bodies;
    bool built = false;
};

static_assert(meios::takes_floating_roots<scene>);

int main()
{
    meios::log_sink_s log{std::cerr};
    scene sink;
    meios::load_sdf_into("model.sdf", meios::sdf_load_options{}, sink, log);
    if (!sink.built)
        return 1;

    for (const auto &[name, item] : sink.bodies)
        std::cout << name << (item.floats ? " starts in the world at " : " is placed in its parent at ") << item.start.translation.x << ' '
                  << item.start.translation.y << ' ' << item.start.translation.z << '\n';
}
```

**`initial` is the place of the link in the world.** The pose of the model is in it, so use it as it is, and
compose the `origin` of each joint below it as usual. `authored` keeps the pose of the link as the document
wrote it. A model may have several floating roots beside each other. A link that a joint holds to `world` is
none of them: its place is the [origin of that joint](sdf-profile.md#a-robot-joined-to-the-world).

**Without the callback you get a warning if a place is lost**, that is, if a floating root starts anywhere
but at the origin of the world without a turn, or if there are several. It is one `undelivered_data` record
for all of them. A single one that starts at the origin is reported at `level::info`, since a sink that knows
nothing of it puts the robot there anyway. The parser, a load and `replay_model` judge this alike.

A joint of the kind `joint_kind::floating` is something else. It is a joint a URDF file writes, between a
parent and a child, and the URDF reader never calls `on_floating_root`. The
[SDF profile](sdf-profile.md#links-that-nothing-holds) has the members of the record.

### Where a loop was cut

The joints of an SDF model may form [loops](sdf-profile.md#loops), as in a four-bar linkage. meios cuts each loop at
one joint, so that the others form a tree. **That joint arrives twice**: through `on_joint`, after all joints of the
tree and with `closes_loop` set, and through `on_loop` as a constraint between two links that the tree has placed
already. Keep it out of the tree, and give your solver the constraint:

<!-- meios:snippet name=loops tu -->
```cpp
#include <meios/sdf.h>
#include <meios/model.h>

#include <string>
#include <vector>
#include <iostream>

struct mechanism
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &node) { bodies.push_back(node.name); }
    void on_joint(const meios::joint<double> &edge) { (edge.closes_loop ? closing : tree).push_back(edge); }
    void on_loop(const meios::loop_constraint<double> &item) { constraints.push_back(item); }
    void finish() { built = true; }

    std::vector<std::string> bodies;
    std::vector<meios::joint<double>> tree;
    std::vector<meios::joint<double>> closing;
    std::vector<meios::loop_constraint<double>> constraints;
    bool built = false;
};

static_assert(meios::takes_loops<mechanism>);

void print(const std::string &link, const meios::transform<double> &offset)
{
    const meios::vector3<double> &at = offset.translation;
    std::cout << "  at " << at.x << ' ' << at.y << ' ' << at.z << " in " << link << '\n';
}

int main()
{
    meios::log_sink_s log{std::cerr};
    mechanism sink;
    meios::load_sdf_into("four_bar.sdf", meios::sdf_load_options{}, sink, log);
    if (!sink.built)
        return 1;

    for (const meios::loop_constraint<double> &item : sink.constraints)
    {
        std::cout << item.joint << " closes a loop\n";
        print(item.parent, item.parent_offset);
        print(item.child, item.child_offset);
    }
}
```

**The two offsets are one place, seen from two links.** `parent_offset` is the place of the joint in the frame of the
link `parent`, and `child_offset` is its place in the frame of the link `child`. While every joint is at zero the two
coincide. When the mechanism moves, the solver has to hold them together, but for the motion that `kind` leaves free:
a turn about `axis` for a `hinge`, a shift along it for a `slider`, any turn for a `ball`, and nothing for `fixed`.
`axis` is in the frame of the joint. The limits and the dynamics of the joint are in the record that `on_joint` got.

**Without `on_loop` the model is refused before the first call**, `on_robot` included. A load, the parser and
`replay_model` judge this alike: one `undelivered_data` error at the first closing joint says "the model closes 1
loop, and the sink has no on_loop, so nothing was delivered". The summary of a load then has no claims. `replay` of a
`tree<double>` refuses a tree that has a joint with `closes_loop` in the same way. No setting drops the loops and
delivers the rest, since the rest is another robot. A sink that wraps another one and has `on_loop` can hand on the answer
of that sink through a member `bool accepts_loops() const`, as `meios::sink_adapter` does; the refusal goes by it.

To record a mechanism, use `meios::pod_recorder<meios::closed_chain<double>>`. It keeps the joints, the closing ones
among them, in `base`, where `parent_of` leaves the closing joints out, and the constraints in `loops`, which is
empty for a model without loops. `meios::pod_recorder<meios::tree<double>>` has no `on_loop`, so it refuses a model with
loops and stays empty. `meios::world_recorder` takes both.

**URDF cannot hold a loop**, so `flatten`, `bundle_to_folder`, `bundle_to_zip` and `urdf_writer` refuse a model with
loops with an `unwritable_model` error for each, and write nothing.

## Extensions

A URDF often holds content that is not URDF: a `<gazebo>` block, a vendor's own element, a provenance
attribute such as `bb8:source` on `<mass>`. meios gives such content no meaning, but it does not drop
it either. Each piece reaches `on_extension` as one `meios::extension`, after the joints and before
`finish`, in document order. `load_urdf` keeps the same records, in the same order, in the model's
`extensions` list. A sink without `on_extension` is told how many it missed by one `undelivered_data`
info record, as the section above describes.

### What an extension holds

Three kinds of content arrive:

- **A foreign element**, one whose prefix is bound to a namespace, with everything inside it.
- **One of URDF's four unnamespaced blocks**, `<gazebo>`, `<ros2_control>`, `<transmission>` and
  `<sensor>`, with everything inside it. The names are matched exactly.
- **A foreign attribute** on a URDF element, `bb8:source="cad"` for one.

The first two have the kind `extension_kind::element`, the third `extension_kind::attribute`.

An extension is identified by `ns`, the namespace URI, and `local`, the name without its prefix. The
prefix is not kept, because two documents may bind different prefixes to one URI and mean the same
thing, so compare `ns` and `local` and never look for a prefix. URIs compare as exact text, case
included. The four blocks have an empty `ns` and their element name as `local`. An attribute written
with `xml:`, such as `xml:lang`, has the namespace `http://www.w3.org/XML/1998/namespace`.

For an element, `attributes`, `children` and `text` hold its content, and each child is an
`extension_node` of the same shape. An attribute without a prefix has an empty `ns`. Text has the
white space at its two ends removed. Where text and child elements alternate, the text is joined into
one string and its position among the children is lost. For an attribute, `text` is the value, and
`attributes` and `children` are empty.

Default namespaces follow the XML rules inside a foreign element or a block, so in `<sim:x
xmlns="urn:y"><c/></sim:x>` the child `c` has the namespace `urn:y`. A block's own `xmlns` applies
to its children, while the block itself keeps the empty `ns`. On a URDF element a default namespace
is ignored, with an `extension_ignored` warning, and an unprefixed child of a URDF element is read
as URDF whatever its own `xmlns` says.

### Where it belongs

The `anchor` says which part of the robot held the content. `owner` and `name` identify the record,
`index` picks one of a link's visuals or collisions, and `path` names the element below the owner,
with `/` between the steps. An empty `path` means the owner's own element.

| Content | `owner` | `name` | `index` | `path` |
|---|---|---|---|---|
| `<gazebo>` directly under `<robot>` | `robot` | empty | 0 | empty |
| `<gazebo>` inside the link `base_link` | `link` | `base_link` | 0 | empty |
| `bb8:source` on that link's `<mass>` | `inertial` | `base_link` | 0 | `mass` |
| `<sim:lod/>` in the `<mesh>` of its second visual | `visual` | `base_link` | 1 | `geometry/mesh` |
| `<sim:pad/>` in its first `<collision>` | `collision` | `base_link` | 0 | empty |
| `<sim:soft/>` in the `<limit>` of the joint `j1` | `joint` | `j1` | 0 | `limit` |
| an attribute on the `<color>` of the material `red` | `material` | `red` | 0 | `color` |
| In SDF: anything directly in `<sdf>` or in `<model>` | `robot` | empty | 0 | empty |
| In SDF: a `<sensor>` in the joint `j1` | `joint` | `j1` | 0 | empty |
| In SDF: `<sim:note/>` in the `<frame>` named `tool` | `frame` | `tool` | 0 | empty |
| In SDF: `<ambient>` in the `<material>` of the first visual | `visual` | `base_link` | 0 | `material` |
| In SDF: `<torsional>` in the friction of the first collision | `collision` | `base_link` | 0 | `surface/friction` |

For an attribute the path names the element that carries it. A visual, a collision and an inertial
have no name of their own that meios keys on, so `name` is their link's. The index counts the
visuals or collisions meios delivered, so it is the position in the link's `visuals` or
`collisions`. Content of a named material defined inside a visual is anchored to that material;
content of a `<material>` that only refers to one stays with the visual, at the path `material`. Only
content of an SDF `<frame>` has the owner `frame`.

The extension, each node of its tree and each attribute in it carry a `loc`: an element's names its
start tag, an attribute's the start of its value. **For xacro input that line is a line of the
expanded text, not of the file you wrote.** The path is the top-level document's, also for content an
included file supplied, and there is no mapping back to the authored line. The diagnostics of the URDF
reader are located the same way.

### What is never delivered

| Content | What happens |
|---|---|
| A namespace declaration, `xmlns` or `xmlns:p` | It is applied and not reported as content. An illegal one, such as `xmlns:p=""`, warns with `unbound_prefix`, and its prefix then counts as unbound. |
| An element or attribute whose prefix nothing binds, or whose name is malformed, such as `a:b:c` | Dropped with an `unbound_prefix` warning. |
| xacro left unexpanded: anything written with the `xacro:` prefix, or with a prefix bound to a xacro namespace | Dropped with an `unknown_element` or `unknown_attribute` warning. |
| A block whose own `xmlns` names a xacro namespace or `http://www.w3.org/2000/xmlns/` | Dropped with an `unknown_element` or `unbound_prefix` warning. |
| An unprefixed element or attribute URDF does not have, on a URDF element | Not an extension. Dropped with an `unknown_element` or `unknown_attribute` warning. |
| A tree nested deeper than 128 levels | Dropped whole with a `foreign_element_dropped` warning. |
| A foreign attribute on a material that an earlier visual already defined, with another value | The material keeps the first value. The other is dropped with a `foreign_element_dropped` warning. |
| Content of an element the reader dropped, such as a refused visual | Dropped with that element, whose own diagnostic names it. |
| Extension content of a repeated element the reader ignores, such as a second `<axis>`, or of a shape it passes over in a `<geometry>` | Each foreign element, block and foreign attribute in it is dropped with an `ignored_extension_dropped` warning, which withdraws the `parsed` claim. The repeated element itself is still ignored without one. See [known limitations](known-limitations.md#modeling-gaps). |
| Comments and processing instructions | Left out. |

No warning in this table fails a load; an element the reader refused may, by its own diagnostic. One
namespace mistake does fail it: two attributes of one element with the same URI and local name, such
as `a:part` and `b:part` with both prefixes bound to one URI. Nothing says which value was meant, so
the load is refused with `duplicate_expanded_attribute` at every setting, and your sink receives
nothing.

### What an SDF document adds

The SDF reader delivers foreign elements and attributes by the rules above, and three kinds of content
more, all with an empty `ns`:

- **Every `<sensor>`** of a link or a joint, whatever its type, without a diagnostic. The tree holds what
  the document says: no default is filled in, and the `<pose>` is text. A sensor of several cameras holds
  one `<camera>` for each.
- **Valid SDF that meios does not model**, `<self_collide>` or `<light>` for example, each with one
  `unsupported_element` warning. A visual or collision whose shape has no record, a `<capsule>` say, arrives
  whole this way, as an extension of its link, and so does what a joint has no use for, such as the `<axis>`
  of a fixed joint, as an extension of the joint. An element that only writes defaults is not
  delivered, but for `<self_collide>` and `<enable_wind>` on a link, which override those of the model.
- **The attribute `optimization`** of a mesh, with the same warning and the kind `extension_kind::attribute`.

The blocks `<gazebo>`, `<ros2_control>` and `<transmission>` mean nothing in SDF and are unknown elements
there. A `<plugin>` is never delivered, a repeated element refuses the document, and nothing writes SDF. The
[SDF profile](sdf-profile.md#what-becomes-of-the-rest) states the rules, the anchors and the defaults of a
sensor.

### The joints and frames of an SDF document

The joints and frames of an SDF model arrive through `on_joint` and `on_frame`. This program reads a model
of two links with one joint and a named frame, and prints each:

<!-- meios:snippet name=sdf-joints-and-frames tu -->
```cpp
#include <meios/sdf.h>

#include <meios/io/source_stack.h>

#include <meios/sink/sink_capabilities.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <iostream>

const std::string crane = R"(<sdf version="1.12">
  <model name="crane">
    <link name="base"><pose>0 0 0.5 0 0 0</pose></link>
    <link name="arm"><pose relative_to="base">0 0 1 0 0 0</pose></link>
    <joint name="shoulder" type="revolute">
      <parent>base</parent>
      <child>arm</child>
      <axis><xyz>0 2 0</xyz></axis>
    </joint>
    <frame name="hook" attached_to="arm"><pose>3 0 0 0 0 0</pose></frame>
  </model>
</sdf>
)";

void print(const std::string &label, const meios::vector3<double> &v)
{
    std::cout << ", " << label << ' ' << v.x << ' ' << v.y << ' ' << v.z;
}

struct crane_printer
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) {}

    void on_joint(const meios::joint<double> &edge)
    {
        std::cout << "joint " << edge.name << ": " << edge.child << " on " << edge.parent;
        print("origin", edge.origin.translation);
        print("axis", edge.axis);
        std::cout << '\n';
    }

    void on_frame(const meios::frame<double> &item)
    {
        std::cout << "frame " << item.name << ": on " << item.body;
        print("offset", item.offset.translation);
        std::cout << '\n';
    }

    void finish() {}
};

static_assert(meios::takes_frames<crane_printer>);

int main()
{
    meios::log_sink_s console{std::cerr};
    meios::capturing_log_sink log{console};
    meios::source_stack sources{};
    meios::sdf_context context{
        .sources       = sources,
        .log           = log,
        .on_missing    = meios::missing_asset::warn,
        .plugins       = meios::plugin_policy::refuse,
        .strict        = meios::strictness::fail,
        .document      = "crane.sdf",
        .withheld      = meios::completeness::none,
        .package_roots = {},
    };

    crane_printer sink;
    meios::basic_parser<meios::sdf_reader>{context}.parse(crane, sink);
    return log.errors() == 0 ? 0 : 1;
}
```

It prints:

```text
joint shoulder: arm on base, origin 0 0 1, axis 0 1 0
frame __model__: on base, offset 0 0 -0.5
frame base: on base, offset 0 0 0
frame arm: on arm, offset 0 0 0
frame shoulder: on arm, offset 0 0 0
frame hook: on arm, offset 3 0 0
```

**You need to know nothing of SDF to place the robot.** SDF may write the pose of a link, a joint or a frame
relative to any other of them. The records have what a URDF load gives: the `origin` of a joint is its place in
the frame of the parent link, and what the child link holds is expressed in the frame of the joint. So a sink that
composes origins along the joints works for both formats. Here the joint has no pose, and its origin 0 0 1 comes from
the pose of `arm`. The axis arrives as a unit vector.

**A frame record is a named place on a link.** The model, each link and each joint have one, and each `<frame>`
adds one, for a tool point say. `body` is the link that the frame moves with, and `offset` its place in the frame
that the records of that link use. You also need the record of a link to place a sensor or anything else that
arrives as text, as the [profile](sdf-profile.md#the-frame-a-record-is-expressed-in) explains.

**`authored` holds the pose as the document wrote it**, with its numbers, its unit and the name in its
`relative_to`. Links, joints, inertials, visuals, collisions and frames have it, and it is empty where no `<pose>`
is written. The pose of the model is there in the frame `__model__`.

The program also logs a warning: one floating root was not delivered. Nothing holds `base`, so it moves freely, and
its height of 0.5 is in no `origin`. It arrives through [`on_floating_root`](#where-a-free-body-starts), which this
sink does not have. A joint whose `<parent>` is `world` would hold `base`. The sink would then get one more link, named
`world`, and the [origin of that joint](sdf-profile.md#a-robot-joined-to-the-world) would place the robot in the world.

### Writing extensions back

`flatten` and the bundle writers put every extension back at its anchor. An element goes after the
standard content of the element that held it, so a `<gazebo>` block under `<robot>` moves behind the
links and joints. Loading the written file gives the same extensions again, in the same order at each
anchor. Only their locations differ. A carriage return in text is written `&#13;`, so it comes back as
one.

The prefixes are generated: `ns0`, `ns1` and so on, in the order the URIs first appear, all declared
on `<robot>`. The four blocks are written unprefixed, and no default namespace is ever declared.

The content itself is written as delivered. That includes any asset reference in it: `bundle` neither
copies a mesh that a `<gazebo>` block names nor rewrites the reference to it.

The writer refuses an extension that would not read back as the same one: a name that is not an XML
name, a xacro namespace or the one reserved for `xmlns`, an attribute extension or an element other
than the four blocks without a namespace, an attribute named `xmlns` without one, one attribute
twice on an element, an element whose text begins or ends with white space, an attribute extension
that holds attributes or children, or a tree deeper than 128 levels. Two attribute extensions that
put one attribute on one element are refused whatever anchors they name it by: the index of a link's
anchor or the name of a robot's makes no difference. The writer logs an `unwritable_model` error that
begins "cannot write the extension", writes nothing, and the status is `unwritable`. This concerns
extensions you build or edit yourself more than loaded ones. Text or a value holding a character XML
1.0 cannot encode ends the write too, with the status `xml_unencodable`, as it does in the rest of
the model.

An extension whose anchor names an element the written file does not have, because you renamed its
link for example, is skipped with an `unwritable_model` warning that begins "skipping the
extension", and the rest is written. So is one whose path leads into another record, such as
`visual/geometry` from a link: a load anchors what that element holds to the visual, so anchor it to
the visual instead, with the path `geometry`. One element is added for an extension's sake: a fixed
or floating joint gets its `<axis>` written, from the joint's record, when an extension is anchored
there.

## Your sink is untouched unless the load succeeded

`load_urdf_into` and `load_sdf_into` build the model internally first and drive your sink only once that has succeeded. A
failed load therefore leaves your types exactly as they were — not partially filled, not filled and
then rolled back — so there is no rollback for you to implement and no half-built state to detect.
The `built` flag above is a sufficient test: if it is false, nothing else on the sink moved either.

The cost of that guarantee, and it is a real one: your types are populated from a staged model rather
than streamed as the document is read, so peak memory holds the staged model and your own copy at
once. The staged model is built for the plain `load_urdf()` path regardless, so the increment over that
path is your own representation. If you cannot afford it for a URDF, drive `parse` from a buffer instead — it
streams, and it is the same sink either way.

**`parse` does not stream an SDF document.** It collects all records and calls your sink only when nothing was
refused, so there too a [refused document](sdf-profile.md#a-refused-document-delivers-nothing) leaves the sink
untouched, and the records are in memory beside your own copy.

## Diagnostics arrive through the summary, not through the sink

There is no `on_diagnostic` hook on `model_sink`, and there will not be one. The concept describes
what a sink receives of the *model*; diagnostics reach you two other ways, and adding a third would
only duplicate them. Take the returned `load_summary` for the accumulated list after the fact, or
pass a `log_sink` for the same records as they are produced. `load_summary` spells its two members
exactly as `load_result` does, so moving between `load_urdf()` and `load_urdf_into` teaches you nothing new.

`summary.claims` answers what the load established rather than what it logged: whether the document
parsed, whether the topology holds, whether every referenced asset resolved. Branch on it with
`has()` rather than counting warnings.

One case withdraws `deployment_complete` although every asset resolved. Where a source layer fails on a
file, on a link that loops or a permission denied say, and a lower layer holds it, the load uses the lower
layer's copy, and the claim is withdrawn because that copy may not be the one you meant. An
`unresolved_asset` warning in `summary.diagnostics` names the layer and the operation that failed. The same
holds for a relative path that could not be read beside the included file it is written in and was found
in a later place.

## A sink written against `parse` needs no edit

The concept is the whole contract, and `load_urdf_into` is constrained on that same concept, unchanged.
A sink you already drive from a buffer works against a path with no edit — the compile-time proof
lives in `tests/compile/pass/sink_serves_both_entry_points.cpp`, which puts one sink type through
both entry points and fails to build if either drifts. `load_sdf_into` has the same constraint, so the sink
takes an SDF file too. Add `on_floating_root` to it if it does not have that yet, or the place of a
free robot is lost.

The runtime proof is `tests/integration/consumer/facade.cpp`, a translation unit in the standalone
project under `tests/integration/consumer/`. That project finds meios through `find_package` against
an *installed* tree rather than the build tree, defines its sink entirely outside meios's sources,
and asserts both halves of the guarantee: the counts after a successful load, and every counter at
zero after a failed one. Three continuous-integration jobs — Linux, macOS and Windows — configure,
build and run it, so a change that breaks the facade breaks a build rather than a reader.

## Why this tier exists

If you were going to copy every link and joint out of a `model` into your own type anyway, the
consumer tier makes you allocate the `model` first and walk it second; the engine tier makes your
`on_link` the copy and leaves you nothing to free. The typed `diagnostic_code` is the same enum
`load_error::code` carries, so a program that records diagnostics can branch on the code — an
unresolved mesh, an LFS-pointer mesh, an invalid topology — without matching against message strings
that are free to change.

For the plain `load_urdf()` → `model` path, see the [consumer guide](consumer-guide.md).
