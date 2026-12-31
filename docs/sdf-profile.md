# The SDF profile: what meios reads and what it refuses

This page is the contract of the SDF reader. It says which parts of an SDF document become part of the
robot, what happens to the rest, and which diagnostic code each refusal and each warning carries, so you
can branch on the code and not on the message text. The [rules](#rules) are in a table at the end, and a
test holds that table to what the reader does.

The reader takes one model: its links with their inertials, visuals, collisions, friction and sensors, each
inertial, visual and collision at its place in the link, its [joints](#joints) with one axis or none, those that
[follow another one](#mimic) included, its [named frames](#named-frames), and the poses of the model, its links, joints and
frames as they are written. The joints may form [loops](#loops). A pose may be measured in
[any link, joint or named frame of the model](#the-frame-a-pose-is-measured-in). A robot may be
[joined to the world](#a-robot-joined-to-the-world). As in URDF, what a link holds is
[expressed in the frame of the joint that holds it](#the-frame-a-record-is-expressed-in). **A document is refused if a joint of
it has two axes, or is a screw or a gearbox.** So is one that includes another model or describes a world.
Links that no joint holds arrive as separate trees, each with a [floating root](#links-that-nothing-holds) that says where it
stands in the world.

How a mesh reference is resolved belongs to [asset resolution](asset-resolution.md), and what an extension
holds to the [engine guide](engine-guide.md#extensions). Neither is repeated here.

## Calling the reader

`load_sdf` loads a file by its path and returns the model, or an error with every diagnostic:

<!-- meios:snippet name=load-sdf tu -->
```cpp
#include <meios/sdf.h>

#include <iostream>

int main()
{
    meios::sdf_load_options opts;
    opts.package_roots = {"/opt/gazebo/models"};

    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_sdf("/opt/gazebo/models/arm/model.sdf", opts);
    if(!loaded)
    {
        std::cerr << meios::to_string(loaded.error().loc) << ": " << loaded.error().message << '\n';
        return 1;
    }

    for(const meios::link<double> &node : loaded->robot.links)
        std::cout << node.name << '\n';
    for(const meios::floating_root<double> &item : loaded->robot.floating_roots)
    {
        const meios::vector3<double> &at = item.initial.translation;
        std::cout << item.link << " floats, and starts at " << at.x << ' ' << at.y << ' ' << at.z << '\n';
    }
    return 0;
}
```

Link `meios::sdf`. The functions have the shape of `load_urdf` and `load_urdf_into`, and the same result types:

- `load_sdf(path, opts, log)` also writes each diagnostic to your log. `opts` and `log` may be left out.
- `load_sdf_into(path, opts, sink, log)` hands the records to a sink of yours in place of a model, and returns the
  diagnostics and the claims. The sink gets no call unless the load succeeds. `log` may be left out.

The options are a `sdf_load_options`, which has [four members](#settings). By default a plugin, a fault of the XML and a mesh that is
not found each refuse the load. **`package_roots` names directories that hold packages.** The load adds a source for each of
them, so `model://arm/meshes/base.stl` is found below `/opt/gazebo/models` in the example. A relative reference
starts at the directory of the document.

**A document that names its own package needs a root as well.** The path you load does not say that `model.sdf` belongs to a
package `arm`. If it names `model://arm/meshes/base.stl` or the same with `package://`, put the directory that holds `arm`
into `package_roots`, as the example does. Without it the load refuses with `unresolved_asset` at that reference.

Both functions also take a source stack of yours, with the `capturing_log_sink` that its sources report to. Use that for packages
that are not directories on disk, or for a document that is not: in place of the path, a `meios::served_reference` names it by its
package and its path in it. A relative mesh is then asked of the layer that served the document, and of no other. With a stack of
yours, `package_roots` adds no source to it. **Keep the stack for as long as you use the model**, since a layer that holds bytes owns
the files the model names; `load_sdf_into` does not compile with a temporary one. The engine guide shows
[a whole program](engine-guide.md#loading-a-document-that-is-not-on-disk) with `load_urdf`, which takes the same arguments.

The model has its [floating roots](#links-that-nothing-holds) and its topology, in which every tree has a root of its own. More
than one root is no fault in SDF: nothing is reported for it and it costs no claim.

### Text that your program holds

For text that is in no file and in no source, call the parser with the text, a context and a sink. The context's `document` names the text in
diagnostics and is where relative mesh references start.

<!-- meios:snippet name=read-sdf tu -->
```cpp
#include <meios/sdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <fstream>
#include <iostream>
#include <iterator>

struct link_printer
{
    void on_robot(const meios::robot_info &robot) { std::cout << robot.name << '\n'; }
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &node) { std::cout << "  " << node.name << '\n'; }
    void on_joint(const meios::joint<double> &edge) { std::cout << "  " << edge.child << " on " << edge.parent << '\n'; }
    void on_frame(const meios::frame<double> &item) { std::cout << "  frame " << item.name << " in " << item.body << '\n'; }
    void on_extension(const meios::extension &item) { std::cout << "  not read: " << item.local << '\n'; }
    void on_floating_root(const meios::floating_root<double> &item)
    {
        const meios::vector3<double> &at = item.initial.translation;
        std::cout << "  " << item.link << " floats, and starts at " << at.x << ' ' << at.y << ' ' << at.z << '\n';
    }
    void finish() { complete = true; }

    bool complete = false;
};

int main()
{
    std::ifstream file{"/opt/gazebo/models/arm/model.sdf", std::ios::binary};
    const std::string text{std::istreambuf_iterator<char>{file}, {}};

    meios::log_sink_s console{std::cerr};
    meios::capturing_log_sink log{console};
    meios::source_stack sources{meios::directory_source{"/opt/gazebo/models", log}};
    meios::sdf_context context{
        .sources       = sources,
        .log           = log,
        .on_missing    = meios::missing_asset::warn,
        .plugins       = meios::plugin_policy::refuse,
        .strict        = meios::strictness::fail,
        .document      = "/opt/gazebo/models/arm/model.sdf",
        .withheld      = meios::completeness::none,
        .package_roots = {},
    };

    link_printer sink;
    meios::basic_parser<meios::sdf_reader>{context}.parse(text, sink);
    return sink.complete && log.errors() == 0 ? 0 : 1;
}
```

The sink gets `on_robot`, then an `on_link` per link, then an `on_joint` per joint, then an `on_frame`
for the model and one per link, joint and named frame, then an `on_extension` per extension, then an `on_floating_root` per
[link that nothing holds](#links-that-nothing-holds), then an `on_loop` per [loop](#loops), each in document order, then
`finish`. Of the joints, those that close a loop come last. A joint may stand before its links in the document, but always
arrives after them. The reader does not call
`on_material`. `on_frame`, `on_extension`, `on_floating_root` and `on_loop` are optional: for a sink without one
of the first three, an `undelivered_data` record at `level::info`, without a line, says how many did not arrive. For floating
roots it is [a warning if a place is lost](#links-that-nothing-holds). **A sink without `on_loop` gets no call at all for a model
with loops**, and an `undelivered_data` error stands at the first joint that closes one. `load_sdf_into` refuses alike, and its
summary then has no claims.

**In a context, `package_roots` alone does not find a `model://` or `package://` mesh.** It only says which directories a
resolved path may lie in. What finds the file is a source in `sources`, such as the `directory_source`
above, as it is for the URDF parser. `load_sdf` adds a source for each root itself; the parser does not.

### A refused document delivers nothing

The reader collects everything first and calls the sink only when nothing was refused, so a sink never
holds half a robot. The warnings of a refused document are written before the refusal is known. One may
therefore say that some content "is delivered as an extension" when nothing is delivered.

A faulty mesh reference is different. It is a fault of that asset and not of the document: the model
arrives without a resolved path for the mesh, also where the fault is logged as an error. Check both
`finish` and the error count, as the example of the parser does.

**A load is stricter there.** `load_sdf` and `load_sdf_into` return an error if anything was logged as an error. So a mesh that is
not found refuses the load at `missing_asset::fail`, which is the default, though the parser delivers that model. With
`missing_asset::warn` the load gives the model, a warning, and no `deployment_complete`.

One read does not always name every fault. The stages run in this order, and the first one that refuses
ends the read:

1. The text is XML.
2. The four faults of the XML that [`strict`](#settings) grades, then attributes with one expanded name.
3. The root element and its version.
4. Refused constructs, among them the types of joint that are not read, repeats, names, plugins, and one shape per visual
   and collision.
5. Poses and values, and the type, the two ends, the axis, the limits, the dynamics, the mimic and the
   [loop mark](#loops) of each joint.
6. The names of frames: the canonical link, the `attached_to` of each named frame, the `relative_to` of each pose, and the
   `<parent>`, the `<child>` and the `expressed_in` of each joint.
7. What each joint and named frame is attached to.
8. The place of each link, joint and named frame in the model.
9. Joints with both ends on one link, and second parents that no cut makes close a loop.
10. The place of each joint, free link, inertial, visual and collision, and the `offset` of each frame.

Stages 4 to 10 go on after a fault and report every one they find. An unknown name ends the read at stage 6, so a cycle,
which stage 7 or 8 finds, is not reported beside it. A cycle of attachments ends it at stage 7, and is not reported again
as a cycle of poses.

## Authority

The reader follows [SDFormat](http://sdformat.org/spec) 1.12, as published in the release `sdformat16_16.1.0`
(commit `d6fb685fb9b4ba8f8c8037bc72f95bbac9bfc3c5` of <https://github.com/gazebosim/sdformat>). Its table of
elements, attributes and defaults is generated from the specification files of that commit, and a fresh
generation is compared with it in CI.

It reads documents that declare version 1.8, 1.9, 1.10, 1.11 or 1.12, all by the rules of 1.12. Any other version is
refused, and so is a document that declares none.

**One default differs between these versions, and that of 1.12 holds.** For a limit of a joint that is not written, 1.8 and
1.9 name -1e16 and 1e16 for the position and -1 for effort and velocity, where 1.12 names infinity. All of them mean that there
is no limit, and it [arrives as infinity](#limits) whatever version the document declares. Otherwise the later versions add
to the older ones in the part read here.

**To convert a file of version 1.2 to 1.7, let libsdformat print it**: `gz sdf -p FILE` writes it in the version of
the installed libsdformat, which is 1.12 for the release above. Read its error stream, since the exit status does not
report errors. The output also holds defaults for required values the file left out, such as the radius of a sphere,
and meios cannot tell them from written ones.

**No other version has a conversion.** Given such a file, the command reports an error and may still print the content
unconverted and labeled 1.12, which meios would then read. A file that declares no version needs its author to say
which one it follows.

## What is read

| Element | Values | Where they arrive |
|---|---|---|
| `<model>` | `name` | `robot_info::name` |
| the same | `canonical_link` | `frame::body` of the [frame `__model__`](#frames) |
| `<link>` | `name` | `link::name`; its line is in `link::origin_loc` |
| `<joint>` in `<model>` | `name` | `joint::name`; its line is in `joint::origin_loc` |
| the same | `type`: `fixed`, `ball`, `revolute`, `continuous` or `prismatic` | `joint::kind` |
| the same | `<parent>` and `<child>`, each the name of a link, joint or named frame, or `__model__` | `joint::parent` and `joint::child`, the links they [lead to](#joints) |
| the same | `<parent>world</parent>` | `joint::parent` is `world`, a [link that is added](#a-robot-joined-to-the-world) |
| `<axis>` of a revolute, continuous or prismatic joint | `<xyz>`, and its `expressed_in`, the name of a link, joint or named frame, or `__model__` | `joint::axis`, a [unit vector in the frame of the joint](#the-axis) |
| `<limit>` in it | `<lower>`, `<upper>`, `<effort>`, `<velocity>` | `joint::limits`, with [a flag for each](#limits) |
| `<dynamics>` in it | `<damping>`, `<friction>`, `<spring_stiffness>`, `<spring_reference>` | `joint::dyn` |
| `<mimic>` in it | `joint`, `<multiplier>`, `<offset>`, `<reference>` | `joint::couple`, with the [reference folded into the offset](#mimic) |
| `<frame>` in `<model>` | `name` | `frame::name` of its [frame](#frames); its line is in `frame::origin_loc` |
| the same | `attached_to`, the name of a link, joint or named frame, or `__model__` | `frame::body`, the link it [leads to](#named-frames) |
| `<inertial>` | `<mass>`, and the six components of `<inertia>` | `link::body` |
| `<visual>`, `<collision>` | one shape | one entry each in `link::visuals`, `link::collisions` |
| `<box>` | `<size>` | `box::size` |
| `<sphere>` | `<radius>` | `sphere::radius` |
| `<cylinder>` | `<radius>`, `<length>` | `cylinder::radius`, `cylinder::length` |
| `<mesh>` | `<uri>`, `<scale>` | `mesh::filename`, `mesh::scale`; the file found is `mesh::resolved_path` |
| `<material>` in a visual | `<diffuse>` | the color of `visual::material_inline`, which has no name |
| `<friction>` in a collision's `<surface>` | in `<ode>`: `<mu>`, `<mu2>`, `<fdir1>`, `<slip1>`, `<slip2>` | `collision::surf`, member `ode` |
| the same | in `<bullet>`: `<friction>`, `<friction2>`, `<fdir1>`, `<rolling_friction>` | `collision::surf`, member `bullet` |
| `<pose>` of an inertial, visual or collision | position and rotation, in either format and either unit | `origin` of the record, in the [frame of the link's records](#the-frame-a-record-is-expressed-in); the pose as written is in `authored`, with its line |
| `<pose>` of a joint | the same | `joint::origin`, in the frame of the parent link's records; as written in `joint::authored`, and in `frame::authored` of the joint's [frame](#frames) |
| `relative_to` of a `<pose>`, on a link, joint, named frame, visual or collision | the name of a link, joint or named frame, or `__model__` | `authored.relative_to`, without the white space around it; `origin` and `offset` are computed through it |
| `<pose>` of a link | the same | as written in `link::authored`, and in `frame::authored` of the link's [frame](#frames); of a link that no joint holds, also in the [floating root](#links-that-nothing-holds), whose `initial` is computed |
| `<pose>` of a named frame | the same | `frame::offset`, computed; as written in `frame::authored` |
| `<pose>` of a model | the same | as written in `frame::authored` of the [frame `__model__`](#frames) |

**A value is the text of its element**, without the white space around it. A number is a decimal real,
with an exponent or a leading `+` if you like. A unit after it is not accepted. It has to be finite, except that a
[limit of a joint](#limits) may be `inf`, `+inf` or `-inf`, in any letter case or spelled out as `infinity`.

**Numbers arrive as written, with three exceptions, all in a joint**: its [axis](#the-axis) arrives as a unit vector in the frame
of the joint, a negative effort or velocity limit as [infinity](#limits), and the offset of a [mimic](#mimic) with a
`<reference>` as the one that needs no reference. An `origin`, the `offset` of a frame and the `initial` of a floating root are
computed, from the poses, and [`authored`](#decisions-of-this-profile) beside them holds the numbers of the document.

**A default is never filled in.** Where the document leaves out a value it may leave out, the member of the
record is empty: `body` without an `<inertial>`, `material_inline` without a `<diffuse>`, `mu` without a
`<mu>`. Some members cannot be empty: the scale of a mesh is then 1 1 1, and an `origin` without a `<pose>` is the place of
the frame the pose would be measured in, with `authored` empty beside it. A limit of a joint is then infinite, with a flag that
says so, a term left out of a `<dynamics>` is 0, and a mimic has [1 and 0](#mimic) for what its author left out.
An `<ode>` without values gives an engine without values.

**The names of visuals and collisions are lost.** They have to be there and be unique, and diagnostics use
them, but the records have no member for them. The position in `visuals` or `collisions` is what identifies
one.

### Frames

The model, each link and each joint have a frame, and a `<frame>` adds one with a name of its own. Each arrives as a `frame`
record through `on_frame`: first the model's, named `__model__`, then those of the links, then those of the joints, then the
named ones, each kind in document order. A record comes also where no `<pose>` is written; its `authored` is then empty.

| Member | In the frame of the model | In the frame of a link | In the frame of a joint | In a named frame |
|---|---|---|---|---|
| `name`, `kind` | `__model__`, `frame_kind::model` | the link's name, `frame_kind::link` | the joint's name, `frame_kind::joint` | its name, `frame_kind::explicit_frame` |
| `body` | the canonical link: the one `canonical_link` names, or the first link if it is absent or blank | the link itself | the child link | the link its [attachments](#named-frames) lead to |
| `authored` | the pose of the model in the world, as written | the pose of the link in the [frame it is measured in](#the-frame-a-pose-is-measured-in), as written | the pose of the joint, the same | the pose of the frame, the same |
| `origin_loc` | the line of the `<model>` | the line of the `<link>` | the line of the `<joint>` | the line of the `<frame>` |

`offset` is the place of the frame in the [frame the records of `body` are expressed in](#the-frame-a-record-is-expressed-in).
For a link that no joint holds it is the identity. For a link that a joint holds it is the place of the link in the joint,
which is the identity unless a pose stands between them.

**A `canonical_link` that names no link of the model is refused** with `unknown_frame`, at the attribute. The model
itself is no link, and neither is a joint or a named frame, so `__model__` and the name of a `<joint>` or a `<frame>` are
refused as well. White space around the name does not count.

**The pose of the model arrives as written** in `authored` of `__model__`, and no `offset` holds it. Beyond that it moves two
things: the `origin` of a joint whose parent is [the world](#a-robot-joined-to-the-world), and the `initial` of a
[floating root](#links-that-nothing-holds). So a sink that ignores frames still gets every tree where the document puts it.

If the `offset` of a frame is too large for a number, because a link stands too far away, the document is refused with
`malformed_pose` at the pose.

### Joints

A `<joint>` holds its child link on its parent link, unless it [closes a loop](#loops). These types are read:

| `type` | The child link | `axis`, `limits` |
|---|---|---|
| `fixed` | stays in place | zero, and empty |
| `ball` | turns any way about the origin of the joint | zero, and empty |
| `revolute` | turns about the axis, between the position limits | always set |
| `continuous` | turns about the axis without end | always set; the kind says that the position limits do not hold |
| `prismatic` | slides along the axis, between the position limits | always set |

`<parent>` and `<child>` may name a link, a named frame, another joint or `__model__`, and the record has **the link that each
leads to**: a named frame leads to its [body](#named-frames), a joint to its child link, and `__model__` to the canonical link.
The names as written are in no record. White space around them does not count.

**The types `universal`, `revolute2`, `gearbox` and `screw` are refused** at the joint, with `unsupported_construct` and the type
in the message, and nothing in such a joint is reported. They have two axes, or tie one motion to another, and no record
holds that. A joint is never passed on as one of a similar type.

A `type` that is missing or blank is `missing_joint_type`, and a word the specification does not list is
`unknown_joint_type`. **The type is compared as it is written.** The types are in small letters, so `Fixed` and `Revolute` are
no types, though libsdformat reads them.

**What else stands in a joint is not lost:**

| In a joint | What becomes of it |
|---|---|
| `<sensor>`, any number of them | an [extension](#where-an-extension-belongs) of the joint, without a diagnostic, as in a link |
| `<axis>` in a fixed or ball joint | silent if it only writes defaults; otherwise one `unsupported_element` warning, and an extension of the joint |
| `<axis2>` in any joint that is read, a second axis for a joint that has one or none | the same |
| `<gearbox_ratio>`, `<gearbox_reference_body>`, `<thread_pitch>`, `<screw_thread_pitch>` | the same |
| `<must_be_loop_joint>` in `<physics><simbody>` | read: it says [where a loop is cut](#loops) |
| `<provide_feedback>`, `<ode>` and any other element in `<physics>` or in its `<simbody>` | the same as `<axis2>`, each by itself, with the path `physics` or `physics/simbody` |
| `<stiffness>` and `<dissipation>` in the `<limit>` of a joint that moves: the spring at its stop | the same, with the path `axis/limit` |
| foreign content | an extension of the joint, without a diagnostic; that of a read element has its path, such as `physics` |

**An `<axis>` says nothing about a joint that has none.** A fixed joint with an axis and limits is a fixed joint, and the
warning tells you that its author may have meant another type.

| Fault | Code | Where |
|---|---|---|
| `<parent>` or `<child>` is missing or blank | `missing_required_field` | the joint |
| one that names nothing in the model, or is in pieces | `unknown_frame` | the element |
| `<child>world</child>`: nothing holds the world | `unsupported_construct` | the element |
| a joint that moves has no `<axis>` | `missing_axis` | the joint |
| its `<axis>` has no `<xyz>`, or a blank one | `missing_axis` | the `<axis>` |
| an `<xyz>` of zeros | `zero_axis` | the `<xyz>` |
| an `expressed_in` that names no link, joint or frame of the model | `unknown_frame` | the attribute |
| a `<mimic>` in an `<axis>` that is read has no `joint`, or a blank one | `dangling_mimic` | the `<mimic>` |
| its `joint` names no joint of the model, the joint itself, or a fixed or ball joint | `dangling_mimic` | the attribute |
| its `axis` is neither blank nor `axis` | `unsupported_construct` | the attribute |
| its offset is too large for a number once the reference is folded into it | `invalid_number` | the `<mimic>` |
| the child is the joint itself, or is attached to or measured in it | `frame_cycle` | [the last member](#the-frame-a-pose-is-measured-in) of the cycle |
| both ends lead to one link | `unsupported_construct` | the joint |
| the child link has a parent joint already, and [no cut](#where-the-order-leaves-a-joint-over) makes the joint close a loop | `multiple_parents` | the joint |
| a `<must_be_loop_joint>` that is neither true nor false | `unsupported_construct` | the `<must_be_loop_joint>` |

**Each link has one parent joint at most.** A second joint that leads to a link [closes a loop](#loops) if the joints that hold a link
join its two ends as well, wherever they stand in the document. So of two joints between the same two links the second one closes a
loop. If nothing else joins its ends, it is a second parent, and the document is refused. The world counts as a link here.

#### A robot joined to the world

A joint whose `<parent>` is `world` fixes the robot in its surroundings, or lets it move against them if the joint moves:

```xml
<model name="robot">
  <pose>1 2 0 0 0 0</pose>
  <link name="base"><pose>0 0 1 0 0 0</pose></link>
  <joint name="anchor" type="fixed">
    <parent>world</parent>
    <child>base</child>
  </joint>
</model>
```

**meios adds a link named `world`**, so that the parent of the joint is a link like any other. It comes once however many joints
name it, after all links of the document, and only if one does. It has no body, no visuals and no collisions, and
no [frame record](#frames). Its `origin_loc` is the line of the first `<parent>` that names it. The document cannot have such a
link itself, since the name is [reserved](#decisions-of-this-profile).

**The `origin` of such a joint is its place in the world: the pose of the model, and in it the place of the joint.** In the example it
is 1 2 1. The robot stands in the same place if its author writes 1 2 1 as the pose of the link and none for the model, or
writes it for the joint and measures the link in that. Where the model has no pose, the origin is the place of the joint in the
model.

**For a consumer: a robot whose root is `world` is held there**, and by a fixed first joint it is fixed in place. Take that root for
the origin of your scene. Any other root is free, and arrives as a [floating root](#links-that-nothing-holds) with its place in
the world.

A model may be **more than one tree**. The world may hold several of them, and all joints from it share the one link `world`. If two
of them lead into one tree, the later one [closes a loop](#loops). A tree that the world does not hold stays free beside the others.

`world` is a parent and nothing else. It is no frame, so no pose, `attached_to` or `expressed_in` may name it, and no `<child>`.

#### Loops

The joints of a model may form loops, as in a four-bar linkage. **In each loop one joint is left open, and the others form
a tree**, in which each link has one parent joint at most. The joint that is left open *closes the loop* and holds no link. Here it
is `right_head`:

```xml
<model name="parallelogram">
  <link name="base"/>
  <link name="left"/>
  <link name="right"><pose>1 0 0 0 0 0</pose></link>
  <link name="top"><pose>0 0 2 0 0 0</pose></link>
  <joint name="left_foot" type="revolute"><parent>base</parent><child>left</child><axis><xyz>0 1 0</xyz></axis></joint>
  <joint name="right_foot" type="revolute"><parent>base</parent><child>right</child><axis><xyz>0 1 0</xyz></axis></joint>
  <joint name="left_head" type="revolute"><parent>left</parent><child>top</child><axis><xyz>0 1 0</xyz></axis></joint>
  <joint name="right_head" type="revolute">
    <pose>1 0 0 0 0 0</pose>
    <parent>right</parent>
    <child>top</child>
    <axis><xyz>0 1 0</xyz></axis>
  </joint>
</model>
```

**The order of the document decides which joint that is**, unless the author [marks one](#the-author-decides-where-a-loop-is-cut).
The joints are taken one after another, and the world counts as a link:

- If the joints so far that hold a link join the two links of a joint already, whichever way, it closes a loop.
- If they do not, and no joint holds its child link yet, it holds that link.
- If another joint holds its child link, the rest of the document is looked at first. The joint closes a loop if its two links are
  joined in the end. If they are not, the order [leaves the joint over](#where-the-order-leaves-a-joint-over).

So the first joint that leads to a link keeps it as a rule, the last joint of a ring closes the ring, and the same document always gives the
same cut. **No joint is ever turned round**: a `<parent>` stays the parent. Where joints lead round in a ring back to
the link they started from, no joint of the ring holds that link, and it is a [floating root](#links-that-nothing-holds) unless a
joint from elsewhere holds it. A joint of any type that is read may close a loop.

##### Where the order leaves a joint over

A ring may be entered late: joints lead round from `a` to `b` to `c` and back to `a`, and a joint further down in the document
leads from outside to `b`, which the joint from `a` holds by then. **There everything that is joined to that joint is cut
anew**, from the link that leads to all others by way of the joints:

- That link is the world, if the world is joined to them, and else the first one in the document that leads to all others.
- Again and again, the first joint of the document that leads from a link reached so far to one that is not holds the latter.
- When all links are reached, every joint that holds none closes a loop.

In this ring the joint from outside holds `b`, and the joint from `a` to `b` closes the ring. Parts of the robot that
nothing joins to these links keep their cut. **If no link leads to all others, the document is refused** with
`multiple_parents` at each joint left over, since a joint would have to be turned round. The simplest case is `base` to `arm`
and `post` to `arm`: neither joint can be left open without cutting the robot in two. Exchange the `<parent>` and the
`<child>` of one of them, which also turns its motion round, or take it out. So every model that can be cut without turning a
joint round is read.

##### The author decides where a loop is cut

A joint with `<must_be_loop_joint>` closes its loop before any joint without it does. In the example this cuts the linkage
between `left` and `top`, and `right_head` holds `top`, though it comes last:

```xml
<joint name="left_head" type="revolute">
  <parent>left</parent>
  <child>top</child>
  <axis><xyz>0 1 0</xyz></axis>
  <physics><simbody><must_be_loop_joint>true</must_be_loop_joint></simbody></physics>
</joint>
```

**The joints without a mark are judged first**, by the three points above and as if the marked ones were not there. Then the
marked ones are judged in the same way, in document order. So a marked joint holds a link only where the joints judged before it
leave its two links apart, and every valid cut can be had: mark the joints that are to close loops, and no others. The value is
`true`, `false`, `1` or `0` in any letter case, and blank counts as false. One of three things becomes of a mark that is true:

| The marked joint | What happens |
|---|---|
| closes a loop | nothing is reported, and `closes_loop` is set |
| is in no loop, or another marked joint has cut its loop already | it is read as an ordinary joint, with one `extension_ignored` warning at the mark; the model is whole and keeps every claim |
| cannot be left open together with the other joints, as where no other joint could hold its child link | the same as in the second row, and the loop is cut elsewhere |

In the last case the robot would come apart if the loop were cut there all the same, or a joint would have to be turned round.
The links are then [cut anew](#where-the-order-leaves-a-joint-over), where a marked joint holds a link only if no joint
without a mark leads on, and among the marked ones those come first whose link no joint without a mark leads to from outside
its ring. The tree starts from a link that leads to all others, and of several the first in the document, but these come before
the rest:

- a link that leads to all others without a marked joint to a link whose ring a joint without a mark leads to from outside;
- among those, or else among all, a link whose own ring no joint without a mark leads to from outside.

A mark is only passed over if no cut honors all of them, where a cut honors them if no joint without a mark closes a loop that
a marked one could close. The robot is the same wherever it is cut. To choose the place, mark a joint of the loop whose child
link another joint leads to as well. Where the reader refuses a document, it says nothing of marks that cut no loop.

##### What arrives with a loop

**What arrives:** `on_joint` gets the joints that hold a link first and then those that close a loop, both in document order. The
latter have `closes_loop` set, and are otherwise like any other joint, with their limits, their dynamics and their `authored`
pose. After the floating roots and before `finish`, `on_loop` gets one `loop_constraint` for each of them, in the same order. In
a loaded model these are `loops`, and `kind` is `structure::closed_chain`.

| Member | What it holds |
|---|---|
| `joint` | the name of the joint that closes the loop |
| `parent`, `child` | the two links, as in the record of that joint; `parent` may be `world` |
| `kind` | `fixed` for a fixed joint, `hinge` for a revolute or continuous one, `slider` for a prismatic one, `ball` for a ball joint |
| `axis` | that of the joint, in the frame of the joint; zero for a fixed or ball joint |
| `parent_offset` | the place of the joint in the [frame of the records](#the-frame-a-record-is-expressed-in) of `parent`, which is the `origin` of the joint |
| `child_offset` | the place of the joint in the frame of the records of `child`, which is the `offset` of the joint's [frame](#frames) |

**For a consumer:** build the tree from the joints without `closes_loop`. While every joint is at zero, `parent_offset` from the
one link and `child_offset` from the other lead to one place. In the example they are 0 0 2 from `right` and 1 0 0 from
`top`. Then let your solver keep the two places together, but for the motion that `kind` allows about or along `axis`. Without
that, the robot comes apart there as soon as it moves. The [engine guide](engine-guide.md#where-a-loop-was-cut) has a sink that
does the first part.

On the command line `meios tree` and `meios info` [show where each loop was cut](#sdf-on-the-command-line).

**Loops are not written to URDF**, which has no syntax for them: a closing joint would give a link a second parent there. The
functions `flatten`, `bundle_to_folder` and `bundle_to_zip`, and `urdf_writer`, refuse the model with an `unwritable_model` error
at each closing joint, and write nothing. The verbs of the command line refuse [every SDF file](#sdf-on-the-command-line).

#### The axis

`joint::axis` is a **unit vector in the frame of the joint**, so a sink that turns it by the `origin` of the joint has it in the
frame of the parent link's records, as for URDF. Without `expressed_in`, or with a blank one, the document writes it in that
frame already. With one, `<xyz>` is written in the frame of that name, and meios turns it. `expressed_in` follows the rules of
[`relative_to`](#the-frame-a-pose-is-measured-in) for names, and makes no cycle, since nothing is measured in an axis. The
numbers as written and the name are in no record.

**An axis is normalized, which the [URDF profile](urdf-profile.md) does not do.** SDF calls it a unit vector, and files round
its numbers. Only the direction counts, so `0 0 2` is 0 0 1, and any length but zero will do.

**No axis is guessed.** The specification gives an `<xyz>` that is left out the default 0 0 1, but an author who forgot the axis
did not choose that one. So a joint that moves is refused without it. **An axis of zeros refuses as well**, with `zero_axis`: no
direction can be made of it. In URDF the same code is a warning, and the zero vector arrives.

#### Limits

`limits` is set for every joint that moves, with or without a `<limit>`. Positions are in radians for a joint that turns and
in meters for one that slides.

| The document has | The bound arrives as | Its flag, such as `lower_defaulted` |
|---|---|---|
| nothing, or a blank element | infinity, negative for `lower` | true |
| a number, or an infinity such as `inf` or `-inf` | what is written | false |
| an `<effort>` or a `<velocity>` below 0, `-inf` included | infinity | false |
| `nan`, a number too large for a double such as 1e999, or a text that is no number | nothing: the document is refused with `invalid_number` | |

**So look at the flag to tell a bound nobody wrote from one written as `inf`.** The value is the same.

**A negative `<effort>` means no limit**, as the specification says. **A negative `<velocity>` means the same here.** This is a
decision of this profile: the specification does not say it of the velocity, but its versions 1.8 and 1.9 have -1 as the default
of both, and a joint cannot keep below a negative speed. libsdformat reads both this way.

**The position limits arrive as written, sensible or not.** `lower` may equal `upper` or lie above it, without a diagnostic. A
`<limit>` on a continuous joint is kept too, though its kind says that the position limits do not hold.

#### Dynamics

`dyn` is set if a `<dynamics>` is written, an empty one included, and a term left out of it is 0, as the specification says.
Beside `damping` and `friction` it has the two terms of a spring: `spring_stiffness`, and `spring_reference`, the position the
spring pulls to. All four have to be finite. URDF has no such spring, so [writing a joint with one](troubleshooting.md) to URDF
is refused.

#### Mimic

A `<mimic>` in the `<axis>` makes the joint follow another one, its leader:

```xml
<mimic joint="left_finger">
  <multiplier>2</multiplier>
  <offset>0.5</offset>
  <reference>0.25</reference>
</mimic>
```

The specification puts the follower at `multiplier * (leader - reference) + offset`. The record `joint::couple` has the name of the
leader, a `multiplier` and an `offset`, as for URDF, and **the reference is folded into the offset**, which arrives as
`offset - multiplier * reference`. In the example that is 0. So a sink that puts the follower at `multiplier * leader + offset`
puts it where the document does. The reference and the offset as written are in no record. Without a `<reference>`, or
with one of 0, the offset arrives as written.

**A `<multiplier>`, `<offset>` or `<reference>` that is missing or blank is 1, 0 or 0.** The specification gives these defaults and
marks the three as required all the same, so to fill them in is a decision of this profile. A `<mimic>` that names only its
leader then means what its author will expect: both joints move alike.

**The leader has to be a joint that moves**: another revolute, continuous or prismatic joint of the model, which may come later
in the document. Otherwise the document is refused with `dangling_mimic`, since the follower would have nothing to follow. A
link or a named frame of that name is no joint. White space around the name does not count.

**A second axis is refused.** The attribute `axis` says which axis of the leader is meant, and `axis2` is that of a joint with two,
which is [not read](#joints). Blank and `axis` are the same. Any other word is refused as well.

**A leader may follow another joint itself, and joints that follow each other are not judged.** Each record names its own
leader and no more, so if you go from one to the next, look out for a ring. URDF documents can hold one too.

A `<mimic>` in the `<axis>` of a fixed or ball joint, or in an `<axis2>`, is part of
[what that joint has no use for](#joints), and is not judged.

### The frame a record is expressed in

SDF measures the visuals of a link in the link, and places the link itself wherever its author likes. In URDF a link has no
place of its own: its frame is that of the joint that holds it. **meios delivers what URDF consumers have.** With `F(L)` for
the frame that everything of the link L is expressed in:

- If a joint holds L, `F(L)` is the frame of that joint. If none does, it is the frame of L itself.
- `joint::origin` is the place of the joint in `F` of its parent link. `F` of the link `world` is the frame of the world.
- `origin` of an inertial, a visual or a collision is its place in `F` of its link.
- `offset` of a frame record is the place of that frame in `F` of its `body`.

So a sink that composes the origins along the joints, as it does for URDF, puts everything where the document has it, and
needs to know nothing of SDF. Where the joint stands in the place of its child link, as it does without a `<pose>`, the
origins of the child pass through as written.

For example, with the parent link at 0 0 1 and the child link at 0 0 10 in the model:

```xml
<link name="base"><pose>0 0 1 0 0 0</pose></link>
<link name="arm">
  <pose>0 0 10 0 0 0</pose>
  <visual name="shell"><geometry><box><size>1 1 1</size></box></geometry></visual>
</link>
<frame name="grip" attached_to="arm"><pose>1 0 0 0 0 0</pose></frame>
<joint name="elbow" type="fixed">
  <pose>0 1 0 0 0 0</pose>
  <parent>base</parent>
  <child>grip</child>
</joint>
```

The pose of the joint is measured in its child, `grip`, so the joint stands at 1 1 10 in the model. Its `origin` is 1 1 9, in
the frame of `base`; its `child` is `arm`, and its `authored` holds 0 1 0. The visual stands in the place of the link, so its
`origin` is -1 -1 0, in the frame of the joint. That is also the `offset` of the frame record of `arm`.

**A pose in an extension is text, and is not moved.** It is measured where the specification says:

| `<pose>` of | In the owner | Without `relative_to` it is measured in |
|---|---|---|
| a sensor, a light, a projector, an audio source or a particle emitter | link | the SDF frame of the link |
| a visual or a collision that was left out | link | the SDF frame of the link |
| a sensor | joint | the frame of the joint |
| a camera inside a sensor | link or joint | the sensor |

With a `relative_to`, it is measured in the frame of that name. The SDF frame of a link, and every other frame of the model,
has a frame record, and its `offset` leads into the frame the records of its `body` use. So **compose the `offset` of the link's
frame record with the pose of a sensor** to have its place among the visuals of that link. If a joint with a `<pose>` holds
the link, leaving this out misplaces the sensor. A sensor in a joint whose pose has no `relative_to` needs no such step: the
frame of the joint is the one that the records of its child link are expressed in. What a `<pose>` in foreign content is
measured in is for its author to say.

### Named frames

A `<frame>` moves with what `attached_to` names: a link, a joint, which moves with its child, another `<frame>`, or
`__model__`. Without `attached_to`, or with a blank one, it is attached to the model, which moves with its canonical link.
So **every attachment leads to one link**, and that link is the `body` of the record. The name in `attached_to` itself is in
no record.

**`attached_to` and `relative_to` are independent.** The first says what the frame moves with, the second what its `<pose>`
is measured in. Only where `relative_to` is absent or blank is the pose measured in the frame that `attached_to` names. A
frame without a `<pose>` stands where that one does.

The frame named may come later in the document. What a frame may be attached to, how names are compared, and what happens
to a name that is not there or to a cycle is the same as for a pose, and follows here.

### The frame a pose is measured in

| Pose of | Without `relative_to` | `relative_to` may name |
|---|---|---|
| a link | the model | any link, joint or named frame of the model, or `__model__` |
| a joint | its child as `<child>` names it, a named frame included | the same |
| a named frame | what it is [attached to](#named-frames), which is the model if nothing is written | the same |
| a visual or a collision | its link | the same |
| an inertial | its link | nothing |
| the model | the world | nothing |

The frame named may come later in the document, and may itself be measured in another one. `origin` is always in the
[frame of the records of its link](#the-frame-a-record-is-expressed-in), wherever the pose was measured, and `authored` keeps the numbers and the name as written.
A blank `relative_to` counts as not written.

**Any other name is refused** with `unknown_frame`, at the attribute, in an `attached_to` as in a `relative_to`, and at the element
in a `<parent>` or `<child>`. `world` is such a name, except in a [`<parent>`](#a-robot-joined-to-the-world), and so are the name
of the model itself and that of a visual or a collision. No default takes the place of a missing frame.

**Names are compared by their bytes**, after the XML references in them are decoded: `Tool` and `tool` are two names, and
so are an `é` written as one character and one written as an `e` with an accent. White space around a reference does not
count, but white space around the name of a link, a joint or a frame belongs to the name. So nothing can refer to one with such a
name.

**Poses that are measured in each other are refused** with `frame_cycle`, as is a link, a joint or a frame measured in
itself, and so are frames and joints attached to each other. Each cycle gives one error, at the member that stands last in the document, and names
up to eight of its members. The error is at the `relative_to` of that member, or at its `attached_to` where that takes the
place of a `relative_to`. A joint is attached to its child, and measured in it by default, and no attribute says so: there the
error is at the element `<child>`. So a link that is measured in the joint that holds it, where that joint has no
`relative_to`, is reported at the `<child>` if the joint comes later, and at the `relative_to` of the link if the link does.
What is only measured in a member, or attached to one, gets no error of its own.

A place that is too far away for a number is refused with `malformed_pose`, at the pose that leads there.

### Links that nothing holds

A link that no joint holds moves freely, and so does the tree that hangs on it. **Each such link gives one `floating_root` record
through `on_floating_root`**, in document order, after the extensions. A joint that [closes a loop](#loops) holds none, so every
model has one at least, unless [the world holds](#a-robot-joined-to-the-world) all of its trees. A link that a joint holds gives
none, whether the world or another link holds it, and neither does the link `world` that meios adds. The link
itself still arrives through `on_link`, like any other.

| Member | What it holds |
|---|---|
| `link` | the name of the link |
| `initial` | the place of the link in the world: the pose of the model, in it the frame the pose is measured in, and in it the pose of the link |
| `authored` | the pose of the link as written, with its line, or nothing if none is written |
| `origin_loc` | the line of the `<link>` |

`initial` is where the body starts, and the pose of the model is in it, as it is in the `origin` of a joint on the world. Where
neither the model nor a frame in between has a pose, the angles of the document pass on unchanged, in radians. **A
sink that starts from the world and from each `initial`, and composes the origins along the joints, has the whole scene.** Several
free links in one model stand beside each other as the document has them.

A place that is too far away for a number is refused with `malformed_pose`, at the pose of the link, or at the link if it has
none. That holds also where only the pose of the model takes it that far.

**A sink without `on_floating_root` is told so**, by one `undelivered_data` record without a line. It is a warning if a place is
lost: if a floating root stands anywhere but at the origin of the world without a turn, or if there are several. It is at
`level::info` for a single one that stands there, where such a sink puts it anyway. Neither withdraws a claim.

## What becomes of the rest

| Content | Diagnostic | Delivered | Costs `parsed` |
|---|---|---|---|
| Valid SDF the reader does not model | `unsupported_element` warning | as an extension | yes |
| The same, writing only the specification's defaults, two elements of a link aside | none | no | no |
| A visual or collision with another shape, or with a `<submesh>` | `unsupported_element` warning | whole, as an extension of its link | yes |
| A sensor | none | as an extension of its link or joint | no |
| An element or attribute with a prefix bound to a namespace | none | as an extension | no |
| An unknown name in a part that is read | `unknown_element` or `unknown_attribute` warning | no | yes |
| An unknown name in a sensor or in valid SDF that is not modeled | the same warning | with the tree it stands in | yes |
| A name whose prefix is bound to nothing, or that is malformed | `unbound_prefix` warning | no | yes |
| xacro left in the document | `unknown_element` or `unknown_attribute` warning | no | yes |
| A default namespace, `xmlns="..."` | `extension_ignored` warning | the content is read as if it were not there | no |
| A [loop mark](#the-author-decides-where-a-loop-is-cut) that cuts no loop | `extension_ignored` warning | no | no |
| A tree nested deeper than 128 levels | `foreign_element_dropped` warning | no | no by itself |
| A `<plugin>` | `plugin_refused` error, or `plugin_dropped` warning if you [lower it](#settings) | no | by the error only |
| Text directly in an element that holds other elements | none | no | no |

`parsed` is the claim that everything in the document was read. A warning in this table never refuses a
document, and no setting silences it.

**Valid SDF that is not modeled gets one warning for the whole element**, for example `<gravity>false</gravity>`,
`<self_collide>`, `<velocity_decay>`, `<light>`, `<density>`, `<ambient>`, `<torsional>`, `<bounce>` and
`<contact>`. The attribute `optimization` of a mesh is treated the same way and arrives as an attribute extension. All
have an empty namespace.

**An element that only writes defaults is silent**, since `<gravity>true</gravity>` says no more than leaving
it out. This holds when everything inside it is a default too. An element that may stand any number of times,
such as the `<light>` of a link, says something by standing there and is never silent.

**`<self_collide>` and `<enable_wind>` on a link are never silent.** The specification lets them override the
elements of the same names on the model, so `false` on a link says something where the model says `true`. Each
gets its warning and is delivered whatever its value, blank included, and whether or not the model writes one.
On the model itself a default is silent as elsewhere.

**A refused construct is not read halfway.** Where passing over an element would leave you with another robot
than the one described, the document is refused instead of warned about: a model fixed to the world, a link no
force moves, a joint of a type that no record holds, a gripper, a stored state, a nested or an included model.

### Where an extension belongs

| Content | `owner` | `name` | `path` |
|---|---|---|---|
| In `<sdf>` or in `<model>` | `robot` | empty | empty, or the element below it |
| In a `<joint>`: a sensor, or an axis the joint has no use for | `joint` | the joint's | empty, or the element below it, such as `parent` or `axis/limit` |
| In a `<frame>` | `frame` | the frame's | empty, or the element below it |
| In a `<link>`: a sensor, or a visual or collision that was left out | `link` | the link's | empty, or the element below it |
| In an `<inertial>` | `inertial` | the link's | empty, or the element below it |
| In a visual or collision that was read | `visual`, `collision` | the link's | such as `material` or `surface/friction` |

The `path` names the element that holds the content, below the owner, so a foreign attribute on the `<pose>`
of a link has the path `pose`. The anchor does not tell `<sdf>` from `<model>`. Its `index` counts only the
visuals or collisions that were read, so it is the position in the link's list.

### Sensors

Every type of sensor is delivered alike, as a tree of what the document says. Nothing in it is read as a
number, its `<pose>` is text and may be any pose, and no default is added. Unknown names are checked against
the tables of all sensor types and stay in the tree. An `<include>` is one such name there, and does not
refuse. The name and the `type` have to be written.

These are the defaults you should know when you read such a tree, from the specification:

| In the sensor | If it is not written |
|---|---|
| `<pose>` | zeros |
| `<always_on>`, `<visualize>`, `<enable_metrics>` | `false` |
| `<update_rate>` | 0, which means once per cycle of the simulation |
| `<topic>`, `<frame_id>` | none |

| In `<imu>` | If it is not written |
|---|---|
| `<enable_orientation>` | `true` |
| `<orientation_reference_frame><localization>` | `CUSTOM` |
| `<custom_rpy>` | 0 0 0 |
| `<grav_dir_x>` | 1 0 0 |
| `parent_frame` of these two | empty, which means the sensor's own frame |
| `type` of a `<noise>` | `none`, though the specification requires it |
| every number in a `<noise>` | 0 |

A sensor nested deeper than 128 levels is dropped with a `foreign_element_dropped` warning, and `parsed`
stands, as it does for such a tree in URDF. Look for the code if you rely on the sensors.

## Settings

`sdf_load_options`, for a load, and `sdf_context`, for the parser, both have these members. In the options each has the value named
first below; in a context you set every member yourself.

| Member | Value | What it does |
|---|---|---|
| `plugins` | `plugin_policy::refuse` | A `<plugin>` refuses the document with `plugin_refused`. |
| | `plugin_policy::drop` | Each one is left out with a `plugin_dropped` warning and the rest is read. |
| `strict` | `strictness::fail` | Four faults of the XML refuse the document. |
| | `strictness::warn` | They are warnings, and `parsed` is withdrawn. |
| | `strictness::skip` | They are not reported. `parsed` is withdrawn through `withheld`. |
| `on_missing` | `missing_asset::fail`, `warn`, `skip` | A mesh that is not there is an `unresolved_asset` error, a warning, or not reported. The parser delivers the model in all three cases, and a load [only at `warn` and `skip`](#a-refused-document-delivers-nothing). `deployment_complete` is withdrawn. |
| `package_roots` | directories, none by default | A load looks up `model://` and `package://` below each of them. For both, a mesh may lie in them. |

The members `on_missing`, `strict` and `package_roots` come from `common_load_options`, the base that `sdf_load_options` shares with
`urdf_load_options`. The two types do not convert to each other, and the URDF settings for topology, materials, xacro and YAML have
no counterpart here. A context has four members more: `sources`, `log`, `document` and `withheld`.

**`plugins` holds wherever a plugin stands**: in a model, a visual or a sensor, in valid SDF that is not modeled, and
also where the specification lists none, such as in a link or directly in `<sdf>`. A plugin names code to load, which
meios never does, so a robot that depends on one is not what the reader could give you. A dropped plugin is not
delivered as an extension either; a sensor or a visual arrives without it. Dropping one costs no claim. A
plugin inside foreign content, or inside an element the reader does not know, belongs to that content: it is
not judged, and arrives with it if that is delivered.

**`strict` lowers exactly four codes**: `duplicate_attribute`, `additional_root_element`, `trailing_content` and
`comment_interrupting`. At the lower settings the first of two equal attributes counts, and what follows the
first root element is ignored. Every other refusal on this page holds at every setting, a value that cannot be
read included.

**A comment inside a value changes its meaning at the lower settings.** `<mass>1<!-- c -->2</mass>` is refused by
default. At `warn` and `skip` the pieces are read as one value, and the mass is 12. A comment before or after
the whole value never matters.

## SDF on the command line

`meios` tells an SDF document by its root element, whatever the file is called, and no flag is needed. Take this
model, with two bodies that nothing holds:

```xml
<sdf version="1.12">
  <model name="cart_and_ball">
    <pose>2 0 0 0 0 0</pose>
    <link name="cart">
      <pose>0 0 0.1 0 0 0</pose>
    </link>
    <link name="pole">
      <pose relative_to="hinge">0 0 0.4 0 0 0</pose>
    </link>
    <joint name="hinge" type="revolute">
      <pose relative_to="cart">0 0 0.05 0 0 0</pose>
      <parent>cart</parent>
      <child>pole</child>
      <axis><xyz>0 1 0</xyz></axis>
    </joint>
    <link name="ball">
      <pose>0 1 0.2 0 0 0</pose>
    </link>
  </model>
</sdf>
```

**`tree` marks each [floating root](#links-that-nothing-holds)**, in `--dot` too, where the mark is in the label:

```console
$ meios tree cart.sdf
# 2 roots
cart (floating)
└─ [hinge: revolute] pole
ball (floating)
```

A tree that the world holds begins at `world`, which has no mark. A tree of more than 1000 levels is not drawn, in URDF
either: `tree` ends with an error, and `--dot` writes it.

**`info` says where each one starts**: its place in the world, then roll, pitch and yaw in radians.

```console
$ meios info cart.sdf
name: cart_and_ball
links: 3
joints: 1
materials: 0
total_dof: 1
independent_dof: 1
joint.revolute: 1
floating_root: cart at 2.0 0.0 0.1 rpy 0.0 -0.0 0.0
floating_root: ball at 2.0 1.0 0.2 rpy 0.0 -0.0 0.0
```

With `--format json` they are the member `floating_roots`, an array that is there also when it is empty. An entry is
`{"link":"ball","initial":{"xyz":[2.0,1.0,0.2],"rpy":[0.0,-0.0,0.0]}}`. For a URDF file there is neither the line nor the
member. The degrees of freedom are those of the joints, and a floating root adds none.

**`tree` and `info` show where each [loop](#loops) was cut.** This is Drake's
[four-bar linkage](../tests/fixtures/sdf/four_bar/four_bar.sdf), in which the joint `coupler_rocker` closes the loop:

```console
$ meios tree four_bar.sdf
world
└─ [world_ground_weld: fixed] ground
   ├─ [world_driver: revolute] driver
   │  └─ [driver_coupler: revolute] coupler
   │     └─ [coupler_rocker: revolute] rocker (closes a loop)
   └─ [world_rocker: revolute] rocker
$ meios info four_bar.sdf
name: four_bar
links: 5
joints: 5
materials: 0
total_dof: 3
independent_dof: 3
joint.fixed: 1
joint.revolute: 4
loop: coupler_rocker (hinge) between coupler and rocker
```

`tree` draws a joint that closes a loop after the joints that hold a link, and draws nothing below it: the link it leads to
stands below the joint that holds it. `--dot` draws such a joint dotted and red. In `info` the word in brackets is the
[`kind`](#what-arrives-with-a-loop) of the loop. With `--format json` the loops are the member `loops`, after `floating_roots`,
an array that is there also when it is empty. An entry is
`{"joint":"coupler_rocker","kind":"hinge","parent":"coupler","child":"rocker"}`. For a URDF file there is no such line or member.

**The degrees of freedom count the joints of the tree alone**, while `joints` and the counts by kind have every joint. So
`total_dof` and `independent_dof` are not the mobility of the mechanism: how many of them the loops take away depends on the
geometry, and the four-bar has three and can move in one way.

The other verbs:

| Verb | With an SDF file |
|---|---|
| `validate` | reports by class, and answers with the lowest class it found: 0 for a sound model, 1 (malformed) for any error but these, 2 (connectivity) for a joint that gives a link a second parent and closes no loop. Loops and several roots are no fault, and a mesh that is not found is none either. A `--format` other than `text` or `json` is refused with 64. |
| `deps` | lists the mesh files of the visuals and collisions, and what these files need in turn as far as this build of `meios` has a scanner for them. It fails if one is not found. With a scanner, a file that a mesh names by a relative path, such as the `.mtl` of an OBJ, is found for certain only if the mesh itself is referenced as `model://` or `package://`: a mesh written as `meshes/a.obj` usually fails here even with `a.mtl` beside it ([when it does not](known-limitations.md)). |
| `resolve` | resolves a reference as if the SDF file had written it. |
| `args` | prints nothing, since SDF declares no arguments. |
| `flatten`, `bundle` | refuse the file with `unsupported_construct`, and write nothing. Both write URDF, and meios does not write an SDF model as URDF. |

**A file that names its own package needs `--package-path`**, with the directory above the package. For
`models/arm/model.sdf`, which names `model://arm/meshes/base.stl`:

```console
$ meios deps models/arm/model.sdf
models/arm/model.sdf:4:41: [error] (unresolved_asset) could not resolve asset 'model://arm/meshes/base.stl'
$ meios deps --package-path models models/arm/model.sdf
```

The second call prints the full path of the mesh. `info` and `tree` only warn of a mesh that is not found.

- **A `<plugin>` refuses the document**, and no flag drops it. Take it out of the file, or load the file in a program with
  [`plugin_policy::drop`](#settings).
- **The settings of xacro do nothing here.** `deps` warns of each `name:=value`, of `--eval` and of `--eval-policy`.
- A file whose XML is torn after its `<sdf>` is still an SDF document: the message begins with `sdf parse error`.

## Decisions of this profile

The specification leaves these open, or meios decides otherwise.

**Values with a default are still required where a wrong one would pass for a real robot.** The specification
gives a mass of 1, a unit tensor, a box of one meter and a sphere with a radius of one meter to documents that
leave them out. Nobody reading the result could tell such a value from a written one, so an `<inertial>` needs
its mass and all six components, and a shape its dimensions. Leaving out the whole `<inertial>` is fine: the
link then has no `body`, and nothing is logged.

**An impossible inertial is refused.** The mass must not be negative, and the tensor has to belong to some rigid
body, by the same tests and tolerance as in [URDF](urdf-profile.md#where-this-profile-decides-on-its-own-authority).
A mass of zero with a tensor of zeros marks a link without a body and passes.

**An element written twice where the specification allows it once is refused**, at the second one, in a sensor
too. Nothing says which of the two holds. The one exception is the `<camera>` of a sensor: a sensor of the type
`multicamera` holds one for each camera, so any number of them is delivered as written.

**Blank means not written.** This goes for the text of an element and for an attribute. A required value is then
missing, and an optional one is absent. So a blank `<static>`, `<kinematic>`, `placement_frame`, `canonical_link` or
`relative_to` passes. The exception is `auto` on an `<inertial>`: `auto=""` is refused, and only a value that reads as
false passes.

**A truth value is `true`, `false`, `1` or `0`, in any letter case.** `<static>`, `<kinematic>` and `auto` refuse
unless they read as false, so a misspelled `flase` refuses as well.

**The pose of a joint, an inertial, a visual or a collision arrives twice: computed in `origin` and as written in
`authored`.** So does that of a named frame, computed in `offset`. That of a model or a link arrives only as written, in its
[frame](#frames). `origin` holds the position and the
roll, pitch and yaw in radians, with the rotation Rz(yaw) · Ry(pitch) · Rx(roll). `authored` holds the numbers of the
document, as angles with their unit or as a quaternion. The document writes a quaternion with `w` last, and the
record has it first. A blank pose is the identity, in either rotation format, and is there in `authored`.

- Angles pass into `origin` as they are written, from degrees where the document says so, if the pose is measured in the
  place of the frame that `origin` is [expressed in](#the-frame-a-record-is-expressed-in).
- A quaternion need not be of unit length. It is normalized for `origin`, and stays as written in `authored`.
- Where `origin` cannot take the angles from the document, as with a quaternion, they are computed. At a pitch of a
  quarter turn only a combination of roll and yaw is determined, and yaw is then 0. So compare rotations, not angles.
- `degrees` is the unit of the angles, and a quaternion has none. The two together are refused, even for the
  identity.

**A model placed by one of its frames is refused.** A `placement_frame` that is not blank says that the pose of the model is
that of the frame it names. The reader reads the frame, but does not turn the pose round, so it does not pass over the
attribute either.

**The pose of a model and that of an inertial take no `relative_to`**, not even with zeros. On the pose of a model the code
is `unknown_frame`, at the attribute: the frames of a model are inside it, and none stands beside it that its own pose
could name. The specification gives the pose of an `<inertial>` no such attribute, so it gets an `unknown_attribute`
warning. If it names a frame, the document is refused as well, with `unsupported_construct` at the pose: read in the
frame of the link, the inertial would not be where its author put it.

A pose that cannot be read is `malformed_pose`, whatever is wrong with it. The pose of a visual or a collision that is
left out is delivered with it and not judged.

**A value in pieces is refused.** If an element, a processing instruction or a dropped plugin stands between two
pieces of a value, as in `<mass>1<sim:note/>2</mass>`, meios does not join them to 12. The code is
`invalid_number` for a number, `malformed_pose` for a pose, `unknown_frame` for an end of a joint and `malformed_asset_uri` for a mesh reference. A
`<static>` or `<kinematic>` in pieces does not read as false and is refused with `unsupported_construct`, and an
unread element with its value in pieces is not taken for a default. Text and CDATA with nothing between them are
one piece. In a tree delivered as an extension nothing is judged this way: its text is joined.

**A shape without a record leaves its whole visual or collision out.** These are `<capsule>`, `<cone>`,
`<ellipsoid>`, `<plane>`, `<heightmap>`, `<image>`, `<polyline>` and `<empty>`. A mesh that selects a `<submesh>` is
left out as well, because the whole mesh would be another shape. Two shapes in one `<geometry>` refuse.

**Numbers are kept as declared, sensible or not.** A negative friction, a negative radius and a color outside 0
to 1 arrive as written, and so do position limits the wrong way round. A negative [limit of effort or velocity](#limits) is the
exception. A `<diffuse>` of three numbers is a color with an alpha of 1.

**`<include>` refuses in every element the reader reads**, also where the specification does not list it. It
stands for a model in another file, which would be missing without a trace.

**Names must be there.** A model, a link, a joint, a frame, a visual, a collision and a sensor need one. Two visuals, two
collisions or two sensors of one link may not share one, and neither may two sensors of one joint. **The links, joints and
frames of a model have one set of names**, since a pose may name any of them, so a joint or a frame may not have the name of a
link. The name of the model lies outside that set, and a link, a joint or a frame may have it. Names are compared as exact
bytes, so `Base` and `base` differ, and a visual may have the name of a collision.

**A name the format reserves is refused**, on the same seven elements and at every setting, with
`reserved_frame_name`. These are `world`, every name of four characters or more that begins and ends with two
underscores, such as `__model__`, and every name with `::` in it, which separates the names of nested models. White
space around the name does not count here. The names inside a sensor, and in other content that is delivered and
not read, are not judged: a `<light>`, a `<projector>` or a `<camera>` named `world` arrives with that name,
though libsdformat refuses some of them.

**Text directly in an element that holds other elements is ignored without a report.** `<friction>0.5</friction>`
in a `<surface>` sets nothing and says nothing.

**`<auto_inertia_params>` may hold names of your own**, by its specification. The reader does not know them, so
each gives an `unknown_element` warning. The element is delivered whole all the same.

**Two attributes with one namespace and one local name are refused** at every setting with
`duplicate_expanded_attribute`, as in URDF. Nothing says which value was meant.

## Where meios and libsdformat differ

libsdformat is the reference implementation. This compares with its sources at the commit above, for a file loaded
with the default settings. It writes its warnings to the console and does not return them with the errors.

A CI job also compares what the two make of the joints, frames, poses, loops and floating roots of hand-written, generated and
public models. libsdformat does not say where a loop is cut, so the job takes the closing joints from meios. It checks by the
joints of libsdformat that the others form trees and that each closing joint lies within one, and compares its place as seen
from both links. Only hand-written models among them have loops. A difference it finds is judged by the specification, and meios
is not changed merely to agree.

| Subject | libsdformat | meios |
|---|---|---|
| A file of version 1.2 to 1.7 | is converted on loading | refused |
| A version it does not know | an error, but the content is still read as 1.12 | refused |
| A `<robot>` document | is converted from URDF | refused; read it with the URDF reader |
| `<sdf>` without a `<model>` | loads without an error | refused |
| An error in the document | often returned beside a model | nothing is delivered, except where only a mesh reference is at fault |
| `<include>` | the model is read and put in its place | refused |
| Joints | read and checked | read and resolved; the types `universal`, `revolute2`, `gearbox` and `screw` are refused |
| A joint that moves and has no `<axis>` | read, without an axis | refused |
| An `<axis>` without an `<xyz>` | the axis is 0 0 1 | refused |
| An axis that is not of unit length | normalized; one shorter than 1e-6 is an error, and one too long for its square becomes zero | normalized, whatever its length |
| `expressed_in` | read, and resolved when you ask for it | resolved in `joint::axis` |
| A `<limit>`, or a bound in it, that is not written | infinite | the same, with a flag that says so |
| A negative `<effort>` or `<velocity>` | infinite | the same |
| A blank `<lower>` or `<upper>`, or a blank number of a `<mimic>` | an error | counts as not written |
| An `<axis>` in a fixed or ball joint | read | delivered as an extension, with a warning, unless it only writes defaults |
| An `<axis2>` in a joint of a type with one axis | read | delivered as an extension, with a warning |
| `<mimic>` | read, with the reference beside the offset | read, with the reference folded into the offset |
| A `<mimic>` of itself, of an unknown or a fixed joint, or of a second axis that is not there | an error | refused |
| Joints that follow each other | read | the same |
| The type of a joint in another letter case, such as `Fixed` or `Revolute` | read | refused |
| A joint that closes a loop | read, like any other joint | read, with `closes_loop` set and a loop constraint beside it |
| A joint that gives a link a second parent and closes no loop | read | refused |
| A joint whose parent is `world` | read, and no link stands for the world | read, with a link `world` added |
| What a child link holds | measured in the link | expressed in the frame of the joint that holds it, as in URDF |
| Named frames | read and checked; a pose is resolved when you ask for it | the same, and resolved in `body` and `offset` |
| `relative_to` | read, and resolved when you ask for it | resolved in `origin` and `offset` |
| The pose of a model or a link | read, and composed with others when you ask for it | arrives as written in its frame record, and composed in a floating root or a joint on the world |
| Poses that together lead to a place too far away for a number | read | refused |
| A `canonical_link` that names something else than a link | read, if it is a frame of the model | refused |
| The pose of an inertial, visual or collision | read | the same, and resolved in `origin` |
| A quaternion that is not of unit length | used as written, which can misplace what is resolved through it | normalized for `origin` |
| Worlds, actors, nested models, `<static>` | read | refused |
| A value that is left out and has a default, such as `<mass>`, `<size>` or `<mu>` | the default, without a report | refused in an inertial or a shape, otherwise empty; the scale of a mesh is 1 1 1 |
| A missing name or sensor type, or a required value that is blank | an error, and no model | refused |
| A link without an `<inertial>` | gets the default one | has none |
| `<inertial auto="true">` | computed from the collisions | refused |
| An element written twice where one is allowed | the first one counts, without a report; a second `<model>` in `<sdf>` is an error | refused |
| Two shapes in one `<geometry>` | one is taken, without a report | refused |
| Text after a number, as in `1.5kg`, or a fourth number in a `<size>` | ignored without a report | refused |
| `inf` or `nan` as a number | read | refused, except `inf` as a limit of a joint |
| A processing instruction inside an element | an error, though XML allows one there | passed over, unless it splits a value |
| A value with a comment or an element inside it | the part before it, without a report | refused; a comment only if you do not [lower it](#settings) |
| A negative `<mu>`, `<mu2>`, `<friction>` or `<friction2>`, or a color outside 0 to 1 | an error, and no model | kept as declared |
| A dimension of zero or below | replaced by a default size, with a warning | kept as declared |
| A `<diffuse>` of three numbers | read with an alpha of 1 | the same |
| A mesh file | not looked for unless you ask | resolved, and reported if it is not there |
| A reserved name, or one with `::` in it, in content meios delivers without reading it, such as a `<light>` | an error | delivered as written |
| An unknown element without a prefix | copied with a warning | dropped with a warning, or kept in the tree of a sensor or of valid SDF that is not modeled |
| An unknown attribute without a prefix | dropped with a warning | the same as an unknown element |
| Content with a prefix | copied without a report | delivered under its namespace, or dropped with a warning if the prefix is bound to none |
| A `<plugin>` | given to the program as data; nothing is loaded | refused, or dropped if you say so |
| Names of visuals and collisions | kept | checked, then lost |

## Rules

*Refuse* means an error at a line of the document and no call to the sink. *Drop* means one warning at a line and
the rest of the model; most of what is dropped from the records is delivered as an extension, as
[above](#what-becomes-of-the-rest). *Accept* means no diagnostic. The records that say what
[a sink has no callback for](#calling-the-reader) depend on the sink and not on the document, and are not counted here.

| Element | Construct | Verdict | Diagnostic code | Rule id |
|---|---|---|---|---|
| any | text that is not well-formed XML, or a reference to a character XML 1.0 forbids | refuse | `xml_parse_error` | `rule:xml-well-formed` |
| root | another root element than `<sdf>` | refuse | `unexpected_root` | `rule:root-element` |
| `<sdf>` | a `version` other than 1.8 to 1.12, or none | refuse | `unsupported_version` | `rule:version` |
| root | a second root element | refuse at `strictness::fail` | `additional_root_element` | `rule:single-root` |
| root | text after the root element | refuse at `strictness::fail` | `trailing_content` | `rule:trailing-text` |
| any | an attribute written twice | refuse at `strictness::fail` | `duplicate_attribute` | `rule:attribute-once` |
| any | a comment between two pieces of a text | refuse at `strictness::fail` | `comment_interrupting` | `rule:comment-in-a-value` |
| any read | a value something other than a comment splits | refuse | `invalid_number`, `malformed_pose`, `unknown_frame`, `malformed_asset_uri` | `rule:value-in-one-piece` |
| any | two attributes with one namespace and one local name | refuse | `duplicate_expanded_attribute` | `rule:expanded-attribute-once` |
| `<sdf>` | no `<model>` | refuse | `missing_required_field` | `rule:model-required` |
| `<model>` | no `<link>` | refuse | `no_links` | `rule:links-required` |
| `<model>`, `<link>`, `<joint>`, `<frame>`, `<visual>`, `<collision>`, `<sensor>` | a name that is missing or blank | refuse | `empty_name` | `rule:names-required` |
| `<link>`, `<joint>`, `<frame>`, `<visual>`, `<collision>`, `<sensor>` | a name another one of the same kind and parent has, or that two of a link, a joint and a frame share | refuse | `duplicate_name` | `rule:names-unique` |
| `<model>`, `<link>`, `<joint>`, `<frame>`, `<visual>`, `<collision>`, `<sensor>` | a name the format reserves, or one with `::` in it | refuse | `reserved_frame_name` | `rule:reserved-names-refused` |
| `<sensor>` | a `type` that is missing or blank | refuse | `missing_required_field` | `rule:sensor-type-required` |
| any | an element written twice where it may stand once, a `<camera>` in a sensor aside | refuse | `unsupported_construct` | `rule:written-twice` |
| any read | `<include>` | refuse | `unsupported_construct` | `rule:include-refused` |
| `<model>` | a `<model>` in it | refuse | `unsupported_construct` | `rule:nested-model-refused` |
| `<sdf>` | `<world>` | refuse | `unsupported_construct` | `rule:world-refused` |
| `<sdf>` | `<actor>` | refuse | `unsupported_construct` | `rule:actor-refused` |
| `<model>` | `<gripper>` | refuse | `unsupported_construct` | `rule:gripper-refused` |
| `<model>` | `<model_state>` | refuse | `unsupported_construct` | `rule:model-state-refused` |
| `<model>` | a `<static>` that is not false or blank | refuse | `unsupported_construct` | `rule:static-refused` |
| `<link>` | a `<kinematic>` that is not false or blank | refuse | `unsupported_construct` | `rule:kinematic-refused` |
| `<model>` | a `placement_frame` that is not blank | refuse | `unsupported_construct` | `rule:placement-frame-refused` |
| `<model>` | a `<joint>` of the type `fixed`, `ball`, `revolute`, `continuous` or `prismatic` | accept, as a joint record and a frame record | — | `rule:joint-delivered` |
| `<joint>` | a `type` that is missing or blank, or one the format does not have | refuse | `missing_joint_type`, `unknown_joint_type` | `rule:joint-type` |
| `<joint>` | the type `universal`, `revolute2`, `gearbox` or `screw` | refuse | `unsupported_construct` | `rule:joint-type-refused` |
| `<joint>` | an `<axis>` in a fixed or ball joint, one that only writes defaults aside | drop | `unsupported_element` | `rule:joint-axis-unused` |
| `<joint>` | an `<axis2>` in a joint of a type that is read, one that only writes defaults aside | drop | `unsupported_element` | `rule:axis2-unused` |
| `<joint>` | a type that moves, without an `<axis>` or without an `<xyz>` in it | refuse | `missing_axis` | `rule:axis-required` |
| `<axis>` | an `<xyz>` of zeros | refuse | `zero_axis` | `rule:axis-zero` |
| `<axis>` | an `<xyz>`, also one expressed in another frame of the model | accept, as a unit vector in the frame of the joint | — | `rule:axis-delivered` |
| `<axis>` | a `<mimic>` of a joint that moves | accept, with the reference folded into the offset | — | `rule:mimic-delivered` |
| `<mimic>` | a missing or blank `<multiplier>`, `<offset>` or `<reference>` | accept, as 1, 0 or 0 | — | `rule:mimic-defaults` |
| `<mimic>` | a `joint` that is missing or blank, or names no joint of the model, the joint itself, or one that is fixed or a ball | refuse | `dangling_mimic` | `rule:mimic-leader` |
| `<mimic>` | an `axis` other than `axis` | refuse | `unsupported_construct` | `rule:mimic-second-axis` |
| `<axis>` | `<dynamics>`, with or without a spring | accept | — | `rule:springs-delivered` |
| `<axis>` | no `<limit>`, or a bound in it that is missing or blank | accept, as an infinite bound with its flag | — | `rule:limits-infinite` |
| `<limit>` | an `<effort>` or a `<velocity>` below 0 | accept, as an infinite bound without the flag | — | `rule:limits-negative` |
| `<limit>` | any other bound, an infinite one or a `<lower>` above the `<upper>` included | accept as written | — | `rule:limits-as-written` |
| `<limit>` | a bound that is `nan`, too large for a number, or no number | refuse | `invalid_number` | `rule:limit-readable` |
| `<limit>` | a `<stiffness>` or a `<dissipation>` that is not the default | drop | `unsupported_element` | `rule:limit-spring-unread` |
| `<joint>` | `<sensor>` | deliver as an extension | — | `rule:joint-sensor` |
| `<joint>` | a missing or blank `<parent>` or `<child>`, or both ends on one link | refuse | `missing_required_field`, `unsupported_construct` | `rule:joint-ends` |
| `<child>` | `world` | refuse | `unsupported_construct` | `rule:joint-child-world` |
| `<parent>` | `world` | accept, with the pose of the model in the origin of the joint | — | `rule:joint-parent-world` |
| `<model>` | one joint or more whose parent is `world` | accept, and add one empty link `world` after the others | — | `rule:world-link` |
| `<joint>` | the joints that hold a link join its two ends without it, two joints from the world into one tree included | accept, as a joint that closes a loop and a loop constraint | — | `rule:joint-loop` |
| `<joint>` | another joint holds its child link, and no cut makes it close a loop | refuse | `multiple_parents` | `rule:joint-second-parent` |
| `<joint>` | a `<must_be_loop_joint>` that is true, in a loop that is not cut yet | accept, and cut the loop at this joint | — | `rule:loop-mark` |
| `<joint>` | one in no loop, in one that another marked joint has cut, or on a joint that its link cannot do without | ignore and warn | `extension_ignored` | `rule:loop-mark-without-effect` |
| `<simbody>` | a `<must_be_loop_joint>` that is neither true nor false | refuse | `unsupported_construct` | `rule:loop-mark-readable` |
| `<model>` | `<frame>`, attached to a link, to a joint, to another frame or to the model | accept, as a frame record | — | `rule:frame-delivered` |
| `<inertial>` | an `auto` that is not false, a blank one included | refuse | `unsupported_construct` | `rule:auto-inertia-refused` |
| `<pose>` | the pose of a model, a link, a joint, a frame, an inertial, a visual or a collision, in either format and either unit, also measured in a link, a joint or a frame of the model | accept, as written, and resolved in joints, the parts of a link and named frames | — | `rule:pose-delivered` |
| `<pose>`, `<frame>`, `<joint>` | a `relative_to`, an `attached_to`, an `expressed_in`, a `<parent>` or a `<child>` that names no link, no joint, no frame and not `__model__`, or a `relative_to` that names anything on the pose of a model | refuse | `unknown_frame` | `rule:frame-known` |
| `<pose>`, `<frame>`, `<joint>` | a link, a joint or a frame measured in itself, or a joint or a frame attached to itself, directly or by way of others | refuse | `frame_cycle` | `rule:frame-cycle` |
| `<model>` | a `canonical_link` | accept, or refuse if it names no link of the model | `unknown_frame` | `rule:canonical-link` |
| `<link>` | no joint holds it | accept, as a floating root at its place in the world | — | `rule:free-root` |
| `<pose>` | a wrong count of numbers, a number that cannot be read, a quaternion of zeros or one in degrees, an unknown `rotation_format` or `degrees`, or a place too far away for a number | refuse | `malformed_pose` | `rule:pose-readable` |
| any but foreign content | `<plugin>` | refuse, or drop with `plugin_dropped` | `plugin_refused` | `rule:plugin-refused` |
| `<link>` | no `<inertial>` | accept, and leave `body` empty | — | `rule:inertial-optional` |
| `<inertial>` | a missing or blank `<mass>`, `<inertia>` or component | refuse | `missing_required_field` | `rule:inertial-whole` |
| `<inertial>` | a negative mass, or a tensor no rigid body has | refuse | `invalid_mass`, `invalid_inertia` | `rule:inertial-physical` |
| `<visual>`, `<collision>` | no `<geometry>`, or one without a shape | refuse | `missing_geometry` | `rule:geometry-required` |
| `<geometry>` | two different shapes | refuse | `unsupported_construct` | `rule:one-shape` |
| `<box>`, `<sphere>`, `<cylinder>` | a missing or blank dimension | refuse | `missing_required_field` | `rule:dimensions-required` |
| `<box>`, `<sphere>`, `<cylinder>` | a dimension of zero or below | accept as written | — | `rule:dimensions-as-declared` |
| `<mesh>` | a missing or blank `<uri>` | refuse | `missing_required_field` | `rule:mesh-uri-required` |
| `<mesh>` | a file that is not there | deliver without a resolved path, graded by `on_missing` | `unresolved_asset` | `rule:mesh-found` |
| any read | a wrong count of numbers | refuse | `vector_arity` | `rule:number-count` |
| any read | text that is not a finite number, the limits of a joint aside | refuse | `invalid_number` | `rule:number-readable` |
| any read | a valid element that is not modeled | drop | `unsupported_element` | `rule:unread-element` |
| `<mesh>` | `optimization` | drop | `unsupported_element` | `rule:unread-attribute` |
| `<visual>`, `<collision>` | a shape without a record | drop | `unsupported_element` | `rule:shape-without-record` |
| `<mesh>` | `<submesh>` | drop the visual or collision | `unsupported_element` | `rule:submesh` |
| any read | an unknown element | drop | `unknown_element` | `rule:unknown-element` |
| any read | an unknown attribute | drop | `unknown_attribute` | `rule:unknown-attribute` |
| `<sensor>`, any not modeled | an unknown name in it | keep in the tree and warn | `unknown_element`, `unknown_attribute` | `rule:unknown-name-in-a-sensor` |
| any | a default namespace | ignore and warn | `extension_ignored` | `rule:default-namespace-ignored` |
| any but foreign content | a name with an unbound prefix, or a malformed one | drop | `unbound_prefix` | `rule:unbound-prefix` |
| any | xacro elements and attributes | drop | `unknown_element`, `unknown_attribute` | `rule:xacro-not-expanded` |
| any | a tree nested deeper than 128 levels | drop whole | `foreign_element_dropped` | `rule:deep-tree-dropped` |
| any not modeled | an element that only writes defaults | accept | — | `rule:defaults-are-silent` |
| `<link>` | `<self_collide>` or `<enable_wind>`, whatever its value | drop | `unsupported_element` | `rule:link-overrides-model` |
| any read | text directly in an element that holds other elements | accept and ignore | — | `rule:loose-text-ignored` |
| `<link>` | `<sensor>` | deliver as an extension | — | `rule:sensor-delivered` |
| any read | an element or attribute in another namespace | deliver as an extension | — | `rule:foreign-content-delivered` |
| `<ode>`, `<bullet>` | friction values, negative ones included | accept as written | — | `rule:friction-as-declared` |
| `<material>` | a `<diffuse>` of four numbers, or of three with an alpha of 1 | accept | — | `rule:diffuse-color` |

A mesh reference can also be refused by itself, while the model arrives: with `malformed_asset_uri`,
`unsupported_uri_scheme`, `unsupported_uri_authority`, `uncontained_asset`, or `lfs_pointer_asset` for a file that
is only a Git LFS pointer. If the lookup of a package path fails in a source layer and no lower layer answers, the
reference is refused with an `unresolved_asset` error, whatever `on_missing` says. These and the way a file is found
are the same as for URDF, and [asset resolution](asset-resolution.md#rules) has their rules.

The claims you compute with `claims_from` are about a document that was delivered. For a refused one, go by the
error. Most refusals withdraw `parsed`, but a split `<uri>` carries an asset code and withdraws
`deployment_complete` instead, `multiple_parents` withdraws `topology_valid`, and `zero_axis`, a
warning in URDF, withdraws nothing.
