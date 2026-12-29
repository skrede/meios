# The SDF profile: what meios reads and what it refuses

This page is the contract of the SDF reader. It says which parts of an SDF document become part of the
robot, what happens to the rest, and which diagnostic code each refusal and each warning carries, so you
can branch on the code and not on the message text. The [rules](#rules) are in a table at the end, and a
test holds that table to what the reader does.

The reader takes one model: its links with their inertials, visuals, collisions, friction and sensors, each
inertial, visual and collision at its place in the link, its [named frames](#named-frames), and the poses of the model,
its links and its frames as they are written. A pose may be measured in
[any link or named frame of the model](#the-frame-a-pose-is-measured-in). **Joints are not read yet, and a document holding
one is refused.** So is one that includes another model or describes a world. Because joints are not read, a model
with several links arrives as that many separate links, with a [warning for each](#links-that-nothing-holds).

How a mesh reference is resolved belongs to [asset resolution](asset-resolution.md), and what an extension
holds to the [engine guide](engine-guide.md#extensions). Neither is repeated here.

## Calling the reader

You hand the parser the text, a context and a sink. Reading from a path is not offered here: read the file
yourself and give its path as `document`, which names it in diagnostics and is where relative mesh
references start.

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
    void on_joint(const meios::joint<double> &) {}
    void on_frame(const meios::frame<double> &item) { std::cout << "  frame " << item.name << " in " << item.body << '\n'; }
    void on_extension(const meios::extension &item) { std::cout << "  not read: " << item.local << '\n'; }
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

Link `meios::sdf`. The sink gets `on_robot`, then an `on_link` per link, then an `on_frame` for the model,
one per link and one per named frame, then an `on_extension` per extension, each in document order, then `finish`. The
reader calls neither `on_material` nor `on_joint`. `on_frame` and `on_extension` are optional: for a sink without one
of them, an `undelivered_data` record at `level::info`, without a line, says how many did not arrive.

**`package_roots` alone does not find a `model://` or `package://` mesh.** It only says which directories a
resolved path may lie in. What finds the file is a source in `sources`, such as the `directory_source`
above, as it is for the URDF parser. `meios::load` adds a source for each root itself; this parser does not.

### A refused document delivers nothing

The reader collects everything first and calls the sink only when nothing was refused, so a sink never
holds half a robot. The warnings of a refused document are written before the refusal is known. One may
therefore say that some content "is delivered as an extension" when nothing is delivered.

A faulty mesh reference is different. It is a fault of that asset and not of the document: the model
arrives without a resolved path for the mesh, also where the fault is logged as an error. Check both
`finish` and the error count, as the example does.

One read does not always name every fault. The stages run in this order, and the first one that refuses
ends the read:

1. The text is XML.
2. The four faults of the XML that [`strict`](#settings) grades, then attributes with one expanded name.
3. The root element and its version.
4. Refused constructs, repeats, names, plugins, and one shape per visual and collision.
5. Poses and values.
6. The names of frames: the canonical link, the `attached_to` of each named frame, and the `relative_to` of each pose.
7. What each named frame is attached to.
8. The place of each link and named frame in the model.
9. The place of each visual and collision in its link, and the `offset` of each frame.

Stages 4 to 9 go on after a fault and report every one they find. An unknown name ends the read at stage 6, so a cycle,
which stage 7 or 8 finds, is not reported beside it. A cycle of `attached_to` ends it at stage 7, and is not reported again
as a cycle of poses.

## Authority

The reader follows [SDFormat](http://sdformat.org/spec) 1.12, as published in the release `sdformat16_16.1.0`
(commit `d6fb685fb9b4ba8f8c8037bc72f95bbac9bfc3c5` of <https://github.com/gazebosim/sdformat>). Its table of
elements, attributes and defaults is generated from the specification files of that commit, and a fresh
generation is compared with it in CI.

It reads documents that declare version 1.8, 1.9, 1.10, 1.11 or 1.12, all by the rules of 1.12. In the part
read here, the later versions only add to the older ones. Any other version is refused, and so is a document
that declares none.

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
| `<frame>` in `<model>` | `name` | `frame::name` of its [frame](#frames); its line is in `frame::origin_loc` |
| the same | `attached_to`, the name of a link or named frame, or `__model__` | `frame::body`, the link it [leads to](#named-frames) |
| `<inertial>` | `<mass>`, and the six components of `<inertia>` | `link::body` |
| `<visual>`, `<collision>` | one shape | one entry each in `link::visuals`, `link::collisions` |
| `<box>` | `<size>` | `box::size` |
| `<sphere>` | `<radius>` | `sphere::radius` |
| `<cylinder>` | `<radius>`, `<length>` | `cylinder::radius`, `cylinder::length` |
| `<mesh>` | `<uri>`, `<scale>` | `mesh::filename`, `mesh::scale`; the file found is `mesh::resolved_path` |
| `<material>` in a visual | `<diffuse>` | the color of `visual::material_inline`, which has no name |
| `<friction>` in a collision's `<surface>` | in `<ode>`: `<mu>`, `<mu2>`, `<fdir1>`, `<slip1>`, `<slip2>` | `collision::surf`, member `ode` |
| the same | in `<bullet>`: `<friction>`, `<friction2>`, `<fdir1>`, `<rolling_friction>` | `collision::surf`, member `bullet` |
| `<pose>` of an inertial, visual or collision | position and rotation, in either format and either unit | `origin` of the record, in the frame of the link; the pose as written is in `authored`, with its line |
| `relative_to` of a `<pose>`, on a link, named frame, visual or collision | the name of a link or named frame, or `__model__` | `authored.relative_to`, without the white space around it; `origin` and `offset` are computed through it |
| `<pose>` of a link | the same | as written in `link::authored`, and in `frame::authored` of the link's [frame](#frames) |
| `<pose>` of a named frame | the same | `frame::offset`, computed; as written in `frame::authored` |
| `<pose>` of a model | the same | as written in `frame::authored` of the [frame `__model__`](#frames) |

**A value is the text of its element**, without the white space around it. A number is a decimal real,
with an exponent or a leading `+` if you like. It has to be finite, and a unit after it is not accepted.
Numbers arrive as written, and meios converts none of them. Only an `origin` and the `offset` of a frame are
computed, from the poses, and [`authored`](#decisions-of-this-profile) beside them holds the numbers of the document.

**A default is never filled in.** Where the document leaves out a value it may leave out, the member of the
record is empty: `body` without an `<inertial>`, `material_inline` without a `<diffuse>`, `mu` without a
`<mu>`. Two members cannot be empty: the scale of a mesh is then 1 1 1, and an `origin` without a `<pose>` is the
identity, with `authored` empty beside it. An `<ode>` without values gives an engine without values.

**The names of visuals and collisions are lost.** They have to be there and be unique, and diagnostics use
them, but the records have no member for them. The position in `visuals` or `collisions` is what identifies
one.

### Frames

The model and each link have a frame, and a `<frame>` adds one with a name of its own. Each arrives as a `frame` record
through `on_frame`: first the model's, named `__model__`, then those of the links, then the named ones, each kind in document
order. A record comes also where no `<pose>` is written; its `authored` is then empty.

| Member | In the frame of the model | In the frame of a link | In a named frame |
|---|---|---|---|
| `name`, `kind` | `__model__`, `frame_kind::model` | the link's name, `frame_kind::link` | its name, `frame_kind::explicit_frame` |
| `body` | the canonical link: the one `canonical_link` names, or the first link if it is absent or blank | the link itself | the link its [attachments](#named-frames) lead to |
| `offset` | where the frame of the model stands in its body | the identity | where the frame stands in its body |
| `authored` | the pose of the model in the world, as written | the pose of the link in the [frame it is measured in](#the-frame-a-pose-is-measured-in), as written | the pose of the frame, the same |
| `origin_loc` | the line of the `<model>` | the line of the `<link>` | the line of the `<frame>` |

**A `canonical_link` that names no link of the model is refused** with `unknown_frame`, at the attribute. The model
itself is no link, and neither is a named frame, so `__model__` and the name of a `<frame>` are refused as well. White
space around the name does not count.

**The pose of the model moves nothing.** It arrives as written in `authored` of `__model__`, and no link, `origin` or
`offset` holds it. A sink that ignores frames therefore gets the robot in its own coordinates, wherever the document puts
it in the world.

If the `offset` of a frame is too large for a number, because a link stands too far away, the document is refused with
`malformed_pose` at the pose.

### Named frames

A `<frame>` moves with what `attached_to` names: a link, another `<frame>`, or `__model__`. Without `attached_to`, or with a
blank one, it is attached to the model, which moves with its canonical link. So **every attachment leads to one link**, and
that link is the `body` of the record. The name in `attached_to` itself is in no record.

**`attached_to` and `relative_to` are independent.** The first says what the frame moves with, the second what its `<pose>`
is measured in. Only where `relative_to` is absent or blank is the pose measured in the frame that `attached_to` names. A
frame without a `<pose>` stands where that one does.

The frame named may come later in the document. What a frame may be attached to, how names are compared, and what happens
to a name that is not there or to a cycle is the same as for a pose, and follows here.

### The frame a pose is measured in

| Pose of | Without `relative_to` | `relative_to` may name |
|---|---|---|
| a link | the model | any link or named frame of the model, or `__model__` |
| a named frame | what it is [attached to](#named-frames), which is the model if nothing is written | the same |
| a visual or a collision | its link | the same |
| an inertial | its link | nothing |
| the model | the world | nothing |

The frame named may come later in the document, and may itself be measured in another one. `origin` is always in the frame
of the link that holds the part, wherever the pose was measured, and `authored` keeps the numbers and the name as written.
A blank `relative_to` counts as not written.

**Any other name is refused** with `unknown_frame`, at the attribute, in an `attached_to` as in a `relative_to`. `world` is
such a name, and so are the name of the model itself and that of a visual or a collision. No default takes the place
of a missing frame.

**Names are compared by their bytes**, after the XML references in them are decoded: `Tool` and `tool` are two names, and
so are an `é` written as one character and one written as an `e` with an accent. White space around a reference does not
count, but white space around the name of a link or a frame belongs to the name. So nothing can refer to one with such a
name.

**Poses that are measured in each other are refused** with `frame_cycle`, as is a link or a frame measured in itself, and
so are frames attached to each other. Each cycle gives one error, at the member that stands last in the document, and names
up to eight of its members. The error is at the `relative_to` of that member, or at its `attached_to` where that takes the
place of a `relative_to`. What is only measured in a member, or attached to one, gets no error of its own.

A place that is too far away for a number is refused with `malformed_pose`, at the pose that leads there.

### Links that nothing holds

A link that no joint holds moves freely in its model. The model is delivered whole, and **each free link gives one
`undelivered_data` warning at the line of the link**, in document order. As joints are not read yet, that is every link.
The warning says what you do not get yet: no record marks the link as free, and its place in the model is not computed but
arrives only as written, in `authored`. If you put several free links into one scene, place each by that pose, and by those
of the frames it is measured in.

The warning withdraws no claim, no setting silences it, and a refused document does not give it. The record at
`level::info` for a sink [without `on_frame`](#calling-the-reader) has the same code but no line.

## What becomes of the rest

| Content | Diagnostic | Delivered | Costs `parsed` |
|---|---|---|---|
| Valid SDF the reader does not model | `unsupported_element` warning | as an extension | yes |
| The same, writing only the specification's defaults, two elements of a link aside | none | no | no |
| A visual or collision with another shape, or with a `<submesh>` | `unsupported_element` warning | whole, as an extension of its link | yes |
| A sensor | none | as an extension of its link | no |
| An element or attribute with a prefix bound to a namespace | none | as an extension | no |
| An unknown name in a part that is read | `unknown_element` or `unknown_attribute` warning | no | yes |
| An unknown name in a sensor or in valid SDF that is not modeled | the same warning | with the tree it stands in | yes |
| A name whose prefix is bound to nothing, or that is malformed | `unbound_prefix` warning | no | yes |
| xacro left in the document | `unknown_element` or `unknown_attribute` warning | no | yes |
| A default namespace, `xmlns="..."` | `extension_ignored` warning | the content is read as if it were not there | no |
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
force moves, a gripper, a stored state, a nested or an included model.

### Where an extension belongs

| Content | `owner` | `name` | `path` |
|---|---|---|---|
| In `<sdf>` or in `<model>` | `robot` | empty | empty, or the element below it |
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

| Member of `sdf_context` | Value | What it does |
|---|---|---|
| `plugins` | `plugin_policy::refuse` | A `<plugin>` refuses the document with `plugin_refused`. |
| | `plugin_policy::drop` | Each one is left out with a `plugin_dropped` warning and the rest is read. |
| `strict` | `strictness::fail` | Four faults of the XML refuse the document. |
| | `strictness::warn` | They are warnings, and `parsed` is withdrawn. |
| | `strictness::skip` | They are not reported. `parsed` is withdrawn through `withheld`. |
| `on_missing` | `missing_asset::fail`, `warn`, `skip` | A mesh that is not there is an `unresolved_asset` error, a warning, or not reported. The model arrives in all three cases, and `deployment_complete` is withdrawn. |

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

**The pose of an inertial, a visual or a collision arrives twice: computed in `origin` and as written in `authored`.** So
does that of a named frame, computed in `offset`. That of a model or a link arrives only as written, in its
[frame](#frames). `origin` holds the position and the
roll, pitch and yaw in radians, with the rotation Rz(yaw) · Ry(pitch) · Rx(roll). `authored` holds the numbers of the
document, as angles with their unit or as a quaternion. The document writes a quaternion with `w` last, and the
record has it first. A blank pose is the identity, in either rotation format, and is there in `authored`.

- Angles pass into `origin` as they are written, from degrees where the document says so.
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
`invalid_number` for a number, `malformed_pose` for a pose and `malformed_asset_uri` for a mesh reference. A
`<static>` or `<kinematic>` in pieces does not read as false and is refused with `unsupported_construct`, and an
unread element with its value in pieces is not taken for a default. Text and CDATA with nothing between them are
one piece. In a tree delivered as an extension nothing is judged this way: its text is joined.

**A shape without a record leaves its whole visual or collision out.** These are `<capsule>`, `<cone>`,
`<ellipsoid>`, `<plane>`, `<heightmap>`, `<image>`, `<polyline>` and `<empty>`. A mesh that selects a `<submesh>` is
left out as well, because the whole mesh would be another shape. Two shapes in one `<geometry>` refuse.

**Numbers are kept as declared, sensible or not.** A negative friction, a negative radius and a color outside 0
to 1 arrive as written. A `<diffuse>` of three numbers is a color with an alpha of 1.

**`<include>` refuses in every element the reader reads**, also where the specification does not list it. It
stands for a model in another file, which would be missing without a trace.

**Names must be there.** A model, a link, a frame, a visual, a collision and a sensor need one. Two visuals, two collisions
or two sensors of one link may not share one. **The links and frames of a model have one set of names**, since a pose may
name either, so a frame may not have the name of a link. The name of the model lies outside that set, and a link or a frame
may have it. Names are compared as exact bytes, so `Base` and `base` differ, and a visual may have the name of a collision.

**A name the format reserves is refused**, on the same six elements and at every setting, with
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

| Subject | libsdformat | meios |
|---|---|---|
| A file of version 1.2 to 1.7 | is converted on loading | refused |
| A version it does not know | an error, but the content is still read as 1.12 | refused |
| A `<robot>` document | is converted from URDF | refused; read it with the URDF reader |
| `<sdf>` without a `<model>` | loads without an error | refused |
| An error in the document | often returned beside a model | nothing is delivered, except where only a mesh reference is at fault |
| `<include>` | the model is read and put in its place | refused |
| Joints | read and checked | refused |
| Named frames | read and checked; a pose is resolved when you ask for it | the same, and resolved in `body` and `offset` |
| `relative_to` | read, and resolved when you ask for it | resolved in `origin` and `offset` |
| The pose of a model or a link | read, and composed with others when you ask for it | arrives as written in its frame record |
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
| `inf` or `nan` as a number | read | refused |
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
[above](#what-becomes-of-the-rest). *Accept* means no diagnostic but the warning for a
[free link](#links-that-nothing-holds), which can also stand beside a drop.

| Element | Construct | Verdict | Diagnostic code | Rule id |
|---|---|---|---|---|
| any | text that is not well-formed XML, or a reference to a character XML 1.0 forbids | refuse | `xml_parse_error` | `rule:xml-well-formed` |
| root | another root element than `<sdf>` | refuse | `unexpected_root` | `rule:root-element` |
| `<sdf>` | a `version` other than 1.8 to 1.12, or none | refuse | `unsupported_version` | `rule:version` |
| root | a second root element | refuse at `strictness::fail` | `additional_root_element` | `rule:single-root` |
| root | text after the root element | refuse at `strictness::fail` | `trailing_content` | `rule:trailing-text` |
| any | an attribute written twice | refuse at `strictness::fail` | `duplicate_attribute` | `rule:attribute-once` |
| any | a comment between two pieces of a text | refuse at `strictness::fail` | `comment_interrupting` | `rule:comment-in-a-value` |
| any read | a value something other than a comment splits | refuse | `invalid_number`, `malformed_pose`, `malformed_asset_uri` | `rule:value-in-one-piece` |
| any | two attributes with one namespace and one local name | refuse | `duplicate_expanded_attribute` | `rule:expanded-attribute-once` |
| `<sdf>` | no `<model>` | refuse | `missing_required_field` | `rule:model-required` |
| `<model>` | no `<link>` | refuse | `no_links` | `rule:links-required` |
| `<model>`, `<link>`, `<frame>`, `<visual>`, `<collision>`, `<sensor>` | a name that is missing or blank | refuse | `empty_name` | `rule:names-required` |
| `<link>`, `<frame>`, `<visual>`, `<collision>`, `<sensor>` | a name another one of the same kind and parent has, or a link and a frame of one name | refuse | `duplicate_name` | `rule:names-unique` |
| `<model>`, `<link>`, `<frame>`, `<visual>`, `<collision>`, `<sensor>` | a name the format reserves, or one with `::` in it | refuse | `reserved_frame_name` | `rule:reserved-names-refused` |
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
| `<model>` | `<joint>`, not read yet | refuse | `unsupported_construct` | `rule:joint-refused` |
| `<model>` | `<frame>`, attached to a link, to another frame or to the model | accept, as a frame record | — | `rule:frame-delivered` |
| `<inertial>` | an `auto` that is not false, a blank one included | refuse | `unsupported_construct` | `rule:auto-inertia-refused` |
| `<pose>` | the pose of a model, a link, a frame, an inertial, a visual or a collision, in either format and either unit, also measured in a link or a frame of the model | accept, as written, and resolved in the parts of a link and in named frames | — | `rule:pose-delivered` |
| `<pose>`, `<frame>` | a `relative_to` or an `attached_to` that names no link, no frame and not `__model__`, or a `relative_to` that names anything on the pose of a model | refuse | `unknown_frame` | `rule:frame-known` |
| `<pose>`, `<frame>` | a link or a frame measured in itself, or a frame attached to itself, directly or by way of others | refuse | `frame_cycle` | `rule:frame-cycle` |
| `<model>` | a `canonical_link` | accept, or refuse if it names no link of the model | `unknown_frame` | `rule:canonical-link` |
| `<link>` | no joint holds it | deliver, with a warning | `undelivered_data` | `rule:free-root` |
| `<pose>` | a wrong count of numbers, a number that cannot be read, a quaternion of zeros or one in degrees, an unknown `rotation_format` or `degrees` | refuse | `malformed_pose` | `rule:pose-readable` |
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
| any read | text that is not a finite number | refuse | `invalid_number` | `rule:number-readable` |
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
`deployment_complete` instead.
