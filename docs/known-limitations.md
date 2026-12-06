# Known limitations

meios never fails silently, and that discipline extends to its own status: this page is the candid
list of the defects and caveats that are live right now. Each is described by the effect you
will see, not by the work that would close it. If a behavior below surprises you, it is documented
here on purpose.

## Sources and resolution

**No runtime remote fetch.** meios cannot pull a description over the network at run time. A source
whose location is only known once the program is running — supplied by a host configuration engine,
say — is not fetchable through the library; you must have the description on local disk (or fetched
during your build) before you call `load()`. Descriptions are hand-vendored today, with the licensing
exposure and unresolvable references that implies. Fetching HTTPS with a single self-contained
dependency across macOS, Linux, and Windows is not currently achievable under the library's
one-extra-dependency rule, and the rule is not bent to force it.

**A colcon `--symlink-install` workspace loads through `install/` with the default options, and a file
the build generated into `build/` refuses.** A symlink install of `ament_cmake` packages lays down real
directories under `install/` holding one absolute link per file into the source tree, `package.xml`
included: measured on a real `colcon build --symlink-install` of two packages, isolated and with
`--merge-install`. A link whose canonical target lies outside the directory it was reached through
is admitted where the target's nearest `package.xml` names the package that directory stands for, and
where the spelling as written and as the operating system reads it name one file. Under a configured
package root that package is the package directory under the root where the path lies; under a package
directory a source layer naming paths holds, a directory layer's or the ROS layer's, it is the name
the layer holds that directory under; under the directory a directory or ROS layer's find located, it
is the package the find named, so a link out of `$(find p)`'s directory into sources whose manifest
names another package
refuses, even where that name is a directory of `p`. So `install/share/p/urdf/c.xacro` linking to
`src/p/urdf/c.xacro`, with `src/p/package.xml` naming `p`, is read as package `p`'s file, and `$(find
p)/urdf/c.xacro` and `package://p/urdf/c.xacro` name that one file. With `install/share` as the root
of a merged install, a `$(find)` include, an include a find held in a property names, the climb from
one package's find into a sibling, `$(find p)/../q/urdf/a.xacro`, an auxiliary document a find names, a
`package://` include and a `package://` mesh each read. Through the ament index alone, with no package
root, a `$(find)` include of an isolated install reads, an auxiliary document a find names loads through
its package's link, and a `package://` mesh and a `$(find)` mesh resolve to one file in its package's
sources. `meios::expand` handed
the install tree as a source layer alone, with no `package_roots`, reads the merged climb too, because
the package directories that layer holds admit it. A file beside the document resolves as it does in
any tree, since its link leads into the directory the document really lives in. A link into another
package's sources, a link to a file with no `package.xml` above it, and, on POSIX, a `..` after a link
whose two readings name different files keep refusing under `uncontained_asset`, a `package://` include
of a link into another package's sources or to a file under no `package.xml` among them,
`optional="true"` included, and an auxiliary document of one as unreachable after that record. A file
anywhere under a directory a layer was configured with is admitted, as an absolute include,
`<ws>/sub/deep.xacro`, as a find's climb, `$(find p)/../sub/deep.xacro`, as an absolute auxiliary
document, and as an absolute or find-led mesh, `<ws>/sub/m.stl` or `$(find p)/meshes/a.stl`, with no
package root. A relative mesh is not: `../ws/p/meshes/a.stl` from a document outside `<ws>` refuses
unless a package root holds it. A filesystem root a layer states counts as such a directory, so a layer
configured at `/`, or at a drive root such as `W:\` on Windows, admits an absolute include and an
absolute mesh anywhere beneath it; the drive-root reading runs only on a Windows host. Those directories are a directory or bundle layer's root, a `ROS_PACKAGE_PATH` entry as
configured, an ament prefix's `share`, so `<pre>/share/other/x.xacro` reads, the directory under a
`ROS_PACKAGE_PATH` entry that the ROS layer found a package directory in, as spelled there, and every
directory between such an entry and such a directory: with a package at `<ws>/src/group/pkg`,
`<ws>/src/loose.xacro`, `<ws>/src/group/loose.xacro` and `$(find pkg)/../../loose.xacro` read. A
configured entry, a found-in directory or a directory between them that is a link admits what lies
under its target, by either spelling: with `<ws>/src` a link to another tree holding `group/pkg`,
`<ws>/src/loose.xacro` reads, and so does anything else under that link's target, so such a link to a
broad directory admits all of it. A file above such a directory or above its target, a file in an
ament prefix outside its `share`, a file beside the directory a linked package directory leads to, and
a link out of such a directory whose target lies under none of them, one leading to no package the
layer found, refuse under `uncontained_asset` unless a package root admits them; configure the
directory holding the file as a package root, or move the file into a package. In an isolated install the climb
lands in `install/p/share/q`, where nothing is, and refuses under `unresolved_include`. A file the build
generates, through `configure_file` say, lives under `build/<package>/`, which holds no `package.xml`,
so a link to it lies outside every package's sources and refuses under `uncontained_asset`. The remedy
is to configure that directory as a package root, which admits every file under it; a program may
instead raise `include_options::outside_links` above `contained`, which follows such a link where it
leads, as the entry on outside links below describes for each level. The manifest keeps the difference as the `install_link_generated_file` row. A root that is
itself a link is read through the directory it leads to. The ROS layer registers a package whose
directory is a link under the directory the link leads to; through `ROS_PACKAGE_PATH`, a package file
that is a link staying inside its package reads as it does through a configured root, a package under an
entry that is itself a link reads, and a package file whose link leads out of its package refuses, with
an `uncontained_asset` record naming the package and the path within it. The link rule is a directory
or ROS layer's: served as a `bundle_source`, the same tree's files refuse under `uncontained_asset` when
looked up as `package://` references, and the bundle says it holds none of them, since a bundle is
meant to hold every file it serves; bundle the files themselves, or serve the tree as a directory
layer. A find the bundle answers names the bundle's package directory and keeps that containment: a
`$(find)` include, a held find and a `$(find)` auxiliary document under that directory refuse a link
out of the bundle as the `package://` spelling of the same file does. A source a program writes against
the `package_source` concept follows the rule nowhere either, whatever kind its `capabilities()`
report.
A directory or ROS layer's answer to whether it holds a linked file, and the path it names for one,
agree with its lookup, so the shadow note names a lower directory layer holding the same linked file
as it names one holding a plain file. An `ament_python` package did
not build under the toolchain measured, so its layout is not covered, and a package installed as one
linked directory is covered only by layouts built by hand.

**A relative asset path anchors to the top-level input document, not to the file it was written in.**
After include and macro expansion a description is commonly assembled from many files, and a
`<mesh filename="meshes/base.stl">` written inside an included file is still measured against the
directory of the document you handed `load()`. Where those two directories differ, that reference does
not resolve. Anchoring to the writing file needs a map from an expanded node back to the document that
produced it, and none is built. The `package://` form is unaffected, and it is what real descriptions
overwhelmingly use. The full rule is in [asset resolution](asset-resolution.md).

**A relative include resolves beside the document that writes it, and refuses to climb above that
directory unless the caller admits the climb.** This evaluator joins `<xacro:include
filename="arm.xacro"/>` onto the directory of the file that writes it, at the path that file was named
by: inside a macro body the anchor is the document that calls the macro, a nested include reads the file
beside the include that names it, and a document opened through a link anchors at the link rather than
at the file the link points to. A relative include found neither there nor, for a document a layer
served, in that layer refuses under `unresolved_include`, and no configured source's same-named copy
stands in. A document named by a relative path anchors its relative includes at the working directory. A
document expanded under no name, handed to `meios::expand` with an empty document path, reads its
relative includes beside the directory `include_options::unnamed_document_directory` names, under the
containment a named document's directory keeps, so a climb above it refuses and a link in it leading out
of every admitting directory refuses at the default link level, `contained`, and an absolute include filename
landing inside that directory is admitted as it is in a named document's directory; while that member
is empty it reads beside nothing, such an include refuses, and the absolute one refuses under
`uncontained_asset` unless a package root or a source layer admits it. No working directory is read to
anchor it. A document a package lookup served, `package://` or `$(find)` through a directory, bundle or
ROS layer, anchors the same way, at the path the lookup named it by, `root/package/relative`, even
where that path is a link;
the file the link leads to stays its identity, the file its cycle check keys and its read opens.
Measured on a package file that is a link into another directory, each of the two directories holding a
same-named sibling, its nested include and its auxiliary document read the sibling beside the named
path. A relative include in a document a memory source served, a layer that serves bytes, is asked of
that layer under the document's package and directory, with or without a `..` element, since a document
the layer materialized holds no links. Nothing beside the file the layer materialized decides it, so the
include resolves the same whatever an earlier include made the layer write, the file it answers carries
the layer's record, and what the layer lacks refuses as not found: with `c.xacro` included before
`sub/../c.xacro`, whose own include of `d.xacro` the layer holds, the layer's `d.xacro` renders, over
the memory layer alone and over one stacked on a directory layer holding a `d.xacro` of its own. Where
nothing is beside a document a directory, bundle or ROS layer served, its sibling is asked of the layer
that served it, under that document's package and directory, except where the spelling holds a `..`
element. Such a miss beside a document a directory, bundle or ROS layer served is not asked of that
layer and refuses, because the spelling's lexical reduction need not name the directory the operating
system read: measured on Linux, where POSIX follows the link, with the document including
`sub/../c.xacro`, `sub` a link to `a/b`, nothing at `a/c.xacro` and a `c.xacro` beside the document, the
load refuses through `$(find)` and `package://` alike, at the command line as well. On Windows the path
interfaces reduce `sub/..` before any link is consulted, so the spelling names the `c.xacro` beside the
named path: measured there, the load succeeds instead of refusing, through `$(find)` and `package://`
alike, and that it reads that `c.xacro` is what `load_served_layer.a sibling miss spelled back through a
linked directory is not asked of the serving layer, so it refuses on POSIX, and is read lexically on
Windows` asserts. A file found beside a document a path-naming layer served carries that layer's record,
so that its own misses are asked of the layer too, only where its spelling holds no `..` element and the
directory the document was named in admitted it. A file beside the document that another directory
admitted, a configured root reached through a link say, carries no record of that layer, so a miss
beside that file is not answered from the layer: measured on Linux with the serving layer's directory
holding the missed name, the load refuses. On Windows a file spelled back through the link to reach that
directory is not reached, since the spelling names a file beside the named path; measured there with
none beside it, the load refuses for want of the spelling itself. Nor does a file spelled through `..`,
because the spelling and the file the operating system reads can then name different directories:
measured on Linux with `sub` a link to `a/b`, a served document including `sub/../b.xacro` reads
`a/b.xacro`, and that file's include of `c.xacro`, absent from `a`, refuses, though the layer holds a
`c.xacro` beside the spelling's lexical reduction, through `$(find)` and `package://` alike and at the
command line as well. On Windows that spelling names the `b.xacro` beside the named path instead:
measured there through `$(find)`, the load succeeds instead of refusing, and at the command line the
flatten exits successfully without reporting the include unresolved. That it reads that `b.xacro`,
through `package://` as well, is what `load_served_layer.a sibling spelled back through a linked
directory carries no served record, so its miss refuses on POSIX, and is read lexically on Windows` and
`cli_package_path: a sibling spelled back through a linked directory refuses on POSIX and is read
lexically on Windows` assert. A filename that climbs out of the document's directory refuses here as
climbing above the directory of the document that writes it: measured on a document whose included file
includes `../include_parent_directory.leaf.xacro`, the load refuses under `xacro_structural_error` and
xacro renders the property that file binds; that is the `include_parent_directory` row the manifest
carries. An auxiliary document's leading `..` is not held by that gate: it is admitted wherever it lands
under one of the directories the outside-link entry below lists, so it loads under a configured root
holding the file, and with no configured root refuses as unreachable, where xacro reads it. A caller
that sets `include_options::climb_above_document`, on `load_options::includes` or as the trailing
argument of `meios::expand`, admits the climb: a spelling that leaves the document's directory is joined
as written onto it and read where the operating system resolves it, and a climb that names nothing
refuses without consulting a configured source. That same document then renders the property the climbed
file binds, which is the `include_parent_directory_climbed` verdict. Where a served document's admitted
climb is answered is decided by the type of the layer that served it, and the layer is asked nothing to
decide it. A layer whose type names no paths, a memory source, holds what it served only as the bytes it
materialized, so the climb in such a document is answered by that layer alone, inside the document's
package, and loads or refuses the same whatever was included before it; a climb out of the package has
an entry of its own below. A directory, bundle or ROS layer names paths, and an admitted climb in a
document one of them served is read where the operating system resolves it, as a document opened from
disk is: measured through the ROS layer alone, a climb inside the package and one out of it each read
the file the operating system resolves the climb to. That holds through a beside link into another
configured root: measured on a package file whose sibling is a link into a second configured root and
climbs from there, the load reads the file the climb names from the link's own directory with no error
record. A `..` that stays inside the directory has an entry of its own below too. Admitting the climb is
a security choice, not a parity one. A description can then name any file the process can open, short of
the package bound a byte-served document keeps, so set it only for descriptions you trust as much as the
process itself.

**A `..` that climbs back inside the document's directory is read where the operating system resolves
it, and refused through a directory that does not exist or a path element that is not a directory
wherever the operating system reports one.** A filename such as `sub/../x.xacro` does not leave the
document's directory as written. An include, an auxiliary document and a mesh each join it onto that
directory as written and judge it where the operating system resolves it, by the rule the outside-link
entry below states, with `climb_above_document` set or unset. On POSIX, with `sub` a link to a directory
under a configured package root, each of the three reads the file the link leads to, and a file the
include reads anchors its own relative includes at the spelling as written. With `sub` a link to a
directory under nothing that admits it, each refuses there at `contained` and `follow`, since the
parent step leaves the link's target, and reads where the link leads at `any`. Measured on Linux against
the pinned xacro with `sub` a link to a directory elsewhere, an `x.xacro` beside the document and another
one level above where the link leads, this evaluator with `outside_links` at `any` renders the property
the second binds, as xacro does. On
Windows the path interfaces reduce `sub/..` before any link is consulted, so the spelling names the
file beside the document whatever `sub` links to, and no link is followed. Measured on Windows, an
include of `sub/../x.xacro` with an `x.xacro` beside the document loads with the default options, where
POSIX refuses it; with `sub` a link into a configured root and no `x.xacro` beside the document, the
include refuses for want of it; and a mesh and an auxiliary document spelled so, through a link leading
under no configured root, refuse as unresolved, the auxiliary document with no `uncontained_asset`
record. The cases that assert the POSIX reading assert this one on Windows, including which file
each load reads. Where a path element exists but is not a directory, `f.txt` a regular file, the
two spellings part by platform. Without `..`, `f.txt/x.xacro` refuses on every operating system:
each element before the last is checked, and one that exists and is not a directory refuses for
that reason. With `..`, `f.txt/../x.xacro` refuses where the operating system reports that `f.txt`
is not a directory, as a POSIX system reports it. On Windows the path interfaces reduce `f.txt/..`
before any element is looked at, so the file beside the document is read. Measured on Windows by the
`xacro_include_read`, `yaml_resource` and `load_linked_mesh` cases that assert the refusal on POSIX,
an include and an auxiliary document of it read the file beside the document with no configured
root's copy standing in, and a mesh resolves beside the document. Measured on Linux, an include and an
auxiliary document refuse in both spellings, the cause reporting that the element is not a directory,
and a mesh spelled either way does not resolve, its record carrying the same reason. No configured
root's copy stands in for such a spelling. At the command line an auxiliary document refused so prints
only that it cannot be reached; the reason is in the load's diagnostics, which the command line does
not print. A directory that does not exist before a `..` is judged by the same platform rule, for an
include, an auxiliary document and a mesh beside the document, for an absolute include filename and
one a find leads, `$(find p)/nonexist/../c.xacro`, for a `package://` include, mesh and auxiliary
document, and for an absolute auxiliary document under a configured root read in a document expanded
under no name with no directory given. On POSIX,
which reports the missing directory, `nonexist/../x.xacro` refuses though an `x.xacro` stands beside
the document, the deeper `nonexist/sub/../../x.xacro` and a step into a sibling directory refuse
alike, a mesh spelled so does not resolve, `package://p/sub/../a.xacro` with no `p/sub` refuses under
`unresolved_include`, naming the path it looked at, through a package directory that is itself a link as
well, a `package://` mesh spelled so does not resolve, `xacro.load_yaml('package://p/sub/../v.yaml')`
with no `p/sub` fails the load, `<root>/nonexist/../v.yaml` read under no name refuses as unreachable,
as it does in a named document, and no configured root's copy stands in for any of them. On Windows the path interfaces reduce `nonexist/..` before the filesystem is asked, so each of
these reads the file its spelling names, as `f.txt/..` reads there. That Windows reading is reasoned
from the path interfaces and checked by a simulation of them on Linux; no Windows host has run it,
though the cases assert it there. A `package://` mesh, include or auxiliary document that a layer serving
only bytes holds is reduced lexically on every platform, since that layer has no directory to ask, and
the bundle's asset reader reads an asset such a layer located the same way. A
configured package root spelled through a directory that does not exist before a `..`,
`<t>/nonexist/../R`, is walked with the path joined under it, so on POSIX it refuses every `package://`
path holding a parent step, a mesh, an include and an auxiliary document alike, even where the
package's `sub` exists; on Windows each reads the package's file. Spell the root without the missing
element, `<t>/R`, to read them on POSIX. A missing directory with no `..` after it is an ordinary miss, and an existing
directory before a `..` reads the file the spelling names. Where `sub` is a link and nothing is at the
spelling as the operating system reads it, an include refuses as not found beside its document, whatever
a configured root or the file beside the document holds, in a document a directory, bundle or ROS layer
served as well, and an auxiliary document spelled so refuses as unreachable, since a relative auxiliary
document is read beside its reader and nowhere else, as its entry below states. On Windows the spelling
names the file beside the document, or beside the path a served document was named by, so a file there
is read.

On Windows a path element that ends in a dot or a space, other than `.` and `..`, is refused as a
missing file, for an include, a mesh and an auxiliary document alike, because the Windows path
interfaces drop those trailing characters and would read a different file: `$(find p)./urdf/c.xacro`
would read `p/urdf/c.xacro`. The reason is that a description gets the same answer on every host; a
POSIX system keeps such a name and reads the element as written, so where no directory of that name
exists both answer with the same diagnostic code and message. Spell the element without the trailing
character. The `load_trailing_spelling` and `io_host_walk` cases pin the rule; the Windows reading is
reasoned from the path interfaces and simulated on Linux, and no Windows host has run it.

**Under the climb option, a climb out of a byte-served document's package refuses, whatever was
included before it.** A byte-served document is one served by a layer whose type names no paths: such a
layer holds the document only as the bytes it materialized. Whether a layer names paths is read from
its type, and the layer is asked nothing to decide it. A memory source names none. A directory, bundle
or ROS layer names paths, so a document one of them served is not byte-served, whatever is at the path
it was served from. With `climb_above_document` set, the layer that served a byte-served document is
the only place a climb in that document is answered. Inside the document's package the layer resolves
it; out of the package the include refuses under `xacro_structural_error`, naming the spelling and the
package, and never reads what an earlier lookup left in the source's scratch tree. Without that rule
the answer would depend on whether an earlier include had made the layer write the file. xacro has no
source layers, so this has no counterpart there to compare against.

**A link beside the document whose target lies under neither of the document's directories nor any
configured package root refuses at the default link level, for an include, an auxiliary document or a
mesh.** xacro opens an include or an auxiliary document beside its document wherever
a link standing there points. Here the three readers share one rule for a spelling that stays inside
the document's directory as written. A leading `..` is where they part, as the relative-include entry
above describes: an include's meets the climb gate first, while an auxiliary document's or a mesh's is
admitted wherever it lands under one of the directories this rule lists, so with no configured root
an auxiliary document's refuses where xacro reads it. A file beside a document is admitted where its
canonical target lies under the directory the document was named in, under the one it really lives in,
or under a configured package root, tried in that order; the first that contains the target admits it,
and the order decides only which directory is reported, never which file is read. The configured roots
are `load_options::package_roots` under `meios::load`, and the trailing `package_roots` a caller hands
`meios::expand`; with none, only the document's two directories admit. A colcon `--symlink-install`
tree opened through `install/` therefore resolves its siblings with the default options, because they
link into the directory the document really lives in, and a sibling linking into a configured root is
read through that root, which makes every file under the root reachable from beside the document. A
sibling linking anywhere else refuses in all three at `contained`, the default level of
`include_options::outside_links`: an include and a mesh under `uncontained_asset`, an auxiliary
document with an `uncontained_asset` record before the load refuses it as unreachable. No configured
root's same-named copy stands in for an include or an auxiliary document. Measured on a document whose
included file includes `part.xacro`, a link to a file one directory up: the load refuses and xacro
renders the property that file binds; that is the `include_outside_link` row the manifest carries. A
caller sets the level, a `meios::link_policy`, on `load_options::includes` or on
`parse_context::includes` when driving the parser directly. At `follow` all three take such a link where
the operating system resolves it, but a parent step taken after the link stays inside the link's
target, and a link whose target is the directory it is spelled in or holds that directory refuses. At
`any` such a parent step is taken at the parent of the link's target and such a link is followed too,
and the same document then renders the property the file one directory up binds, which is the
`include_outside_link_followed` verdict. The [containment](asset-resolution.md#containment) rule gives
an example of each level. At `any`, any link on the spelling's way makes the followed answer final, a
link that stays inside the document's directory included: measured with `sub` a link to an empty
directory beside the document and a configured root holding `sub/leaf.xacro` and `sub/cfg.yaml`, an
include of `sub/leaf.xacro` and an auxiliary document of `sub/cfg.yaml` each refuse, the include naming
the link it followed. At `contained` both refuse too, the include as not found beside its document and
the auxiliary document as unreachable. Where nothing is at a link's target that `any` follows, the
include refuses under `unresolved_include`, naming the link it followed, and the auxiliary document as
unreachable; where an auxiliary document's target is a directory, it refuses under `cannot_open` with
the operating system's cause. In neither case does a configured root's same-named copy stand in. A
dangling link is a followed link with nothing at its end: at `any` an include or an auxiliary document
of one refuses so, and at every level a mesh of one is a missing asset, never a root's copy. A spelling
that climbs out lexically, or an absolute path landing outside, stays refused at every level: a level
admits where a link leads, never where a spelling leads. For an absolute or find-led include, a level
above `contained` also follows a link spelled inside any other directory that admits the include: a
package root, the find's directory, a package directory a source layer holds, or anywhere under a
directory a layer was configured with or found a package directory in. With a directory layer's root
`<ws>` the only source and no package root, `<ws>/linked.xacro`, a link to a file outside `<ws>`, is read
at `any` and refused at `contained`, as is one under a subdirectory, one in a package directory, one
reached by `$(find p)/../linked.xacro`, and one directly in an ament prefix's `share` through the ROS
layer. Where a link is spelled is judged by its spelling, never by resolving the link itself, against
each of a layer's directories as the layer states it and as its target is spelled: with the layer
configured as `<t>/wslink`, a link to `<ws>`, both `<t>/wslink/linked.xacro` and `<ws>/linked.xacro` are
followed at `any`, while a spelling through another alias of such a directory, `<t>/alias/linked.xacro`
with `<t>/alias` a link to `<ws>`, or `<t>/other/p/urdf/linked.xacro` with `<t>/other/p` a link to
`<ws>/p`, lies inside none of them and refuses even at `any`, as a spelling through an alias of a package
root does. On POSIX a link that a later `..` climbs out of is judged both as spelled and with its parent
directory resolved, the link itself still unresolved, so a link reached through an alias of its parent
directory counts as inside; the landing it admits stays beneath the link's target at `follow` and
beneath the parent of its target at `any`. An absolute or find-led auxiliary document or mesh spelled
through such a link in a layer's directories is followed as the include is: at `any`, `<ws>/linked.yaml`,
`<ws>/p/linked.yaml` and `$(find p)/../linked.yaml` read where they lead, the same `.stl` spellings
resolve there, and so do both readers through a link directly in an ament prefix's `share`; at
`contained` the auxiliary document refuses as unreachable and the mesh under `uncontained_asset`. Both
readers follow every link the include of the same spelling follows: at `any`, with a source stack that
admits none of these spellings, `<R>/linked.yaml` and `<R>/linked.stl` under the package root `<R>`, and
`<doc>/linked.yaml` and `<doc>/linked.stl` written as absolute paths in the reading document's
directory, read where they lead, as `$(find p)/linked.yaml` and `$(find p)/linked.stl` do through a link
in the find's directory and the relative mesh `R/linked.stl` does under the relative package root `R`;
each refuses at `contained`. A spelling of either outside every directory that admits it refuses even at
`any`. At `contained`, a dangling link is what the standard says `weakly_canonical` makes of it
([fs.op.weakly.canonical]): an absent file beside the document. An include of one then refuses as not
found beside its document and an auxiliary document of one as unreachable, even where a configured root
holds the name, and a mesh of one is a missing asset. Following links is the same kind of security
choice as admitting a climb: at `any`, whoever can place a link beside a description can then have it
read any file the process can open; at `follow`, any file beneath the target of such a link, unless that
target holds the directory the link stands in.

**A relative auxiliary document is read beside the document that reads it, and nowhere else.**
`xacro.load_yaml('c.yaml')` is joined onto the directory of the document that reads it, held to
the containment the outside-link entry above states, and read there; with nothing there it refuses
as unreachable, even where a configured package root holds a `c.yaml`, as a relative include with
nothing beside it refuses. Only an absolute spec is looked for further, under the configured roots
after the directories beside its reader, and then under the package directories a source layer naming
paths holds. A spelling through a path element that is not a directory refuses: `f.txt/c.yaml`
on every operating system, and `f.txt/../c.yaml` wherever the operating system reports `f.txt`
as not a directory, while on Windows, which reduces `f.txt/..` first, the file beside the document
is read. A document expanded under no name reads a relative auxiliary document beside the directory
`include_options::unnamed_document_directory` names, and while that member is empty reads it nowhere. To
read a file that lies elsewhere, write its path as it lies from the reading document, or name it by its
package, `package://p/c.yaml` or `$(find p)/c.yaml`. Measured against the pinned xacro on a document
whose relative auxiliary document lies under the configured root and not beside it, both refuse; that is
the `auxiliary_document_not_beside` agreement verdict.

**A relative auxiliary document written in a description a byte source served resolves only once
that source has written the file.** A source that serves bytes writes an entry into its scratch
tree the first time that entry is looked up, and hands back the path of the file it wrote. The
auxiliary-document reader resolves a relative spec by probing the filesystem beside the document that
reads it, and nowhere else; it does not ask the layer that served the document. Measured on a source
holding `pkg/urdf/a.xacro` and `pkg/urdf/c.yaml`: a relative `c.yaml` asked for beside the served
`a.xacro` refuses as unreachable, and the same request after `pkg/urdf/c.yaml` has itself been looked
up returns its text. So whether such a spec resolves depends on whether something looked the file
up first. Includes no longer behave so, since a relative include in such a document is asked of the
layer that served it; the auxiliary-document reader does not do that yet. A spec in the package form,
`package://` or `$(find)`, asks the source stack and is unaffected.

**A `package://` include filename names a package's file and resolves through the configured sources.**
The spelling is split at its first separator after `package://` into a package and a path within it,
and resolved through the configured sources as a package-qualified include, with the containment every
package-qualified include keeps: a path leaving the package, `package://p/../q/a.xacro`, refuses under
`xacro_structural_error` as escaping the source root. The spelling is the URL a mesh reference uses,
so it has one meaning, and it names no relative path a description would write beside itself. A
description written with `package://` includes therefore loads here, and one meant for other xacro
processors too writes `$(find <pkg>)/...`, which this library reads as well. The manifest keeps the
difference as the `include_package_filename` row, measured on a document whose include names a package
meios's comparison serves from the fixture directory. An auxiliary document behaves the same way:
`xacro.load_yaml('package://p/cfg.yaml')` reads the file through the configured sources. No manifest row
carries that half, because the document probes read auxiliary documents through a loader that consults
no source. Through a root at `install/share` of a symlink install, a `package://` include whose file
links into its own package's sources reads, and one whose file links into another package's sources
refuses under `uncontained_asset`, as its mesh does and as the symlink-install entry above states, with
`optional="true"` too. The path is looked up as written, so a `..` is resolved where the operating
system resolves it: a directory that does not exist before a `..`, `package://p/sub/../a.xacro` with no
`p/sub`, refuses on POSIX, as the `..` entry above states, and where `p/sub` is a link the include reads
on POSIX the file the operating system opens through it, the one `$(find p)/sub/../a.xacro` and a mesh
of the same spelling name. A package directory that is itself a link is read through that link, a `..`
after an existing directory included, and refuses a missing one before a `..` on POSIX.

**A find written with a backslash in its package name reads the directory of that name on POSIX,
while a `package://` reference refuses such a name on every platform.** On POSIX a backslash is part
of a name, so `$(find a\b)` written into a document is looked up as the package `a\b`: it renders
`<root>/a\b`, and `$(find a\b)/a.xacro` includes the file in that directory. Where a backslash
separates paths, on Windows, the same find refuses under `unresolved_find`, as `$(find a/b)` does on
every platform; that arm is read from the code and has not run on a Windows host. On every platform a
`package://a\b/...` include refuses under `unresolved_include`, a mesh of that spelling refuses under
`malformed_asset_uri`, and an auxiliary document of that spelling, or one computed as
`$(find a\b)/<rel>`, records `malformed_asset_uri` before the load refuses it. The find written into a
document's text keeps the reading the host gives it, so a description that renders on POSIX keeps
rendering. Measured on Linux over a root holding `a\b/a.xacro`: the written find renders `<root>/a\b`
and its include reads the file, and the `package://` include of the same file refuses. Name a package
by its name alone, with no separator of either kind, and the difference never arises.

**A glob include filename refuses; xacro includes every file it matches.** An include filename is not
globbed here: the pattern is looked for as a file of that name, and the load refuses under
`unresolved_include`. xacro expands an include filename holding `*`, `[` or `?` to the files the
pattern matches, in sorted order, and includes nothing, with a warning, where none matches. Measured on
a document including `$(find p)/urdf/c.xac?o` over a root holding `p/urdf/c.xacro`: the load refuses
and xacro renders the included link; that is the `include_glob_filename` row the manifest carries.
Measured with `nomatch_*.xacro`, which matches nothing, beside one link, the load refuses and xacro
warns and renders the link without the include; that is the `include_glob_matching_nothing` row. Name
each file in an include of its own.

**`$(find)` writes a package's directory as its root was configured, and a filename the find leads is
read under the package the find located.** Through a configured root that is itself a link, `$(find p)`
renders `<root>/p` with the link as it was written, not the directory it leads to: measured with `Rl`
a link to `R`, it renders `<…>/Rl/p`. A relative root renders relative, so `--package-path R` given
from the directory holding `R` renders `R/p`, and a root's `.` element is kept, so `<…>/./R` renders
`<…>/./R/p`. Through the ROS layer the text is likewise the root as configured: a `ROS_PACKAGE_PATH`
entry that is a link renders the spelling the crawl found the package at, `<…>/Rl/p`, a relative crawl
root `R` renders `R/p`, a relative ament prefix `W` renders `W/share/p`, and a dotted prefix keeps its
`.` element. That a relative `AMENT_PREFIX_PATH` entry is written as configured rests on reading the
ament index as joining its prefix as given; no relative prefix was measured against the real index. The
spelling reaches the text alone: the lookup, containment, the read and an include's cycle check go
by the absolute directory, with no `.` element, that the link leads to. A package name made of dots
alone names no package: `$(find .)`, `$(find ..)` and `$(find ...)` refuse under `unresolved_find`
rather than write a configured root or the directory above it. A `package://./meshes/a.stl` mesh refuses
under `malformed_asset_uri`, an auxiliary document of that shape records the same code before the load
refuses it under `unresolved_asset` as unreachable, and a `package://./a.xacro` include refuses under
`unresolved_include`. A filename a find leads, `$(find p)/urdf/c.xacro`, is opened under the directory
the find's layer located, whatever the find's text says, so through a relative root an include read from
a document outside the working directory still reads `p`'s file. One layer can stand above it, for the one spelling a layer that
serves only bytes answers on its own: where a layer that serves only bytes, a memory source, ranks
above the find's layer and holds the file, an include whose filename a find leads outside any span reads
that layer's bytes, as a `package://` include would, while the find's text still names the directory
copy, and the info note naming that copy as shadowed records the disagreement. Every other spelling
reads what the layer that answered the find holds, under the same stack: a held find,
`property d="$(find p)"` read as `${d}/urdf/a.xacro`; a find nested in a span,
`${'$(find p)'}/urdf/a.xacro`; a composed find, `$(find p)urdf/a.xacro`, which reads `purdf/a.xacro` in
the directory the package directories lie in; a filename whose rest after the find holds a `..`,
`$(find p)/sub/../urdf/a.xacro`; and a mesh and an auxiliary document a find names, whose readers ask
the find's directory. Each of these readings is pinned. Through a source stack the caller builds with
no package root, a find-led mesh resolves the file the find's directory holds, as the include of the
same spelling reads it, through a directory layer whose root is absolute, relative, dotted or `.`, and
through a ROS layer whose `ROS_PACKAGE_PATH` entries or ament prefixes are absolute or relative, `.`
included; a configured package root spelled any of those ways does the same. The relative text a find
writes under a relative root begins with that root as the caller spelled it, for the ROS layer an entry
or an ament prefix joined with `share`; where nothing is beside the document, the mesh is read under
that root and admitted under the directories the stack's layers name. Under a root of dots alone, a mesh
text written with a leading `.` is read under that root only where its leading elements reach a
directory holding a `package.xml` or a `manifest.xml`; every other such text is read beside its document. So
`./p/meshes/a.stl`, the text a find of such a root writes, is led where `p` holds its `package.xml`, and
`./grp/p/meshes/a.stl` under a ROS entry `.` where `grp/p` holds it, while `./meshes/a.stl` refuses
under `unresolved_asset` when nothing is beside the document. A package directory without a
`package.xml` or a `manifest.xml` under such a root is still found by `$(find)`, but the mesh text the find writes there is
read beside the document, so a package meant to be read that way gets its `package.xml`. An auxiliary document a
find names reads through such a layer configured with an absolute root; under a relative root it is a
relative auxiliary document, read beside the document that reads it and nowhere else, as under a
relative package root. A find-led include notes
each lower layer that holds the same package path, and a rest that climbs notes none. The manifest
keeps the include read through a relative root from a document outside the working directory as the
`include_find_relative_root_elsewhere` row: reading the find's relative text where the including
document lies would name a file that does not exist. Relative find text that reaches a mesh or an
auxiliary document is read by that reader's own rule. A mesh, `$(find p)/meshes/a.stl` written as
`R/p/meshes/a.stl` under `--package-path R`, is a relative mesh path: it is read beside the top-level
document first, and where nothing is there and a relative root leads the path, under that root made
absolute against the working directory, with the same containment, the first configured relative root
that leads it answering; the [asset resolution](asset-resolution.md#base-context) page states this
extension. Measured with the documents in `doc/` and the working directory at the workspace's top,
the mesh resolves to `<workspace>/R/p/meshes/a.stl`, and to `doc/R/p/meshes/a.stl` where that copy
exists. An auxiliary document, `xacro.load_yaml('$(find p)/config/v.yaml')`, is a relative auxiliary
document, read beside its reader and nowhere else, so from a document outside the working directory it
refuses as unreachable. Either of two remedies serves it: give the package root as an absolute path,
or read the document from the working directory the relative root was given in.

**A source that serves bytes leaks its scratch tree on a platform that will not delete an open file.**
Such a source materializes an asset into a scratch directory it owns and removes the tree when it is
destroyed. Removal stops at the first error, so a still-open handle to a file inside the tree leaves
the directory behind rather than corrupting or half-deleting it. What you see is an abandoned
temporary directory, not a damaged one.

**There is a narrow window between creating a scratch root and narrowing its permissions.** The
directory is created with an unpredictable name and its permissions are tightened immediately after; a
process watching the system temporary directory during that interval sees a directory with default
permissions. Nothing has been written into it yet. The window is the whole exposure: a root whose
permissions could not be narrowed at all is removed and refused rather than served from.

**Narrowing that root to its owner replaces permission bits, and not every platform decides access
that way.** Where the real access decision is an access-control list, the call leaves that list
untouched and narrows nothing, so the root's protection there rests on the per-user temporary
directory it was created inside and on the unpredictable name. Treat those two as the exposure on such
a platform rather than reading the narrowing call as a guarantee it cannot give everywhere.

**The guard that refuses an entry offered into the publication staging directory folds ASCII case,
and that fold has run on no case-folding filesystem.** The comparison folds because a differently-cased
leading component names the same real directory where the filesystem folds case. Every run to date has
been on a case-sensitive filesystem, so the fold is correct by construction and unmeasured. A second
guard, at publication rather than at the offer, refuses a target another entry's file already
occupies. It compares the files themselves where it can and the canonicalized paths where it cannot:
a recorded file removed from outside the source cannot be compared as a file, and to that comparison
absence reads as difference. The path comparison answers an aliasing spelling a canonicalization
collapses onto the recorded one. It does not answer a spelling that a canonicalization keeps distinct
while the recorded file is absent — a differently-cased package on a volume that folds case is that
shape — so that combination is the one the guard still cannot see. The guard itself has since run
where case folds, on APFS and on NTFS, and refuses the differently-cased package there while the
recorded file is present. It is the absence, not the folding, that remains unexercised.

**Creation beneath a resolved temporary directory is not driven through a source.** What a source does
when the system temporary directory itself does not exist is driven end to end — pointing the
temporary-directory environment at a path that does not exist is the steering, and what runs is the
diagnostic the source raises and the refusal that follows. The narrower branch, where the temporary
directory resolves and the root creation beneath it fails, is driven against the creation step
directly — with an unusable parent, and with scripted candidate names and a scripted narrowing outcome
behind the operations seam — but never with a source above it.

**A byte-backed source resolves the system temporary directory to its real path once, when it creates
its scratch area.** The root it reports and every asset path it derives are therefore the same kind of
path, and a resolved asset lies under the root its own resolution names. Before that, the root was
reported with whatever spelling the environment carried: where the system temporary directory is
reached through a symbolic link, that spelling is not a prefix of the paths derived beneath it, so a
consumer relating a resolved path to the root it was served from — the relation the reported root
exists for — got the wrong answer and refused. That is measured rather than hypothetical: an installed
consumer performing exactly that relation refused on both platforms whose temporary directory is
reached through a link. The relationship is now driven by a case that points the temporary-directory
environment at a symbolic link, so the shape is reproduced on any host rather than waited for.

**What has been driven natively, and where, stated exactly.** The candidate-collision sweep, the
occupancy discrimination and the setup-precedence cases have been run and have passed on Linux, on
macOS and on Windows, with the two symlink-occupancy forms compiled out on the platform that has no
symbolic links and nothing reported as skipped in their place. The publication and replacement cases
have been run and have passed on all three as well. The cause-carrying publication step genuinely
differs by platform and each value is its own system's: Linux reports 20, "Not a directory"; macOS
reports 17, "File exists"; Windows reports 183, "Cannot create a file when that file already exists."
The installed consumer — a duplicate refusal, a replacement and rematerialization on one stable path,
a cause-carrying publication failure, and the scratch teardown — has been built against an installed
package and run directly on all three, and it is the run that refused on the two platforms whose
temporary directory is reached through a symbolic link, on the containment relation described above
and on nothing else. **The resolution that closes that refusal has been observed on this project's
development platform only.** A green consumer run on the other two platforms at a revision carrying it
is an observation that has not been made, and nothing here should be read as claiming it.

**Whether a replacement over a destination somebody still holds open succeeds is a platform fact, and
it is measured on POSIX only.** The case asserts whichever branch its host takes rather than assuming
one; on Linux the rename succeeds, the pre-existing handle keeps reading the prior bytes and a reopen
reads the replacement. On the other two platforms the case runs and passes, but which branch it took
is not retained: a passing case's output is not kept, and both branches pass. **No native value for
the refusal has been recorded on any platform**, so the input a retry bound would need does not exist
yet. No bound is derived from it, and none appears anywhere in the publication path.

**Whether containment over-refuses on Windows is unmeasured.** The containment check canonicalizes
both paths and compares them lexically, folding no case and expanding no short (8.3) name of its own.
Whether a candidate that differs from its root only in case, or that arrives in short form, is
therefore refused despite genuinely sitting inside that root depends on how much the standard
library's `weakly_canonical` normalized first — and no test exercises it on any platform. The
direction is safe either way: the comparison can only refuse a path it should have accepted, never
the reverse. Suspect it first behind an unexplained containment refusal on Windows.

**On Windows, the second open of a reparse point that is not a link runs in no test.** A reparse
point that is not a link, such as a cloud placeholder, a deduplicated file or a compressed one, is
read under its root through a second open, and kept only when both opens name the same file: the
same volume serial number and the same 128-bit file identifier, or the same 64-bit file index where
the file system reports no 128-bit identifier. The one case that would run this compresses a file
and skips when the volume keeps no compressed file behind a reparse point, which is what the
`windows-2022` runner every Windows job uses does. The second open and the identity comparison are
therefore checked by reading only; a case would need a volume or a fixture that keeps such a reparse
point on the runner. The reading itself is stated in
[asset resolution](asset-resolution.md#containment).

**Containment is enforced at resolution, not at every subsequent copy.** An asset path is checked
against the configured package roots and the input document's directories once, when it is resolved.
Whether a component that later consumes a resolved path re-checks what it handles is that component's
own business, so do not read the containment rule as an end-to-end guarantee about every file that
ends up somewhere.

## Diagnostics

**A successful `load()` does not mean a clean load.** A value on the success arm tells you meios
produced a model, not that the document was clean. A `<visual>` naming a material nothing defines
under a `warn` material policy, a topology issue under a `warn` topology policy, and an unresolved
`package://` reference under a lowered `on_missing` all pass without failing the load. A material
*collision* is not among them: a duplicate name is reported outside the policy tiers and fails the
load at every setting. The result carries every diagnostic the document raised, alongside the three
completeness claims; branch on those rather than on the presence of a value. The failure arm carries
the same list beside the error that names the failure. The diagnostics are ordered by the reader's
own pass — every material, then every link, then every joint — which is not the order a document
that interleaves them was written in.

**Two of the five policies still leave their claim standing when set to `skip`.** A completeness claim
answers for the document rather than for the log, so silencing a class of diagnostic must not restore
the content it reported. The document-validity, material and missing-asset policies hold to that: a
drop they silence withdraws its claim all the same. `topology_policy::skip` and `eval_policy::skip` do
not. Both suppress at a layer with no reach into the claim accumulator, so a graph defect silenced by
the first leaves `topology_valid` set on a model whose graph was never checked, and a substitution left
verbatim by the second leaves `parsed` set on a document that still carries an unevaluated expression.
Closing them means threading the accumulator through the topology reconstruction and the substitution
scanner. Until then, do not set either of those two to `skip` and then branch on the claim it governs;
`warn` costs nothing but the diagnostic and keeps both claims honest.

**Nothing is printed unless you ask.** meios installs no output stream of its own. A program that
injects no `log_sink` sees nothing at the moment a diagnostic is raised and reads the same
diagnostics off the result afterwards instead. That is deliberate rather than a defect, and it is
listed here only because silence during a load is easy to mistake for evidence of a clean one. The
engine guide shows a sink that captures typed diagnostics into your own record type as they are
raised.

## Modeling gaps

**Extension fragments are dropped, not carried through.** Robot-level `<gazebo>`,
`<ros2_control>`, `<transmission>`, and `<sensor>` fragments are recognized, reported at the `warn`
tier naming the element, and then discarded. The `extension` record type exists but nothing
populates it, and the model's extension collections are always empty. A consumer that needs
simulator, controller, transmission, or sensor configuration cannot recover it from a loaded model
and must read the source document itself. Preserving these losslessly is planned; until it lands,
treat a meios load as lossy for everything outside the URDF kinematic and visual surface.

**An unreadable `<axis>` on a `fixed` or `floating` joint leaves a zero vector in a field nothing
reads.** The wiki states those two kinds do not use the axis, so this profile applies no rule to it
there. An `xyz` whose component count is wrong is reported under the document-validity policy and
withdraws the parse claim, but the joint keeps the zero vector the reader seeded, which is
indistinguishable from the `<axis xyz="0 0 0"/>` this profile accepts on those kinds. On the four
kinds that do use the axis the same zeros reach the zero-axis rule and the joint is refused at every
setting, so what remains is confined to a field the profile already states nothing reads.

**An inertia tensor is checked for mathematical admissibility, never for physical plausibility.**
meios refuses a negative mass, a negative moment of inertia, a tensor that is not positive
semi-definite, and one that violates a triangle inequality on its diagonal — all properties of the
tensor alone. It has no model of the link's shape and will not guess one. A tensor that satisfies
every rule and is off by three orders of magnitude for the body it describes passes, and so does one
whose principal axes point somewhere the geometry cannot support. Checking a tensor against its
geometry is a job for a consumer that owns both.

**A repeated element is silently ignored.** Where a document carries two `<origin>` elements on one
joint, two `<inertial>` elements in one link, or a second `<axis>`, `<limit>`, `<mimic>`,
`<geometry>`, `<parent>` or `<child>`, meios reads the first and discards the rest with no diagnostic
at any level. The specification says nothing about how many of these an element may carry, and the
reader has never counted.

**An empty fixed-length numeric attribute is silently accepted.** A `<origin xyz="  "/>`, a `<mesh
scale=""/>` or a `<color rgba=""/>` carries zero tokens where the reader wants three or four. It is
not reported at any level: the reader treats "no tokens at all" as "attribute not written" and keeps
the default the caller seeded, so the document reads as though the attribute were absent. A wrong
*count* is reported and withdraws the parse claim; only the empty case passes quietly. Together with
the repeated element above, these are the two silent acceptances left in the URDF reader.

**Under a permissive document-validity setting a partially-valid element is lost whole.** The default
setting refuses the document. Lower it and the same defect drops the element that contained it
instead: an `<inertial>` whose `<mass>` cannot be read leaves the link with no inertial at all rather
than with the tensor that was present, and a `<visual>` whose geometry cannot be read is not added to
the link. That is the accepted cost of never completing a value nobody wrote — a link with no
inertial is a fact you can see and act on, while a link carrying a zero mass nobody authored is
indistinguishable from a real one.

**`load_into` stages the model before it pushes.** The facade that drives your own `model_sink` from
a path loads into meios's `model` first and walks that into your sink only once the load has
succeeded. That is what makes the atomicity guarantee free — a failed load never touches your sink —
but it means peak memory holds both representations at once, and a description large enough for that
to matter is better served by loading and walking in two explicit steps you control. The staged
`model` also carries only the robot's name, so a sink driven through the facade receives a
`robot_info` whose version and extension collections are empty whatever the document declared.

**The Python evaluator runs a restricted subset, and the restriction has false refusals.**
`meios::eval-python` refuses an expression that reaches past arithmetic, comprehensions, the
mathematics names and twenty builtins — the import machinery, the filesystem and the process are not
reachable through it. That costs coverage in both directions: `map` and `filter` are not available,
every use of the string formatting method is refused including an innocent one, and a description
property named `format` is refused the moment it enters a composed expression. This backend is off by
default and nothing reaches it unless a build asks for it: the [evaluation
guide](evaluation.md) leads with the built-in grammar that actually runs, and carries this backend's
subset, its four refusal rules and `meios::unrestricted_python_evaluator` — which applies none of
those rules and is reachable only from C++ — in a section of its own at the end. The built-in
evaluator has no such exposure. Its grammar is closed rather than restricted: it has no interpreter to
widen, no object protocol and no way to name a file, and it loud-fails on anything outside what it
carries.

**The Python evaluator renders `sum`.** `sum` is among the twenty builtins `meios::eval-python` binds,
so `${sum(x*k for x in range(3))}` with `k` bound to `3` renders `9` under this backend; xacro's
expression globals hold no name of that spelling, so a description written with it does not load under
xacro. `abs` is another builtin this backend binds that xacro's table lacks. The built-in evaluator
refuses `${sum([1, 2])}`, for a cause of its own: it reads no list literal, so it refuses the
expression as unsupported. That difference is a row of the divergence manifest; the Python backend's
rendering has none, because the differential renders meios through the built-in evaluator.

**The Python backend has no bound on resource exhaustion.** Under `meios::eval-python` an expression
such as `${10**10**10}` or `${[0]*10**12}` is refused by nothing — it names no withheld builtin,
traverses no attribute and touches no file — and will burn processor time and memory. The
restriction above is about authority (the filesystem, the network, the process), never about
availability. A real bound needs a per-expression watchdog against an embedded interpreter holding
the interpreter lock, portable across macOS, Linux and Windows; there is none today. The built-in
evaluator, which is the default path, does not share this: eleven finite ceilings bound one load, and
both expressions above fail loudly there — the first on its 4300-digit integer ceiling before any
work, the second because the grammar has no list literal to multiply.

**Python xacro expressions are recovered by literal re-parsing.** With the Python evaluation
enrichment enabled, the result of a Python expression is re-hydrated by re-parsing its literal form.
A result that is not expressible as a Python literal is therefore not representable through this seam;
the principled opaque-value path is not yet in place.

## Expression evaluation

**Forty-eight ways this evaluator differs from xacro are measured, and further ones no row can carry are
written down beside them.** That is not a claim that the list is complete. The reviewed manifest
carries forty-eight rows and the differential drives them on every push in both directions, so a
divergence that quietly stopped reproducing fails the comparison as loudly as a new one does.
Twenty-eight of them are the grammar record's, set out after this list. Of the rest, thirteen are
constructs xacro renders and this evaluator refuses — the first five entries below, the argument helper
the seventh names, and the mapping key an auxiliary document did not write as text, which has an entry
of its own further down, and an include climbing above its document's directory, a link beside a
document leading out of its directory, and a glob include filename, the `include_glob_filename` row,
whose entries are under sources and resolution:

- A string repeated by an integer, and one string ordered against another. Only the addition of two
  strings and equality between two were measured into this grammar. A macro default written in single
  quotes is text, so `p:='1'` read as `${p*2}` is such a repetition and refuses under
  `unsupported_expression` under the built-in evaluator. Under `meios::eval-python` it is Python's
  string repetition: `p:='1'`, and `p:='${x}'` with `x` at `1`, each render `${p*2}` as `11`. Write a
  numeric default unquoted, `p:=1`.
- `split()` with no separator, which collapses runs of whitespace and drops the leading and trailing
  fields, and `split(sep, n)` with a count. One separator, given explicitly, is the whole of what the
  named split takes.
- The mapping constructor built from a sequence of pairs, and from a positional argument mixed with
  keyword ones. `dict(a=1, b=2)` is the one admitted shape.
- The remainder operator against a string, which xacro formats: `${'%.3f' % 1.2345}` renders under
  xacro.
- An auxiliary document whose anchor holds an alias to itself, inside the node the anchor names. A
  value here never contains itself, so such an alias refuses, and the refusal is located at the
  expression that loads the document. An anchor reused by aliases anywhere outside the node it names
  loads, each alias reading the value the anchor holds. PyYAML builds a value that contains itself.
- A member name that spells a mapping operation — `${config.keys}` and the ten others like it, which
  xacro's mapping wrapper answers before it consults the document. Here that spelling refuses and names
  `${config['keys']}` instead, rather than answer it with a meaning xacro does not give it.
- The mathematics names reached through a `math` namespace no include wrote, and xacro's
  `xacro.tokenize` and message helpers, which are not exposed at all. An include namespace falls
  through to the names of the file that wrote the include and then to the global names, and of those
  global names `pi` and a call to a function xacro's global table lists read as they do bare: `${n.pi}`
  and `${n.sin(0)}` render, and so does `${math.pi}` under an include whose namespace is `math`. The
  other constants are among these differences: under the built-in evaluator `${n.e}`, `${n.tau}`,
  `${n.inf}` and `${n.nan}` refuse as undefined names, as their bare spellings do, and xacro renders
  both, and `${n.math.pi}` refuses as the undefined name `math`, while the bare `${math.pi}` refuses as
  an unsupported call target, so the two spellings of the `math` head refuse differently here, and
  xacro renders both. Under the python evaluator `${n.e}` renders `2.718281828459045`. xacro's
  `xacro.arg`, which reads an argument by name inside an expression, is not exposed either, and apart
  from `${n.e}`, which the grammar record holds, it is the one of these the manifest carries:
  `${xacro.arg('p')}` over an argument defaulted to `A` refuses here, naming the `$(arg)` command, and
  xacro renders `Aarm`.
- `map` and `filter`, which are not among the functions this grammar carries — the omission most likely
  to be met in a real description.

Seven differ in the other direction, rendering here where xacro refuses: a closing brace inside a string
literal, one expression span written inside another, the absolute value, an argument declared without
a default, `$(dirname)`, a `package://` include filename, and a raw `<` in an attribute value. The
first two are meios's close finder, kept by decision: a `${}` span ends at the `}` that balances its
opener, so a span written inside another nests, and a brace inside a quoted string literal is that
literal's text and steers no span, so `${'a}b'}` renders `a}b` and `${${'1 + 2'}}` renders `3`. They
are the `div_span_closing_brace_in_literal` and `div_span_nested_expression` rows, and the [evaluation
page](evaluation.md#where-meios-and-xacro-differ) describes the finder. The finder reads a `#` outside
a string literal and outside any inner brace pair as a comment that runs to the end of its line, so a
brace inside the comment closes the span: `${1 #'}'}` is the span `1 #'` followed by the text `'}`, and
a newline ends the comment and lets the span run on to its own closing brace. Under the Python evaluator
that spelling renders `1'}`; the built-in evaluator reads no comment and refuses it, as its own entry
below states. No row of the manifest compares that spelling. The third is a difference in what the
evaluator itself carries: xacro's expression globals hold the mathematics module and the two reducers
and no builtins at all, so `${abs(-3)}` renders `3` here and refuses as an undefined name under xacro,
while every other name on this grammar's mathematics list renders under both. The next two have entries
of their own further down, the sixth has one under sources and resolution, and the last has one further
down.

The last three entries above, the argument helper and `${n.e}` apart, are the ones the manifest does
not carry, because none of them can be matched by exact text: the colliding member names produce text
under xacro embedding an object's own address, and the other two are absences rather than divergent
renderings. They are recorded here and on the evaluation page instead. The colliding names are checked
against a committed measurement of what xacro's wrapper answers, and the `math` namespace refuses by a
named case. `pi` read through an include namespace is held against xacro by the
`include_namespace_reads_mathematics_name` agreement probe, while `e` read the same way is the
`include_namespace_reads_global_constant` row; the `xacro_namespace.a global name other than pi refuses
through an include namespace under the built-in evaluator, each constant as it refuses bare` case pins
meios's refusal of `e`, `tau`, `inf`, `nan` and the `math` head through a namespace, and xacro's render
of the spellings no row holds was measured when this was written. A call to the tokenizing or message
helpers refuses naming `xacro.load_yaml` as the only helper either evaluator exposes, the two missing
functions refuse as any unrecognized name does, and nothing names them individually. A fourth
difference the manifest cannot carry is the separator a located path is written with, further down: it
is observable on Windows alone, and the job that renders a fresh xacro to compare against runs on
Linux, where meios and xacro write the same character.

Nineteen of the forty-eight are rows meios keeps by decision, as an extension, as the meaning a
construct evidently has where xacro does otherwise, or as a bound of its own. Eighteen of them are
paired with their constructs under the reviewed standing rather than the open one. The nineteenth, the
raw `<` in an attribute value, named above, is kept by decision as well and carries no pairing, since no
construct of xacro's grammar carries it. The eighteen are five named above, the closing brace inside a
string literal, the nested span, the argument declared without a default, `$(dirname)` and the
`package://` include filename, and thirteen of the grammar record's; each but the two span rows has an
entry of its own further down or under sources and resolution. Of those thirteen, six more render here
where xacro refuses: a condition written `1.0`, a condition padding one span with spaces, an include
whose `optional` attribute an expression yields, an `xacro:attribute` whose value is not text, an
evaluated name that is not text, and an include a find leads through a relative root, read from a
document outside the working directory. Four render under both with different answers: an
`xacro:attribute` under a conditional, a macro's body, an included document's root or a block's wrapper,
each a node the output drops, sets its attribute on an element here and is lost under xacro. Three
refuse here where xacro renders: a missing include inside a file that an optional include read, an
integer of more than 4300 digits computed inside an expression, which is the bound meios keeps, and a
file a symlink install links in from where the build generated it.

**The grammar record lists twenty-eight measured differences in xacro's own grammar, fifteen of them not
yet closed.** Each is a construct of the element grammar, the attribute lists, the substitution lexer or
its commands, measured against the pinned xacro on a minimized document both read, and each is a row of
the divergence manifest held in both directions; none is claimed to agree. Not yet closed means not
paired under the reviewed standing, on this page wherever it is used. Thirteen of them are paired under
that standing, each a row meios keeps by decision with an entry of its own further down or under sources
and resolution: a condition written `1.0`, `xacro:attribute` under a conditional, a macro's body, an
included document's root and a block's wrapper, an `xacro:attribute` value that is not text, an include
whose `optional` attribute an expression yields, a missing include inside a file an optional include
read, an integer of more than 4300 digits computed inside an expression, a condition padding one span
with spaces, an evaluated name that is not text, a file a symlink install links in from where the build
generated it, and an include a find leads through a relative root, read from a document outside the
working directory. The fifteen not yet closed are, in the manifest's order, a spelling of infinity and a
real beyond the double range written as a property's value, which xacro reads as infinity and meios
keeps as the text written, since a real here is always finite. They are also comments and processing
instructions, which meios does not parse, so none reaches its expansion: a comment, which xacro keeps;
the comments after one holding `xacro:eval-comments`, which xacro evaluates until an element, non-empty
text or the marker that switches evaluation off; a comment directly before an element of xacro's
grammar, which xacro deletes; and processing instructions, which xacro also keeps. They are also a glob
include filename matching no file, which xacro warns about and includes nothing for, and an include
whose namespace evaluates to a list, which meios and xacro refuse for different causes, xacro because a
list cannot key a table and meios because it does not read a bracketed list literal. They are also a
comment after one holding `xacro:eval-comments:off`, which xacro keeps verbatim since its evaluation
stops there, and a find read with no package index. The pinned install ships none, so there xacro
refuses every find as a substitution it cannot support, where meios refuses a find no configured source
answers as unresolved; that probe alone is rendered without the package index vendored beside the
oracle. They are also a chain of properties, each reading the next, deeper than the expression-depth
ceiling admits, which refuses here and xacro renders. They are also an include namespace read as a
value, which refuses here and xacro reads as the table holding its names, a call to `sum`, which the
built-in evaluator refuses because it does not support the list it is given, while xacro, whose
expression globals do not bind `sum`, refuses `${sum([1, 2])}` as an undefined name, and a global
constant other than `pi` read through an include namespace, which refuses here and xacro renders. They
are also an imaginary literal, which refuses here as unsupported and xacro renders. A probe marked to
keep comments is compared on its comments and processing instructions as well, which the canonical text
drops. Its probes can be handed caller arguments, ordered package roots, their stage as working
directory and one fixed environment, so that held finds, root precedence and the command layer are
measured on equal terms. An attribute a property, an argument, a macro, an include, a block insertion or
a conditional does not use warns here; the differential compares no warning, so a unit case pins it.

**Every construct of the pinned xacro grammar is paired with what measures it, or with the evidence that
no document reaches it; nine still have recorded differences not yet closed, and thirteen only reviewed
ones.** The grammar is the derived record `grammar_constructs.cases`: ninety-seven constructs, one per
element branch, attribute list, lexer token, substitution command, special form, raise site and warning
site of the pinned source. Eighty-five are measured, and each is counted by its least settled standing:
an open difference outranks a reviewed one, and either outranks agreement. Three of them have at least
one open recorded difference on which meios renders something other than xacro; six more have open
differences only where meios refuses; thirteen more have only reviewed differences, all of them ones
meios keeps by decision, which are `xacro:if` and its attribute list, the raise site for a condition
that is not a boolean, `xacro:macro`, `xacro:insert_block`, `xacro:element`, `xacro:attribute` and its
attribute list, `xacro:include`, the attribute list of `xacro:arg`, the `dirname` and `find` commands
and the raise site for a directory command that has no file to name; and sixty-three are carried by
measurements on which meios and xacro agree, four of them warning sites carried by a unit case alone,
since the differential compares no warning. The seven constructs of the `${}` expression surface and the
command-line driver are left to the boundary rather than measured here. The five sites no document
reaches under the pinned install are four raise sites, a filename read without a symbol table and three
value conversions no caller requests, and the warning for a parent scope at the top, since every table
has a parent there; each is paired with that evidence instead of a measurement, and its standing stays
open. Of the four warning sites a unit case alone carries, two are raised here. An attribute that a
property, an argument, a macro, an include, a block insertion or a conditional does not use warns at
that element, and the warning is raised without a code, like the other warnings of the structural
constructs, so a load whose document renders keeps its claims; and an include redeclaring a namespace
prefix with another value keeps the outer value and warns. The other two are not raised here: an
include's child elements are ignored without a warning, and a `default` written beside a `scope` binds
without one. A macro name written with the `xacro:` prefix warns and defines the rest of the name, which
the `macro_name_with_xacro_prefix` agreement probe compares against xacro and a unit case pins with its
warning. The two warnings for built-in names are raised here: a property, a macro parameter or an
include namespace named after a built-in redefines it with a warning, and removing a built-in keeps it
with a warning. The `property_shadows_pi` and `property_removes_builtin` agreement probes compare the
documents against xacro, and unit cases pin each warning, which the differential does not compare.

**On Linux no generated case differs from the pinned xacro, a host that reduces a parent step holds
one reviewed row, and a case that starts to differ fails the comparison.** The generated comparison
the [evaluation page](evaluation.md#the-input-space-the-comparison-was-measured-over) describes draws
six hundred cases from a committed grammar and seed and compares meios's whole rendered document,
as canonical text, with the pinned xacro's recorded one, and two refusals by the code each gives
for its cause. Every one of them agrees on Linux, where the reference was recorded. Among them are
include filenames whose parent element after a find leaves the find's package, a find held in an
argument and written into the filename, a trailing separator after the file a find names, and an
element missing before a parent element beside the document, each read or refused where its filename
lands. `generated_divergences.cases` holds one row, `include_102`, marked for a host whose path
interfaces reduce a parent step before the filesystem is asked, as Windows does: its filename names
a directory missing before a `..`, which such a host reads as the file beside the document where the
recorded render refuses it. On any other host the row is neither honored nor checked. Its verdicts are
reasoned from the path interfaces and a simulation of them on Linux, not measured on a Windows host. The
other case of that shape, `include_161`, agrees on such a host by the same simulation, since its reduced
filename names nothing beside the document and both refuse. A generated case that starts to disagree
fails the comparison unless a reviewed row is added for it, and a row whose case stops disagreeing as
recorded fails it too.

**A block argument's contents now take effect where the caller wrote them, and a description that
relied on them not doing so will refuse.** A macro's block argument is expanded at the call site, in
the caller's macros and scope, before the macro binds it, and walked again wherever the macro inserts
it, in the inserting scope. This evaluator did not do so until recently: it used to expand a block only
if the receiving macro inserted it. Two consequences are visible on descriptions that load today. A
property, an include or a nested macro call written inside a block the receiving macro never inserts
now takes effect anyway. And a block argument naming a property nobody bound now fails the load whether
or not the block is ever reached. Measured on minimized documents compared against the pinned xacro: a
block the macro never inserts that carries a property, a macro call writing a global property, or a
macro call emitting a link renders the property, the global and no emitted link; one carrying an
include renders the included property with no source configured; and a block naming an unbound property
refuses, under a `*` parameter never inserted and under a `**` parameter inserted only behind a false
condition. So a description that was only ever validated against meios, and that hid a defect inside an
unreachable block, will stop loading; it never loaded under xacro. There is no shim, alias or migration
note: this project is pre-release and the behavior was changed outright.

**An argument is read only through the substitution commands, and a description that named one bare now
refuses.** Arguments and properties are two binding tables here: the `$(arg n)` command and the
`$(eval)` command read the argument table, an expression span reads the property table, and a property
of an argument's name is a second binding beside the argument, never a write to it. This evaluator used
to keep one table for both, so whichever wrote a name last answered both reads. Two consequences are
visible on descriptions that load today. A property's `default=` now binds over an argument of the same
name, and a property's `value=`, a global property or a macro parameter of the same name leaves what
`$(arg n)` answers alone. Measured against the pinned xacro, which renders each the same way: an
argument `p` defaulted to `A` under a property `p` defaulted to `B` renders `${p}base_$(arg p)arm` as
`Bbase_Aarm`, and as `Bbase_Carm` with the caller argument `p:=C`; written with `value=`, before or
after the argument's declaration, it renders `${p}_$(arg p)` as `B_A`, and a global property written by
a macro as `G_A`; and a macro parameter named like an argument leaves `$(arg prefix)` reading the
argument. The vendor idiom `<xacro:property name="x" default="$(arg x)"/>` therefore binds the property
it was written to bind. And an expression that named an argument by its bare name — plainly, in a
conditional, under `not`, or as a dotted head — now refuses under `undefined_property`, under either
evaluator; a bare `^` default whose name only an argument binds refuses under `xacro_structural_error`,
while `^|fallback` takes its fallback; and `$(arg n)` naming only a property refuses under
`unresolved_arg`. Each refusal names the `$(arg n)` spelling. `$(eval)` evaluates its body over the
arguments, each one it names converted — to a real where the text holds a `.`, an integer otherwise,
either boolean spelling in any letter case, the text itself last, with digits and surrounding spaces
read as Python 3.14's `int()` and `float()` read them — after the evaluator's built-in names, its
helpers, the boolean spellings `true` and `false` and the mathematics names, which shadow an argument
of the same name, and with no property visible. The digits, the spaces and the mathematics names are
tables taken from Python 3.14 and its Unicode 16.0 data; xacro running on another interpreter reads
whatever that interpreter's tables hold, so a name or a digit added or retired between versions is read
here as 3.14 reads it. A body holding a double underscore refuses before anything is evaluated. Its
body ends at the first closing parenthesis, so a call, a parenthesized subexpression or a `$(arg n)`
written inside it refuses. Every other command ends at its first closing parenthesis too, and a `(` or
a `$` left in its text once its spans are resolved refuses: `$(arg zz $(arg q))`, `$(arg p $(arg q))`
over a bound `p`, `$(find $(arg pkg))`, `$(optenv NAME (a))`, `$(optenv NAME x$y)` and an
`$(optenv NAME ${w})` whose property holds `a(b` refuse, and `$(arg ${w})` reads the argument `w`
names: a span-built name is resolved before its words are counted, and a second word, written or
produced, refuses under `unresolved_arg` before any argument is looked up. Measured against the pinned
xacro, which renders each the same way: an argument `q` defaulted to `3` beside a property `q` written
`10` renders `$(eval q + 1)` as `4`; an argument `p` defaulted to `A` renders `$(eval p + 'arm')` as
`Aarm`, and as `Carm` with the caller argument `p:=C`; a conditional testing `$(eval flag == 'yes')`
over a `yes` default takes its branch; the defaults `1.50`, `TRUE`, `1e3`, `1_000` and ` 7 ` evaluate
to `1.5`, `True`, `1e3`, `1000` and, plus one, `8`; arguments named `e`, `true` and `len` evaluate to
the mathematics constant, `True` and the argument; `١٢` plus one is `13`, `١.٥` is `1.5`, a `7` padded
with a no-break space and an ideographic space is, plus one, `8`, and `²`, which is no decimal digit,
stays text; `$(eval a__b)` over an argument `a__b` refuses; and a name only a property binds refuses.
An argument's integer of any size up to 4300 digits is read as an integer, so `$(eval q + 1)` over a
`q` defaulted to `99999999999999999999` renders `100000000000000000000`. Three forms xacro reads
refuse here instead, measured but not carried by the manifest: the names `inf` and `nan` under the
built-in evaluator, a name xacro binds to a function, which renders as the function's own text under
xacro, and an argument whose real is beyond the double range, such as `1.0e400`, which xacro reads as
infinity. Those three apart, the pinned
xacro was measured above to give the same result for every form this entry names; the sixteen pinned
corpus documents flatten byte for byte as they did before the change, and none of them reaches
`$(eval)`. There is no shim, alias or migration note: this project is pre-release and the behavior was
changed outright.

**An argument declared without a default is a required argument.** The declaration binds nothing. A
caller supplies the value, or a `$(arg n)` the expansion reaches refuses under `unresolved_arg`,
located at the use and naming the argument; a document that declares one and never reads it renders.
xacro requires a `default` attribute on every `<xacro:arg>` and refuses the whole document without one,
whatever the caller supplies, so such a description does not load under xacro. Measured on a document
declaring `<xacro:arg name="p"/>` beside one link: the link renders here and xacro refuses, which is the
`argument_without_default` row the manifest carries.

**A condition written as a real number is read by its truth, so `1.0` takes its branch.** A condition
reads a number written as text by whether it is nonzero, a finite real as well as an integer, so
`<xacro:if value="1.0">` takes its branch here, as `<xacro:unless value="0.0">` does its own. xacro
reads only integer text as a number in a condition, so to it `1.0` is not a boolean, and it refuses the
whole document. Measured on a document whose `<xacro:if value="1.0">` holds a link named `t`: the link
renders here and xacro refuses, which is the `conditional_real_one` row. A description writing such a
condition loads here and not under xacro.

**An include's `optional` attribute is evaluated before it is read, so an expression can mark an
include optional.** `optional` is evaluated like every other attribute read as a boolean and then read
by the condition rule, so `optional="${True}"` marks the include optional, and a missing file it names
is skipped with a located note, as one marked `optional="true"` is. xacro reads `optional` without
evaluating it and refuses the whole document where it is an expression. Measured on a document
including a missing file with `optional="${True}"` beside a link named `l`: the link renders here and
xacro refuses, which is the `include_optional_from_expression` row.

**A missing include inside a file that an optional include read refuses here, and xacro renders the
document without that file's content.** `optional` applies to the file its own include names: where
that file is missing, is a directory or cannot be opened, the include is skipped with a located note.
Once the file is read, every include inside it is judged by its own attribute, so an include there of a
missing file, not itself marked `optional`, refuses under `unresolved_include` as it would anywhere
else. The refusal is deliberate and kept on purpose: `optional` covers the file its own include names,
and a missing include inside a file that was read is a mistake meios reports rather than content it
drops. xacro, inside an optional include it has read, also passes over a nested include whose file it
cannot read, and drops everything the included file held. Measured on a document optionally including a
file that holds a link named `o` and an include of a missing file, beside the document's own link `l`:
the load refuses here, and xacro renders `l` alone, which is the `include_optional_nested_missing` row.
A description relying on that loads under xacro without the included file's content and refuses here.

**An `xacro:attribute` whose parent the output drops sets its attribute on the element that parent's
content lands in, where xacro loses it.** An `xacro:attribute` sets an attribute on the element that
holds it, overwriting a value already there. Where that parent is not itself output — a conditional, a
macro's body, an included document's root, the wrapper of a block inserted by its content alone, or a
block property's body — the attribute is set on the element the parent's content lands in, and one
located note names the attribute and that element. Among a call's arguments, where it lands in no
element, it sets nothing and warns. xacro sets the attribute on the parent itself, which the output
then drops, so the attribute is lost. Measured on four minimized documents, each setting `a="1"` inside
a link named `l` through a conditional, a macro's body, an included root and a block's wrapper: each
renders the link with `a="1"` here and without it under xacro, which are the
`attribute_under_conditional`, `attribute_under_macro_body`, `attribute_under_included_root` and
`attribute_under_block_wrapper` rows. A block property's body was measured the same way, and no row
carries it. A block passed whole through one call's `*` parameter into another call's `**` parameter
loses the attribute on both sides, which the `attribute_through_passed_block` agreement probe holds,
and here one located note names it.

**An `xacro:attribute` value that is not text is written as its text.** Its `name` and `value` are each
evaluated and written as text, so `value="${1}"` sets `a="1"`. xacro writes only a value that is
already text and refuses the whole document otherwise. Measured on a link holding
`<xacro:attribute name="a" value="${1}"/>`: the link renders with `a="1"` here and xacro refuses, which
is the `attribute_value_not_text` row. A real and a boolean value, `${0.5}` and `${True}`, were measured
refusing under xacro as well and write their text here; no row carries them.

**A mapping key an auxiliary document wrote as a number or a boolean loads, and nothing can read it.**
Such a key is admitted, it counts toward the mapping's extent, and it collides with another key exactly
as Python's key comparison would have it collide. What no expression has is a spelling that reaches it:
every subscript key is text, and a dotted member is a name. So the entry is present and unreadable
rather than refused at the parse, and a description that needs one needs the explicit backend. An empty
scalar written as a key, the explicit-key form with nothing after it, `? ` then `: v`, is the null key,
as `~` written as a key is, in block and in flow form, so the document loads and the keys beside it read
as written; like the other kinds, the null key is present and no expression reaches it. A mapping
written where a key belongs still refuses, at its own line and column, as a mapping used as a key. A
value written with no key at all, a `:` opening an entry with nothing before it, as the line `: x`
after `b: 1` or `{b: 1, : x}` in flow form, refuses under `expression_error` at that `:`'s line and
column, in block and flow form and nested, while the explicit empty key beside it still reads. The
refusal holds in every encoding an auxiliary document may arrive in, UTF-8, UTF-16 and UTF-32, at the
same line and column, and in a UTF-8 document carrying a second byte-order mark, which is read as part
of the first key rather than as a further mark. An ill-formed UTF-16 or UTF-32 unit, a final unit cut
short included, reads as U+FFFD with the text after it kept, as the document's UTF-8 spelling reads, and
ill-formed UTF-8 reads one U+FFFD for each maximal subpart of an ill-formed sequence, so every encoding
yields well-formed text. A C0 control character other than tab, line feed and carriage return, DEL
(U+007F), a C1 control other than next line (U+0080 to U+009F less U+0085) and the noncharacters U+FFFE
and U+FFFF refuse the document as one that does not parse, under `expression_error`, with the same
message naming the character as U+XXXX and its line and column in every encoding; written as an escape
in a double-quoted scalar, a control character reads. Next line, U+0085, reads as a line break, as YAML
1.1 counts it, wherever a line feed would, so `k: a` followed by U+0085 loads `k` = `a` and `a: 1`,
U+0085, `b: 2` loads both keys; a carriage return directly before it is a line break of its own, and the
escapes `\N` and `\x85` in a double-quoted scalar still write U+0085 itself. Line separator, U+2028, and
paragraph separator, U+2029, read as line breaks too, wherever a line feed would, as next line does:
`a: 1`, U+2028, `b: 2` loads both keys and a comment ends at one. Inside a flow scalar, plain or quoted,
a fold keeps a separator in place of the space a line feed would give, so `k: a`, U+2028, ` z` loads
`a`, U+2028, `z`. Inside a block scalar, literal or folded, a separator is kept as the line break it is,
a folded block scalar never folds one into a space, and a final break that chomping clips or keeps is
kept as written, so `k: >`, a line feed, `  a`, U+2028, `  b` loads `a`, U+2028, `b`. The escapes `\L`
and `\P` in a double-quoted scalar still write the separators. A document with no
byte-order mark is read in a wider encoding only when the zero bytes of its first character recur in its
second, so `a`, a zero byte, `: 1` is read as UTF-8 and refuses for its U+0000.

**`$(dirname)` renders the absolute directory of the document it is evaluated in, the calling
document's inside a macro body.** In the document handed to the load, it is the directory of
that path made absolute against the working directory, so a bare file name renders the working
directory and `top/t.xacro` renders `<working directory>/top`; a `.` or `..` element in that path is
folded lexically, so `./t.xacro` and `../doc/t.xacro` from `doc/` render `<working directory>` and
`<root>/doc/../doc/t.xacro` renders `<root>/doc`. The fold reads no link, so `<root>/link/../doc/t.xacro`
renders `<root>/doc` wherever `link` leads, even though the file read is the one the operating system
reaches through the link. Inside
an include, it is the canonical directory of the file the include located, whichever route found it,
and it is the same from any working directory; an include reached through a linked directory names the
real directory, not the link. A document expanded under no name gives the command no file to name, so it
refuses there under `unknown_substitution`. Inside a macro body it names the directory of the document
that calls the macro, not the one that defines it: measured with a macro defined in `inc/m.xacro` and
called from `t.xacro`, the body's `$(dirname)` renders `t.xacro`'s directory. The command takes the
file from the expansion's own record of it, which is the meaning its name gives it, and the manifest
keeps the difference from xacro as the `dirname_command` row, measured on a document including
`dirname_command.d/inner.xacro`, which names a link after the last segment of its `$(dirname)`. The
value is written into the expanded document, so it is a path on the machine that ran the load. No pinned
corpus document uses the command.

**A located path is written with forward separators on every platform.** `$(find)` and `$(dirname)`
render the path they resolve in the generic spelling, so a document reads the same separator on Windows
as it does elsewhere. xacro writes the native one, which on Windows puts a backslash inside the
document text — and where the command sits inside an expression span, that text is resolved before the
expression is lexed, so the backslash lands inside a string literal. A backslash in a literal is
refused here rather than given the escape meaning nothing measured, so the native spelling would make a
description that loads everywhere else refuse on Windows alone. The generic spelling is accepted by the
platform's own filesystem interfaces and is what a mesh URI carries in any case. The reviewed manifest
cannot carry this one. A row there is matched by exact text against a render the pinned xacro produces
at that moment, and the job producing that render runs on Linux, where xacro writes the same separator
meios does — so on the platform where the difference exists there is no fresh render to compare
against, and on the platform that renders there is no difference. What carries it instead is the set of
unit assertions that compose the expected path in the generic spelling and therefore hold on every
platform the suite runs on, including the one that would otherwise write a backslash.

**The string operations compare and count by bytes rather than code points, and no description can tell
the difference.** Substring containment, the named split, the addition of two strings and a string's
truth value all work over bytes. That was written down here as an unmeasured risk; it has since been
measured, by driving all four through meios and xacro over text carrying multi-byte characters, and the
two agree character for character. They have to. Well-formed UTF-8 is self-synchronizing, so a
byte-wise search for a well-formed needle cannot match across a character boundary and a byte-wise
split cannot cut one in half; byte equality and code-point equality coincide exactly; and none of the
four operations exposes a length or an index, because this grammar has no string-length function and no
string subscript. A byte sequence that is not well-formed text cannot be written into an XML document
in the first place. The difference is real in the implementation and has no spelling that reaches it
from a description.

**A chain of properties, each reading the next, renders ten deep; xacro renders one hundred and
sixty-five.** A property is evaluated at its first read, so a property whose value reads another nests
one evaluation inside the other. Each nested read is charged against the expression-depth ceiling at a
cost measured in stack, so a long chain refuses with `expansion_budget_exceeded`, located at the
innermost definition it reached, rather than running the thread out of stack; so charged, the longest
chain admitted keeps ninefold headroom on a 512 KiB thread, which the test suite measures in an
unoptimized build. With the built-in evaluator, a chain of ten properties, `p0` written as `${p1}` down
to a tenth holding a number, renders, and a chain of eleven refuses; a read written inside parentheses
or arithmetic is charged its nesting as well, so such a chain refuses sooner: written as `${p1 + 1}`,
six properties render and seven refuse. Under `meios::eval-python` each read also carries the
interpreter's own frames: where the description reads the first property as a bare `${p0}`, a chain of
five properties written that way renders and one of six refuses, and where that read is itself inside
an expression, `${p0 + 1}`, a chain of four renders and one of five refuses. xacro bounds the same
chain only by its interpreter's recursion limit: measured against the
pinned xacro 2.1.1, it renders a chain of one hundred and sixty-five and refuses one of one hundred and
sixty-six. The `property_chain_deeper_than_depth_ceiling` row of the divergence manifest compares a
chain of thirty-two. A description that needs a longer chain can write each property after the one it
reads and mark every ninth `lazy_eval="false"`: such a property is evaluated where it is written and
caches its value, so a later read stops there, and the chain of thirty-two written that way renders
under meios and xacro alike, whether the description reads its first property as a bare `${p0}` or
inside an expression such as `${p0 + 1}` or `${(p0)}`. Every tenth is enough for the bare read; read
through an expression, such a chain refuses for one placement of the marks in ten under
`meios::eval-python`, whose own read is charged, and under the built-in evaluator where that read sits
inside parentheses or a call, whose nesting is charged. A chain whose reads sit inside arithmetic needs
one marked in every six, and one in every four under `meios::eval-python`. A first read two levels
deep, `${((p0))}`, needs every eighth under the built-in evaluator, or every fifth inside arithmetic.

**An integer of more than 4300 digits arising inside an expression refuses here; xacro computes it.**
`${10**5000 // 10**4990}`, `${10**4300 // 10}`, `${2**20000 > 1}` and `${(2**20000) % 7}` render
under xacro, as `10000000000`, a 4300-digit power of ten, `True` and `4`, and refuse here with
`expansion_budget_exceeded`: an integer holds at most 4300 digits, and an operation whose result has
more crosses that ceiling and halts the load, whatever the result is then used for. A `0x`, `0o` or
`0b` literal whose value has more than 4300 digits refuses too, under `expression_error`, where xacro
reads it, so `${0x<3600 f digits> > 0}` renders `True` there. xacro computes
integers of any size and refuses only to write one of more than 4300 digits as text, so a result that
long written into the document refuses under both. The ceiling is kept by decision, to bound what one
expression can demand, and no pinned description reaches it. The
`integer_intermediate_past_digit_ceiling` row of the divergence manifest compares the first shape
through both implementations, so a change to either side fails the differential.

**An imaginary literal refuses here as unsupported; xacro renders it.** `${07j}` and `${1.5j}` render
under xacro as `7j` and `1.5j`, and refuse here with `unsupported_expression`: an imaginary literal
names a complex number, which the built-in evaluator does not hold, and complex arithmetic is left out
of it by decision. The refusal is an unsupported construct rather than a fault, so `--eval-policy skip`
and `warn` leave the span as written, `l_${07j}`. `meios::eval-python` evaluates the literal, so an
expression that turns it into a number or text renders there (`${abs(3+4j)}` is `5.0`, `${str(7j)}` is
`7j`), while a complex result is not written as text there either and refuses as an `error`. The
`number_literal_imaginary` row of the divergence manifest compares `${07j}` through both
implementations.

**The built-in evaluator reads no comment in an expression, so a span holding one refuses.** The close
finder reads a `#` outside a string literal as a comment that runs to the end of its line, as the entry
on the forty-eight differences above states, but the built-in evaluator has no comment syntax, so the
text it is handed still holds the comment: `${1 # }` and `${1 + 2 #}` refuse under `expression_error`
at the attribute that holds them. Measured against the pinned xacro, which reads the rest of the line
as a comment, they render `1` and `3`. Under `meios::eval-python` the interpreter reads the comment,
so `${1 #'}`, whose span the comment's brace closes, renders `1`. A description that writes a comment
inside an expression loads under the Python evaluator, or under either once the comment is moved out of
the span. No row of the manifest compares these spellings.

**A real literal too large for a double refuses under the built-in evaluator; xacro reads it as infinity.**
`${1e999}` and `${1e309}` render under xacro as `inf`, and `${-1e999}` as `-inf`; here each refuses
under the built-in evaluator with `expression_error`, naming the literal as too large for a double. The
refusal is a fault of the literal, not an unsupported construct, so `--eval-policy skip` and `warn`
refuse it as `fail` does. `meios::eval-python` reads the literal as infinity, as xacro does, so an
expression that turns it into text, a comparison or a finite number renders there (`${str(1e999)}` is
`inf`, `${1e999 > 0}` `True`, `${1 / 1e999}` `0.0`), while a result that is still not finite refuses as
an `error`, as the bare `${1e999}` and `${-1e999}` do. Under the built-in evaluator the literal sits with
the other non-finite values xacro reads and meios does not, each stated above: the
names `inf` and `nan`, which the built-in evaluator does not bind, bare or through an include namespace
(this section's first entry and the entry on reading an argument); a spelling of infinity and a real
beyond the double range written as a property's value, which meios keeps as the text written (the
grammar record's entry); and an argument whose real is beyond the double range, which `$(eval)`
refuses (the entry on reading an argument). All of them follow from one ground: a real the built-in
evaluator holds is always finite, as is a real meios reads from a property's value or an argument, under
either evaluator.

**Under a lenient policy, an unsupported construct ahead of a malformed literal leaves the span as written; xacro refuses the expression.**
Under `--eval-policy skip` or `warn`, the reading of an expression stops at its first unsupported
construct, an imaginary literal (`${1j + 07}`, `${1j + 1_}`) or a dotted name neither evaluator binds
(`${a.b + 07}`). A malformed literal later in the same span is therefore never reached, and the span is
left as written, `warn` noting it. xacro reads every token of an expression before it evaluates any and
refuses each of these. Under `fail` the load refuses either way, naming the unsupported construct. A
malformed literal ahead of the unsupported construct, `${07 + 1j}`, refuses under every policy.

**An include namespace read as a value refuses; xacro reads it as the table holding its names.** An
include written with `ns="n"` binds `n` to a namespace, and here a namespace has no value of its own. A
bare `${n}`, or an expression using it as an operand, such as `${'a' if n else 'b'}`, refuses with
`expression_error` under every policy and names the spelling `n.<name>` that reads one of its names; a
read that stops at a namespace inside another, `${a.b}`, refuses the same way. xacro evaluates the name
to its interpreter's table, so under xacro that condition is true over a namespace holding a name and
renders `a`. A bare `${n}` there renders the table's printed form, which writes xacro's own functions
with their addresses in the running process, so it differs from one run to the next and cannot be
recorded; the manifest compares the conditional spelling, the `include_namespace_read_as_value` row.
Read a name the namespace holds instead: `${n.w}` renders under both.

**An integer wider than 64 bits that a property or a macro argument forwards keeps its digits.** A
value that is one span reading such an integer binds the integer itself, not its text read again:
a property written `value="${b}"`, whether read at its first use or marked `lazy_eval="false"`, and
a macro argument `a="${b}"` each carry it to every later read, where it renders and computes
exactly. Measured on three documents binding `b` to `99999999999999999999` and naming a link after
the forwarded value: each renders the link named with all twenty digits here and under xacro, which
the `property_wide_integer_forwarded`, `property_wide_integer_forwarded_eager` and
`macro_argument_wide_integer_forwarded` agreement probes hold.

**An `xacro:arg` whose `name` is written empty loads.** It is a declaration like any other: its
`default` is evaluated, so a default that fails to evaluate refuses, and the value is bound under the
empty name, which no `$(arg)` can read. A document declaring `<xacro:arg name="" default="1"/>` beside
one link renders the link here and under xacro, which the `argument_empty_name` agreement probe holds.

**Every attribute of an included document's root and of a macro definition is evaluated, and one
that fails to evaluate refuses.** An included root is read before its content, in the scope the
include reads into, so a root `name="${p}"` refuses where only the included content defines `p`. A
macro definition is read on each call with the call's parameters bound, so `doc="${nope}"` refuses
where the macro is called and nowhere else. An attribute in the xacro namespace, and a definition's
`params`, are not evaluated this way. The results are discarded, apart from the namespace
declarations the [evaluation page](evaluation.md) says are lifted. An included root naming an
undefined property, one naming a property only its content defines, and a called macro definition
holding `doc="${nope}"` refuse under `undefined_property` here and refuse under xacro for the same
cause, and the same definition never called renders under both, which the
`included_root_attribute_evaluated`, `included_root_attribute_before_content`,
`macro_definition_attribute_evaluated` and `macro_definition_attribute_uncalled` agreement probes
hold.

**`xmlns:xacro` is evaluated wherever it is written.** On an output element, the top document's root,
a block's element or wrapper, an included root, or a macro definition each time it is called, it is
evaluated like the element's other attributes, so `<link name="l" xmlns:xacro="${nope}"/>` refuses
under `undefined_property`. Its result is then left out of the output. That link refuses here and
under xacro for the same cause, which the `xacro_namespace_declaration_evaluated` agreement probe
holds.

**An evaluated element or attribute name is checked as an XML 1.0 Name, not as a qualified name, so
`:a` and a name with two colons pass and a name xacro would write as malformed XML refuses.** The
check is the Name production of XML 1.0 (fifth edition, section 2.3), which admits a colon anywhere
and the non-ASCII name characters. `xacro:name=":a"`, `"a::b"` and `"a:b:c"` make elements of those
names here and under xacro, and the robot model then drops each under a link with an
`unknown_element` warning. Text the production refuses, such as `a b` or `1x`, refuses here under
`xacro_structural_error`, naming the text, so evaluated text cannot write markup into the output.
xacro writes that text into its output as it is, so there `<a b/>` and `<1x/>` make a document that
is not XML. Measured on a link holding `<xacro:element xacro:name="…"/>` for each of the five
spellings. `${1}` is not an XML name either, and refuses here and under xacro.

**White space around an evaluated name is removed, with a warning.** An evaluated `xacro:name`, or
the `name` of an `xacro:attribute`, loses the XML white space at either end (space, tab, carriage
return and line feed, nothing else) before the Name check. When any was removed, one located warning
with no diagnostic code names the evaluated text and the name used, so a load that renders with it
keeps its claims. `xacro:name="link "` renders a link `l` here and under xacro, and an
`xacro:attribute` named `" a "` sets `a` under both, which the `element_padded_name` and
`attribute_padded_name` agreement probes hold. A padded name that strips to the name of an xacro
element is handled as that element, so `xacro:name="xacro:if "` is a conditional here, and xacro
refuses that spelling.

**A condition padding one expression span with spaces is read by what the span yields, where xacro
refuses.** `<xacro:if value=" ${True} ">` takes its branch here and `value=" ${0} "` does not. xacro
reads the padded value as text, which is not a boolean, and refuses the whole document. meios keeps
this by decision, as an extension. Measured on a document whose `xacro:if value=" ${True} "` holds a
second link and a joint: they render here and xacro refuses, which is the
`conditional_padded_expression` row; with `value=" ${0} "` the first link alone renders under both.
Only a condition reads the span through its padding. A property, an argument's default or a macro
argument written `"  ${'a'}"` binds the text `  a`, its spaces kept, and one written `"  ${1}"` binds the
number `1`, because the rendered text is read as a literal; a padded condition with no span,
`value=" true "`, refuses as text that is not a boolean.

**An evaluated name that is not text is written as its text, where xacro refuses.**
`xacro:name="${True}"` makes an element `True`, and an `xacro:attribute` whose `name` is `${True}`
sets an attribute `True`. The text must still be an XML name, so `${1}` refuses as the entry above
says. xacro refuses a name that is not text. meios keeps this by decision, as the meaning the
construct evidently has. Measured on a link holding `<xacro:element xacro:name="${True}"/>`: it
expands to `<True/>` under the link here, which the robot model then drops with an `unknown_element`
warning, and xacro refuses, which is the `element_name_boolean` row. The attribute name was measured
refusing under xacro as well, and no row carries it.

**A raw `<` in an attribute value is read as the character, where xacro's parser refuses the
document.** The reader takes the character inside a quoted value as text, so `<link name="l_${c < 2}"/>`
over a property `c` of `1` renders `l_True`, and no diagnostic is raised. xacro's XML parser refuses
the document as malformed. meios keeps this by decision, as an extension. It is markup the reader
tolerates rather than a construct of xacro's grammar, so the `attribute_value_raw_less_than` row
carries it with no construct pairing. Write `&lt;` for a document both read.

## Command-line behavior

**`info` and the completion engine fail loudly on a broken topology.** On a robot whose graph does
not reconstruct — a link with more than one parent, or a cycle — `meios info` exits non-zero with no
output and the completion engine yields no completions, rather than printing a partial view. This
follows from silent-by-default plus the default `fail` topology policy. `meios tree` uses a `warn`
policy and still prints what it can. An *undeclared* link is not in that set: it is reported outside
the policy tiers and returns from the reader before any record is emitted, so it defeats `tree` too,
at every setting.

**Unresolved meshes do not stop the reporting verbs.** `info`, `tree`, `validate` and the completion
engine lower `on_missing` to `warn`, because none of them renders asset bytes and `info`'s mesh
listing is the report of what did *not* resolve. `flatten`, `bundle`, and `deps` keep the refusing
default: each produces an artifact that names or needs the asset.

**The completion engine is not a verb you can type.** The verb `meios completion` only prints a
shell script. What that script calls back into is `meios __complete`, which is hidden, carries no
help entry, and is the thing the paragraphs above mean whenever they name the completion engine.

**`info` counts degrees of freedom by each joint's motion group, and neither count is actuation.**
`meios info` reports `total_dof` and `independent_dof`, in text and under `--format json`.
`total_dof` is the sum, over the joints, of the dimension of the group each joint moves in: a fixed
joint is trivial and adds 0; a revolute or continuous joint moves in SO(2) and a prismatic one in ℝ,
and each adds 1; a planar joint moves in SE(2) = ℝ² ⋊ SO(2) and adds 3; a floating joint moves in
SE(3) and adds 6. `independent_dof` is that total less one coordinate for every joint carrying
`<mimic>` whose group has any. A mimic is the holonomic constraint q_m = k·q + c, which fixes one
coordinate, so a mimic on a fixed joint removes nothing. Two joints that each mimic the other each
remove one, which removes one too many where their multipliers multiply to one, because the two
constraints are then the same constraint; URDF does not forbid that shape. The model `info` reports
is a tree, because a broken topology fails the verb, so no loop-closure term enters either count.
Actuation is declared in `<transmission>`, outside URDF's kinematic tree, which is why neither count
is called actuated: a passive joint and a driven one count alike.

## What the description corpus proves

**The blocking corpus reaches five vendors, plus one description this project wrote itself.** Every
rule about what a description may say is held against pinned, real robot descriptions, and a rule that
refuses one of them turns a pull request red. What that gate covers, exactly, is twenty top-level
documents named outright in the build, never found by globbing a directory:
`ros-industrial/kuka_experimental`'s `kr6r900sixx.xacro` and the four pre-expanded descriptions beside
it, six documents of `UniversalRobots/Universal_Robots_ROS2_Description` — five variants of its main
entry point and a second entry point the same package ships — the single entry point
`lbr-stack/med14_r820_description` carries, six of the eight `frankarobotics/franka_description`
ships, the seven-joint variant of `Kinovarobotics/ros2_kortex`, and a two-file gantry authored in this
repository because no surveyed vendor writes a merge key into a file a description loads. Four of
those twenty — the pre-expanded KUKA set — sit behind a breadth option that the blocking job turns on
and a plain local build does not, so a developer running the corpus by hand sees sixteen. Five vendors
is not every authoring style, and a description written in some other house style can still meet a
refusal that nothing here would have caught.

**Two of the pinned family's own entry points do not load.** All eight documents `franka_description`
ships were rendered against the pinned xacro and compared; the six that are corpus documents load and
agree, and the two that are not — its two-arm and mobile two-arm assemblies — build their arm list with
a bracket literal and then take a slice of it. Neither spelling is read here, so both refuse rather
than loading with the wrong model. A description assembling its parts that way is outside what the
corpus proves.

**The corpus exercises two of the asset reference forms.** Nearly every asset reference in it is a
`package://` URI or a `$(find …)` substitution. The absolute `file://` form is covered by one
document — the Universal Robots entry point loaded with `force_abs_paths=true`, whose recorded mesh
rows are `file://` throughout — and no shipping document carries a relative reference at all. So
what the corpus leaves to a case table of crafted documents is the containment rule and the
relative base, not the whole URI contract.

**The comparison against a fresh xacro render is confined to Linux, and so is the corpus that feeds
it.** Every corpus document the built-in evaluator handles is expanded by it, with the interpreter
binding switched off, and both that comparison and the pinned corpus run on every push — on Linux.
Producing a fresh xacro render needs the pinned xacro tooling and only the Linux workflow installs it,
which is the older half of this. The other half is that the corpus tier is a Linux gate too. What macOS
and Windows fetch the corpus for is the `clean-consumer` job, and that job loads two of the twenty
documents — the `ur3e` variant and the KR6 — through a consumer that takes meios both by `find_package`
against an installed package and by `FetchContent` from the source tree, checking them against the same
recorded facts. So on those two platforms eighteen of the twenty pinned documents are not loaded at
all, and no statement here that a pinned entry point loads on three platforms reaches further than that
pair.

**The KUKA LBR family is pinned as a description package, not as its umbrella repository.**
`lbr-stack/lbr_fri_ros2_stack` is deliberately not fetched: its published tarball contains no robot
description of any kind, and every top-level document in it includes description packages that are
not inside the tarball. What is pinned in its place is `lbr-stack/med14_r820_description` at
`v2.5.0`, with its own license determination and one loadable entry point. The remaining description
packages that umbrella repository refers to are still unpinned, so the authoring styles they carry
are not covered.

**Fragments are not loaded, by design.** Macro and include files carrying a `<robot>` root with no
name and no links are not top-level documents, and the corpus does not treat them as such. That
means the rules are proven against assembled descriptions only; a refusal that would fire on a
fragment loaded directly is not exercised.

## The CMake resource modules

**The acquisition tests never reach the network.** Every acquisition case builds its own origin on
the local disk, so nothing in that set exercises a transport failure, a redirect, a certificate
problem, or a host that serves different bytes than it did last week. The split is deliberate: the
tests that must pass on every machine cannot depend on a third party being up. Two paths do reach a
real host — the corpus acquisition, behind its own option, and the example build, behind
`MEIOS_EXAMPLE_FETCH_NETWORK`, which defaults on — so a configure on a machine with no network fails
in the examples unless that option is turned off.

**The `GITHUB` short form is exercised only through the examples.** It rewrites into `URL` or
`GIT_REPOSITORY`, and both of those are exercised offline. The rewrite itself needs a real host, and
what reaches one is the example build: it declares a `GITHUB` resource behind
`MEIOS_EXAMPLE_FETCH_NETWORK`, which defaults on and is left on in every workflow, so the composed
archive URL and the `STRIP_TOP_LEVEL` it implies do run against the real host on all three
platforms. What no run covers is `GITHUB` combined with `SPARSE_PATHS`.

**`MEIOS_RESOURCE_TLS_CAINFO` is exercised by nothing.** Forwarding a CA bundle to the download
needs an origin served over TLS, which nothing offline can be. On a machine whose CMake ships
without a trust store that variable is the documented way through, and nothing here drives it. It is
not the only claim on this page carried by nothing; the index below answers *Nothing* for each one it
applies to, which is where to read them off rather than from a count in this sentence.

**Flattening is not proven from an installed package.** That an installed meios carries acquisition
and deployment to a `find_package` consumer is proven on all three platforms — the `install-test`
job builds, installs and runs the `examples/install_consumer` program — but no automated run
flattens a description through an installed meios; the tests reach the modules through the module
path instead.

**Precedence between `PACKAGE_PATH` entries is reasoned about, not measured.** That an entry adds
reach is exercised in both directions: a package vendored inside another package's directory is
invisible to the crawl of the tree root and resolves once the directory holding it is passed. What
no test covers is two roots offering the same package name. The acquired tree goes first and the
entries follow in the order written, and the first root to supply a name is the one that wins, so
an entry cannot displace the tree — but that ordering is read off the module rather than observed.

**Flattening with the Python backend is only ever really run on Linux.** The macOS and Windows
`enrichments` jobs build the evaluation enrichment and run its unit suite against Python 3.12, but
configure no command-line tool, so no flatten through the Python backend runs there; their one case
that builds the tool does so in a tree of its own, installs it and runs nothing through it. On those
platforms the configure-time behavior — the disclosure, the refusal, the accepted backend names — is
exercised with the capability supplied by hand, and no flatten expands a description through the
backend.

**Submodules and large-file objects are left alone in a real clone, by design.** meios initializes
no submodule and fetches no Git-LFS object of its own; what a clone brings back is whatever the
host's git is configured to bring back, and an unsmudged mesh pointer that survives is refused
loudly rather than shipped as stub geometry. The LFS half of that is measured: a case clones a local
origin carrying an unsmudged pointer and asserts the refusal — though the origin is a plain
repository holding pointer text, not one with real LFS objects behind it. Nothing clones a
repository carrying a submodule, so what happens there is still reasoned about.

**Nothing in the automated set cross-compiles.** `meios_target_flatten_resource` refuses a cross
build that has not been handed a host-runnable binary, and both that refusal and the path it points
at — a flatten driven by a binary built for the build host — are reasoned about rather than
measured. If you cross-compile and flatten, you are the first to do it.

**How the build integration finds the command-line tool is proven for two of the three ways it can
be found.** A test hands the module an explicit path to a binary, another hands it nothing and
checks that it refuses, and a third builds a project carrying a `meios` target and asserts that the
binary that target names is the one that ran. The route left unexercised is picking the tool up from
an installed package. That is one of the routes that motivated exporting the tool as a target rather
than recording a path string, because a target resolves to the right binary on a generator that
builds several configurations out of one project — and for the installed case that property is
reasoned about, not measured.

**An unrecognized evaluator name is refused by the build integration and accepted by the
command-line tool.** `meios_target_flatten_resource(… EVAL pyhton)` is a configure error listing the
names that are accepted. `meios flatten … --eval pyhton` is not an error at all: the tool carries no
list of accepted names, silently uses its default for anything it does not recognize, and prints a
document with no diagnostic. A typo therefore changes which evaluator runs, and the only sign is
that an expression the core evaluator refuses starts failing to resolve.

**Steps take turns only within one runtime directory of one build.** Every deploy and flatten step
holds a lock keyed on its target's runtime directory, where every write it makes lands, so targets
built into one directory never write at once. Two arrangements fall outside that key, and neither is
serialized: targets whose runtime directories nest, where one target's `SUBDIR` or `OUTPUT` reaches
into the other's directory, and two build trees writing into one directory. The lock orders nothing
either: two targets that write different content to one path end with whichever step ran last, and
that can differ from one build to the next. That no writer races another is shown by repetition,
which cannot prove a race absent; what is shown deterministically is that each step takes the lock and
waits on it.

## API stability

**No deprecation cushion before `v1.0.0`.** meios is pre-release. A superseded type or function is
deleted outright rather than marked `[[deprecated]]`, so an API you depend on can change or disappear
between versions with no compiler warning to cushion the transition. This holds until the `v1.0.0`
boundary, which is where the pre-release breaking-change license ends. Pin a revision if you need
stability in the meantime.

## What carries each claim

This page makes ninety-one claims — the bold sentence that opens each entry above — and this table
says, for every one of them, what would fail if the claim stopped being true. A claim is carried by a
case (named by the stem it lives in and its own wording), by a row in a committed record, or by
nothing at all. **Nothing at all is a legitimate answer here and it is written as one**, because a
good half of this page exists to say what is *not* measured; what is not legitimate is leaving a
reader to guess which kind a sentence is. Where an entry says *nothing*, the sentence above it is the
claim that nothing measures it, and the entry says what would have to be written to change that.

The pairing is not enforced by a test. It is checked by reading, and it is written down so the
reading can be repeated rather than redone from scratch by whoever next doubts a sentence.

### Sources and resolution

| Claim | Carried by |
|---|---|
| No runtime remote fetch | Nothing, and that is the claim: it is an absent capability. Every source the library has is driven by `io_sources.*` and `io_source_stack.*`, and none of them takes a URL. |
| A colcon `--symlink-install` workspace loads through `install/`, and a generated file refuses | The same-package link rule, over a test-built tree laid out as the measured colcon one, absolute per-file links and `package.xml` linked: `load_package_link.a find include into another package of a merged symlink install loads through that package's link`, `load_package_link.a held find names an included file of a merged symlink install that loads`, `load_package_link.a find climbing into a sibling package of a merged symlink install reads that package's file`, `load_package_link.an auxiliary document a find names in a merged symlink install loads`, `load_package_link.a package include of a merged symlink install loads through its package's own link` and `load_package_link.a package mesh of a merged symlink install resolves to the file its find spelling names`, the last asserting that the two spellings name one file; through the ament index, `ros_package_install.a find include of an isolated symlink install loads through the ament index with no package root`, `ros_package_install.an auxiliary document a find of the ament index names loads through its package's link with no package root` and `ros_package_install.a package mesh of an isolated symlink install resolves through the ament index into its package's sources` and `ros_package_install.a find-led mesh the ROS layer answers resolves its symlink-installed file with no package root, as its package reference does`; held against xacro by the `install_link_find_include`, `install_link_find_auxiliary` and `install_link_find_climb` agreement verdicts of `native_differential`, over a committed `install/share` tree of links, whose expansion side is handed that tree as a source layer alone, which carries the `meios::expand` sentence. A layer's package directories: `load_layer_package.a held find through a directory layer with no package root reads the file it lands on in the package`, `load_layer_package.a find climb through a directory layer with no package root reads a sibling package's file`, `load_layer_package.a find-led link into a sibling package of a directory layer reads with or without the layer as a package root`, `load_layer_package.a link out of a layer's package directory is admitted only into that package's own sources` and `load_layer_package.a landing directly in a directory layer's root reads and one in a directory outside it or above it refuses as uncontained`. A directory a layer was configured with: `load_layer_package.a link directly in a directory layer's root out of it refuses, and a missing directory before a parent step in the root refuses on POSIX`, `load_layer_package.an absolute auxiliary document directly in a directory layer's root loads with no package root`, `xacro_include_spelling.a path that climbs out of a find's package reads in another package or in the root the layer holds and refuses as uncontained above that root`, the directory layer's subdirectories `load_layer_package.a file in a subdirectory of a directory layer's root reads, absolute or by a find's climb, and one above the root refuses as uncontained`, `load_layer_package.a link in a subdirectory of a directory layer's root out of it refuses, and a missing directory before a parent step there refuses on POSIX`, `load_layer_package.a directory layer's root given as a link admits a file in a subdirectory of its target by either spelling` and `load_layer_package.an absolute auxiliary document in a subdirectory of a directory layer's root loads with no package root`, the mesh by `load_layer_package.a find-led mesh through a directory layer with no package root resolves the layer's file, as does an absolute mesh anywhere under its root` and `load_layer_package.a mesh above a directory layer's root, linked out of it, or reached by a relative climb refuses as uncontained with no package root`, a filesystem root a layer states by `load_layer_package.a source layer configured at a filesystem root admits an include and a mesh anywhere beneath it`, and through the ROS layer `ros_package_link.a file directly in a ROS_PACKAGE_PATH entry holding its packages reads by an absolute or a find-led include, and one above the entry refuses`, `ros_package_link.a file anywhere under a ROS_PACKAGE_PATH entry reads, in a directory no package directory lies directly in included`, `ros_package_link.a file directly in an ament prefix's share directory reads by an absolute or a find-led include`, `ros_package_link.a file anywhere under an ament prefix's share directory reads by an absolute or a find-led include`, `ros_package_link.a landing in an ament prefix outside its share directory refuses as uncontained`, `ros_package_link.a link directly in an ament prefix's share directory out of it refuses, and a missing directory before a parent step there refuses on POSIX`, `ros_package_link.a file directly in a ROS_PACKAGE_PATH entry or in the directory a nested package lies in under it reads, and a link out of either refuses` and `ros_package_install.a file beside the target of a ROS package directory that is a link refuses as uncontained, an include and an auxiliary document alike`; the linked directories by `ros_package_link.a ROS_PACKAGE_PATH entry given as a link admits a file anywhere under its target by either spelling`, `ros_package_link.a directory a package directory was found in that is a link admits a file anywhere under its target, and one beside that target refuses`, `ros_package_link.a linked directory between a ROS_PACKAGE_PATH entry and the directory a package directory was found in admits a file under its target, and one beside that target refuses`, that shape held against xacro by the `include_absolute_in_linked_ros_between_directory` agreement verdict of `native_differential`, an absolute filename through a linked directory between the entry and its package, whose load and expansion sides are handed the entry as a ROS layer alone, and `ros_package_link.a link under a ROS_PACKAGE_PATH entry on no path to a package directory admits nothing at its target`; held against xacro by the `include_find_climbs_to_layer_root` and `include_absolute_at_layer_root` agreement verdicts of `native_differential`, a find climbing to a directory layer's root and an absolute filename naming a file there, and by its `include_find_climbs_into_layer_subdirectory` and `include_absolute_in_layer_subdirectory` agreement verdicts, a find climbing into a subdirectory of that root that holds no package and an absolute filename naming a file in another such subdirectory, the expansion side of all four handed that root as a source layer alone. The find's own package: `load_layer_package.a find-led link out of the directory the find located is admitted only into the sources of the package the find named` and `ros_package_install.a find include linked into sources whose manifest names a directory of the package refuses through the ament index as uncontained`. The refusals: `load_package_link.an installed link into another package's sources refuses as uncontained`, `load_package_link.a find include linked into sources whose manifest names another package refuses as uncontained`, `load_package_link.a package reference linked into another package's sources refuses as uncontained, a mesh and an include alike, while a missing include stays unresolved`, `load_package_link.an installed link to a file under no package manifest refuses as uncontained`, `load_package_link.a parent step after an installed directory link that names another file than its lexical reading refuses`, which asserts the refusal on POSIX and the lexical reading on Windows, and `load_package_link.a find climbing out of its prefix of an isolated symlink install finds nothing there`; through a root whose links lead under no manifest, `load_linked_root.a package reference through a root whose files link out of it refuses as uncontained`, which asserts the mesh's refusal and the auxiliary document's with its one `uncontained_asset` record, beside `xacro_include_read.a package include of a link pointing out of its configured root refuses as uncontained` for the include. The generated file: the `install_link_generated_file` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `load_package_link.an installed link to a file the build generated refuses as uncontained`; the package-root remedy by the measurement the entry states, the `meios` command line with that directory added as a package path, and the followed link by `xacro_include_landing.an absolute include filename a link carries out of every admitting directory is read only when outside links are followed`. The siblings beside the document: `load_linked_install.a relative include loads beside a document opened through a linked install directory`, `load_linked_install.a relative include loads beside a document opened through per-file install links`, the two `load_linked_install` auxiliary-document cases of the same shapes, `load_linked_mesh.a relative mesh resolves beside a document opened through a linked install directory` and `load_linked_mesh.a relative mesh resolves beside a document opened through per-file install links`. The root that is itself a link: `load_linked_root.a package root given as a link serves its package includes`, `load_linked_root.a package root given as a link serves its package-form auxiliary documents`, `load_linked_root.a package root given as a link resolves a package mesh` and `load_linked_root.a directory source and a bundle source over a linked root report its real directory and read the asset through it`. The ROS layer's linked package directory: `ros_source.a colcon --symlink-install package dir resolves to the real files`; its per-file links: `ros_package_link.an in-package link reads through ROS_PACKAGE_PATH as through a configured root`, `ros_package_link.a package under a ROS_PACKAGE_PATH entry that is itself a link reads` and `ros_package_link.a link leading out of its ROS package still refuses as uncontained`. The bundle: `load_package_link.a bundle refuses its file linked into the package's own sources, which a directory layer over the same tree reads`, `load_package_link.a package mesh linked out of the only bundle fails the load as uncontained, while a file the bundle holds itself resolves` and `load_package_link.a bundle says it does not hold a file linked out of its root and names no path for it`; a source written outside the library, `load_package_link.a find a caller's own layer answers refuses a file linked out of its root as its package reference does, though the layer reports itself a directory layer`; the find a bundle answers: `load_package_link.a find a bundle answers refuses a file linked out of the bundle as its package reference does, an include, a held find and an auxiliary document alike`, beside `load_package_link.a find a directory layer answers reads its symlink-installed file with no package root, an include, a held find and an auxiliary document alike` and, for a mesh, `load_layer_package.a find-led mesh of a symlink install a bundle answers refuses as uncontained, as its package reference does` beside `load_layer_package.a find-led mesh of a symlink install a directory layer answers resolves with no package root to the file its package reference resolves to`, and `ros_package_install.a find the ROS layer answers reads its symlink-installed file with no package root, an include, a held find and an auxiliary document alike`. A layer's answers agreeing with its lookup: `load_package_link.a directory layer says it holds a symlink-installed file and names it where its lookup reads it, and says no for a link out of the package's sources`, `load_package_link.a lower directory layer holding the same symlink-installed file is named in the shadow note` and `ros_package_install.the ROS layer says it holds a symlink-installed file and names it where its lookup reads it, and says no for a link out of the package's sources`. The colcon layouts by the measurement the entry states; an `ament_python` layout by nothing, which is the claim. |
| A relative asset path anchors to the top-level input document | `uri_cases.uri relative base survives a document named relatively`, and the rule marker the asset-resolution page publishes, held to the table by `uri_drift.the asset document and the uri table name the same rules`. |
| A relative include resolves beside its document and refuses to climb above it unless the caller admits the climb | The `include_parent_directory` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_resolution.a relative include climbing above its document's directory refuses as escaping`, which pins the row's bare refusal to its cause. The admitted climb is held against xacro by the `include_parent_directory_climbed` agreement verdict of `native_differential`, the same document loaded with the climb admitted and compared whole, through the load path and the expansion entry, beside `load_include_options.a caller admitting a climb reads an include above the document's directory`, `load_include_options.an admitted climb that names nothing refuses and consults no source` and `load_include_options.an admitted climb resolves through a linked directory as the operating system does`, which opens a document through a linked directory and climbs out of it, refused unset and read where the operating system resolves it admitted. The climb in a document a memory source served, inside its package, is carried by `load_include_options.a served document's climb inside its package resolves through its layer whatever was included first`, in both include orders. That the layer's type decides it, asking the layer nothing: `load_served_layer.a layer's type alone says whether it names paths`, over a directory, a bundle and a memory source, and a test-local source that names no paths. The climb in a document a bundle source served, read where the operating system resolves it: `load_include_options.a bundle-served document's admitted climb reads where the operating system resolves it`; through a beside link into a second configured root: `load_served_layer.a beside link into a second configured root climbs from its named path, with no record naming a path the description never wrote`. The ROS layer's climb, in its package and out of it, is carried by the measurement the entry states, a program loading through that layer alone against pinned xacro 2.1.1; no case drives it. `load_include_options.the include options default to refusing a climb` pins the default. An auxiliary document's leading `..`: `load_beside_root.an auxiliary document's leading .. landing under a configured root loads, and refuses with none`, beside `load_beside_root.an include's leading .. landing under a configured root meets the climb gate`; xacro's reading of both is carried by the measurement the entry states. The resolution itself is held against xacro by five of the `include_` agreement verdicts (a file beside its document, a nested include, the same nested include with a configured root holding a same-named file, an include in a macro body, and a document opened through a link, whose includes resolve beside the link), beside the other `xacro_include_resolution`, `xacro_include_precedence` and `xacro_include_identity` cases. The anchor of a package-served document: `load_package_anchor.a document a package lookup served through an in-root link anchors its includes where it was named` and `load_package_anchor.a document a package lookup served through an in-root link anchors its auxiliary documents where it was named`, each by both package spellings, with `load_package_anchor.a package-served document reached through an in-root link is keyed by its canonical file` for the identity and `ros_package_link.a document the ROS layer served through an in-package link anchors its includes where it was named` for the ROS layer; xacro's reading through `$(find)` is carried by the measurement the entry states. The served document is carried by `xacro_include_served.a relative include in a document a byte source served resolves through that source` and `xacro_include_served.a served document's sibling resolves the same whether or not an earlier include wrote it`; a sibling where nothing is beside the named path by `load_served_layer.a sibling of a document served through an in-root link refuses where nothing is beside its named path`, and the file another directory admitted by `load_served_layer.a beside hit a configured root admitted through a linked directory carries no served record on POSIX, so the serving layer does not answer its miss, and the spelling is read lexically on Windows`, which on Windows requires the file beside the named path to be read, beside `load_served_layer.a beside hit a configured root admitted through a linked directory with nothing beside the named path refuses its sibling's miss on POSIX and the spelling itself on Windows` for the refusal measured there with nothing beside it, for want of the spelling itself. The file spelled through `..`: `load_served_layer.a sibling spelled back through a linked directory carries no served record, so its miss refuses on POSIX, and is read lexically on Windows`, over `$(find)` and `package://`, and at the command line `cli_package_path: a sibling spelled back through a linked directory refuses on POSIX and is read lexically on Windows`; that a spelling with no `..` keeps the record, by `load_served_layer.a sibling spelled without a parent element keeps the served record, so the serving layer answers its miss`. xacro's refusal of that shape is carried by the measurement the entry states. The miss spelled through `..` beside a document a path-naming layer served, not asked of that layer: `load_served_layer.a sibling miss spelled back through a linked directory is not asked of the serving layer, so it refuses on POSIX, and is read lexically on Windows`, over `$(find)` and `package://`; the layer that serves bytes, asked first: `load_served_layer.a byte-served document's sibling spelled through a parent element is still asked of the layer that served it`, and whatever an earlier include made it write, with no lower layer's copy standing in, `load_served_layer.a byte-served document's sibling spelled through a parent element resolves in the layer that served it whatever an earlier include wrote, and no lower layer's file stands in`, over the memory layer alone and over one stacked on a directory layer; the command line and xacro by the measurement the entry states. The miss found neither beside the document nor in its serving layer, refused with no configured source's copy standing in: `xacro_include_resolution.a relative include with nothing beside its document refuses though a configured source holds that path`, `xacro_include_served.a sibling the serving layer lacks refuses though a configured source holds that path`, `load_served_layer.a byte-served document's miss names the package that served it alone` and `xacro_include_resolution.a relative include found nowhere names the spelling written and the place looked`. The document named by a relative path: `xacro_include_resolution.a document named by a relative path anchors its relative includes at the working directory`. The document expanded under no name: `xacro_include_unnamed.a relative include in a document expanded under no name is read beside the directory its caller gives`, `xacro_include_unnamed.a relative include in a document expanded under no name and no directory refuses, whatever the working directory or a configured source holds`, `xacro_include_unnamed.a relative include climbing above the given directory refuses`, `xacro_include_unnamed.a link in the given directory that leads out of every admitting directory refuses as uncontained`, `xacro_include_unnamed.a followed link in the given directory is read where it leads`, `xacro_include_unnamed.an absolute include inside the directory given for a document expanded under no name is read, and refuses with no directory given` and `xacro_include_unnamed.a named document reads beside itself whatever directory is given for an unnamed one`. |
| A `..` that climbs back inside the document's directory is read where the operating system resolves it, and refused through a directory that does not exist or a path element that is not a directory wherever the operating system reports one | Through a link to a directory under nothing that admits it, for the include: `load_include_options.a spelling back through a linked directory is judged where the operating system resolves it`, refused with the default options and with the climb alone and reading where the link leads at `any` on POSIX, and reading the file beside the document in all three on Windows, beside `load_link_policy.a spelling back through a linked directory beside the document is followed only at the widest link level` for each level; for the auxiliary document and the mesh: `load_beside_root.an auxiliary document spelled back through a linked directory leading under no configured root refuses unless outside links are followed on POSIX and is read lexically on Windows` and `load_beside_root.a mesh spelled back through a linked directory leading under no configured root refuses unless outside links are followed on POSIX and is read lexically on Windows`. Through a link into a configured root: `load_beside_root.an include spelled back through a linked directory into a configured root reads where the link leads on POSIX, its nested include anchored there, and is read lexically on Windows`, `load_beside_root.an auxiliary document spelled back through a linked directory into a configured root loads where the link leads on POSIX and is read lexically on Windows` and `load_beside_root.a mesh spelled back through a linked directory into a configured root resolves where the link leads on POSIX and is read lexically on Windows`. Each of these linked-directory cases asserts the POSIX reading on POSIX and the lexical reading the entry states on Windows, and the `load_beside_root` ones write a file beside the document and assert on Windows that the load reads it. The outcomes the entry gives as measured there are those of the include with the default options, and the refusals with nothing beside the document, which their own cases carry: `load_beside_root.an include spelled back through a linked directory into a configured root with nothing beside the document reads where the link leads on POSIX and refuses for want of the file beside the document on Windows`, `load_beside_root.an auxiliary document spelled back through a linked directory leading under no configured root with nothing beside the document refuses as unresolved, with one uncontained record on POSIX and none on Windows` and `load_beside_root.a mesh spelled back through a linked directory leading under no configured root with nothing beside the document refuses, as uncontained on POSIX and as unresolved on Windows`, the last two at `contained`. The path element that is not a directory, without `..`, on every platform: `xacro_include_read.an include spelled through a file that is not a directory with no parent element refuses, and no configured source's copy stands in`, `yaml_resource.a spelling through a file that is not a directory with no parent element refuses, and no configured root's copy stands in` and `load_linked_mesh.a mesh spelled through a file that is not a directory with no parent element does not resolve, and its record names why`; with `..`: `xacro_include_read.an include spelled back out of a file that is not a directory refuses on POSIX and reads the file beside the document on Windows, and no configured source's copy stands in`, `yaml_resource.a spelling back out of a file that is not a directory refuses on POSIX and reads the file beside the document on Windows, and no configured root's copy stands in` and `load_linked_mesh.a mesh spelled back out of a file that is not a directory does not resolve on POSIX, its record naming why, and resolves beside the document on Windows`, each asserting the refusal on POSIX and, on Windows, the reading the entry states as measured there. The command line printing only the primary line is carried by the measurement the entry states. The directory that does not exist, beside the document: `load_beside_root.a spelling through a directory that does not exist refuses on POSIX and reads the file beside the document on Windows`, for all three readers, `load_parent_element.an include naming a missing directory before a parent step refuses on POSIX and reads the file beside the document on Windows`, `load_parent_element.an include naming a missing directory deeper before its parent steps refuses on POSIX and reads the file beside the document on Windows`, `load_parent_element.an include naming a missing directory before a parent step into a sibling directory refuses on POSIX and reads the sibling on Windows`, `load_parent_element.an auxiliary document naming a missing directory before a parent step refuses on POSIX and reads the file beside the document on Windows, and no configured root's copy stands in` and `load_parent_element.a mesh naming a missing directory before a parent step is unresolved on POSIX and resolves beside the document on Windows`, with `load_parent_element.an include naming an existing directory before a parent step reads the file beside the document` for the existing one, beside `load_include_options.a climb that stays inside the document's directory takes the ordinary lookup with the climb admitted` and `load_include_options.a served document's climb that stays inside its directory resolves through its layer with the climb admitted`; the absolute filename: `xacro_include_landing.an absolute include filename through a missing element a parent step follows refuses on POSIX and is read beside the document on Windows`; under a find's directory: `xacro_include_find_landing.a missing directory before a parent step under a find's directory refuses on POSIX and is read in the package on Windows`; the package form: `load_parent_element.a package include naming a missing directory before a parent step refuses on POSIX and reads the package's file on Windows`, `load_parent_element.a package mesh naming a missing directory before a parent step is unresolved on POSIX and resolves to the package's file on Windows`, `load_parent_element.a package include naming an existing directory before a parent step reads the package's file`, `load_parent_element.a package mesh naming an existing directory before a parent step resolves to the package's file`, `load_parent_element.a package auxiliary document naming a missing directory before a parent step refuses on POSIX and reads the package's file on Windows, and no later root's copy stands in`, `load_parent_element.a package auxiliary document naming an existing directory before a parent step reads the package's file`, `load_package_link.a package include through a linked package directory reads its file, a parent step included, and refuses a missing directory before it on POSIX` through a package directory that is itself a link and, for the layer serving bytes, `load_parent_element.a package mesh a byte-serving layer holds reads a parent step after a missing directory lexically`, `load_parent_element.a package auxiliary document a byte-serving layer holds reads a parent step after a missing directory lexically`, `xacro_include_bytes.a memory layer's package include holding a parent step after a missing directory reads the file it holds` and `bundle_checked_assets.an asset a byte-serving layer located through a parent step after a missing directory reads the file it holds`; the root spelled through a missing directory: `load_parent_element.a package root spelled through a missing directory before a parent step refuses a package mesh, include and auxiliary document holding a parent step on POSIX`; the absolute auxiliary document read under no name: `yaml_resource_unnamed.with no directory given an absolute auxiliary document through a missing directory before a parent step refuses on POSIX and reads on Windows`; through a layer's package directory: `load_layer_package.an auxiliary document a find names through a directory layer with no package root loads, and one naming a missing directory before a parent step refuses on POSIX`. They are held against xacro on Linux by the `include_missing_element_before_parent`, `include_missing_element_before_parent_nested` and `include_find_missing_element_before_parent` agreement verdicts of `native_differential`. Each case asserts the POSIX refusal on POSIX and the reading the entry states on Windows, where no host has run them. The include's miss through a link: `load_served_layer.a sibling miss spelled back through a linked directory is not asked of the serving layer, so it refuses on POSIX, and is read lexically on Windows` for a served document, beside `load_served_layer.a byte-served document's sibling spelled through a parent element is still asked of the layer that served it` for a layer that serves bytes; the unserved document with a configured root holding the name by the measurement the entry states, the `meios` command line on Linux, which no case pins; the auxiliary document through the link by the rule its own entry states, `yaml_resource_relative.a relative spec through a directory with nothing beside the document refuses where a configured root holds it`, and no case pins the linked shape. xacro's readings through the link and through the regular file are carried by the measurement the entry states, and no manifest row compares them. |
| Under the climb option, a climb out of a byte-served document's package refuses | `load_include_options.a served document's climb out of its package refuses whatever was included first`, which asserts the refusal in both include orders over a memory source. The definition, read from a layer's type: `load_served_layer.a layer's type alone says whether it names paths`, which asserts that a directory and a bundle source name paths, that a memory source and a test-local source with no paths do not, and that asking logs nothing. A bundle source's document read from disk: `load_include_options.a bundle-served document's admitted climb reads where the operating system resolves it`; a directory source's, through a beside link: `load_served_layer.a beside link into a second configured root climbs from its named path, with no record naming a path the description never wrote`. The ROS layer is carried by the measurement the relative-include entry states. |
| A link beside the document whose target lies under neither of its directories nor any configured root refuses at the default link level | The `include_outside_link` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_resolution.a link beside the document that escapes it refuses without falling through`. The followed link is held against xacro by the `include_outside_link_followed` agreement verdict of `native_differential`, the same document loaded with `outside_links` at `any` and compared whole, through the load path and the expansion entry, beside `load_include_options.a caller following outside links reads a sibling link that leaves the document's directory`; `load_include_options.the include options default to refusing an outside link` pins the default. The fixture's link is a committed symbolic link, so the comparison runs where the fresh-render job runs, on Linux. The one rule and a configured root's admission, for the three readers: `load_beside_root.an include linked beside its description into a configured root loads`, `load_beside_root.an auxiliary document linked beside its description into a configured root loads` and `load_beside_root.a mesh linked beside its description into a configured root resolves`; the roots an expansion is handed, and none: `load_beside_root.a beside include linking into the roots an expansion is given is read, and refused with none`. Where a leading `..` parts them: `load_beside_root.an include's leading .. landing under a configured root meets the climb gate` and `load_beside_root.an auxiliary document's leading .. landing under a configured root loads, and refuses with none`; xacro's reading of the auxiliary document by the measurement the relative-include entry states, and the mesh's admission by the measurement the [containment](asset-resolution.md#containment) rule states; no case pins the mesh's. The colcon sentence and the refusal in all three: the include and auxiliary-document cases of `load_linked_install`, `load_linked_mesh.a mesh linked into neither directory of its document refuses with the default options` and `load_linked_mesh.a mesh linked into neither directory of its document resolves with outside links followed`. The stand-in sentence for an auxiliary document: `yaml_resource_containment.an escaping link beside the document refuses even where a configured root holds the name` and `yaml_resource_containment.a configured root reached through a link reads the resource it contains`. The followed answer through a link that stays inside the document's directory, at `contained` and `any`: `load_beside_root.a miss through a link that stays inside the document's directory refuses, naming the link only with outside links followed` and `load_beside_root.an auxiliary document's miss through a link that stays inside the document's directory is final however outside links are set`; xacro's refusal by the measurement the entry states. The followed answer through a link leading out: `load_include_options.a followed directory link to an absent target refuses even where a configured root holds the name`, `yaml_resource_followed.a followed link to a directory lacking the spec ends the sweep where a configured root holds the name` and `yaml_resource_followed.a followed link naming a directory ends the sweep where a configured root holds the name`. The dangling link at `any`: `load_include_options.a dangling sibling link with outside links followed refuses even where a configured root holds the name` and `yaml_resource_followed.a dangling link with outside links followed ends the sweep where a configured root holds the name`; a dangling mesh link at every level: `load_linked_mesh.a dangling mesh link beside its document is a missing asset, never a root's copy, at every link level`; at `contained`, `load_include_options.a dangling sibling link with outside links unset refuses as a miss beside the document though a configured source holds that path` and `yaml_resource_followed.a dangling link with outside links unset refuses where a configured root holds the name`. The spelling sentence: `yaml_resource_containment.a traversal spec stays refused with outside links followed` and `load_linked_mesh.a mesh path climbing out of its document's directories stays refused with outside links followed` for the lexical climb-out; for an absolute path landing outside, `xacro_include_landing.an absolute include filename spelled outside every admitting directory refuses even when outside links are followed` and `load_layer_package.a landing spelled outside every directory a directory layer admits refuses even when outside links are followed` assert it at `any` for an include, the direct `<t>/elsewhere` spellings of the two layer-link cases for an auxiliary document and a mesh named below assert it at `any` for those readers, and `yaml_resource_containment.an absolute spec is judged by where it lands, not by how it looks` pins that refusal at `contained`. An include's link spelled inside a source layer's directory, at `contained` and `any`: `load_layer_package.a link directly in a directory layer's root out of it is followed only when outside links are followed`, `load_layer_package.a link under a directory layer's subdirectory or its package directory, or reached by a find's climb, is followed only when outside links are followed` and `ros_package_link.a link directly in an ament prefix's share directory out of it is followed only when outside links are followed`; the spelling judged against a layer's directories as stated and as their targets are spelled, `load_layer_package.a link in a directory layer whose root is given as a link is followed by the root's spelling or its target's only when outside links are followed`, and never through another alias of one, `load_layer_package.a landing spelled through an alias elsewhere of a directory layer's root or of a package directory it holds refuses even when outside links are followed`; a root spelled through a link's parent step judged by its target where the platform walks the step, and by its reduced spelling where Windows reduces it: `load_layer_package.a plain file under the lexical form of a directory layer or package root spelled through a link's parent step refuses on POSIX even when outside links are followed`, `load_layer_package.a link inside the target of a directory layer or package root spelled through a link's parent step is followed on POSIX only when outside links are followed` and `load_layer_package.a mesh or an auxiliary document under the lexical form of a directory layer root spelled through a link's parent step refuses on POSIX even when outside links are followed`; a spelling judged as the platform walks it, a link inside an admitting directory admitting a landing a parent step reaches through it only beneath the parent of its target: `load_layer_package.an include spelled through a link's parent step outside every admitting directory refuses where the platform walks the step, even when outside links are followed`, `load_layer_package.an include climbing out of a link inside an admitting directory is followed only to a landing beneath the parent of the link's target, even when outside links are followed`, `load_layer_package.a mesh or an auxiliary document spelled through a link's parent step outside every admitting directory refuses where the platform walks the step, even when outside links are followed`, `load_layer_package.a mesh or an auxiliary document climbing out of a link inside an admitting directory is followed only to a landing beneath the parent of the link's target, even when outside links are followed` and `load_layer_package.a parent step out of a root configured as a link is not inside that root, even when outside links are followed`; the auxiliary document and the mesh through such a link, at `contained` and `any`: `load_layer_package.an auxiliary document spelled through a link in a directory layer's directories is followed only when outside links are followed`, `load_layer_package.a mesh spelled through a link in a directory layer's directories is followed only when outside links are followed` and `ros_package_link.an auxiliary document and a mesh spelled through a link directly in an ament prefix's share directory are followed only when outside links are followed`. The two readers through a link the include of the same spelling follows, each asserted beside that include at `contained` and `any`: `load_include_options.an absolute mesh or auxiliary document spelled through a link inside a package root or the document's directory is followed only when outside links are followed, as the include of the same spelling is`, `load_include_options.a find-led mesh or auxiliary document through a link in the find's directory is followed only when outside links are followed, as its include is` and `load_include_options.a relative mesh a package root leads through a link is followed only when outside links are followed`; the direct spelling for all three at `any`, `load_include_options.a spelling outside every directory that admits it refuses for the include, the mesh and the auxiliary document even when outside links are followed`. Each level for the three readers, with a link back to the directory it is spelled in, a link to the directory above it, a link out and a parent step after that link, beside a named document and one under no name: `load_link_policy.an include spelled beside its document through a link is followed only as far as the link level allows`, `load_link_policy.a mesh or an auxiliary document spelled beside its document through a link is followed only as far as the link level allows` and `load_link_policy.an include or an auxiliary document read by a document under no name through a link beside its directory is followed only as far as the link level allows`; under the document's directory, a directory layer and a package root: `load_link_policy.an include under the document's directory or a package root is followed through a link only as far as the link level allows`, `load_link_policy.an include under a directory layer is followed through a link only as far as the link level allows` and `load_link_policy.a mesh or an auxiliary document under each admitting kind is followed through a link only as far as the link level allows`; the examples of each level the containment rule gives, `load_layer_package.an include climbing out of a link inside an admitting directory is followed only to a landing beneath the parent of the link's target, even when outside links are followed` and `load_layer_package.a mesh or an auxiliary document climbing out of a link inside an admitting directory is followed only to a landing beneath the parent of the link's target, even when outside links are followed`, beside the link-level cases above for `<ws>/l/x.xacro` and a link back; the bound at a filesystem root, `load_link_policy.a link to a directory directly under the filesystem root, or to the root itself, is followed out of its target only at the widest link level`; and the find-rendered climb under a root spelled through a link's parent step, `load_link_policy.a find-rendered climb under a root spelled through a link's parent step is followed only at the widest link level`. |
| A relative auxiliary document is read beside the document that reads it, and nowhere else | `yaml_resource_relative.a relative spec with nothing beside the document refuses where a configured root holds the name`, `yaml_resource_relative.a relative spec through a directory with nothing beside the document refuses where a configured root holds it`, `yaml_resource_relative.a relative spec beside the document reads its own copy where a configured root holds another` and `yaml_resource_relative.an absolute spec under a configured root still reads`, held against xacro by the `auxiliary_document_not_beside` agreement verdict of `native_differential`. The absolute spec through a layer's package directory: `load_layer_package.an auxiliary document a find names through a directory layer with no package root loads, and one naming a missing directory before a parent step refuses on POSIX`. The path element that is not a directory: `yaml_resource.a spelling through a file that is not a directory with no parent element refuses, and no configured root's copy stands in` and `yaml_resource.a spelling back out of a file that is not a directory refuses on POSIX and reads the file beside the document on Windows, and no configured root's copy stands in`. The followed and dangling links: `yaml_resource_followed.a followed link to a directory lacking the spec ends the sweep where a configured root holds the name`, `yaml_resource_followed.a followed link naming a directory ends the sweep where a configured root holds the name`, `yaml_resource_followed.a dangling link with outside links followed ends the sweep where a configured root holds the name` and `yaml_resource_followed.a dangling link with outside links unset refuses where a configured root holds the name`. The document under no name: `yaml_resource_unnamed.with no directory given a relative auxiliary document is read nowhere, even where a configured root holds it` and `yaml_resource_unnamed.a document expanded under no name reads an auxiliary document beside the directory its caller gives`. The include that refuses alike: `xacro_include_resolution.a relative include with nothing beside its document refuses though a configured source holds that path` and `xacro_include_served.a sibling the serving layer lacks refuses though a configured source holds that path`. |
| A relative auxiliary document in a byte-served description resolves only once its source has written the file | `yaml_resource.a relative spec in a byte-served document resolves only once its source has written the file`, which asserts both the refusal before the file is written and the text after. |
| A `package://` include filename names a package's file and resolves through the configured sources | The `include_package_filename` row of the divergence manifest, driven as a whole document through both implementations, meios serving the fixture directory as a configured source for that probe alone, and paired under the reviewed standing, beside `xacro_include_identity.an include found through the sources expands the same from any working directory`, which reads its first file through a `package://` filename, and `xacro_include_read.a package include of a link pointing inside its configured root is read through the root`. The escape out of the package and the auxiliary-document sentence are carried by the measurement the entry states, the `meios` command line with `--package-path` on one crafted tree; no manifest row compares the auxiliary document, because the document probes read auxiliary documents through a loader that consults no source. The symlink-install tree: `load_package_link.a package include of a merged symlink install loads through its package's own link` and `load_package_link.a package reference linked into another package's sources refuses as uncontained, a mesh and an include alike, while a missing include stays unresolved`. The missing directory before a `..`: `load_parent_element.a package include naming a missing directory before a parent step refuses on POSIX and reads the package's file on Windows`. The path looked up as written: `load_package_link.a package include through a linked package directory reads its file, a parent step included, and refuses a missing directory before it on POSIX`, which asserts the POSIX refusal on POSIX and the reading on Windows, and `load_package_link.a package include holding a parent step after a link reads the file its find and its mesh of the same spelling name`, which asserts the reading through the link on POSIX and the reduced one on Windows, `load_package_link.a package include whose parent step follows a link to a directory lacking the file refuses on POSIX rather than reading the package's own file` and `load_package_link.a package include whose parent step follows a link to a file outside the root refuses as uncontained on POSIX rather than reading the package's own file`, which assert the POSIX refusals and the reduced reading on Windows, the refusal's text naming the spelling as written and the link the parent step followed, with `load_package_link.a package include finding nothing is named as written where its spelling holds a parent step, and by its package and path where it holds none`, and the agreement probe `include_package_parent_after_link`, both sides refusing, this side under `unresolved_include`. The link out of the package refusing under `uncontained_asset`: the symlink-install case above, `xacro_include_read.a package include of a link pointing out of its configured root refuses as uncontained` and `xacro_include_read.an optional package include of a link out of its source root refuses`. |
| A find written with a backslash in its package name reads the directory of that name on POSIX, while a `package://` reference refuses such a name on every platform | `load_package_name.a find written with a backslash in its package name reads the directory of that name where a backslash does not separate paths, while its package reference refuses on every platform`, which asserts the written find's rendering and its include on POSIX, its refusal under `unresolved_find` where a backslash separates paths, and the `package://` include's refusal on every platform; the mesh and the auxiliary document: `load_package_name.a mesh whose package URL holds a backslash in its package name is a malformed URL on every host` and `load_package_name.an auxiliary document whose package URL holds a backslash in its package name is malformed, held or computed`. |
| A glob include filename refuses here | The `include_glob_filename` row of the divergence manifest, driven as a whole document through both implementations, the probe handed its own package tree as the only root for meios and xacro alike. The pattern that matches nothing: the `include_glob_matching_nothing` row, driven the same way, its stage holding no file the pattern matches. |
| `$(find)` writes a package's directory as its root was configured, and a filename the find leads is read under the package the find located | The linked root: `load_package_anchor.the find command through a linked root renders the root as it was configured`, and at the command line `cli_package_path: the find command through a linked root renders the root as it was configured`. The relative and dotted roots: the `find_relative_root` and `find_dotted_root` agreement verdicts of `native_differential`, each probe handing meios and xacro the same root spelling from the same directory, beside `load_find_spelling.the find command through a relative package root renders the root as it was configured`, `load_package_anchor.a configured root's current-directory elements reach the find command's text` and, at the command line for a package path and a ROS package path, `cli_package_path: a relative package path or ROS package path renders the find command's directory as it was configured`. The ROS layer: `ros_source.a ROS1 crawl through a linked root names its packages where they were crawled`, `cli_package_path: the find command through a linked ROS package path renders the crawled spelling` and `ros_package_install.the find command through a relative or dotted ament prefix renders the prefix as it was configured`; the reading of the real index by nothing, which the entry says. That the lookup, containment and the cycle check go by the absolute directory: `load_find_spelling.a directory root's hit is looked up absolute and carries the root as it was configured`, `ros_prefix.a relative ROS root's and ament prefix's hits are looked up absolute and carry the spelling as configured`, `ros_source.a ROS root's current-directory elements do not reach a located package's name`, `load_find_spelling.a document a find reads under a relative root reads beside itself and is named by its absolute path` and `load_package_anchor.a package-served document reached through an in-root link is keyed by its canonical file`. The filename a find leads: the `include_find_relative_root_elsewhere` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `load_find_spelling.an include the find command leads under a relative or dotted root reads its file` and `ros_package_install.an include the find command leads through a relative ament prefix reads its file from a document outside the working directory`. The package name of dots alone: `xacro_include_find.a find naming its package by dots alone names no package, neither a configured root nor its parent`, held against xacro by the `find_package_name_only_dots` agreement verdict of `native_differential`, beside `load_package_name.an include whose package URL names its package by dots alone names neither a root nor its parent`, `load_package_name.a mesh whose package URL names its package by dots alone is a malformed URL` and `load_package_name.an auxiliary document whose package URL names its package by dots alone is a malformed URL`. The layer serving bytes above the find's layer: `xacro_include_bytes.a memory layer above the directory layer that answers a find serves the file it holds`, `xacro_include_bytes.a memory layer above the directory layer that answers a find leaves a file it does not hold to that directory` and `xacro_include_bytes.a held find reads the directory layer's file under a memory layer above it that holds the file too`, `xacro_include_bytes.a find nested in a span reads the directory layer's file under a memory layer above it that holds the file too`, `xacro_include_bytes.a composed find and a find whose rest climbs leave the file to the find's layer under a memory layer above it`, `load_served_layer.a find-led mesh under a memory layer above the find's layer resolves the directory layer's file` and `load_served_layer.a find-led auxiliary document under a memory layer above the find's layer reads the directory layer's file`, both through a stack with no package root, the mesh's admission by `load_layer_package.a find-led mesh through a directory layer with no package root resolves the layer's file, as does an absolute mesh anywhere under its root` too, through a relative or dotted layer root by `load_layer_package.a find-led mesh through a directory layer configured with a relative or dotted root resolves the layer's file, as its include reads` and the auxiliary document there by `load_layer_package.a find-led auxiliary document through a directory layer configured with a relative root is looked for beside the document that reads it only, and reads through an absolute root`, through a layer or a package root spelled `.` by `load_layer_package.a find-led mesh through a directory layer or a package root spelled as the working directory resolves the file its include reads, and a copy beside the document is read first`, `load_layer_package.a relative mesh text without a leading dot is not led by a root spelled as the working directory`, `load_layer_package.a relative mesh text written with a leading dot is led by a root spelled as the working directory only where it names a package directory holding a manifest` and `load_layer_package.a find-led auxiliary document through a directory layer or a package root spelled as the working directory is looked for beside the document that reads it only`, and at the command line by `cli_package_path: a find-led mesh under a package path spelled as the working directory resolves, as the find's include reads` and `cli_package_path: a mesh text written with a leading dot that names no package directory is not read under a package path spelled as the working directory`, through the ROS layer by `ros_package_link.a find-led mesh through a ROS layer whose package path entry is relative or the working directory resolves the file its include reads`, `ros_package_link.a find-led mesh through a ROS layer whose ament prefix is relative resolves the file the find's directory holds`, `ros_package_link.a relative mesh text a relative ROS package path entry does not lead is not read under the entry`, `ros_package_link.a relative mesh text written with a leading dot that names no package directory is not read under a ROS package path entry spelled as the working directory` and `ros_package_link.a find-led auxiliary document through a ROS layer whose package path entry is relative is looked for beside the document that reads it only, and reads through an absolute entry`, and at the command line by `cli_package_path: a find-led mesh under a relative ROS package path entry resolves, as the find's include reads`, beside `xacro_include_bytes.a memory layer's find composed with text or nested in a span refuses naming the package` for the same spelling rule with the memory layer alone. The notes: `ros_package_link.a find-led include notes once the lower layer that holds the same package path` and `ros_package_link.a find-led include whose rest climbs notes no lower layer`. The mesh a relative root leads: `load_relative_root_reads.a mesh the find writes under a relative root reads under that root from a document outside the working directory`, `load_relative_root_reads.a mesh the find writes under a relative root reads the copy beside the document where one is there`, `load_relative_root_reads.a relative mesh no relative root leads reads beside its document` and `load_relative_root_reads.a relative mesh that exists neither beside its document nor under the root leading it is unresolved`; the command-line paths by the measurement the entry states. The auxiliary document and its remedies: `load_relative_root_reads.an auxiliary document the find writes under a relative root refuses from a document outside the working directory`, `load_relative_root_reads.an auxiliary document the find writes loads when the package root is given absolute` and `load_relative_root_reads.an auxiliary document the find writes under a relative root loads when the document is in the working directory`. |
| A byte-serving source leaks its scratch tree where an open file cannot be deleted | `io_sources.the scratch tree is removed when the source that owns it dies` and the `scratch_teardown.*` stems, which drive removal stopping at its first error. The platform that will not delete an open file is not one the suite runs on. |
| A narrow window between creating a scratch root and narrowing it | Nothing drives the window itself. Its two ends are carried: `scratch_setup.the candidate loop takes the first free name and exhausts at its bound` and `scratch_setup.a root that could not be narrowed is removed and refused`. |
| Narrowing replaces permission bits, and not every platform decides access that way | `io_sources.the scratch root is reachable by its owner alone`, on the platforms whose access decision *is* a permission bit. Nothing drives an access-control-list platform, which is the claim. |
| The staging-directory guard folds ASCII case, and that fold has run on no case-folding filesystem | `scratch_case_fold.a differently-cased package reaching one file is refused` — which now runs where case folds — and `scratch_alias.a publication onto a vanished entry's file is refused rather than silently taken` for the absence half. The combination of the two is what nothing drives. |
| Creation beneath a resolved temporary directory is not driven through a source | `scratch_unusable.*` drives the outer branch through a source; `scratch_setup.a collision ahead of a permanent creation failure reports the permanent cause` drives the narrower one against the creation step alone. The claim is the seam between them. |
| A byte-backed source resolves the temporary directory once | `scratch_symlinked.a resolution lies under the scratch root it reports when the temporary directory is a symbolic link` and `scratch_symlinked.the reported scratch root resolves the link rather than repeating it`. |
| What has been driven natively, and where | The `install-test` job in the three platform workflows, which builds the consumer under `tests/integration/consumer` against an installed package and runs it directly. The sentence about the resolution being observed on one platform only is carried by nothing, and says so. |
| Whether a held-open replacement succeeds is a platform fact, measured on POSIX only | `scratch_publish.a replacement with the destination held open is measured, not assumed` — it asserts whichever branch its host takes, which is why no native refusal value exists. |
| Whether containment over-refuses on Windows is unmeasured | Nothing, on any platform. A case would hand the containment check a candidate differing from its root only in case, or in short form, and assert the verdict. |
| On Windows, the second open of a reparse point that is not a link runs in no test | **Nothing.** `text_reader_reparse.a file compressed behind a reparse point reads its content under a root` would carry it, and it skips on the `windows-2022` runner. |
| Containment is enforced at resolution, not at every subsequent copy | `io_sources.a containment decision on a candidate that is not absolute is refused`, `uri_cases.uri rows unsoftened containment refusal`. That a later consumer does not re-check is carried by nothing. |

### Diagnostics

| Claim | Carried by |
|---|---|
| A successful `load()` does not mean a clean load | `load_report.a successful load returns every diagnostic the document raised, not the first`, `model_diag.a document that said nothing wrong claims everything`, and the duplicate-material exception by `urdf_profile`'s `duplicate_material_name` row. |
| Two of the five policies leave their claim standing under `skip` | Half carried: `load_report.a document the reader could not read whole still reports a valid topology` pins the topology half. The evaluation half — `parsed` surviving a span left verbatim — is asserted by no case; `eval_policy.a leading python-only span is left verbatim under skip and warn` drives the span but not the claim. |
| Nothing is printed unless you ask | `silent_default.a default load writes nothing to cerr or cout`, and `model_diag.default log_sink is a silent no-op on both overloads`. |

### Modeling gaps

| Claim | Carried by |
|---|---|
| Extension fragments are dropped, not carried through | `urdf_vocabulary.each recognized extension block is disclosed under its own code` and `urdf_material.a dropped robot-level ros2_control child raises a loud WARN naming it`. |
| An unreadable `<axis>` on a `fixed` or `floating` joint leaves a zero vector | `urdf_axis.a zero axis on a fixed joint loads clean through the whole entry point`, against `urdf_axis.a zero axis on a turning joint is refused at a real location`. |
| An inertia tensor is checked for admissibility, never for plausibility | `urdf_inertia.*` — six cases over the tensor rules, including `a real tensor sits orders of magnitude inside the boundary`. That plausibility is unchecked is the absence those six leave. |
| A repeated element is silently ignored | **Nothing.** The published rule table carries no row for it, because a row states a diagnostic and this raises none, and no case asserts the silent acceptance either. |
| An empty fixed-length numeric attribute is silently accepted | **Nothing**, for the same reason. The wrong-*count* half is carried by `urdf_fields.a non-finite value is refused under a code rather than under none` and the profile table's own rows; the empty case is not. |
| Under a permissive setting a partially-valid element is lost whole | `profile_permissive.a visual whose origin the reader refuses is dropped whole` and `urdf_fields.a required part that is missing drops its containing element at every setting`. |
| `load_into` stages the model before it pushes | `load_into.a failed load leaves every counter on the sink at zero`, `load_into.an unopenable path leaves the sink untouched too`, `load_into.the success summary agrees with the entry point it delegates to`. |
| The Python evaluator runs a restricted subset with false refusals | `eval_python_refusal.a scope-bound name spelled format is refused all the same`, `eval_python_refusal.an expression reaching past arithmetic refuses under a named rule`, and the `eval_python_abuse.*` stem. |
| The Python evaluator renders `sum` | `eval_python_scope.a name read inside a generator expression reads the property`, which pins `l9` for the generator sum, and `eval_python_refusal.the allowlisted names a description actually uses still evaluate`, which pins `sum(range(4))` and `abs(-3.5)`. xacro's refusal is the `upstream` column of the `sum_not_a_reference_global` row of the divergence manifest, driven as a whole document through both implementations, whose other column is the built-in evaluator's refusal. |
| The Python backend has no bound on resource exhaustion | **Nothing** — there is no bound to drive. The contrast is carried: `native_ceilings.*` and `native_limits.*` drive the built-in evaluator's eleven, and `xacro_depth.*` and `xacro_budget.*` the expansion three. |
| Python xacro expressions are recovered by literal re-parsing | `eval_python_container.an authored literal-shaped property value stays a string under subscript`, `eval_python_container.a set is refused rather than emitted as a container it is not`, and the `eval_python_container_table` stem. |

### Expression evaluation

| Claim | Carried by |
|---|---|
| Forty-eight measured differences | The forty-eight rows of `tests/golden/oracle/differential_divergences.cases`, driven in both directions by `native_differential`. The count on the page and the row count of that file are the same number and are meant to be compared. The nineteen kept by decision are the rows the entry names; eighteen are paired under the reviewed standing in `tests/unit/grammar_construct_pairs.h`, `grammar_construct_lexical.h` or `grammar_construct_sites.h`, and the `attribute_value_raw_less_than` row, whose construct is none of the grammar's, carries no pairing. The span spelling holding a `#`: `xacro_span_comment.a brace inside a comment closes the span the comment sits in`, `xacro_span_comment.a newline ends a comment and the span runs on to its own closing brace` and `xacro_span_comment.the core evaluator refuses a span a comment's brace closes, at its attribute`, and under `meios::eval-python` `eval_python.a single-quoted brace inside a comment closes the span and the rest renders as text`. The single-quoted default read as text: `xacro_macro_params.a single-quoted number default binds text, which the core evaluator refuses in arithmetic` and, under `meios::eval-python`, `eval_python.a single-quoted numeric default binds text, so a product repeats it` and `eval_python.a single-quoted macro default holding a span binds the span's text`. The alias inside the node it names is the `div_self_reference` row, and its located refusal through `xacro.load_yaml` is pinned by `native_load_yaml.an alias inside the node it names refuses at the line of the expression that loads it`, beside `native_yaml_alias.an alias to an anchor that is not yet complete refuses by name` at the reader; the reused anchor by `native_load_yaml.an anchor reused by an alias outside the node it names loads as the value it holds`. |
| Twenty-eight measured differences of the grammar record, fifteen not yet closed | The twenty-eight entries of `differential::grammar_document_probes` in `tests/integration/grammar_document_probes.h`, listed at the same positions in `tests/tools/oracle/grammar_probes.py`, each a row of `tests/golden/oracle/differential_divergences.cases` driven in both directions by `native_differential.the divergence manifest matches the measured divergences and no others`. The count on the page and the length of that table are the same number. The thirteen reviewed among them are the rows whose pairings carry `standing::deliberate` in `tests/unit/grammar_construct_pairs.h`, `grammar_construct_lexical.h` and `grammar_construct_sites.h`, and the fifteen not yet closed are the rest. The arguments, ordered roots, working directory, relative root and document opened inside a probe's tree are the `args`, `roots`, `in_stage`, `relative_root` and `tree_document` members of `differential::document_probe`, mirrored by `GRAMMAR_PROBE_ARGUMENTS`, `GRAMMAR_PROBE_ROOTS`, `GRAMMAR_PROBES_IN_STAGE`, `RELATIVE_ROOT_PROBES` and `TREE_DOCUMENT_PROBES`, and the fixed environment is the `ENVIRONMENT` and `ENVIRONMENT_MODIFICATION` of `native_differential` in `tests/cmake/integration_tests.cmake`, set alike by `probe_environment()`. The comment comparison is the `keeps_comments` member of `differential::document_probe` and `differential::comments_and_instructions` in `tests/integration/differential_document.h`. The probe rendered without the package index is `GRAMMAR_PROBES_WITHOUT_PACKAGE_INDEX`, taken off the import path by `without_package_index()` in `tests/tools/oracle/grammar_probes.py`. The warning sentence is carried by `xacro_property.an attribute outside a property's attribute list warns at the property`. |
| Each construct of the pinned xacro grammar paired with what measures it, or with the evidence that no document reaches it | `grammar_constructs.every construct the derived enumeration lists is paired, and by its scope` and `grammar_constructs.every pairing names a construct the record lists and a carrier its record holds`, over `grammar::element_pairings` in `tests/unit/grammar_construct_pairs.h`, `grammar::lexical_pairings` in `tests/unit/grammar_construct_lexical.h` and `grammar::site_pairings` in `tests/unit/grammar_construct_sites.h`, held against `tests/golden/oracle/grammar_constructs.cases` in both directions. Each standing is checked against the record its keys name: an agreeing construct points only at an agreement probe, a corpus document, a generated case with no reviewed row, an expression case with no reviewed row or a unit case of the named stem's own sources, and a recorded difference at a row of `differential_divergences.cases` or `generated_divergences.cases` whose column for meios reads `REFUSED` exactly where the standing says it refuses, and a reviewed difference, `standing::deliberate`, at a row the divergence manifest holds, whatever its columns read; `grammar_constructs.a deliberate pairing holds only where the manifest keeps its row` pins that last arm. The counts on the page are each construct's least settled standing across its pairings, counted from the three tables, a pairing standing open outranking one that refuses, either outranking a deliberate one, and that outranking agreement. The five unreached sites are paired with their evidence in `grammar::unreached_sites`, standing open, and no other pairing names them. The warning sentences are carried by the `xacro_property` and `xacro_include_read` cases tagged `[warning]`, the warning for an attribute an element does not use by `xacro_property.an attribute outside a property's attribute list warns at the property`, and the claims a load keeps beside it by `load_report.a load keeps every claim beside the warning for an attribute a xacro element does not read`; by the `macro_name_with_xacro_prefix` agreement probe beside `xacro_macro_redeclared.a macro name opening with the xacro prefix warns and defines the rest of the name`; by the `include_glob_matching_nothing` row; and by the `property_shadows_pi` and `property_removes_builtin` agreement probes beside the `xacro_property` cases that pin the two warnings for the built-in names. |
| On Linux no generated case differs from the pinned xacro, and a host that reduces a parent step holds one reviewed row | `generated_differential.every generated case agrees with the pinned reference or is a reviewed divergence` over `tests/golden/oracle/generated_divergences.cases`, which holds its header and the `include_102` row marked for a reducing host, beside `generated_differential.every reviewed generated divergence still disagrees as recorded` and `generated_differential.the record holds the committed count in every family`; on Linux the marked row is set aside before either case reads the record. The row's Windows verdicts and `include_161`'s agreement there by nothing measured on a Windows host, as the entry says. |
| A block argument's contents take effect where the caller wrote them | The `block_property_never_inserted`, `block_global_call_never_inserted`, `block_emitting_call_never_inserted`, `block_include_never_inserted`, `block_unbound_never_inserted` and `block_unbound_discarded` agreement verdicts of `native_differential`, each a minimized document loaded here and compared whole against a fresh xacro render, beside `xacro_block.a property written inside a block the macro never inserts takes effect at the call site` and `xacro_block.a block argument naming an unbound property fails the load where the macro discards it`. The include sentence is carried by `block_include_never_inserted`, one of the six. The insertion walked again in the inserting scope is held against xacro by the `block_evaluated_where_inserted`, `block_inserted_twice_evaluated_each_time`, `block_reads_inserting_scope`, `block_wrapper_attribute_evaluated` and `block_parameter_seen_by_nested_call` agreement verdicts. |
| An argument is read only through the substitution commands | Thirty-five of the agreement verdicts of `native_differential`: thirty-two minimized binding documents, three of them driven again with a caller argument, each loaded as a consumer loads it and compared whole against a fresh xacro render, a refusal by both agreeing only where meios's diagnostic code is the one the cause xacro raised maps to. Beside them `xacro_property.the minimized binding documents render each name by its property, argument and parameter precedence`, `xacro_property.a read of an argument other than through the argument command refuses and names it`, `xacro_arg_domain.an argument read by its bare name refuses and names the argument command`, `xacro_arg_domain.a conditional testing an argument by its bare name refuses and names the argument command`, `xacro_arg_domain.a bare name computing on an argument refuses as the plain read does`, `xacro_arg_domain.a dotted read whose head is an argument refuses and names the argument command`, `load_arg_domain.a property default binds over an argument of the same name`, `load_arg_domain.a property default binds over a caller argument of the same name` and `load_arg_domain.a property defaulting to its argument reads the caller's value`. The python evaluator's refusal is carried by `eval_python.an argument read by its bare name refuses and names the argument command`, and on an interpreter that attaches no name to the error by `eval_python_argument.the argument hint is read from the error itself, whether or not the interpreter names the unbound name`. The one-word sentence is carried by the `argument_command_second_word`, `argument_command_second_word_bound`, `argument_command_expression_name` and `argument_command_expression_words` agreement verdicts, beside `xacro_subst_command.substitution command dispatch resolves find, arg, eval and dirname`. The sentences on the other commands are carried by the seven `command_` agreement verdicts and the `xacro_command_body` cases over the same documents. The `$(eval)` sentences are carried by twelve of the fifteen `eval_` agreement verdicts beside them, by the `xacro_eval_command` cases over the same documents, by `load_arg_domain.the evaluation command reads a caller's argument`, and under the python evaluator by the `eval_python_argument` cases. An argument's integer wider than 64 bits is carried by `xacro_eval_command.the evaluation command reads an argument's integer wider than 64 bits`. Of the three readings that refuse here, the real beyond the double range is carried by `xacro_eval_command.an argument the evaluation command reads and cannot carry refuses by name`; the other two by nothing beyond the measurement the entry states. The corpus sentence was measured when the change was made, by flattening each of the sixteen before and after it; the corpus arm of `native_differential` compares each against a fresh xacro render on every run, so a later change to their output surfaces there as a disagreement. |
| An argument declared without a default is a required argument | The `argument_without_default` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_arg_declaration.a declaration without a default is a required argument whose unsupplied use refuses naming it`, which pins the code, the line and the message, and `xacro_arg_declaration.a required argument renders where a caller supplies it or nothing uses it`. |
| A condition written as a real number is read by its truth | The `conditional_real_one` row of the divergence manifest, driven as a whole document through both implementations, beside `native_boolean_value.a finite real spelling reads by whether it is nonzero` and `xacro_condition.a zero real takes an unless branch and an empty produced text refuses`. |
| An include's `optional` attribute is evaluated before it is read | The `include_optional_from_expression` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_read.optional is read by the boolean rule once evaluated` and, for the note, `xacro_include_read.an optional include of a missing file includes nothing and notes it at the include`. |
| A missing include inside a file that an optional include read refuses here | The `include_optional_nested_missing` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_read.an include missing inside a file an optional include read refuses`. The files `optional` skips: `xacro_include_read.an optional include of a missing file includes nothing and notes it at the include`, `xacro_include_read.an optional include of a directory includes nothing and notes it` and `xacro_include_read.an optional include of a file this process may not read is skipped`. |
| An `xacro:attribute` whose parent the output drops sets its attribute on the element that parent's content lands in | The `attribute_under_conditional`, `attribute_under_macro_body`, `attribute_under_included_root` and `attribute_under_block_wrapper` rows of the divergence manifest, each driven as a whole document through both implementations, beside `xacro_attribute_place.an attribute under a conditional is placed on the element the conditional's content lands in`, `xacro_attribute_place.an attribute under a macro's body is placed on the element holding the call`, `xacro_attribute_place.an attribute under an included root is placed on the element holding the include` and `xacro_attribute_place.an attribute under a block's wrapper is placed where the block's content is inserted`, each asserting the one located note. The block property's body: `xacro_attribute_place.an attribute under a block property's body is placed where the property is inserted`, and xacro's loss of it by the measurement the entry states. The call's arguments: `xacro_attribute_place.an attribute among a call's arguments sets nothing and says so`. The overwrite: `xacro_attribute_place.xacro:attribute overwrites a value its element already holds`. |
| An `xacro:attribute` value that is not text is written as its text | The `attribute_value_not_text` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_attribute_place.xacro:attribute evaluates its name and its value as text`. The real and boolean values are carried by the measurement the entry states. |
| A non-text mapping key loads and nothing reads it | The `non_text_mapping_key` row of the divergence manifest, driven as a whole document through both implementations, plus `native_yaml.a key is read in any of the scalar kinds a document can write`. The empty-scalar sentence beside it: `native_yaml_empty_key.an explicit empty key reads as the null key beside the other keys`, `native_yaml_empty_key.an explicit empty key, a tilde key and an explicit tilde key read alike`, `native_yaml_empty_key.an explicit empty key reads in flow, valueless, repeated and nested forms` and `native_yaml_empty_key.a mapping written in key position still refuses as a mapping key`, held against xacro by the `yaml_empty_scalar_key` agreement verdict of `native_differential`. The value with no key: `native_yaml_empty_key.a value with no key refuses at its position while an explicit empty key still reads`, held against xacro by the `yaml_value_without_key` agreement verdict of `native_differential`; in the wider encodings, `native_yaml_empty_key.a value with no key refuses at its position in a UTF-16 or UTF-32 document` and `native_yaml_empty_key.an explicit empty key reads as the null key in a UTF-16 or UTF-32 document`; with a doubled mark, `native_yaml_empty_key.a second UTF-8 byte-order mark is read as the first key's text, so a value with no key after it refuses`, beside `native_yaml_empty_key.a UTF-8 document reads alike with one byte-order mark and with none` and `native_yaml_empty_key.a zero byte right after a UTF-8 byte-order mark is read as UTF-8 text, never as UTF-16`; the ill-formed units, `native_yaml_empty_key.an unpaired surrogate or an out-of-range unit reads as U+FFFD and keeps the unit after it, as its UTF-8 spelling reads` and `native_yaml_empty_key.ill-formed UTF-8 reads as U+FFFD for each maximal subpart, as the same text in UTF-16 reads`; the cut-short final unit, `native_yaml_empty_key.a final UTF-16 or UTF-32 unit cut short reads as U+FFFD, as a truncated UTF-8 sequence reads, marked or unmarked`; the control characters, `native_yaml_empty_key.a C0 control character refuses as a document that does not parse, with the same message in every encoding` and `native_yaml_empty_key.DEL, a C1 control other than next line, U+FFFE and U+FFFF refuse as a document that does not parse, with the same message in every encoding` beside `native_yaml_empty_key.tab, line feed and carriage return read in every encoding`; next line, `native_yaml_empty_key.next line reads as a line break wherever a line feed reads, in every encoding` and `native_yaml_empty_key.the next line escapes write the character itself, as the no-break space escape does, and a refused character after a raw next line is named on the next line`; the unmarked encodings, `native_yaml_empty_key.an unmarked document whose second character is not narrow is read as UTF-8, so a zero byte in it refuses, while genuine unmarked UTF-16 and UTF-32 documents read`. |
| `$(dirname)` renders the absolute directory of the document it is evaluated in, the calling document's inside a macro body | The `dirname_command` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `xacro_include_identity.the directory command names the located directory of the file it is written in`, which pins the value inside a package include and a beside include and at the top, from two working directories, `xacro_dirname_command.the directory command names the absolute directory of a document named by a bare file name`, `xacro_dirname_command.the directory command names the parent of a document named by an absolute path` and `xacro_dirname_command.the directory command refuses in a document expanded without a file name`. The folded `.` and `..` elements: `xacro_dirname_command.the directory command names the normalized directory of a document named by a relative path with dot or parent elements` and `xacro_dirname_command.the directory command names the normalized directory of a document named by an absolute path with parent elements`; the spelling through a link: `xacro_dirname_command.the directory command folds a parent step after a linked directory lexically`. The macro-body value: `xacro_dirname_command.the directory command in a macro body defined in an included file names the calling document's directory`; the linked-directory value by the measurement the entry states. |
| A located path is written with generic separators | The assertions in `xacro_subst_command` that compose an expected path in the generic spelling, and `xacro_arg.a nested arg default resolves at declaration`, which is where the last native spelling was found. No manifest row is possible, and the entry says why. |
| The string operations count bytes | Measured through both implementations over multi-byte text while this page was swept: the four operations agree, so there is no divergence for a row to carry. `native_string.membership against a string haystack tests substring containment` and `native_split.the named split yields the fields between separators, the empty ones included` carry meios's behavior. |
| A chain of properties each reading the next renders ten deep; xacro renders one hundred and sixty-five | The `property_chain_deeper_than_depth_ceiling` row of the divergence manifest, driven as a whole document through both implementations, beside `native_span_depth.a chain of deferred reads refuses one level past what the ceiling admits`, which counts the longest chain the ceiling admits and refuses one longer. The lengths and the headroom are pinned by `native_span_depth.a chain of bare deferred reads keeps ninefold headroom` and `native_span_depth.a chain of deferred reads inside arithmetic keeps ninefold headroom`, each counting its chain exactly and refusing one longer before it meters the stack, and the Python backend's by `eval_python_scope.a deferred chain read by the backend refuses on the shared ceiling one level past its pin`, `eval_python_scope.a deferred chain the backend reads through an expression refuses one level sooner` and `eval_python_scope.a deferred chain read by the backend keeps ninefold headroom`. xacro's one hundred and sixty-five, the rewritten chains rendering under both, and the spacing each first read needs were measured while this page was written and are carried by nothing. |
| An integer of more than 4300 digits arising inside an expression refuses here; xacro computes it | The `integer_intermediate_past_digit_ceiling` row of the divergence manifest, driven as a whole document through both implementations, beside `native_ceilings.an integer past its digit ceiling is a crossed ceiling wherever an expression computes it`, which pins the exhausted refusal of the intermediate shapes and of a power past the ceiling, and `native_ceilings.each new ceiling is terminal under every evaluation policy`, which pins it terminal under every policy. The prefixed literal's refusal is pinned by `native_prefixed_literal.a prefixed literal whose value is past the digit ceiling refuses`. xacro's renders of the other three shapes and of the prefixed literal, and its refusal of a result that long written as text, were measured while this page was written and are carried by nothing. |
| An imaginary literal refuses here as unsupported; xacro renders it | The `number_literal_imaginary` row of the divergence manifest, driven as a whole document through both implementations, beside `native_number_literal.an imaginary literal refuses as unsupported, naming a complex number`, which pins the refusal of seven spellings, and `native_number_literal.a lenient policy leaves an imaginary literal's span as written`, which pins the span kept under `skip` and `warn`. xacro's render of `${1.5j}` and the `meios::eval-python` renders were measured while this page was written and are carried by nothing. |
| The built-in evaluator reads no comment in an expression, so a span holding one refuses | `xacro_span_comment.the core evaluator reads no comment in an expression, so a span holding one refuses loudly`, which pins the refusal of `${1 # }` and `${1 + 2 #}` and the line it names, and, under `meios::eval-python`, `eval_python.a quote a comment opens leaves the span closed at the comment's brace`, which pins the interpreter reading the comment. xacro's renders were measured while this page was written and are carried by nothing; the divergence manifest has no row for them. |
| A real literal too large for a double refuses under the built-in evaluator; xacro reads it as infinity | `native_malformed_literal.a malformed literal refuses as an expression fault naming the fault`, whose `1e309` and `1e999` rows pin the built-in evaluator's refusal under `fail` and the fault it names, beside `eval_python_container.a real literal too large for a double reads as infinity inside a Python expression, and only a result still not finite refuses`, which pins the `meios::eval-python` renders of `${str(1e999)}`, `${1e999 > 0}` and `${1 / 1e999}`, the built-in evaluator's refusal of each as an `expression_error` naming the literal as too large for a double, and the backend's refusal of a result still not finite. Under `meios::eval-python` the entry's closing clause is carried by `eval_python_argument.a real beyond the double range refuses by name as an argument, and stays as written as a property's value, under the python evaluator`, which pins an argument defaulted to `1.0e400` refusing by name, and a property's value written `1e999` reaching a Python expression as that text, `${str(p)}` rendering `1e999`; its bare `${p}`, which renders the value as written, is answered by the core before either evaluator, so it carries the core's half. The refusal under `skip` and `warn` and xacro's reading were measured while this page was written and are carried by nothing; the divergence manifest has no row for it. |
| Under a lenient policy, an unsupported construct ahead of a malformed literal leaves the span as written; xacro refuses the expression | `native_syntax.an unsupported construct ahead of a malformed literal leaves the span as written under a lenient policy`, which pins the span kept under `skip` and `warn` for `${1j + 07}`, `${1j + 1_}` and `${a.b + 07}`, their refusal as `unsupported_expression` under `fail`, and the refusal of `${07 + 1j}` under every policy. xacro's refusal was measured when this entry was written and is carried by nothing. |
| An include namespace read as a value refuses here | The `include_namespace_read_as_value` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_namespace.a namespace read as a value refuses under every policy, naming the dotted spelling` and `xacro_namespace.a namespace an expression stops at inside another refuses with its dotted spelling`. The printed form of a bare read under xacro was measured while this page was written and is carried by nothing. |
| An integer wider than 64 bits that a property or a macro argument forwards keeps its digits | The `property_wide_integer_forwarded`, `property_wide_integer_forwarded_eager` and `macro_argument_wide_integer_forwarded` agreement verdicts of `native_differential`, each compared whole against a fresh xacro render, beside `xacro_literal_read.a lazy property forwarding a wide integer renders its digits`, `xacro_literal_read.an eager property and a macro argument forwarding a wide integer render its digits` and the `xacro_wide_integer` cases, which compute on a forwarded wide integer. |
| An `xacro:arg` whose `name` is written empty loads | The `argument_empty_name` agreement verdict of `native_differential`, beside `xacro_attribute_table.an argument declaration refuses without a name, binds an empty name, and binds nothing without a default`, which pins the render and the refusal of a default that fails. |
| Every attribute of an included root and of a macro definition is evaluated, and one that fails refuses | The `included_root_attribute_evaluated`, `included_root_attribute_before_content`, `macro_definition_attribute_evaluated` and `macro_definition_attribute_uncalled` agreement verdicts of `native_differential`, the first three refusing on both sides on the same cause, beside `xacro_output_shape.an included root's attributes are evaluated before its content, in the including scope`, `xacro_output_shape.an included root whose attribute fails to evaluate refuses the load at that root` and `xacro_output_shape.a macro definition's attributes are evaluated on each call with its parameters bound`. |
| `xmlns:xacro` is evaluated wherever it is written | The `xacro_namespace_declaration_evaluated` agreement verdict of `native_differential`, refusing on both sides on the same cause, beside `xacro_output_shape.an element's or the top root's xacro namespace declaration is evaluated`, `xacro_output_shape.a block's element and a block wrapper evaluate their xacro namespace declaration`, `xacro_output_shape.an included root's xacro namespace declaration is evaluated`, `xacro_output_shape.a called macro definition's xacro namespace declaration is evaluated` and `xacro_output_shape.the xacro namespace declaration never reaches the output`. |
| An evaluated name is checked as an XML 1.0 Name, not as a qualified name | `xacro_element_construct.xacro:element accepts any XML name, a non-ASCII or a prefixed one among them`, `xacro_element_construct.xacro:element refuses an evaluated name that is not an XML name, naming the text`, which pins `a b`, `1x` and the other spellings a stricter check would refuse, and `xacro_attribute_place.xacro:attribute refuses a name that is empty or not an XML name`; the `element_name_not_text` agreement verdict of `native_differential` holds the refusal of `${1}` on both sides. The `:a`, `a::b` and `a:b:c` spellings, and xacro's output for `a b` and `1x`, are carried by the measurement the entry states; no case names them. |
| White space around an evaluated name is removed, with a warning | The `element_padded_name` and `attribute_padded_name` agreement verdicts of `native_differential`, beside `xacro_element_construct.xacro:element removes the whitespace around its evaluated name and warns`, which also pins the padded `xacro:if`, and `xacro_attribute_place.xacro:attribute removes the whitespace around its evaluated name and warns`, which pin the warning the differential does not compare. xacro's refusal of the padded `xacro:if` is carried by the measurement the entry states. |
| A condition padding one expression span is read by what the span yields | The `conditional_padded_expression` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `xacro_condition.a condition padding one expression span with spaces is read by what the span yields`. The `${0}` shape is carried by that case and the measurement the entry states. The padded span bound as text everywhere else: `xacro_padded_span.a property holding one span beside spaces binds the spaces as part of its text`, `xacro_padded_span.an eager property holding one span beside spaces keeps the spaces`, `xacro_padded_span.a macro argument holding one span beside spaces keeps the spaces`, `xacro_padded_span.an argument default holding one span beside spaces keeps the spaces`, `xacro_padded_span.a padded span yielding a number still binds a number` and `xacro_padded_span.a condition reads a padded span by what it yields`, held against xacro by the `property_padded_span` agreement verdict of `native_differential`; the unspanned `" true "`: `xacro_padded_span.a padded boolean spelled without a span refuses as a condition`. |
| An evaluated name that is not text is written as its text | The `element_name_boolean` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `xacro_element_construct.an evaluated name that is not text is written as its text, which must still be an XML name`, which pins the element and the attribute name. xacro's refusal of the attribute name is carried by the measurement the entry states. |
| A raw `<` in an attribute value is read as the character | The `attribute_value_raw_less_than` row of the divergence manifest, driven as a whole document through both implementations; it carries no construct pairing, and the entry says why. |

### Command-line behavior

| Claim | Carried by |
|---|---|
| `info` and the completion engine fail loudly on a broken topology | `cli_verbs: info exits nonzero and prints each failure's typed code exactly once`, `cli_tree: tree exits nonzero and prints each failure's typed code exactly once`, and `cli_tree: an unknown --root link exits nonzero and renders nothing`. |
| Unresolved meshes do not stop the reporting verbs | Half carried. The four lowering sites are one assignment each in the verbs' own sources, and `cli_table_drift: resolve names every accepted asset form and deps carries the override surface` holds the surface; no case drives a reporting verb over a document whose mesh does not resolve. |
| The completion engine is not a verb you can type | `cli_verbs: completion bash equals the golden and calls __complete`, `cli_table_drift: the completion verb is part of the shared surface`, and the three `completion_emit` golden cases. |
| `info` counts degrees of freedom by each joint's motion group | `cli_info: info reports the total and the independent degrees of freedom`, `cli_info: info --format json carries both counts and drops the single count`, `cli_info: a floating, a planar and two revolute joints, one mimicking the other, report eleven and ten`, and `cli_info: a mimic removes one coordinate from a planar joint and none from a fixed one`. The sentence on two joints that each mimic the other is carried by nothing; no case drives that shape. |

### What the description corpus proves

| Claim | Carried by |
|---|---|
| Five vendors, twenty documents | `cmake/corpus_documents.cmake`, which names every one outright, and the sixteen rows of `tests/golden/oracle/compatibility_ledger.cases`, which the ledger test pairs against the listfile in both directions — a pinned document with no row fails, and a row naming no pinned document fails. |
| Two of the pinned family's own entry points do not load | **Nothing drives them**, because they are deliberately not corpus documents. The measurement that put them outside is recorded in the listfile beside the six that are in. |
| The corpus exercises two of the asset reference forms | The `file://` rows of `ur5e_abs_paths_facts.cases`, and `uri_cases.uri rows accepted` for the forms the corpus does not reach. |
| The fresh-render comparison, and the corpus, are Linux gates | The three platform workflows, read against each other: one installs the pinned xacro tooling and registers the corpus tier, and the other two fetch the corpus only for the `clean-consumer` job. |
| The KUKA LBR family is pinned as a description package | Its `PINS` row and its license determination in `cmake/corpus.cmake`. That the umbrella repository's other packages are unpinned is carried by their absence from the listfile. |
| Fragments are not loaded, by design | The listfile's own rule, and the count it states: pointing the selection at the macro extension would load twenty-one documents carrying a `<robot>` root with no name and no links. |

### The CMake resource modules

| Claim | Carried by |
|---|---|
| The acquisition tests never reach the network | `tests/integration/cmake/meios_cmake_origin.cmake`, which builds every origin on local disk. That no transport failure is exercised is the absence that leaves. |
| The `GITHUB` short form is exercised only through the examples | `cmake_declare_url_hash` and `cmake_declare_git_sparse` offline, and the example build behind `MEIOS_EXAMPLE_FETCH_NETWORK` for the rewrite. `GITHUB` beside `SPARSE_PATHS` is carried by nothing. |
| `MEIOS_RESOURCE_TLS_CAINFO` is exercised by nothing | **Nothing.** No case, no row and no run: forwarding a CA bundle needs a TLS origin, which nothing offline can be. |
| Flattening is not proven from an installed package | `cmake_flatten_install_destination` and `cmake_flatten_install_component` install a flattened document; both reach the modules through the module path, which is what leaves the claim standing. |
| `PACKAGE_PATH` precedence is reasoned about, not measured | `cmake_flatten_package_path_reaches_vendored_package` carries the adds-reach half. Two roots offering one package name is carried by nothing. |
| Flattening with the Python backend is only ever really run on Linux | `cmake_flatten_eval_python_live` where the command-line tool is built with the Python backend, which only Linux's `eval-python` job builds; `cmake_flatten_eval_python_statement` and `cmake_flatten_eval_python_refusal`, the capability supplied by hand, wherever the command-line tool is built. |
| Submodules and large-file objects are left alone | `cmake_declare_lfs_pointer_refusal` and `urdf_mesh.a resolved mesh that is an unsmudged Git-LFS pointer is rejected, not accepted`. Nothing clones a repository carrying a submodule. |
| Nothing in the automated set cross-compiles | **Nothing**, by construction. A case would need a toolchain file and a host-runnable binary. |
| Tool discovery is proven for two of three routes | `cmake_flatten_runs_a_cli_target` and `cmake_flatten_no_cli_refusal`. The installed-package route is carried by nothing. |
| An unrecognized evaluator name is refused by the build and accepted by the tool | `cmake_flatten_eval_unknown_refusal` for the refusal, and the three `cmake_eval_vocabulary` cases holding the module's backend list to the binary's. The tool's silent acceptance is asserted by nothing. |
| Steps take turns only within one runtime directory of one build | By repetition, `cmake_deploy_shared_directory` and `cmake_flatten_shared_directory`, plus their `_multiconfig` variants where Ninja Multi-Config is available. Deterministically, `cmake_deploy_waits_for_a_held_lock` and `cmake_flatten_waits_for_a_held_lock`. Nested runtime directories and a second build tree are carried by nothing. |

### API stability

| Claim | Carried by |
|---|---|
| No deprecation cushion before `v1.0.0` | The absence of any deprecation attribute in the shipped headers, and `version.*`, which holds the declared version to the one the package config exports. |
