# Changelog

All notable, user-facing changes to meios are recorded here. The format follows the conventions of
[Keep a Changelog](https://keepachangelog.com/). meios is in public preview: expect breaking
changes onwards to a stable `v1.0.0` release.

## v0.4.0

### Added

- `load_urdf_into` takes a source stack the caller owns, by reference, with a `capturing_log_sink`, so layers such as a
  ROS package source serve the whole load and their errors refuse it, leaving the sink untouched. A temporary stack does
  not compile.
- The Python evaluator installs, and an installed package finds it as the `eval-python` component. The package declares
  the interpreter it links, so a project requesting the component needs a CPython with its embeddable library, and one
  that does not request it never asks for Python. A project that exports a target linking `meios::eval-python` now
  generates.
- An installed package refuses a request for the `eval-python` component, or for the `cli` component when the tool embeds
  the Python evaluator, from a project whose CPython minor version differs from the one meios was built against, or
  that finds none; `meios_target_flatten_resource(... EVAL python)` refuses the same project. Each refusal is at
  configure and names both versions. A component requested as optional is marked not found instead, with the same
  reason given as a status line, and the package is still found.
- `meios::joint_limits` carries `lower_defaulted`, `upper_defaulted`, `effort_defaulted` and `velocity_defaulted`. Each is
  true when the reader filled its bound in and false when the bound is as written, which is also the value of a
  value-initialized record. The URDF reader sets `lower_defaulted` and `upper_defaulted` from whether the `<limit>` writes
  the attribute, whatever its value; `effort` and `velocity` are required in URDF, so their flags stay false. The URDF
  writer still writes all four bounds.
- `meios::extension_owner` (`robot`, `material`, `link`, `joint`, `visual`, `collision`, `inertial`, `frame`),
  `meios::extension_kind` (`element`, `attribute`), and the records `meios::extension_attribute`,
  `meios::extension_node` and `meios::extension_anchor`, which make up the located extension tree. An anchor names the
  owning element by kind and name, with an index among a link's visuals or collisions and the element path below the
  owner.
- `meios::loop_kind` (`fixed`, `hinge`, `slider`, `ball`), the kind of joint that closes a loop.
- `model<>::extensions`, the one list of a model's extensions, kept in document order. Each entry names its owner
  through its anchor, so a consumer finds a link's or a joint's extensions by filtering the list.
- `meios::authored_pose`, a placement as the document wrote it: the frame it is relative to (empty where the format's
  default applies), the translation, the rotation as an `rpy` or a `quaternion` (`w` first, so name the members when
  filling one from a document that writes `x` first), whether an `rpy` is in degrees, and its location. `meios::link`,
  `meios::joint`, `meios::visual`, `meios::collision` and `meios::inertial` carry one as their last member, `authored`,
  beside the resolved origin. The URDF reader leaves every `authored` empty, also where the document writes an
  `<origin>`.
- `meios::surface`, a collision's friction as the document wrote it: an optional `ode` block
  (`meios::ode_friction`: `mu`, `mu2`, `fdir1`, `slip1`, `slip2`) and an optional `bullet` block
  (`meios::bullet_friction`: `friction`, `friction2`, `fdir1`, `rolling_friction`). Every field is optional, so a field
  the document does not write stays absent rather than taking a default; the blocks of other engines are carried in the
  extension tree. `meios::collision` carries one as `surf`, which the URDF reader leaves empty.
- `meios::frame`, a named frame rigidly attached to a link: its `name`, its `kind` (a `meios::frame_kind`: `model`,
  `link`, `joint`, `explicit_frame`), the link it is attached to as `body`, its `offset` from that link's frame (the
  identity where the two coincide), the `authored` pose and its location. `model<>::frames` lists them. The SDF reader
  delivers one for the model and for each link, joint and `<frame>`; a URDF load leaves the list empty.
- `meios::floating_root`, the initial placement of a link that no joint holds: the `link`, its `initial` pose, which is
  its place in the world with the pose of the model in it, the `authored` pose of the link as written and its location.
  The link itself still arrives as a link. `model<>::floating_roots` lists them. The SDF reader delivers one for each such
  link of the document, in document order after the extensions; a URDF load leaves the list empty. It is not
  `joint_kind::floating`, which is a joint that a URDF file writes.
- Optional sink callbacks `on_frame`, `on_extension`, `on_floating_root` and `on_loop`, detected at compile time through
  the public concepts `meios::takes_frames`, `meios::takes_extensions`, `meios::takes_floating_roots` and
  `meios::takes_loops` in `meios/sink/sink_capabilities.h`. Each refines `model_sink`, so a sink with only the five
  `model_sink` members compiles unchanged and satisfies none of them. A callback with another name, such as `on_loops`,
  or one taking another scalar type is not detected; `static_assert(meios::takes_frames<my_sink>)` turns that into a
  compile error.
- Frames, extensions and floating roots handed to a sink that has no callback for them are counted rather than dropped
  unnoticed: before the sink's `finish`, one record with `undelivered_data` per stream gives the count and the missing
  callback, such as "2 frames not delivered: the sink has no on_frame", in the order frames, extensions, floating roots.
  It is at info level, except that a sink without `on_floating_root` gets a warning if a place is lost: if a floating root
  has an `initial` other than the identity, or if there are several. The warning ends in "so its place in the world is
  lost". None of them clears a claim.
- **Breaking.** A sink without `on_loop` is refused a model with loops: one that has an entry in `loops`, or a joint with
  `closes_loop`. It gets no call, not even `on_robot`, and one `undelivered_data` error at the first closing joint says "the
  model closes 1 loop, and the sink has no on_loop, so nothing was delivered". This holds for `load_sdf_into`, whose summary
  then has no claims, for the parser, for `replay_model` and for `replay`. Such a sink would build the closing joint as an
  ordinary one, and so another robot. Give the sink `on_loop` to take these models. No model from a URDF load has a loop, so
  a program that loads URDF alone sees no change.
- `meios::pod_recorder<meios::closed_chain<double>>` records a mechanism with loops: the joints in `base.joints`, the closing
  ones last, the parents in `base.parent_of` without them, and the constraints in `loops`. It takes a model without loops
  too and leaves `loops` empty. `pod_recorder<tree<double>>` has no `on_loop` and refuses a model with loops.
- `meios::world_recorder` takes all four streams and keeps each in arrival order in its model; a recorded loop
  constraint makes the model's `kind` `structure::closed_chain`.
- `meios::replay_model(const model<double> &, Sink &, log_sink &)` in `meios/sink/replay_model.h` replays a stored
  model into any `model_sink`: `on_robot`, every material, link and joint, then the frames, extensions, floating roots
  and loop constraints for a sink that takes them, then `finish`. Joints come in stored order, except that every joint
  closing a loop follows all tree joints, so a sink building a tree has placed both links a closing joint joins. Before
  `finish` it logs one `undelivered_data` record per stream the sink does not take, as the parse path does. It returns
  `true`, or `false` if it refused a model with loops to a sink without `on_loop`. A
  consumer that keeps its own loop over a stored model's records can drop it for this call.
- `meios::replay(const model<double> &, Sink &, log_sink &)` and `meios::replay(const tree<double> &, Sink &,
  log_sink &)` in `meios/bundle/replay.h`. The model form forwards to `replay_model` and reports what the sink cannot
  take through the log. A tree carries none of the optional streams, but a joint of it may have `closes_loop`, as in the
  `base` of a recorded `closed_chain`: such a joint comes after the others, and a sink without `on_loop` is refused the tree.
- `meios::urdf_writer::on_extension`, so the URDF writer, and with it `flatten`, `bundle` and the zip bundle, writes
  delivered extensions back at their anchors: an element under the element its anchor names, after the standard
  content and in arrival order, an attribute onto that element, and `<gazebo>`, `<ros2_control>`, `<transmission>`
  and `<sensor>` blocks unprefixed where they sat. Each distinct namespace gets a generated prefix `ns0`, `ns1`, ... in
  order of first appearance, declared on `<robot>`; the XML namespace is written as `xml`, and no default namespace is
  declared. An extension at the `axis` of a fixed or floating joint writes that joint's `<axis>` from its record. A
  carriage return in text is written `&#13;`, so a second load gives the same text.
- The writer refuses, with an `unwritable_model` error and nothing written, an extension it cannot write so that it
  reads back the same: a local name that is not an XML name, the `xmlns` or a xacro namespace, an attribute extension
  or an element other than the four blocks without a namespace, an attribute `xmlns` without a namespace, two
  attributes with one namespace and local name on one element, whatever anchors name that element, an element whose
  text begins or ends with white space, an attribute extension that holds attributes or children, or a tree deeper than
  128 levels. An extension whose anchor names an element the written file does not have, or whose path leads into
  another record, such as `visual/geometry` from a link, is skipped with an `unwritable_model` warning, and the rest is
  written. A character XML 1.0 cannot encode in extension text now ends the write with `xml_unencodable`, as it does in
  an attribute value.
- The URDF reader delivers an attribute in a foreign namespace on a URDF element, such as `bb8:source` on `<mass>`, as an
  extension of kind `attribute`: `ns` is the namespace URI, `local` the local name, `text` the value, and the anchor's
  path names the element that carries it. An `xml:` attribute arrives in the XML namespace. Such an attribute was dropped
  with `unknown_attribute` before; `flatten` and `bundle` now write it back. Where several visuals define one material
  inline, the material keeps the first value of each attribute, and another value is dropped with
  `foreign_element_dropped`. One on or inside a repeated element the reader ignores, such as a second `<axis>`, or a
  shape it passes over is not delivered and warns with `ignored_extension_dropped`, where it warned with
  `unknown_attribute` before; both withdraw the `parsed` claim.
- `meios::served_reference{package, relative}` in `meios/io/served_reference.h`, and overloads of `load_urdf` and
  `load_urdf_into`, as of `load_sdf` and `load_sdf_into`, taking one in place of a path, so a description held in memory
  or behind a source of your own loads without being written to disk first. They take the `source_stack` your program
  owns, by reference, and a `capturing_log_sink`; there is no form without a stack, and `load_urdf_into` with a temporary
  one does not compile. Keep the stack as long as the model: a layer holding bytes owns the files the model names.
  - The document is looked up through the stack in layer order.
  - A relative mesh, texture or include in the document is asked of the layer that served it and of no other. A relative
    `xacro.load_yaml` in a document served as bytes is not covered, and `$(dirname)` and
    `xacro.abs_filename` of a relative name refuse there; write `package://`.
  - A malformed reference refuses with `malformed_asset_uri`, a document that leaves its package or its layer with
    `uncontained_asset`, and one no layer holds or that cannot be read with `cannot_open`, each located at
    `<package>/<relative>`.
- `meios::source_stack::try_locate` has an overload that takes the `source_location` at which to report a layer that
  failed and was passed over. The one without it gives the same warning with no location.
- `meios::zip_source` in `meios/source_zip/zip_source.h`, a read-only source layer that serves the packages of a zip
  archive: `zip_source{zip_input::file("robot.zip"), zip_layout::by_folder(), log}`. xacro, URDF, SDF, YAML and every asset
  in it load as from a directory of packages. The guide is [docs/zip-source.md](docs/zip-source.md).
  - It is a target and an installed component of its own, `meios::source-zip`, built with `MEIOS_SOURCE_ZIP_SUPPORT`
    (default `OFF`), and needs miniz and no other meios target than the core ones. An installed build is requested as
    `find_package(meios COMPONENTS source-zip)` and needs miniz 3.1.2 or later found there too. A build that fetched
    miniz installs only with miniz's own option `INSTALL_PROJECT` on; otherwise it installs nothing and says why.
  - A required `zip_layout` says what the packages are; nothing is guessed. `by_folder()` takes each folder at the top, or
    inside one named; `one_package("arm", "arm-1a2b")` takes a folder, or the whole archive, under the name you give, as
    the archive a source host makes of a repository needs; `by_manifest()` takes each folder holding a `package.xml`.
  - `zip_input::bytes(data, "robot.zip")` opens an archive in memory, which behaves as the same archive in a file.
  - The first lookup into a package unpacks the whole of it to a scratch directory, so your sink receives real file paths.
    They are readable until the source, or the stack holding it, is destroyed.
  - Names are found by their exact bytes on every operating system, in an include pattern such as `parts/*.xacro` too.
  - A location in a diagnostic or a delivered record reads `robot.zip!/arm/urdf/arm.xacro`, with its line. It is a name to
    show, not a path to open. A piece you drive yourself with a path and no stack holding the source, `package_writer`
    say, repeats the path it was given.
  - The archive is not trusted: [docs/security.md](docs/security.md#zip-archives) says what is promised about it. One bad
    entry refuses it whole, with `archive_entry_refused`. A symbolic link is such an entry, so a repository archive
    holding one does not open. An archive whose entries claim more compressed data together than it holds refuses too.
    An archive over 1 GiB for a file, 4 GiB in total or 65,536 entries refuses with `archive_limit_exceeded`;
    `meios::zip_options` changes the three ceilings. So does one whose names imply more folders than the ceiling for
    entries without listing them, and one with a name of more than 128 elements.
  - A damaged file refuses its package, unless `zip_options::damage` is `zip_damage::refuses_entry`: then the package is
    served without it, with a warning, and only a load that uses the file refuses.
  - A refused archive or package refuses the load, through an optional include too, and no lower layer's copy is used
    instead. `opened()` says whether the archive could be read, and a failed lookup carries a `meios::zip_errc`, or the
    operating system's code where the archive could not be read or a file could not be written.
- `meios::flatten(robot, sources, out, log)`, an overload taking the source stack the model was loaded with, which a
  description that uses files out of a `zip_source` needs. Each reference and each path in an extension that leads to an
  unpacked file is written as `package://<package>/<path>`, so the text can be saved anywhere and loads again with the
  same archive in the stack. Where another source answers that text with another file, a located `ambiguous_asset_base`
  warning says so. `bundle_to_folder` and `bundle_to_zip` write extension content the same way. A parameter that an
  extension hands to another program then reads `package://`, which that program has to understand.
  - `flatten(robot, out, log)`, and a `urdf_writer` a program drives itself, refuse such a model where the document would
    hold a path of an unpacked archive, or a relative reference that a file out of one answered: status `unwritable`, one
    `unwritable_model` error, nothing written. A name of a link or a joint holding such a path is refused by every writer.
    A model loaded without a zip source is written as before.
  - A mesh or texture that a description names by `$(find arm)`, by `file://` or by an absolute path into an unpacked
    package is already carried as `package://arm/<path>` in the loaded model and in what your sink receives, beside its
    resolved path. The path is the file's own, so `$(dirname)/../meshes/a.stl` is carried without the `..`; a file that is
    not found keeps the steps as written.
- `meios::operation_kind::unpack`, the operation a source reports when an archive or a package in it could not be
  unpacked. **Breaking** for an exhaustive `switch` over the enumeration, which needs an arm for it.
- `meios::ends_lookup(const operation_failure &)`, in `meios/diagnostic/operation_failure.h`: whether a layer's failure
  is a refusal that ends a lookup, true for `operation_kind::contain` and `operation_kind::unpack`. A program that asks
  layers in turn itself asks it where it compared with `contain`.
- An SDF reader, `meios::basic_parser<meios::sdf_reader>` in `meios/sdf.h`, which reads the text of an SDF document of
  version 1.8 to 1.12 into any sink. It is a target and an installed component of its own, `meios::sdf`, always built,
  and needs no other than `core`, `model` and `io`. The new page `docs/sdf-profile.md` states every rule with its
  diagnostic code, the settings, and where meios and libsdformat differ.
  - It reads one model: its links with their inertials, visuals and collisions of a box, sphere, cylinder or mesh, the
    diffuse color of a visual, the ODE and Bullet friction of a collision, and its joints and frames. A mesh is found by
    the rules of URDF, `model://` included. A missing mass, inertia or size refuses instead of taking the default of the
    specification, and most other values left out stay empty.
  - The poses of the model, its links, joints and frames, and of inertials, visuals and collisions are read, as angles
    in radians or degrees or as a quaternion, and measured in the link, joint or frame that `relative_to` names. The
    records are expressed as those of a URDF load are: `joint::origin` in the frame of the parent link, and what a link
    holds in the frame of the joint that holds it. So a sink that composes origins along the joints places the robot
    without knowing SDF. The pose as written is in `authored` beside it. Poses or attachments that lead round in a ring
    refuse with `frame_cycle`, and a name that is not there with `unknown_frame`.
  - The model, each link, each joint and each `<frame>` arrive at `on_frame`, with the link the frame moves with as
    `body` and its place there as `offset`. `canonical_link` and `attached_to` decide the body. The pose of the model as
    written is in the frame `__model__`.
  - Joints of the types `fixed`, `ball`, `revolute`, `continuous` and `prismatic` are read. The axis arrives as a unit
    vector in the frame of the joint, turned from the frame `expressed_in` names; a missing one refuses with
    `missing_axis` and one of zeros with `zero_axis`. A bound of the limits that is not written is infinite and has its
    flag set, such as `lower_defaulted`, and a negative effort or velocity means no limit. Damping, friction and the
    spring arrive in `dynamics`. A `<mimic>` arrives with its `<reference>` folded into the offset, as
    `offset - multiplier * reference`, and refuses with `dangling_mimic` if its leader is missing, is the joint itself,
    or is a fixed or ball joint.
  - A joint whose parent is `world` hangs on a link named `world`, without a body, that the reader adds after the links
    of the document. The origin of such a joint holds the pose of the model, so the robot stands in the world where the
    document puts it. A link that no joint holds moves freely, and arrives at `on_floating_root` with its place in the
    world. A model may have several.
  - The joints may form loops, as in a four-bar linkage. A joint whose two links the joints before it join already closes a
    loop, and so does a second joint to a link if the others join its ends. Where that order leaves a joint over, as in a
    ring that a later joint enters, the links joined to it are cut anew from the link that leads to all others. No joint
    is turned round, and every model with a cut that needs none turned round loads. The joint that closes a loop arrives
    at `on_joint` after all joints of the tree, with `closes_loop` set, and at `on_loop` as a `loop_constraint` with its
    place as seen from both links. A joint of every type that is read may close a loop: the constraint is a `hinge` for
    `revolute` and `continuous`, a `slider` for `prismatic`, and `fixed` or `ball` for those. `load_sdf` keeps the
    constraints in `loops` and sets `kind` to `structure::closed_chain`. The tree alone leaves the mechanism open, so a
    program that moves it needs the constraints as well.
  - `<must_be_loop_joint>` in the `<physics><simbody>` of a joint decides where a loop is cut: a joint with it closes its
    loop before any other does. In no loop, in one that another marked joint has cut, or on a joint that its link cannot
    do without, it cuts no loop and warns with `extension_ignored`. A value that is neither true nor false refuses with
    `unsupported_construct`.
  - What else stands in the `<physics>` of a joint arrives in pieces: `<provide_feedback>` and `<ode>` are each an extension
    of their own, with the path `physics`, and there is none for `<physics>` as a whole.
  - Sensors of every type, of a link or a joint, foreign content, and valid SDF that meios does not model arrive at
    `on_extension` as located trees. A sensor may hold several `<camera>`. The last kind warns with
    `unsupported_element`; what only writes the specification's defaults is silent, but for `<self_collide>` and
    `<enable_wind>` on a link, which override those of the model.
  - It refuses what it could only misread: `<include>`, nested models, worlds, static models, joints of the types
    `universal`, `revolute2`, `gearbox` and `screw`, and further constructs with `unsupported_construct`, a second
    parent of a link that closes no loop with `multiple_parents`, another version with `unsupported_version`, another
    root with `unexpected_root`, a pose it cannot read with `malformed_pose`, and a name the format reserves, `world`,
    `__x__` or one with `::` in it, with `reserved_frame_name`. A refused document gives the sink no call.
  - A `<plugin>` refuses with `plugin_refused`, or is left out with a `plugin_dropped` warning under
    `meios::plugin_policy::drop`. That setting, the strictness, the sources and the log are members of the
    `meios::sdf_context` the reader is made with.
  - The names, places and defaults it judges by are a table generated from the published SDFormat 1.12 specification.
- `meios::load_sdf` and `meios::load_sdf_into` in `meios/sdf.h`, which load an SDF file by its path into a `model` or into
  your sink. They have the forms of `load_urdf` and `load_urdf_into`: with or without a log, and with a `source_stack` of
  yours and a `capturing_log_sink`, for a path or for a `served_reference`, so a description in a zip archive loads too. A
  temporary stack does not compile. The result types are `load_result`, `load_summary` and `load_error`, as for URDF. Link
  `meios::sdf`, or request the component `sdf`.
  - A load refuses where the parser only reports an error: by default a mesh that is not found, with `unresolved_asset`.
  - `package_roots` adds a source for each directory. A description that names its own package, as
    `model://rover/meshes/hull.dae` in the model `rover`, needs the directory above the package there.
  - The topology of the model has a root for each tree. Several roots are no fault and cost no claim.
  - A sink that places bodies needs `on_floating_root` beside `on_joint`: the place of a free robot is in no joint.
- `meios::sdf_load_options`, the options of an SDF load, which `meios::sdf_reader::options` names too: `plugins`, which is
  `plugin_policy::refuse` by default, and the three members of `meios::common_load_options`.
- `meios::common_load_options` in `meios/load/common_load_options.h`, with `on_missing`, `strict` and `package_roots`, the
  base of `urdf_load_options` and `sdf_load_options`. A function of yours that sets only these can take a reference to it
  and serve both formats. The two derived types do not convert to each other.
- The command line takes SDF, which it tells by the root element, without a flag. Two of the changes below concern URDF
  too: the control characters and the very deep trees.
  - `meios tree` marks a floating root, as `base (floating)`, in `--dot` in the label of the node.
  - A control character beyond ASCII (U+0080 to U+009F, U+2028, U+2029) in a name no longer reaches the terminal from `tree`
    and completion, in URDF either: it is `?`, and left out in `--dot`, as the ones of ASCII are.
  - `meios tree` does not draw a tree of more than 1000 levels, in URDF either, and `--root` on a link of a cycle is an error
    with `link_on_cycle`. Both could overflow the stack. `--dot` writes a robot of any depth.
  - `meios info` prints a line `floating_root: base at 1.0 2.0 0.3 rpy 0.0 0.0 0.0` for each, and `--format json` has them in
    an array `floating_roots`, each with `link` and `initial`, itself with `xyz` and `rpy`. The array is there for every SDF
    file, also when it is empty, and never for URDF.
  - `meios tree` draws a joint that closes a loop below its parent link, after the other joints, as
    `[coupler_rocker: revolute] rocker (closes a loop)`, and nothing below it. `--dot` draws it dotted and red.
  - `meios info` prints a line `loop: coupler_rocker (hinge) between coupler and rocker` for each loop, and `--format json` has
    them in an array `loops`, each with `joint`, `kind`, `parent` and `child`. The array is there for every SDF file, also when it
    is empty, and never for URDF. `total_dof` and `independent_dof` leave out the joints that close a loop, so they are the
    coordinates of the tree and not the mobility of the mechanism; `joints` and the counts by kind have every joint.
  - `meios validate` exits with 0 for a sound model, 2 for a joint that gives a link a second parent and closes no loop, and
    1 for every other error, or if there are both. Loops and several roots are no fault in SDF.
  - `meios deps` lists the meshes and what they need. A file that names its own package needs `--package-path` with the
    directory above it. `name:=value`, `--eval` and `--eval-policy` have no effect on SDF, and each gives a warning.
  - `meios flatten` and `meios bundle` refuse an SDF file with `unsupported_construct` before they load or write anything:
    both write URDF, and meios does not write an SDF model as URDF.
  - A `<plugin>` refuses the file in every verb that loads it, and no flag lowers that.
- `meios::strictness` has a header of its own, `meios/diagnostic/strictness.h`. `meios/urdf/policy.h` includes it, so no
  code that uses it changes.
- The built-in evaluator evaluates `<<`, `>>`, `&`, `|`, `^` and unary `~` on integers of any size up to 4300 digits,
  with Python's precedence and results: `${1 << 4}` renders `16`, `${5 & 3 | 8 ^ 1}` renders `9`, `${-7 >> 1}` renders
  `-4`, `${True | False}` renders `True` and `${~5}` renders `-6`. Each used to refuse. A real, a text or any other
  operand that is no integer, and a negative shift count, refuse as errors under every policy, the union of two mappings
  is left to eval-python, and a left shift whose result would pass 4300 digits halts the load before it is computed.
- The built-in evaluator judges the text beside one of these operators in a part nothing evaluates, as it does beside
  `+`. A malformed use such as `${2 if True else 1 & & 2}` therefore refuses there, where it rendered. So does a
  construct only Python reads in the same expression as one of these operators, such as
  `${2 if True else a | (lambda: 1)}` or `${2 if True else (x | 1 for x in b)}`; both rendered `2`, as under xacro. In
  `$(eval ...)` the names after one of these operators are checked too: `math`, `xacro`, `python` and a function such as
  `arg` named without a call refuse, so `$(eval 2 if True else 1 | math.pi)` refuses, where it rendered `2`, as under
  xacro. An `=` where a value is owed in a call, as in `${2 if True else str(a += 1)}`, refuses in such a part too, as
  under xacro.

### Changed

- **Breaking.** The functions that load a URDF description carry the format in their name, and so do their options:
  `meios::load` is now `meios::load_urdf`, `meios::load_into` is `meios::load_urdf_into`, and `meios::load_options` is
  `meios::urdf_load_options`, which `meios::urdf_reader::options` names too. Nothing else about them changes. The old
  names still compile, `load` and `load_into` as forwards in every form and `load_options` as an alias, and will be
  removed before a stable release. One use of them does not compile: a forward declaration `struct load_options;`, since
  the name is an alias now. Write `struct urdf_load_options;`, or include `meios/urdf/load.h`.
- `on_missing`, `strict` and `package_roots` of `urdf_load_options` are members of its base `common_load_options`. Reading
  and setting them by name, and their defaults, are as before. `load_result` and `load_summary` stand in
  `meios/load/load_result.h`, which `meios/urdf/load_result.h` includes.
- `load_urdf` still refuses an `<sdf>` root with `non_robot_root`, and its message now names `load_sdf`. `load_sdf` refuses a
  `<robot>` root with `unexpected_root` and names `load_urdf`.
- `meios::reconstruct_topology`, and with it every load, takes time in proportion to the links and joints, where it grew with
  their square. The result, the records and their order are the same.
- **Breaking.** A document in which one element carries two attributes with one namespace and local name under different
  prefixes is refused with a located `duplicate_expanded_attribute` error at every document-validity setting. A default
  namespace on a URDF element is still ignored, and is now disclosed with `extension_ignored`, which clears no claim. An
  attribute on a URDF element whose prefix is unbound or whose name is malformed is dropped with `unbound_prefix`, which
  was `unknown_attribute` before, and an illegal namespace declaration there warns with the same code.
- **Breaking.** The URDF reader delivers `<gazebo>`, `<ros2_control>`, `<transmission>` and `<sensor>` blocks, and
  elements in a foreign namespace, through `on_extension` instead of dropping them with a warning. Each is a located
  tree anchored to the robot, material, link, joint, visual, collision or inertial that holds it, pushed in document
  order after the joints. A block has an empty `ns` and its element name as `local`; a foreign element is keyed by its
  namespace URI, whatever its prefix. `load_urdf` keeps them in `model<>::extensions`, so `flatten` and `bundle` write
  them. A sink without `on_extension` gets one `undelivered_data` info record with the count, and `extension_ignored` is
  no longer logged for the four blocks. Unexpanded xacro left in the document is still dropped with `unknown_element`,
  whether by the `xacro:` prefix or by a prefix bound to a xacro namespace, and an element whose prefix is unbound or
  whose name is malformed is dropped with `unbound_prefix`, which was `unknown_element` before. A block or a foreign
  element inside a repeated element the reader ignores, such as a second `<axis>`, or inside a shape it passes over is
  not delivered and warns with `ignored_extension_dropped`, where a foreign element warned with `unknown_element` and a
  block with `extension_ignored` before. The new code withdraws the `parsed` claim, as `unknown_element` did and
  `extension_ignored` did not.
- **Breaking.** `$(dirname)` in a document that a source layer serves as bytes, such as an include a memory source answers,
  refuses with `unknown_substitution`. It rendered the directory of a temporary copy, which then stood in the model and in
  a flattened document. Write `package://` there instead. A document on disk is unaffected.
- **Breaking.** `xacro.abs_filename`, and the bare `abs_filename`, of a relative name refuses with `expression_error` where
  the document that reads it is one a source layer serves as bytes, under both evaluators. It joined the name with the
  directory of a temporary copy, with no warning. Write `package://` there instead. An absolute name is still answered as
  it is.
- **Breaking.** `meios::diagnostic_code` gains twenty-one enumerators after `unmatched_include_glob`, so no earlier value
  moves, and a consumer's exhaustive `switch` over the enumeration needs an arm for each:
  - `unsupported_element`: an element the format defines that meios does not read.
  - `foreign_element_dropped`: an extension tree nested too deep, or an attribute of an inline material that an earlier
    definition gives another value, dropped with a disclosure.
  - `unsupported_construct`: a construct outside the supported subset, such as an include, a nested model, a world, an
    automatic inertial or a joint type that is not read, or an SDF file given to `meios flatten` or `meios bundle`.
  - `plugin_refused`: a plugin, refused by default.
  - `plugin_dropped`: a plugin dropped under the policy that lowers that refusal.
  - `malformed_pose`: a pose that cannot be read, or that leads to a place too far away for a number.
  - `frame_cycle`: a frame whose placement refers back to itself, directly or through other frames.
  - `unknown_frame`: a reference to a frame that does not exist.
  - `reserved_frame_name`: a name the format reserves.
  - `missing_axis`: a joint kind that needs an axis, given none.
  - `unbound_prefix`: a namespace prefix with no declaration in scope.
  - `duplicate_expanded_attribute`: two attributes with the same namespace and local name.
  - `archive_entry_refused`: an archive entry refused for its name, its kind or the way it is stored.
  - `archive_limit_exceeded`: an archive entry or the archive's total over its size ceiling, too many entries, or data
    past the size its entry declares.
  - `unreadable_archive`: an archive that cannot be read.
  - `unwritable_model`: a model the URDF writer cannot express.
  - `unwritable_joint_kind`: a joint kind URDF cannot express.
  - `undelivered_data`: data a sink has no callback for, reported at info level, as a warning if the place of a floating
    root is lost, or as an error if the model has loops, which refuses the load.
  - `unexpected_root`: a root element of another format.
  - `ignored_extension_dropped`: extension content inside a repeated element or a shape the reader passes over.
  - `ambiguous_asset_base`: a relative asset path of an included file that was answered beside the top-level document,
    that names two different files, or whose file no text in the top-level document is sure to lead to.
- **Breaking.** `meios::joint_kind::ball` is appended after `planar`: a joint rotating freely about a point, with three
  degrees of freedom. The SDF reader produces it, the URDF reader never. A consumer's exhaustive `switch` over the
  enumeration needs an arm for it.
- **Breaking.** `meios::emit_status::unwritable` is appended after `io_error`, the status of a model holding what URDF
  cannot express, so an exhaustive `switch` over it needs an arm too. `flatten` and `bundle` refuse a model holding a ball
  joint with `unwritable_joint_kind`, naming the joint, and write nothing.
- `flatten` and `bundle` refuse a joint with a spring, or with a limit that is not finite, with an `unwritable_model` error
  naming the joint, and write nothing. A limit that was not finite used to be written as `inf` or `nan`, which no reader
  takes. A continuous joint is still written where it has no bound at all, without a `<limit>`, and where only its position
  is unbounded, with a `<limit>` of `effort` and `velocity` alone.
- `flatten`, `bundle_to_folder`, `bundle_to_zip` and `urdf_writer` refuse a model that has floating roots, wherever they
  stand, with one `unwritable_model` error for each at the line of its link, and write nothing: URDF cannot hold the place
  of a body in the world. That concerns nearly every model from SDF, and one with `floating_roots` that you built yourself.
  No model from a URDF load has any.
- **Breaking.** `flatten`, `bundle_to_folder`, `bundle_to_zip` and `urdf_writer` refuse a model that has loops, with one
  `unwritable_model` error for each at the line of its closing joint, and write nothing: in URDF that joint would give a link
  a second parent. This holds for a `tree<double>` with such a joint too, and for a model that has the constraint alone, whose
  error names the two links and has no line. `urdf_writer` gains `on_loop` for it. The joint used to be written like any
  other. No model from a URDF load has a loop, so what is written for those is the same.
- `flatten`, `bundle_to_folder`, `bundle_to_zip` and `urdf_writer` write a model whose collisions have friction
  (`collision::surf`) without it, since URDF has no element for it, and log one `undelivered_data` warning for each such
  link, with the number of its collisions. No model from a URDF load has any.
- **Breaking.** `meios::joint_limits` gains four members after `velocity`, so a brace initializer listing only the four
  bounds warns under `-Wextra` (`-Wmissing-field-initializers`). Value-initialize the record and assign its members, or
  name the new members too.
- **Breaking.** `meios::dynamics` gains `spring_stiffness` and `spring_reference` after `friction`, so a brace initializer
  listing only `damping` and `friction` warns under `-Wextra` (`-Wmissing-field-initializers`). Value-initialize the record
  and assign its members, or name the new members too. URDF has no spring, so its reader leaves both at 0.
- **Breaking.** `meios::extension` is redefined in place as a located element tree keyed by namespace URI and local
  name: `kind`, `ns`, `local`, `attributes` (each an `extension_attribute` with its own namespace, local name, value and
  location), `children` (`extension_node`, nested to any depth), `text`, `loc` and `anchor` (an `extension_anchor`).
  Its `element`, `content` and pair-list `attributes` members are gone. A foreign attribute on a standard element is an
  extension of kind `attribute` whose `ns`, `local` and `text` hold the attribute, anchored to the element carrying it.
- **Breaking.** `meios::loop_constraint` gains `joint` (the closing joint's name), `kind` (a `loop_kind`), `axis` and
  `child_offset`, and its `origin` is renamed `parent_offset`. `parent` and `child` stay first, so a designated
  initializer naming them still compiles, and a value-initialized constraint is still a weld (`loop_kind::fixed`).
- **Breaking.** `meios::link`, `meios::joint` and `meios::robot_info` lose their `extensions` members, which no reader
  ever filled; a model's extensions are carried in `model<>::extensions` alone. `meios::robot_info` is now
  `{ name, version }`, so a positional initializer of it changes, as does a positional initializer of `link` or `joint`
  that listed the removed member. Name the members you set instead.
- **Breaking.** `meios::model` gains `extensions` after `topo`, so a brace initializer listing every earlier member warns
  under `-Wextra` (`-Wmissing-field-initializers`). Value-initialize the model and assign its members, or name
  `extensions` too.
- **Breaking.** `meios::link`, `meios::joint`, `meios::visual`, `meios::collision` and `meios::inertial` gain a trailing
  `authored` member, so a brace initializer listing every earlier member warns under `-Wextra`
  (`-Wmissing-field-initializers`). Value-initialize the record and assign its members, or name `authored` too.
- **Breaking.** `meios::collision` gains `surf` after `authored`, and `meios::model` gains `frames` and
  `floating_roots` after `extensions`, so a brace initializer listing every earlier member warns under `-Wextra`
  (`-Wmissing-field-initializers`). Value-initialize the record and assign its members, or name the new members too.
- **Breaking.** `meios::model` gains `version` after `name`: the version the `<robot>` element declares, absent where it
  declares none. `meios::world_recorder` records it and `replay_model` hands it to `on_robot`. A positional initializer
  that gives `kind` second no longer compiles; a designated initializer still does, and one naming every member names
  `version` too.
- **Breaking.** `meios::erased_sink` and `meios::sink_adapter` moved from `meios/urdf/urdf_reader.h` to
  `meios/sink/erased_sink.h`, which `urdf_reader.h` still includes. `erased_sink` gains the pure virtuals `on_frame`,
  `on_extension`, `on_floating_root` and `on_loop`, which a class deriving from it must implement, and `sink_adapter`
  takes a `log_sink` beside the sink, which receives the undelivered-data records. `erased_sink` also gains the pure
  virtual `accepts_loops`: a class that wraps another sink hands on its answer, and one that takes loops itself returns
  `true`. The SDF reader, `replay_model` and `replay` ask it before their first call. They also ask any other sink that has
  a member `bool accepts_loops() const`; one that is not `const`, or returns something else, does not compile. A
  `sink_adapter` driven by hand that is given a loop its sink cannot take reports it as an error before `finish`.
- `load_urdf_into`, `flatten` and `bundle` replay the model through `replay_model`, so they share its order and report
  what a sink cannot take: `load_urdf_into` logs each `undelivered_data` record to the log you pass and appends it to
  `load_summary::diagnostics`, also when no log is passed; `flatten` and `bundle` log it to their log. The URDF writer
  takes no frames, so a model holding a frame flattens to the same bytes as without it, and the
  log says so. A URDF load marks no joint as closing a loop, so its joints are replayed in document order, as before.
- **Breaking.** `meios::replay` returns `bool` in place of `void`, in all its forms: `false` if it refused a robot with loops
  to a sink without `on_loop`, and has not called the sink. A call that ignores the result compiles as before; a pointer to
  the function, or a `return` of its result from a function returning `void`, has to change.
- The two-argument `meios::replay(const model<double> &, Sink &)` forwards to `replay_model` too, so a sink taking
  the optional streams now receives them and every joint closing a loop follows the tree joints; it reports what the
  sink cannot take nowhere. Pass a log as the third argument to be told.
- `${[0 for for d in [1]]}` refuses as an error under `skip` and `warn` too, where the span used to be kept as
  unsupported. A comprehension whose loop binds no name is malformed, not a form only Python reads.
- **Breaking.** `meios::value_kind` gains `timestamp` as its last enumerator, the kind of a date or a datetime read from
  an auxiliary document, so a consumer's exhaustive `switch` over the enumeration needs an arm for it. Under
  `meios::eval-python` a date bound into the scope refuses at the expression that reads it.
- A date or a datetime used as a key of an auxiliary document's mapping refuses as unsupported, where it used to be read
  as text.
- A module the installed export cannot carry stops a configure that installs, naming the module and the reason, where it
  used to be left out of the package with a status line.
- `meios tree --dot` draws every joint that has a degree of freedom as a solid edge, so a floating, a planar and a ball
  joint are drawn solid, where floating and planar joints used to be drawn dashed like a fixed joint. A fixed joint
  stays dashed, and a joint closing a loop stays dotted and red.
- `model://name/rest` in a mesh or texture reference of a URDF resolves through the source stack exactly as
  `package://name/rest`: the same layers in the same order, the same name rules and the same refusals. It was refused
  with `unsupported_uri_scheme` before, so a program that relied on that refusal now sees a resolved path, or
  `unresolved_asset` where no source holds the file. `xacro:include` and `xacro.load_yaml` still refuse `model://`. The
  `resolve` verb accepts it, and `bundle` copies such a reference, in a description and inside a mesh file, as it does a
  `package://` one. A directory of Gazebo models is configured as a package root or a `directory_source`; no environment
  variable is read.
- **Breaking.** A relative mesh or texture path in a xacro description is looked for first in the directory of the file it
  is written in, then beside the top-level document, where alone it was looked for before. The file is the one holding the
  `filename` attribute, whatever its `${}` values came from: for a macro the file defining it, for an element inside a
  block the file the block is written in, and for `xacro:attribute` the file that element stands in. A relative package
  root, or a source layer's relative root, that leads the path is still tried last. What changes for a description that
  loads today:
  - A file found only beside the top-level document is still used, with a located `ambiguous_asset_base` warning naming
    it and the writing file. No warning is logged where a relative root the program configured leads the path to that
    very file.
  - Where both places hold a file of that name and the two differ, the one beside the writing file is now used, so the
    model's geometry changes. An `ambiguous_asset_base` warning names both files and says which one was used.
  - A path that exists beside the writing file but lands outside every admitted directory, through a link say, now
    refuses the load with `uncontained_asset`, also where a valid copy beside the top-level document was used before.
  - A path the operating system fails on beside the writing file, a link that loops say, logs a located
    `unresolved_asset` warning with the cause where a later place answers, which withdraws `deployment_complete`.
  - A path found nowhere is one `unresolved_asset`, whose message now names every place looked in.
  - An included file that a source layer served has its relative meshes and textures asked of that layer alone before the
    top-level document's directory is looked in. In a file served as bytes, by a `memory_source` say, a mesh of the
    layer therefore resolves that did not before, and a path climbing out of the file's package refuses with
    `uncontained_asset`, unless a relative root the program configured leads it to a file.
  - `mesh::filename` and `material::texture`, and so what a sink receives and what `flatten` writes, hold a path that
    names the file from the top-level document's directory where the path was found beside an included file:
    `meshes/a.stl` in `parts/part.xacro` becomes `parts/meshes/a.stl`. Where the included file belongs to another package
    it is `package://<package>/<path>`, and where neither form leads to the file its absolute path. A flattened document
    therefore loads the same files from the top-level document's directory, and `bundle` keeps two files apart that two
    included files name by one text. A program comparing `filename` with the authored text of an included file needs an
    update. Every other reference is held and written as authored, and `resolved_path` and `resolved_texture` are as
    before.
  - Where no such text is sure to lead to the same file, for a mesh served as bytes under a layer that holds another file
    of its name say, a located `ambiguous_asset_base` warning names the text the model carries.

  A program that parses the text of `meios::expand` itself still gets the top-level document's directory alone.
- **Breaking.** `meios::parse_context` gains a last member, `origins`, which `load_urdf` fills in, so a brace initializer
  listing every earlier member warns under `-Wextra` (`-Wmissing-field-initializers`). Leave it empty.
- `meios::archive-zip` needs miniz 3.1.2 or later, where it took any. meios fetches its own where the one it finds is
  older, and an installed meios that holds the module refuses an older one.
- A lookup through a `source_stack` ends at a layer that fails with `operation_kind::unpack`, as it does at one that
  fails with `operation_kind::contain`: no lower layer is asked and the load refuses. This concerns a source of your own
  that answers it; no source of the library did before the zip source. Any other failure is passed over as before.

### Fixed

- The lines and columns told of a URDF, xacro or SDF document in UTF-16, UTF-32 or declared Latin-1 are those of its text,
  where they were counted in the bytes of the file and named a wrong place. This holds for diagnostics, for the location of an
  extension, and for an included file. A column counts the bytes of the text in UTF-8. A byte-order mark no longer moves the
  columns of the first line by three. An unpaired surrogate, or a UTF-32 unit that is no character, is read
  as U+FFFD.
- `meios validate` tells an expansion error of a xacro document in UTF-16 or UTF-32 as class 4, as it does in UTF-8, and no
  longer as class 1.
- `meios info` takes `--format text`, which is its default.
- A zip archive given in place of a document or of an included file is refused with a message that says it is one.
- `meios validate` refuses a `--format` it does not know, with exit code 64, where it printed the text report. The values are
  `text` and `json`.
- `meios` warns of a `--package-path` that is a file, a zip archive for example, where it ignored it.
- `--format json` escapes DEL, U+0080 to U+009F, U+2028 and U+2029, and writes a byte that is not UTF-8 as U+FFFD, where the
  output was no valid JSON.
- `meios tree` draws a link that several joints lead to once, below the first of them. Two joints between the same links drew
  everything below them twice, so a chain of such pairs doubled the output at each link.
- On Windows, a mesh or a texture in a directory whose name the active code page cannot spell no longer ends `load_urdf`
  with a `std::system_error` where the reference is a relative path, an absolute path or a URI. It is reported under
  `unresolved_asset`, as the missing-asset policy grades it, with a message that names the path. `$(find)`, `$(dirname)`
  and `abs_filename` still throw where they would write the path of such a directory. `to_string` of a `source_location`
  no longer throws for a file under one, so the text sink prints a record located there, with the path in UTF-8.
- A namespace prefix that an included file's root or a macro definition binds to another value than the element its
  content lands in is now declared on each element the include or the call inserts, so that content keeps the URI its own
  file gave it. The content used to take the outer value, as it does under xacro. The warning that names the prefix and
  both values stays and now says where the declaration is written.
- Malformed expression text in a branch that is never taken, behind a short circuit, or in a loop that never runs now
  refuses at its location under every evaluation policy, as under xacro: `${2 if True else (1]}` and
  `${[1 < not 2 for x in []]}` used to render. Malformed text after a character the built-in evaluator does not read,
  such as `${2 if True else (a @ b}`, now refuses too, and so does a malformed number, `07` for one, wherever it
  stands, under every policy, where `${1j + 07}` used to keep its span under `skip`. An undefined name in an untaken
  branch still renders. A bytes literal holding an escaped copy of its own quote now ends at its closing quote, as in
  Python, so `${2 if True else b'x\'y'}` renders `2`, where it used to refuse with "unexpected 'y'".
- Every `meios` verb exits non-zero whenever it reported an error, and then writes nothing to standard output, so a
  failed run never looks like a result. `meios args` used to exit 0 after reporting an error, and `meios deps` used to
  print the dependencies it had resolved before it failed. Warnings leave the exit status alone, including a refusal
  that a lowered policy reports as a warning, such as an unresolved mesh under `info` or `tree`. `validate` keeps its
  graded exit codes and prints its full report for each of them.
- A `meios` verb whose result cannot be written to standard output, such as one redirected to a full device or a
  closed descriptor, now exits non-zero and says so on standard error, where it used to exit 0 with nothing written.
- An auxiliary document's unquoted date or datetime, `2020-01-02` or `2020-01-02T03:04:05Z`, reads as one at the top
  level and inside lists and mappings alike, as under xacro. It is written in Python's form, `2020-01-02 03:04:05+00:00`
  alone and `[datetime.date(2020, 1, 2)]` in a list, it compares and orders as Python compares it, and it equals no
  text: `${c['d'] == '2020-01-02'}` used to render `True`. Tested for membership in a mapping it answers `False`. A
  member, a method or the difference of two dates refuses as left to `meios::eval-python`, and a use Python refuses,
  such as `len` or arithmetic with a number, refuses as an error under every policy. A date or a time that does not
  exist, `2020-02-30`, refuses the load instead of reading as text, and a `!!str`-tagged scalar reads as text instead of
  refusing as an unsupported tag.
- `load_urdf_into` now hands a sink the version the `<robot>` element declares, and `flatten` and `bundle` of a loaded
  model write it back on the `<robot>` element. The staged model used to drop it, so a sink driven through
  `load_urdf_into` received a `robot_info` with no version whatever the document declared, and a flattened copy lost the
  attribute.
- `meios::reconstruct_topology` no longer takes a joint that closes a loop as its child link's parent joint: it sets
  neither `parent_of` nor `joint_of` for it, and grades no `multiple_parents` or cycle from it. Both of that joint's
  links must still be in the model; otherwise it refuses with `invalid_topology` under every policy. A
  `meios::world_recorder` under `topology_policy::fail` therefore records a closed chain that `replay_model` sends it,
  where it used to refuse it with `multiple_parents` or a cycle diagnostic. A URDF load marks no joint as closing a
  loop, so its topology is unchanged.
- A source layer that fails on a file, on a link that loops or a permission denied for example, is no longer skipped
  without a record when a lower layer holds the file. The lower layer's file is still used and the load still succeeds,
  but each layer that failed is now reported with an `unresolved_asset` warning that names the layer's rank, the
  operation and the package path and carries the operating system's error, and `deployment_complete` is withdrawn although
  the asset resolved, so a program that requires the claim now refuses such a load. This holds for `package://` and
  `model://` meshes and textures, for `load_yaml`, for a document loaded by a `served_reference`, and for the files a mesh
  names when `bundle` follows them. A containment refusal still ends the lookup, and an include over a failing layer still
  refuses.
- `bundle` now locates the refusal of a file that a mesh names at that mesh file, where the record had no location.
- A bundle of a description whose mesh or texture climbs above the document's directory, as `../meshes/a.stl` does, loads
  again; `bundle` exited 0 and wrote a reference that did not resolve. The file is copied to
  `meshes/<bundle>-<hash>/a.stl`, the hash being of the resolved file's path, or below `textures/` for a texture.
- `bundle` copies a file referenced by an absolute path or a `file://` URI to such a directory too, where it repeated the
  whole path of the writing machine inside the bundle and refused a description that also had an ordinary relative reference.
- `bundle` copies a file referenced in several forms once and rewrites every one of them to that copy; a second form was
  rewritten to a file that was not there. Relative references with and without `.` or `..` elements, such as
  `./meshes/a.stl` and `meshes/b.stl`, no longer refuse the bundle.
- `bundle` refuses a description in which two files would be copied to one place, or in which one reference text stands
  for two files, with an error naming both. One of the files was silently used for both.
- `bundle` and `deps` no longer take a file from a package that happens to have the bundle's name for one that a mesh names by
  a relative path, where the description names the mesh by a relative path, an absolute path or a `file://` URI. Such a file is
  used only if it is the one beside the mesh; any other is left out with an `unresolved_asset` warning.
- `bundle` no longer refuses with "claimed by two distinct source roots" where one relative path leads through a linked
  directory and another does not. Files under the second root are copied below `<bundle>-<hash>/`.
- The time to load a URDF or a xacro document now grows with its length, where twice the length used to take four times as
  long. Each element, attribute and expression was located by counting from the start of the document, of its tag or of its
  value. `meios info` over a URDF of 10,000 links takes under 1 s in a debug build, where it took 160 s. The lines and columns
  of the diagnostics are unchanged.
- A lookup in a YAML mapping or another dictionary searches the sorted keys and no longer compares them one by one. With 45,000
  keys, 8,000 lookups took 29 s in a debug build and take less than 4 s with the loading of the file.
- `meios::capturing_log_sink`, and so every load, shortens a message of more than 1,000 bytes: of each text between single
  quotes that is longer than 228 bytes it keeps the first 120 and the last 60 and says how many it left out, and of the whole
  message 8,000 bytes. `meios validate` shortens what it reports of a URDF or xacro document in the same way.
  Each message used to repeat a name in full, however long.
- A YAML mapping of many keys loads without comparing each key with all keys before it. One of 12,000 keys took 22 s in a debug
  build, and takes under 1 s. The mapping it gives is unchanged. The same holds for a mapping built with `value::make_mapping`.

## v0.3.0

### Added

- An include takes `ns=`, so `<xacro:include filename="arm.xacro" ns="arm"/>` keeps that file's properties and macros
  apart: `${arm.width}` reads a property and `<xacro:arm.link/>` calls a macro.
- `xacro:call` calls the macro its `macro` attribute names, `xacro:element` writes an element whose name is evaluated, and
  `xacro:attribute` sets an attribute on the element it stands in.
- A property written without a value holds the elements inside it, and `xacro:insert_block` writes them out.
- A property's `lazy_eval="false"` evaluates it where it is written.
- `optional="true"` on an include skips a file that cannot be found or read, with a note. The attribute may be an expression.
- The built-in evaluator computes with integers of any size up to 4300 digits, so `${2**70}` renders
  `1180591620717411303424`. An integer past 64 bits used to refuse as an overflow, or to render as a real.
- The built-in evaluator reads hexadecimal, octal and binary integer literals, and digits grouped with underscores, so
  `${0x10}` renders `16` and `${1_000}` renders `1000`.
- `$(eval ...)` reads a numeric argument as a number, so `$(eval n*2)` over an argument `2` renders `4`.
- `$(cwd)` renders the working directory. `$()` is kept as text.
- `operation_kind::contain`, named `"contain"`: the typed refusal a source answers from `try_locate`
  for a file it finds outside every directory it admits, carrying `std::errc::permission_denied` as
  its native code. A source stack ends a lookup at it, so no lower layer's copy of that file is read.
- `bundle_source::try_locate` and `ros_package_source::try_locate`, the typed lookup a directory layer
  already had, so a bundle or a ROS layer that refuses a file ends a lookup as a directory layer does.
  Their `locate` is unchanged.
- The built-in evaluator reads a double-quoted string literal as it reads a single-quoted one, so
  `${"a"}` renders `a` and `${"b" + "c"}` renders `bc`; the other quote character inside a literal is
  ordinary text. A backslash escape in either quote style is still refused as unsupported, left to
  eval-python.
- The built-in evaluator reads a `#` outside a string literal inside an expression as a comment that
  runs to the end of its line, so `${1 + 2 # c}` renders `3` and `${1 #}` renders `1`. A `#` inside a
  literal is the literal's text.
- `meios::value` constructs a real from any double, infinity and NaN included; `value::make_real`
  still answers nothing for a non-finite number.
- The built-in evaluator holds infinity and NaN as reals and follows Python's float arithmetic, so
  `${1e999}` renders `inf`, `${1e999 - 1e999}` renders `nan`, `${-1 % 1e999}` renders `inf`, an
  infinity orders past every integer, a NaN orders against nothing, and both are true as a condition.
  A real literal past the double range reads as an infinity instead of refusing. A power of two finite
  operands that leaves the reals, a zero divisor and a mathematics function whose argument or result
  is not finite still refuse.
- A property's text, a macro parameter's text and an argument the evaluation command reads as a real
  keep the infinity or NaN that text spells, so a property `INFINITY` or `1e400` renders `inf` and
  `nan` renders `nan` wherever it is read, and `$(eval a * 2)` over an argument `1.0e400` renders `inf`.
  An expression that yields the text `inf` or `nan` keeps it as text, so a condition over it refuses.
- The built-in mathematics functions follow Python's rule for infinity and NaN: a function renders an
  infinity it computes from an infinite input and passes a NaN input through, so `${sqrt(1e999)}`
  renders `inf`, `${atan(1e999)}` renders `1.5707963267948966` and `${sin(1e999 - 1e999)}` renders
  `nan`; `degrees` and `radians` overflow to an infinity like any product. A function that computes a
  NaN from an input that is not one, or an infinity from a finite input, still refuses, as do
  `floor` and `ceil` of an input that is not finite.
- `max` and `min` keep the operand they hold when a comparison is unordered, so
  `${max(1e999 - 1e999, 1)}` renders `nan` and `${max(1, 1e999 - 1e999)}` renders `1`, and either
  renders an infinity it selects.
- An auxiliary document's `.inf`, `-.inf` and `.nan` scalars read as reals, and its integer outside
  64 bits, in any base, reads as that integer up to 4300 decimal digits, so `r: 99999999999999999999`
  renders `99999999999999999999`. Every NaN key of one mapping is a single key. An integer outside
  64 bits as a mapping key is still refused as unsupported.
- The built-in evaluator binds `e`, `tau`, `inf` and `nan` beside `pi`, bare, through an include
  namespace that does not bind the name and in the evaluation command, so `${e}_${tau}` renders
  `2.718281828459045_6.283185307179586`, `${n.e}` renders `2.718281828459045` and `$(eval inf)`
  renders `inf`. It reads the `math.` and `python.` namespaces for the names it binds: `${math.pi}`
  renders `3.141592653589793`, `${math.sqrt(4)}` renders `2.0` and `${python.min(2, 1)}` renders `1`,
  also through an include namespace, as in `${n.math.pi}`. Every other name of either namespace, such
  as `math.log` or `python.len`, is refused as unsupported and left to eval-python, and the evaluation
  command binds neither namespace. A property of the same name still shadows a constant or a
  namespace.
- The built-in evaluator reads `None` as the null value, so `${None}` renders `None`, `${None == None}`
  renders `True` and `${1 == None}` renders `False`; an ordering against `None` is refused as an
  ordering against any non-number is. It reads `not in` as the negation of `in`, refusing what `in`
  refuses, so `${'a' not in 'abc'}` renders `False`, and it reads `is None` and `is not None`, so a
  property bound to `${None}` compares equal to `None` and `${1 is not None}` renders `True`. An
  identity test against anything but `None` is refused as unsupported and left to eval-python.
- The built-in evaluator takes the truth of an include namespace where a truth is taken: the
  condition of a conditional expression, the operand of `not`, an `xacro:if` or `xacro:unless`
  value written as the namespace alone, and the left operand of `and` or `or` when its truth carries
  the chain on, so `${n and 1}` renders `1`. A namespace nested in another is read through a dot in
  each of these places, so `${'a' if o.i else 'b'}` renders `b` when `o.i` stored only a macro. A
  namespace is true when it binds at least one property, so `${'a' if n else 'b'}` renders `a` over
  an include that stored a property and `b` over one that stored only a macro, and `math`, `python`
  and `xacro` are true. `==` and `!=` find a namespace equal to itself and unequal to any value that
  is not a namespace or a mapping, so `${'a' if n == 1 else 'b'}` renders `b`; two different
  namespaces are equal when both bind nothing and unequal when only one binds names. Where only the
  names bound could decide, between two namespaces that both bind names or a namespace and a
  mapping, the comparison is refused as unsupported, and ordering a namespace refuses as an
  expression error. A property of the same name is read as the property. A namespace that would
  itself be the result, or is read any other way, still refuses, and the evaluation command, which
  binds none of the three global namespaces, now refuses `xacro` as it refuses `math` and `python`.
- The built-in evaluator reads `xacro.arg`, `xacro.abs_filename` and `xacro.dotify`, and the bare
  `load_yaml`, `abs_filename` and `dotify` xacro still binds. A bare `load_yaml` reads the document
  `xacro.load_yaml` reads, through the same loader, containment and ceilings. `xacro.arg('p')` yields the argument's text as written,
  never a number, so `${xacro.arg('p') + '1'}` renders `11` for a default of `1`; an argument with no
  value refuses naming it. `abs_filename` joins a relative name with the directory of the document
  that writes it, or with the configured directory for a document read under no name, writes it with
  `/` separators and opens nothing; an absolute name is returned as written, and a `package://` or
  `$(find)` name is refused. `dotify` opens a mapping to dotted member access at every depth, so
  `${dotify(dict(a=1)).a}` renders `1`. A property or an include namespace named `xacro` shadows
  these helpers, as it does in xacro.
- The built-in evaluator reads `xacro.message`, `xacro.warning`, `xacro.error` and
  `xacro.print_location`. Each yields the empty string and logs a record at the expression's
  `file:line`: `message` and `print_location` at `info`, `warning` and `error` at `warn`, the text
  arguments joined by spaces, so `<link name="l${xacro.message('hi')}x"/>` renders `lx`. A line break
  or control character in the text is escaped by the log, so it cannot start a further record.
- `xacro.fatal(text)` refuses the document at the expression's location with the author's text in
  the diagnostic.
- `xacro.tokenize(text, sep, skip_empty)` splits on commas, semicolons and spaces by default and drops
  empty fields unless `skip_empty` is false, so `${xacro.tokenize('a, b;c')[2]}` renders `c`. The
  separators are read as literal characters; a separator set holding a backslash, a bracket, a leading
  `^` or a `-` between two characters is left to eval-python, and an empty one refuses. Each field
  counts against the collection-element ceiling.
- `eval_scope::set_unnamed_document_directory`, which an expansion sets from its include options.
- The built-in evaluator repeats a string by an integer count written on either side of `*`, so
  `${'ab' * 3}` renders `ababab`, a count at or below zero renders the empty string and a boolean
  count reads as 0 or 1; a single-quoted macro default `p:='1'` therefore renders `11` under
  `${p*2}`. The produced length is charged against the string-length ceiling before the string is
  built. A count past 64 bits refuses, and so does a count of any other kind.
- The built-in evaluator orders two strings by their code points, so `${'a' < 'b'}` renders `True`
  and `${'B' >= 'a'}` renders `False`, chained comparisons included. Ordering a string against any
  other kind refuses.
- The built-in evaluator splits a string with no separator or with `None` on runs of whitespace,
  the Unicode spaces included, and keeps no empty field, so `${'  a  b '.split()[1]}` renders `b`.
  A split also takes a count, positionally or as `maxsplit=`, and the separator as `sep=`:
  `${'a,b,c'.split(',', 1)[1]}` renders `b,c`, a negative count means no limit, and a count that is
  not an integer refuses. Each field counts against the collection-element ceiling.
- The built-in evaluator formats a string by `%` against one number with the real conversions
  `f F e E g G`, the flags `- + space # 0`, a width and a precision, rounding the exact binary value,
  so `${'%.3f' % 1.2345}` renders `1.234`, `${'%05.1f' % -2.25}` renders `-02.2` and `${'%g' % 0.00001}`
  renders `1e-05`; `%%` is a percent sign. A format with no conversion, a malformed conversion or an
  operand that is not a number refuses, and a field is charged against the string-length ceiling
  before it is built.
- The `%` format in the built-in evaluator also writes integers, strings and characters against one
  value. `d i u` write an integer, or a real's integer part, so `${'%05d' % -42}` renders `-0042` and
  `${'%d' % 3.7}` renders `3`; `x X o` write an integer in hexadecimal or octal, `#` prefixing `0x`,
  `0X` or `0o`, and an integer of any width writes exactly, so `${'%x' % 2**64}` renders
  `10000000000000000`. `s` writes the text a `${}` writes and `c` one character from a code point or
  a one-character string; their width and precision count characters, so `${'%.1s' % 'éa'}` renders
  `é`. An operand of the wrong kind, a code point outside Unicode or a surrogate, and an infinite or
  NaN real under `d` refuse.
- The `%` format in the built-in evaluator takes a parenthesized list of values after a string, each
  conversion taking the next one, so `${'%s-%d' % ('a', 3)}` renders `a-3`, `${'%s' % (1,)}` renders
  `1` and `${'abc' % ()}` renders `abc`; a list with values left over or too few refuses. A `*` width
  or precision takes the next integer of the list, so `${'%*d|' % (4, 3)}` renders `   3|`; a negative
  width left-justifies, and the field is charged against the string-length ceiling before it is built.
  A mapping, authored or loaded, fills `%(key)` conversions, so `${'%(a)s/%(b)d' % dict(a='x', b=2)}`
  renders `x/2`, and a missing key refuses naming it. `r` and `a` write a number, a boolean or `None`
  as `s` writes it. Only there is a parenthesized comma list read: a tuple anywhere else, and `r` or
  `a` of a string, are refused as unsupported, left to eval-python.
- `meios::unit_operand_evaluator` and `yaml_parser_handle::parser::parse_with_evaluator`, through
  which a YAML parser may take an evaluator for the operand of a unit tag, with a matching overload of
  `yaml_parser_handle`'s call operator and of `eval_scope::parse_yaml`. The evaluator answers a
  number, a refusal it has already logged, or a decline the parser reports itself. The default
  forwards to `parse` and ignores the evaluator, so an existing parser implementation compiles and
  reads as before; one compiled against an earlier header must be rebuilt, since the class gains a
  virtual function.
- A unit-tagged YAML scalar loaded by the built-in evaluator is evaluated as an expression over the
  global names and the arguments, converted to a real as Python's `float()` converts and multiplied by
  the tag's constant, so `!radians pi/2` loads `1.5707963267948966`, `!degrees 0x10` and
  `!radians radians(90)` convert, a text such as `'1'` reads by its spelling, and `!meters 1e400`,
  `!radians inf` and `!meters nan` load `inf`, `inf` and `nan`. A property name, an empty text, an
  undeclared argument and a value that is not a number refuse, and a further `xacro.load_yaml` or
  `load_yaml` refuses as an expression error stating that no auxiliary document is loaded inside a
  unit-tagged value; the evaluation is charged to the load's own ceilings. A parser call that lends no evaluator still
  refuses every tagged text but a numeric literal.

- eval-python binds xacro's global names: the `python.` namespace, holding `len`, `map`, `filter`,
  `isinstance`, `repr` and the other builtins xacro lists there, the `math.` namespace beside the bare
  mathematics names, and bare `map` beside the bare `sorted` and `range`, so `${python.len('ab')}`
  renders `2`, `${math.pi}` renders `3.141592653589793` and `${list(map(int, ['1', '2']))[1]}` renders
  `2`. `vars` is bound nowhere, and `python.type` answers the type of one argument and refuses any
  other number of arguments; bare `type` is still refused. A whole `xacro:if` or `xacro:unless`
  value naming `math`, `python`, `xacro` or an include namespace takes that namespace's truth under
  eval-python as under the built-in evaluator.
- eval-python binds the rest of xacro's helpers beside `xacro.load_yaml`: `xacro.arg` yields an
  argument's text and refuses one with no value; `xacro.abs_filename` and bare `abs_filename` join a
  relative name with the document's directory and refuse a package-locating one; `xacro.dotify` and
  bare `dotify` open a mapping to dotted access; `xacro.message`, `xacro.warning`, `xacro.error` and
  `xacro.print_location` log one record at the expression and yield nothing; `xacro.fatal` stops the
  expansion at the expression with the author's text; and `xacro.tokenize` splits text on xacro's
  character class of separators, refusing a separator set that would close the class before its end.
- eval-python evaluates a unit-tagged YAML scalar as an expression over the global names and the
  arguments, as the built-in evaluator does, so `!radians pi/2` loads `1.5707963267948966`. The tagged
  text passes the same guard as an expression first, so a dunder name or a withheld builtin there
  refuses; it reads no property and loads no further document, and it is evaluated only once the
  whole document is parsed.
- An include filename holding `*`, `?` or `[` is globbed as xacro globs it once no file of exactly
  the written name exists, so a file named `a[1].xacro` is still included by that name. Every match is
  included in xacro's order, by code point over the full path; a wildcard does not match a name opening
  with a dot unless the pattern does. Case counts, except on Windows, and there it still counts in a package
  out of a zip. A match outside every admitted directory refuses the whole include under
  `uncontained_asset` before any match is read. A pattern matching nothing includes nothing and warns
  under `unmatched_include_glob`, or, under `optional="true"`, leaves only the note a missing optional
  file leaves. A `package://` filename, a relative include in a document a layer served as bytes, and a
  find spelling only a layer serving bytes answers are looked up literally, as before.
- `diagnostic_code::unmatched_include_glob`, named `"unmatched_include_glob"`: the warning for an
  include filename whose pattern matched no file. It clears no claim.
- The built-in evaluator reads a bracket list literal as a value: nested, empty, with a trailing comma
  and holding any value the evaluator has, so `${[1, 2][-1]}` renders `2` and `${1 if [] else 2}`
  renders `2`. `in` and `not in` test membership in a list, a split result and a loaded sequence, so
  `${'b' in ['a', 'b']}` renders `True`. Numbers compare by value and lists and mappings by content, so
  `${1 in [1.0]}` and `${[1] in [[1]]}` render `True`. Each comparison is charged to the evaluation-step
  ceiling by what it reads.
- The built-in evaluator compares two lists or two mappings with `==` and `!=` by content, so
  `${[1, [2]] == [1.0, [2]]}` renders `True`, as does `${dict(a=1, b=2) == dict(b=2, a=1)}`, key order not
  counting. A list or a mapping is unequal to a value of any other kind, where the comparison used to
  refuse. An ordering between two lists, such as `${[1] < [2]}`, is refused as unsupported and left to
  eval-python, and so is a test for membership in a list written inside a chain of comparisons, such as
  `${2 == 2 in [2]}`.
- The built-in evaluator writes a list or a mapping as text as xacro writes it, so
  `${[1, 2.0, 'a']}` renders `[1, 2.0, 'a']` and `${dict(a=[None])}` renders `{'a': [None]}`. It does so
  in an attribute, in mixed and element text, through a property, a macro default and a macro argument,
  from `$(eval ...)`, for an argument holding one that `$(arg)`, `xacro.arg` or the evaluation command
  reads, under `%s`, and in the text of `xacro.message` and its siblings. `%r` and `%a` of a list or a
  mapping are answered too, beside `%s`; the two still refuse a string. The text is bounded by the
  string-length ceiling while it is written. A list or a mapping holding a string with a non-ASCII
  character, as an element or a key at any depth, is refused as unsupported and left to eval-python.
  Each of these used to refuse, and the `warn` and `skip` policies kept the expression as written; a
  description relying on that now gets the text. A whole include filename that evaluates to a list or a
  mapping keeps refusing, as an include namespace and a property name do.
- The built-in evaluator slices a list as Python does, so `${[1, 2, 3, 4][:2]}` renders `[1, 2]`,
  `${[1, 2, 3, 4][::-1]}` renders `[4, 3, 2, 1]` and a bound past the list, however large, stops at its
  end. A bound is an expression that yields an integer, a boolean or `None`. A slice of a string is
  refused as unsupported and left to eval-python.
- The built-in evaluator joins two lists with `+` and repeats one by a whole number with `*`, so
  `${[1] + [2]}` renders `[1, 2]`, `${[1, 2] * 2}` renders `[1, 2, 1, 2]` and `${[1] * -1}` renders `[]`.
  Every element a slice, a sum or a repetition produces is charged to the collection-element ceiling, and
  the text or the digits it holds to the byte ceiling, before the list is built. As in xacro, a mapping
  taken out of a loaded list by `+` or `*` answers no dotted read, where one taken out by a slice does.
- The built-in evaluator calls `len`, `str` and `list`, so `${len([1, 2])}` renders `2`, `${'joint' + str(1 + 1)}`
  renders `joint2` and `${list('ab')}` renders `['a', 'b']`. `len` counts the characters of a string, the elements of a
  list and the entries of a mapping; `str` writes what the evaluator writes as text; `list` takes the characters, the
  elements or the keys. A number or `None` given to `len` or `list`, and an argument the function does not take, refuse
  as expression errors. `str` of a list or a mapping holding a non-ASCII string is left to eval-python, as that text is.
  A property or a macro parameter of one of these names is what the name reads, and calling it refuses. `python.len` and
  the other `python.` spellings are still left to eval-python.
- The built-in evaluator lowers and replaces in a string, so `${'AICO1-V2'.lower().replace('-', '_')}` renders
  `aico1_v2`. `replace` takes a count, positionally or as `count=`, and an empty text to find matches before every
  character and at the end, as in xacro. The length of the result is checked against the string-length ceiling before it
  is built. A text or a count of another kind refuses as an expression error. Lowering a string that holds a non-ASCII
  character is refused as unsupported and left to eval-python.
- The built-in evaluator answers `keys()` on a loaded mapping and on one `dict(...)` built. The result goes into
  `list(...)` and `len(...)`, takes `in` and `not in`, and has a truth value, so `${list(dict(a=1).keys())}` renders
  `['a']` and `${'a' in dict(a=1).keys()}` renders `True`. It is not a list: indexing, slicing, adding to or repeating
  it refuses as an expression error, as it does in xacro. Compared for equality, ordered against another such result,
  subtracted or given alone to `min` or `max`, it is refused as unsupported and left to eval-python. It has no text in
  this evaluator, so written into a document it refuses and asks for `list(...)` around it. `values()` and `items()`
  still refuse.
- `value::make_keys_view` and `value::is_keys_view()`: the result of `keys()` is a sequence carrying a mark, and the
  query tells it from a list.
- A substring test in the built-in evaluator is charged evaluation steps for the places its text can start, and a read of
  a long string a step for each thousand bytes, so a search that would run for seconds refuses as exhausted.
- The built-in evaluator reads a list comprehension with one `for`, one variable and any number of conditions, so
  `${[x * 2 for x in [1, 2, 3] if x > 1]}` renders `[4, 6]`. It runs over the elements of a list, the characters of a
  string and the keys of a mapping. The variable hides a property, a function or an include namespace of the same name
  and is gone once the comprehension ends; a property read inside the loop does not see it. Each item is charged an
  evaluation step and a further one for each thousand bytes read again for it, and each kept element is charged to the
  collection-element ceiling with the text it holds to the byte ceiling. A comprehension enters three expression-depth
  levels beside that of its bracket. A generator expression, a second `for` in one comprehension, a variable that
  unpacks its item, and a set or mapping comprehension are refused by name as unsupported and left to eval-python.
- `evaluator_construct::list_comprehension`, named `"list-comprehension"`: a load reports a comprehension that answered.
- `evaluator_construct::sequence_slice`, named `"sequence-slice"`: a load reports a slice it took of a
  list, a split result or a loaded sequence.
- `value::without_yaml_origin()`, which answers the value without the mark an auxiliary document's values
  carry.
- `evaluator_construct::list_literal` and `evaluator_construct::sequence_membership`, named
  `"list-literal"` and `"sequence-membership"`: a load reports a list literal it read and a membership
  test it answered in a list, a split result or a loaded sequence.
- Five more robot documents load with the built-in evaluator alone; none needs Python. They are the
  `Rizon4` and `AICO1-4-V2` models of `flexivrobotics/flexiv_description` 3.0.0, the `openarm_v20`
  document of `enactic/openarm_description` 1.0.0, each at the commit the corpus pins, and `fr3_duo`
  and `mobile_fr3_duo_v0_2` of the `frankarobotics/franka_description` release the corpus pinned
  already. The corpus test loads each, and the live comparison holds each whole to what xacro renders.
- `meios::value::depth`, the nesting depth of a value: zero for a scalar, and one more than its deepest
  element for a sequence or a mapping.
- `meios::value::make_kept_source` and `is_kept_source`: a string that is the source text of an
  expression a lenient policy left unevaluated.

### Changed

- `${name}` no longer reads an argument: it refuses under `undefined_property` and names the `$(arg name)` spelling.
  Arguments and properties are two tables now, as in xacro. A property no longer changes what `$(arg name)` answers, and a
  property's `default=` binds when an argument has the same name.
- `$(arg name)` above the argument's declaration refuses under `unresolved_arg` unless the caller supplied a value. It used
  to read the default written further down.
- A property is evaluated when it is first read, so it may name one defined later, and one that is never read cannot fail
  the load. A property whose value depends on itself refuses with each step named.
- A relative include is looked for beside the file that writes it. Inside a macro that is the file calling the macro.
- `and` and `or` yield the operand that decides them, so `${0 or 5}` renders `5` where it rendered `True`.
- A macro call that sets an undeclared parameter, or passes an element no block parameter takes, refuses. Both were ignored.
- A macro defined inside another macro is gone once the call returns.
- Reading a property after `remove="true"` refuses instead of rendering nothing.
- A property name must be one an expression can read and may not open with two underscores. Any other name refuses where it
  is written.
- A property written over a built-in name such as `pi` now takes effect, with a warning. It was ignored.
- A quoted property value binds the text inside the quotes, so `value="'a b'"` binds `a b`.
- `$(arg a b)` refuses; the second word was ignored. A run of `$` before anything but `{` or `(`, as in `a$$$b`, refuses,
  and `$${b}` writes `${b}`.
- An integer literal other than zero refuses when it opens with a zero, as in `${010}`.
- `meios info` prints `total_dof` and `independent_dof` in place of `dof`, counted from each joint's motion, the second with
  the joints that mimic another taken off.
- The command line drops an argument override with an empty name or value and says so. `:=3` used to be an error.
- `meios::eval-python` needs Python 3.11 or later. It starts the interpreter without the working directory on its module
  path and without its signal handlers, and uses an interpreter the program already runs.
- Under the `warn` and `skip` policies, no expression computes on the source text of an unsupported
  one. With a property `p` written `${(1,2)}`, `${len(p)}` rendered `8` and
  `<xacro:if value="${len(p) == 2}">` dropped its content. Now an expression reading `p` is unsupported
  itself: it is left as written in text and attributes, and a condition refuses under
  `unsupported_expression`. This holds through a copy, a macro parameter and an argument. `${p}`
  and `$(arg a)` alone still write the text. `meios::eval-python` keeps no such text.
- The built-in evaluator refuses to build a list or a `dict(...)` nested deeper than 128 levels, under
  `expansion_budget_exceeded`, where a `dict(...)` nested through properties could exhaust the stack. A
  string, and the digits of an integer past 64 bits, kept in either now count against the byte ceiling
  once for each copy.
- The built-in evaluator refuses an auxiliary document that builds a list or a mapping nested deeper
  than 128 levels, under `expansion_budget_exceeded` at every policy. A chain of YAML anchors, each
  wrapping an alias to the one before, could build one, and a long chain overflowed the stack when the
  value was released. A shorter chain past the bound loaded before and refuses now.
- The built-in evaluator refuses `min` and `max` of one list, one mapping or one string that is not
  exactly one character as unsupported, left to eval-python. Before, it handed the argument back as the
  answer, so `${max('abc')}` rendered `abc` where xacro renders `c`. One number and a one-character
  string answer as before.
- An include filename holding a glob character no longer refuses under `unresolved_include` when no
  file has that exact name; it is globbed instead.
- Under the built-in evaluator a raw U+0001 to U+0004 written directly into element text or an
  attribute now refuses at the element, as any character XML 1.0 forbids does; before, it was erased. A
  CDATA section and the values of `xacro:attribute` and `xacro:element` still erase it. An evaluation
  result holding U+0003 or U+0004, such as `l${'%c' % 3}x`, now refuses the same way instead of being
  written as `None` or as the spelling of an infinity.
- Under the `warn` and `skip` policies, an expression that resolves keeps its informational records
  as well as its warnings, so a `xacro.message` or `xacro.print_location` record is not dropped.
- The evaluator ceiling on the magnitude of an exponentiation's real operands bounds a finite operand
  only, so `${2 ** 1e999}` renders `inf` rather than crossing the ceiling.
- A string left of `%` is a format rather than an operand with no arithmetic meaning, so `${'x' % 'y'}`
  now refuses as an expression error (the format has no conversion for its operand) instead of as
  unsupported.
- A string added to an operand that is not a string, a string repeated by a count that is not an
  integer, and a string ordered against an operand that is not a string, as in `${'mesh.' + 2}`,
  `${'ab' * 1.0}` and `${'a' < 1}`, now refuse as expression errors and no longer suggest
  eval-python, which refuses them too. Under the `warn` and `skip` policies they refuse instead of
  leaving the expression as written. A called `values` or `items` on a loaded mapping still
  refuses as unsupported but no longer suggests eval-python, which writes no such view as text.
- Generator expressions and lambdas, and raw, triple-quoted and side-by-side string literals, as in
  `${max(x for x in l)}`, `${(lambda: 3)()}`, `${r'a'}`, `${'''a'''}` and `${'a' 'b'}`,
  now refuse under the built-in evaluator as unsupported and suggest eval-python, which reads them,
  instead of refusing as malformed or as an unbound name. Under the `warn` and `skip` policies they are
  left in the output as written, as any unsupported expression is. An unterminated raw or
  triple-quoted literal refuses as an unterminated string.
- Diagnostics from the built-in evaluator and the xacro expansion are now worded in meios's own
  terms rather than repeating Python's or xacro's messages. The refusal classification is unchanged:
  every refusal keeps its diagnostic code, failure kind and location, so code that branches on the
  code is unaffected. A character no name admits is now named by its code point alone, and a
  refusal naming an operand's kind gives it the right article, as in "an integer".
- Under the python evaluator, a read of an include-namespace member that nothing binds no longer
  suggests the argument command, matching the built-in evaluator. A message the interpreter raises
  itself is still passed through as the interpreter wrote it.
- Path containment is one rule for every reader: an include, an auxiliary document and a mesh are
  admitted when the operating system's canonical form of the path lies under an admitted root. The
  roots are the directories of the reading document and of the top-level document, each configured
  package root, and each directory a source layer was configured with: a directory or bundle layer's
  root, each `ROS_PACKAGE_PATH` entry and each ament prefix's `share`. Each package a directory or
  ROS layer finds, and each package directly under a configured package root, also admits the real
  directory holding its `package.xml`, or its `manifest.xml` where its `package.xml` does not lead to
  a regular file, for a mesh as for an include and an auxiliary document and under every `meios::load`
  overload, so a colcon `--symlink-install` workspace loads through `install/` with the default
  options, while a file the build generated into `build/` refuses with `uncontained_asset` until its
  directory is registered as a package root. `docs/security.md` states what the rule defends and what
  it does not. A file v0.2.2 loaded that now refuses with `uncontained_asset` only because its path
  reaches outside every admitted root is refused by design, as `docs/security.md` states; registering
  its directory as a package root admits it again. This covers no change in which packages discovery
  finds or what it names them.
- A configured root the operating system cannot resolve, such as a link that loops, is reported only
  for a path that would lie under it as spelled or as resolved, under `unresolved_asset` with the
  failure as its cause; any other path is judged by the remaining roots, so one naming a file outside
  every root refuses under `uncontained_asset` and one naming nothing is a missing asset. v0.2.2
  refused a mesh or an auxiliary document no other root held under `unresolved_asset`, naming the
  failure.
- A relative include whose `..` climbs above its document is judged by where it lands, as a mesh's
  is: it is read under an admitted root, refused with `uncontained_asset` when it names an existing
  file elsewhere, and reported as an unresolved include, skipped when optional, when it names nothing.
  v0.2.2 refused every such climb as a structural error.
- A relative mesh or auxiliary document whose path lands under a source layer's root now resolves
  there, as one landing under a configured package root does.
- An auxiliary document naming a file outside every admitted root, spelled absolute, with a leading
  `..` or through a link beside its document, now refuses under `uncontained_asset` at its
  `file:line`; a `package://` one a bundle refuses does the same. v0.2.2 refused each under
  `unresolved_asset`. Under `meios::load` the refusal leaves two `uncontained_asset` records, the
  resolver's own, which names no line, and the located one the load ends on. A missing one is still
  `unresolved_asset`, wherever its spelling would land.
- A target that does not exist is a miss for every reader, wherever its spelling would land. A mesh or
  a texture naming nothing outside every root, spelled relative, absolute or as a `file://` URI, is a
  missing asset graded by the missing-asset policy, so `warn` and `skip` load past it, where v0.2.2
  refused it under `uncontained_asset` at every setting; the folder writer lists such a mesh as
  unresolved and copies nothing for it. An optional `package://` include whose target does not exist
  is skipped with a note, through a link out of its package's directory below the package too, where
  v0.2.2 refused it under `unresolved_include`. A file that exists outside every root still refuses
  under `uncontained_asset` at every setting.
- `directory_source::try_locate` answers a file that exists outside every directory it admits on the
  error arm, as `operation_kind::contain`, and logs nothing; v0.2.2 logged an `uncontained_asset`
  record with no location and answered a miss. Its `locate` logs that record and answers a miss as
  before.
- A directory, bundle or ROS layer asked for a name that leads out of every directory it admits to
  nothing answers a miss and logs nothing, through `locate`, `try_locate` and `path_of` alike; v0.2.2
  logged an `uncontained_asset` record with no location for it, on which a `meios::load` of such a
  `package://` mesh failed. A name leading to a file outside them is still refused and, through
  `locate`, logged.
- `source_stack::try_locate` and `source_stack::locate` end a lookup at a layer's containment refusal:
  no lower layer is asked for the file, and the shadow note names each lower layer that holds it. The
  logging `locate` now asks a layer's `try_locate` first and its `locate` only after a failure, so the
  layer still logs its own record; a source with `locate` alone is asked exactly as before.
- A `$(find p)` outside an include's filename, in an attribute or a property, ends at a layer that
  finds `p`'s directory outside every directory it admits and fails under `unresolved_find` at its
  line; v0.2.2 named the next layer's directory for `p`.
- A source you write with `locate` alone does not end a lookup at a refusal, since it has no way to
  report one, so a lower layer holding the name answers in its place, and with none its `package://`
  mesh or auxiliary document refuses under `unresolved_asset`. Giving it `try_locate`, failing with
  `operation_kind::contain`, ends the lookup there. `docs/known-limitations.md` states it.
- A `resolved_asset` a ROS layer answers carries as its source root the canonical `ROS_PACKAGE_PATH`
  entry or ament `share` it admitted the file under, or the real directory of a symlink-installed or
  linked package's `package.xml` or `manifest.xml`, with the file's path below it as its source
  relative path, as a directory layer's does. v0.2.2 carried the package's directory and the
  path as asked.
- ROS package discovery names a package it finds by its `manifest.xml` after its directory, as rospack
  and rospkg do, and never after a `<name>` in it; a package directory reached under several names,
  itself and links to it, is listed under each, as rospack and rospkg list it. A `package.xml` is still
  looked for first, and a package found by it keeps the `<name>` it holds. A manifest of either name
  that does not parse, and a `package.xml` with no `<name>`, is passed over with a warning naming the
  file. v0.2.2 named a `manifest.xml` package after a `<name>` element in it: one whose `<name>`
  differs from its directory is no longer found under that `<name>`, and a well-formed one with no
  `<name>` is now listed, ahead of a package of the same name found after it.
- The built-in evaluator refuses a value that has no text form with one `expression_error` saying so:
  an include namespace or `math`, `python` or `xacro` written as text, a function named without a
  call (`${sin}`, `${math.sin}`, and `$(eval env)` or `$(eval sin)` in the evaluation command), a
  mapping operation of a loaded document named without a call (`${c.items}`), and a bytes literal
  (`${b'a'}`). xacro writes each as its Python representation, most with a memory address. A function
  name used to refuse as undefined, and a bytes literal as malformed.
- In the built-in evaluator a colon is read where a slice may hold one, so what is wrong in a slice is
  refused for its own cause. A bound of another kind (`${xs['a':]}`), a zero step (`${xs[::0]}`), a slice
  of a value that is no list (`${None[:1]}`) and a malformed one (`${xs[1:2,]}`) refuse as
  `expression_error` under every policy. So do a list added to, repeated by or ordered against another
  kind (`${[1] + 'a'}`, `${[1] * 'a'}`, `${[1] < 2}`) and a function given what it cannot read
  (`${len(1)}`), and an index past a list literal (`${[1][5]}`) refuses as `undefined_property`, as one
  past a loaded list does. A slice, a list literal and these functions used to refuse as unsupported,
  where the `warn` and `skip` policies kept the expression as written; a description relying on that
  for one of these now stops. A colon anywhere else is refused in a branch that is not taken too, so
  `${1 if True else 2: 3}`, which rendered `1`, refuses as it does in xacro, and `${dict(a:1)}` refuses
  as `expression_error`.
- Under the built-in evaluator a list or a mapping that cannot be written into text refuses as
  `unsupported_expression`, so the `warn` and `skip` policies keep its expression verbatim; before, any
  list or mapping there refused as `expression_error` under every policy.
- eval-python writes a null result as `None` without a warning, as the built-in evaluator does, and
  refuses a value with no text form in the built-in evaluator's wording: a namespace (`${math}`, an
  include namespace `${n}`), a function or type named without a call (`${len}`, `${int}`), an
  operation bound to a value (`${(1).bit_length}`) and any other value with no text form, such as a
  bytes value, a frozenset or a range, are each refused as having no text form, without a memory address.
- A `revolute`, `continuous`, `prismatic` or `planar` joint whose `<axis>` is all zeros, or gives no
  `xyz`, now loads with the zero vector and one `zero_axis` warning located at the `<axis>` element,
  instead of being refused under the strict setting (as `zero_axis` or `missing_required_field`).
  `cleared_by(diagnostic_code::zero_axis)` is now `completeness::none`, so the warning clears no
  claim. On a `fixed` or `floating` joint either axis still loads silently.
- The URDF profile's two axis rules carry new identifiers that say what each rule now does:
  `rule:axis-xyz-required` is now `rule:axis-no-xyz-reads-zero` and `rule:axis-nonzero-when-used` is
  now `rule:axis-zero-warns-when-used`. A reference to either old identifier should use the new one.
- The built-in evaluator resolves a chain of deferred properties, each property's text reading the
  next, without nesting one evaluation inside another for every property of the chain. A chain of any
  length now renders where it refused with `expansion_budget_exceeded` after nine bare reads (fewer
  inside arithmetic or parentheses), and its stack use no longer grows with its length. A chain deeper
  than the 164 properties xacro resolves also renders, an extension, since xacro refuses it. Each
  deferred property evaluated is charged one evaluation step, so the step ceiling bounds a chain of
  any length. A refusal inside a long chain is still one record naming every property it was read
  through, but a warning raised deep in a long chain may now be logged before one raised by a
  property that reads it.
- `meios::eval-python` resolves a chain of deferred properties as the built-in evaluator does. A
  chain of any length now renders where it refused with `expansion_budget_exceeded` after nine bare
  reads (four inside arithmetic or parentheses, three when the chain is itself read inside an
  expression), and the interpreter's stack use no longer grows with the chain's length. A property of
  a long chain may be evaluated more than once, so a document it loads with `xacro.load_yaml` may be
  read again, but its records are logged once.
- Under `meios::eval-python`'s restricted evaluator, an attribute whose name opens with `f_`, `co_`,
  `tb_`, `gi_`, `cr_` or `ag_` refuses under the rule `frame-attribute`, so an expression cannot walk
  a frame, code object, traceback, generator or coroutine. A mapping key spelled that way still reads
  by subscript, as in `${m['f_max']}`. The unrestricted evaluator is unchanged.

### Fixed

- The archive writer refuses an entry name that holds a backslash, begins with a drive, has a root, or names a directory or
  the archive itself, in a write and in a dry run.
- The text log writes a control character or a line separator in a message visibly, so a quoted value cannot start a further
  record.
- A URDF number may follow white space and one plus sign.
- `meios::eval-python` refuses an auxiliary document that nests a list or a mapping deeper than 128
  levels, under `expansion_budget_exceeded` at every policy, as the built-in evaluator does. A chain of
  YAML anchors, each wrapping an alias to the one before, could end the process with a stack overflow.
  A shorter chain past the bound loaded before and refuses now.
- `meios validate` reads the auxiliary documents a description loads with `xacro.load_yaml`. Before, it
  reported every such description as `unsupported-feature` and exited with 4, though `flatten` and
  `info` read it.
- A character reference XML 1.0 forbids (for example `&#x1F;`, `&#0;`, a surrogate, `&#xFFFE;` or a
  value past U+10FFFF, including a decimal too large for 32 bits) now refuses where it is written, with
  its `file:line`, in a xacro document, an included document, the argument scan and a plain URDF.
  Before, it was decoded silently, and `&#0;` cut the value short.
- A character XML 1.0 forbids that an evaluation writes into the output now refuses at the element
  that writes it, naming the code point, so `l${'%c' % 1}x` no longer renders `lx` and `${'%c' % 0}`
  no longer cuts an attribute short. Under `meios::eval-python` the four container-marker code points
  are still taken out of the output. The bundle writer refuses a record string holding a NUL as
  `xml_unencodable` instead of truncating it.
- A backslash-escaped quote inside a string literal no longer ends the literal when the end of a `${`
  span is found, so `${'it\'s'}` renders `it's` under eval-python instead of refusing as an
  unterminated substitution. The built-in evaluator refuses that span as unsupported, leaving the
  escape to eval-python.
- A `package://` include, mesh or auxiliary document whose answering source layer, a directory,
  bundle or ROS layer, finds the file outside every directory it admits no longer falls through to a
  lower layer's copy of the same name: it refuses under `uncontained_asset` at its `file:line`.
  v0.2.2 expanded the lower layer's copy of an include under `meios::expand`, and under `meios::load`
  refused the include, the mesh and the auxiliary document with an `uncontained_asset` diagnostic
  carrying no location.
- A `package://` include whose answering source layer finds the package's directory itself outside
  every directory it admits, such as a link out of every root to a directory holding no
  `package.xml` or `manifest.xml`, now refuses under `uncontained_asset` at its `file:line`, optional
  or not, whether or not the file is there, and whether or not a lower layer holds the package; no
  lower layer's copy is read. v0.2.2 refused it under `unresolved_include`, optional or not, where no
  lower layer held the file; where one did, `meios::load` refused it with an `uncontained_asset`
  record carrying no location, and `meios::expand` logged that record and read the lower layer's copy
  of a required include and included nothing for an optional one. A package directory that is a link
  to nothing is not found, and the next layer holding the package answers.
- A `$(find p)` that leads an include's filename, where the first layer naming `p` finds `p`'s
  directory outside every directory it admits, now refuses under `uncontained_asset` at the include's
  `file:line`, optional or not and whether or not the file is there, and no lower layer's copy is
  read, a layer that serves only bytes included; one that serves only bytes and is ranked above it
  still answers. v0.2.2 refused it under `unresolved_include` where no lower layer held the file;
  where one did, `meios::load` refused it with an `uncontained_asset` record carrying no location,
  and `meios::expand` read that layer's file, as it read the file of a layer below that serves only
  bytes.
- A ROS layer judges each lookup against the `ROS_PACKAGE_PATH` entry or the ament prefix's `share`
  it found the package under, as the containment rule states, never against the package's own
  directory. Where that directory is a link out of every root, such as an ament `share/<package>`
  linking to a directory that holds no `package.xml` or `manifest.xml`, a `package://` mesh, include
  or auxiliary document there refuses under `uncontained_asset` at its `file:line`, so a folder
  bundle copies nothing from there. An include there, `package://` or find-led, refuses whether or
  not the file is there, optional or not, and no lower layer's copy is read. A mesh or an auxiliary
  document missing there is a miss, and the next layer holding it answers. A `$(find p)` outside an
  include fails under `unresolved_find` at its line. v0.2.2 loaded such a mesh from the linked
  directory, and a folder bundle copied it. Through a `ROS_PACKAGE_PATH` entry, v0.2.2 read the
  include and the auxiliary document there as well; through an ament `share`, it refused them under
  `unresolved_include` and `unresolved_asset`. A `$(find p)` named the linked directory. Over a
  linked directory holding nothing, `meios::load` and `meios::expand` read a lower layer's copy of a
  required include and included nothing for an optional one. A package directory that is a link to
  nothing is not found, and the next layer holding the package answers.
- A rosbuild package, whose `manifest.xml` holds no `<name>`, is now found through a
  `ROS_PACKAGE_PATH` entry, directly under the entry or through a link, and its `package://` mesh, its
  includes and its auxiliary documents load. v0.2.2 never listed it.
- On Windows, ROS package discovery no longer throws `std::system_error` out of the
  `ros_package_source` constructor for an ament index entry, or a directory under a
  `ROS_PACKAGE_PATH` entry, whose name the active code page cannot spell; it passes the entry over
  with a warning and lists the rest. v0.2.2 threw for such an ament index entry.
- A `ROS_PACKAGE_PATH` entry that is itself a package directory is now listed under its name, as
  rospack and rospkg list it, and the packages below it are still listed. Its `$(find)` is written as
  its absolute path, as rospkg writes it, so an entry spelled `.` never leads a find-led include or
  mesh to a same-named file beside the document; found by its `manifest.xml`, it is named after the
  last element of its absolute path, and the filesystem root, which has none, is passed over with a
  warning. Such an entry is read where its text leads, with `..` taken textually, as rospkg reads it,
  while the walk below it goes where the operating system resolves it, as v0.2.2 walked it. An entry
  that is itself a package and holds a `CATKIN_IGNORE` file is not listed, as neither tool lists it.
  A package under a directory holding `AMENT_IGNORE` is now listed too, as they list it. v0.2.2
  listed neither, so a package listed now can take its name ahead of a package of the same name
  found after it.
- A directory under a `ROS_PACKAGE_PATH` entry that cannot be read, unless for want of permission, is
  now passed over with a warning naming it, and the packages beside it are still listed; v0.2.2 ended
  the entry's walk there without a word. The walk holds one directory open at a time, so a deep tree
  no longer runs it out of descriptors. A `CATKIN_IGNORE` hides its directory only when it is a
  regular file, or a link to one, as rospack reads it; v0.2.2 also hid a directory holding a
  directory of that name.
- An ament index entry names a package only when it is a regular file, or a link to one, whose name
  does not begin with a dot, as ament_index_python reads it, so a directory, a dangling marker left by
  a removed build, or a dot-named file in one prefix no longer hides the package of that name in a
  later prefix. v0.2.2 listed every entry. A prefix whose index cannot be read, other than for want
  of one, is now passed over with a warning naming the index; v0.2.2 passed it over without a word.
- On Windows, `ROS_PACKAGE_PATH` and `AMENT_PREFIX_PATH` are now read as wide strings, so an entry or
  a prefix whose path holds a character the active code page cannot spell is read in full and the
  packages under it are listed; v0.2.2 read the code page's spelling, with that character as `?`, and
  listed nothing there.
- A path that ends in a separator after a file, a mesh `meshes/m.stl/` or an include
  `$(find p)/urdf/c.xacro/`, refuses on every platform, macOS included, where the operating system
  resolves such a spelling to the file itself.
- An include namespace read for its truth under eval-python, as in `${'a' if n else 'b'}`, is false
  when the include stored no property, as under the built-in evaluator; before, it was always true.
- Under eval-python a null bound to a property or a macro parameter stays null instead of becoming the
  text `None`, so `${a == None}` over a property `a` bound to `${None}` renders `True`, and a condition
  over null reads as false, so `<xacro:if value="${None}">` is not taken instead of refusing.
- Under eval-python an infinity or NaN keeps its value across a property, also inside a list or
  mapping and as a unit-tagged scalar of an auxiliary document, so `${a + 1}` over a property bound to
  `${float('inf')}` renders `inf` and `!meters 1e400` reads as `inf`; before, a non-finite result
  refused. A condition over one is taken as xacro takes it, so `<xacro:if value="${1e999}">` takes
  its body, as does one over `${float('nan')}`, where it refused as not a boolean; the value still
  writes as `inf`, `-inf` or `nan`.
- Under `meios::eval-python` a set crosses into a property or a macro argument as a set, so
  `${'a' in p}` over a property `p` bound to `${python.set('a b'.split())}` renders `True` and
  `${python.set(p) - python.set(['a'])}` renders `{'b'}`, and written into a document it writes its
  display, as `{1, 2}` or `set()`; before, it refused as a set value with no text form. A frozenset
  still has no text form.
- Under `meios::eval-python` a condition over a container result takes the container's truth, as xacro
  does, so `<xacro:if value="${python.set(['a']) - python.set(['a'])}">` skips its body and one over a
  non-empty list, tuple, dict or set takes it; before, it refused as not a boolean. A property's
  `remove` and `lazy_eval` and an include's `optional` read such a result the same way.
- A property that `meios::eval-python`'s restricted evaluator evaluates while another expression reads
  it no longer runs above a frame of the evaluator's own setup, through which an expression could
  reach the unrestricted builtins.
- The built-in evaluator refuses a line break, LF or CR, between two tokens outside brackets, also
  one that ends a comment, and a raw line break inside a string literal, as Python's expression
  grammar does, in `${}` and in `$(eval)` alike: `${1&#10;+ 2}` refuses as a line break outside
  brackets and `${'a&#10;b'}` as an unterminated string. Before, the first rendered `3` and the
  second rendered the break into the text. A break inside brackets, as in `${(1&#10;+ 2)}`, or only
  at either end of the expression still reads.
- Under the built-in evaluator an auxiliary document's real past the double range reads as an
  infinity or a zero of its sign, as PyYAML reads it, so `r: 1.0e+400` renders `inf`,
  `r: -1.0e+400` renders `-inf` and `r: -1.0e-400` renders `-0.0`, instead of refusing as a number
  outside the range the evaluator reads. A real whose exponent carries no sign, such as `1.0e400`,
  is still text.

## v0.2.2

### Added

- `load()` now hands back the resolved robot model through an error channel: a consumer receives
  either a fully resolved `model<double>` or a typed `file:line` diagnostic, never a half-built
  model to guess about. Both arms carry every diagnostic the document raised, in source order, so a
  failed load reports the whole document rather than the first problem in it.
- A result states what it is claiming. Three independent claims travel with it: that the document
  was parsed whole, that its topology reconstructed, and that every asset it references resolved.
  They are facts about different things rather than a ranking, and a load may hold any combination —
  a description can be parsed whole and still describe a topology meios refuses. Branch on the
  claims instead of on the presence of a value.
- `load_into` drives your own `model_sink` straight from a path on disk. The sink is reached only
  after the load has succeeded, so a failed load leaves it untouched and there is no rollback
  contract to honor. It is the engine tier without the two-step.
- A published URDF profile. `docs/urdf-profile.md` states every rule the reader enforces, the
  diagnostic code each refusal carries, the frame and unit conventions the numbers follow, and every
  place the profile decides something the specification is silent about or departs from something it
  states. A rotation reference file ships alongside it with worked values a consumer can check its
  own implementation against.
- The resolved model carries its topology. Link parentage and a root-first traversal order are
  exposed to the consumer rather than being discarded during resolution.
- A documented consumer surface. The exported, installed `meios::urdf` target — the one a newcomer
  links to reach the public API — is now spelled out for both the FetchContent and `find_package`
  integration paths.
- An unrestricted Python evaluator, for a consumer who wants the wider expression surface
  deliberately. It is a separate class reachable only from code: the command-line tool never
  constructs it and carries no flag for it.

### Changed

- **Breaking.** Expanding or substituting a xacro document directly now hands back either the
  finished result or a typed diagnostic, never a success flag beside a half-built document. On the
  way out you get the expanded document — or the substituted text — and nothing else, or a
  diagnostic naming the `file:line` that failed, the code for what failed there, and the underlying
  system cause where the failure came from one. That diagnostic is reported once through the sink
  you supplied and handed to you as the failure arm, so there is nothing to log twice and nothing to
  reconstruct from message text; warnings and every other non-fatal diagnostic keep travelling the
  sink as before. An expression left alone by a permissive evaluation policy is still a success with
  the span untouched. A failed `<xacro:include>` read also now names what went wrong — a missing
  file, a directory where a file was expected, a read that failed part-way — and the operating
  system's own reason for it, instead of reporting only that something could not be read. Callers
  branch on the result; `docs/evaluation.md` states the contract in full.
- **Breaking.** A description that says something meios cannot read is now refused instead of
  quietly completed. A two- or four-component offset, an unparseable or non-finite number, a missing
  mass or inertia component, a misspelled or absent joint type, an unrecognized geometry shape, a
  bounded joint with no limit, a blank or duplicated name, a joint naming a link that was never
  declared, a mimic naming a joint that does not exist, a joint told to turn about a zero axis, and
  an inertia tensor that no rigid body could have: each of these used to load clean and produce a
  robot the document never described. Each is now a refusal with a code and a `file:line`. If a
  description of yours stops loading, `docs/urdf-profile.md` names the rule and why it exists.
- **Breaking.** The document-validity policy is now `fail`, `warn` and `skip`, matching its three
  siblings, and it defaults to `fail`. It also governs a wider class than before: rules about what a
  document may say answer to it, while identity and reference integrity are refused at every setting
  and cannot be softened. The graph policy is correspondingly narrower — it governs root count,
  cycles, reachability and multiple parents, and no longer reopens a dangling link reference.
- **Breaking.** An unresolved `package://` or `$(find)` asset now fails the load by default. Lower
  `on_missing` to `warn` and the load succeeds, withholds its deployment claim, and names every
  asset that failed, one diagnostic each.
- The library is silent by default. Diagnostics travel through a caller-installed sink instead of a
  stream the library chose; a program that installs no sink emits nothing on its own, and reads the
  same diagnostics off the result afterwards.
- A consumer can collect diagnostics straight into its own record type. The diagnostic sink accepts
  a caller-defined type that receives each `(level, code, message)`, so records land in the
  consumer's representation without an intermediate format.
- Project status moved to public preview, with the README documenting the exported consumer target
  and the integration path a first-time adopter follows.
- The Python evaluation enrichment now restricts what a description's expressions can reach. An
  expression that reaches past the supported subset — the import machinery, the filesystem, the
  process — is refused with a located diagnostic naming the rule that refused it, instead of being
  executed. `docs/evaluation.md` states the subset, the refusal rules, and where they diverge from
  canonical xacro.
- An auxiliary configuration file loaded from an expression now resolves through the same source
  stack as every other asset. A `package://` or `$(find)` spec resolves the way a mesh does, a
  relative spec resolves against the document it is written in, a source layer that serves bytes
  rather than a path works, and a spec that resolves outside every containment root is refused.

### Fixed

- The command-line tool's help text now describes what the `resolve` and `deps` commands actually
  accept — `resolve` reads a `package://<pkg>/<rel>` reference and fails loudly on anything else —
  and `deps` gained the `key:=value` property override and the evaluation flag its behavior always
  implied.
- A refused expression is no longer softened by a permissive evaluation policy, and no longer leaves
  the unevaluated expression behind in the flattened output.
