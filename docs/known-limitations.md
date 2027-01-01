# Known limitations

meios never fails silently, and that discipline extends to its own status: this page is the candid
list of the defects and caveats that are live right now. Each is described by the effect you
will see, not by the work that would close it. If a behavior below surprises you, it is documented
here on purpose.

## Sources and resolution

**No runtime remote fetch.** meios cannot pull a description over the network at run time. A source
whose location is only known once the program is running — supplied by a host configuration engine,
say — is not fetchable through the library; you must have the description on local disk (or fetched
during your build) before you call `load_urdf()`. Descriptions are hand-vendored today, with the licensing
exposure and unresolvable references that implies. Fetching HTTPS with a single self-contained
dependency across macOS, Linux, and Windows is not currently achievable under the library's
one-extra-dependency rule, and the rule is not bent to force it.

**A colcon `--symlink-install` workspace loads through `install/` with the default options, and a file
the build generated into `build/` refuses.** A symlink install of `ament_cmake` packages lays down real
directories under `install/` holding one absolute link per file into the source tree, `package.xml`
included: measured on a real `colcon build --symlink-install` of two packages, isolated and with
`--merge-install`. Each package a directory or ROS layer finds, and each package under a configured
package root, admits the real directory holding its `package.xml`, or its `manifest.xml` where its
`package.xml` does not lead to a regular file, which for such a tree is `src/<package>/`, as the
[containment](asset-resolution.md#containment) rule states. So
`install/share/p/urdf/c.xacro` linking to `src/p/urdf/c.xacro` is read, `$(find p)/urdf/c.xacro` and
`package://p/urdf/c.xacro` name that one file, and a link into another found package's sources reads
too. A `$(find)` include, a held find, a find's climb into a sibling package of a merged install, an
auxiliary document a find names, and a `package://` include and mesh each load, through `install/share`
as a package root, through the ament index alone, or through `meios::expand` handed the tree as a source
layer. In an isolated install the climb `$(find p)/../q/a.xacro` lands in `install/p/share/q`, where
nothing is, and refuses under `unresolved_include`. A file the build generates, through `configure_file`
say, lives under `build/<package>/`, which holds no `package.xml` or `manifest.xml`, so a link to it
refuses under `uncontained_asset` until that directory is configured as a package root; the manifest
keeps the difference as the `install_link_generated_file` row. A bundle admits nothing outside its own
root, so served as a `bundle_source` the same tree's links refuse: bundle the files themselves, or serve
the tree as a directory layer. A source a program writes against the `package_source` concept admits no
manifest directory either. A layer's answer to whether it holds a linked file, and the path it names
for one, agree with its lookup, so the shadow note names a lower layer holding the same linked file as
it names one holding a plain file. An install whose `package.xml` is a real file rather than a link,
with a file linked into `src/<package>/`, refuses that file under `uncontained_asset` at the
reference's `file:line`, since the directory holding the manifest is `install/share/<package>/` and
`src/<package>/` is then under no admitted root; register the source directory as a package root,
`src` say, and it loads. v0.2.2 refused it too, under `unresolved_include`. An `ament_python` package
did not build under the toolchain measured, so its layout is not covered, and a package installed as
one linked directory is covered only by layouts built by hand.

**ROS package discovery names packages as rospkg does, and walks a ROS_PACKAGE_PATH entry by a few
rules of its own.** Where rospkg aborts the whole lookup on one bad manifest, meios passes the
directory over with a warning naming the file: a manifest of either name that does not parse, and a
`package.xml` with no `<name>` or an empty one. rospkg lists a directory whose `manifest.xml` does not
parse, since it never reads that file; meios does not. meios lists a package under a directory whose
name begins with `.`, under a directory holding `rospack_nosubdirs` and under an entry that itself
holds `CATKIN_IGNORE`, and it lists a metapackage, none of which rospack or rospkg lists. A
`ROS_PACKAGE_PATH` entry that is itself a package is listed, as both tools list it, and the packages
below it are listed too, which neither tool does. An entry that is itself a package and holds a
`CATKIN_IGNORE` file is not listed, as neither tool lists it, while the packages below it still are.
Where such an entry is found by its `manifest.xml`, it is named after the last element of its
absolute path, as rospkg names it, so an entry spelled `.` or ending in `..` is listed under its
directory's own name; the filesystem root has no such element, and discovery warns that it lists no
package there. Such an entry is read where its text leads, with `..` taken textually, as rospkg reads
it, while the walk below it goes where the operating system resolves it, as rospack and v0.2.2 walk
it, so where the operating system follows a link before a `..` after it, as Linux and macOS do,
an entry spelled with `..` after a link is read at one directory and walked at another; Windows
removes the `..` first and reads and walks such an entry at the same directory.
`AMENT_IGNORE` is not read, as neither tool reads it, so a package under a directory
holding it is listed. A `CATKIN_IGNORE` hides its directory only when it is a regular file, or a
link to one, as rospack reads it; rospkg also hides a directory whose `CATKIN_IGNORE` is a dangling
link, which meios lists, as v0.2.2 did. A directory under an entry that cannot be read, unless for
want of permission, is passed over with a warning naming it, and the walk goes on, as rospack goes
on, while one the process may not read is passed over silently, as both tools pass it. The walk
holds one directory open at a time, as rospkg's does, so a deep tree cannot run it out of
descriptors. An ament index entry names a package only when it is a regular file, or a link to one,
whose name does not begin with a dot, as ament_index_python reads it, so a directory, a dangling
marker or a dot-named file in one prefix leaves the name to a later prefix. A prefix whose index
cannot be read, other than for want of one, is passed over with a warning naming the index, where
ament_index_python's lookup passes it over without one and its listing raises. Duplicates are not
reported: the first entry wins, and within an entry the first package a depth-first walk reaches,
taking each directory's entries in the order the filesystem lists them, as rospkg and rospack walk
it; an ament prefix wins over every entry.
On Windows a directory, or an ament index entry, whose name the active code page cannot spell is
passed over with a warning, because a package name is a narrow string. `ROS_PACKAGE_PATH` and
`AMENT_PREFIX_PATH` themselves are read as wide strings, so an entry or a prefix whose path the code
page cannot spell is still read.

**A relative include resolves beside the document that writes it, and a `..` in it is judged by where
it lands, as a mesh's is.** This evaluator joins `<xacro:include filename="arm.xacro"/>` onto the
directory of the file that writes it, at the path that file was named by: inside a macro body the
anchor is the document that calls the macro, a nested include reads the file beside the include that
names it, and a document opened through a link anchors at the link rather than at the file the link
points to. A relative include found neither there nor, for a document a layer served, in that layer
refuses under `unresolved_include`, and no configured source's same-named copy stands in. A document
named by a relative path anchors its relative includes at the working directory. A document expanded
under no name, handed to `meios::expand` with an empty document path, reads its relative includes
beside the directory `include_options::unnamed_document_directory` names, which is admitted as a named
document's directory is; while that member is empty it reads beside nothing, and no working directory
is read to anchor it. A document a package lookup served, `package://` or `$(find)` through a
directory, bundle or ROS layer, anchors the same way, at the path the lookup named it by,
`root/package/relative`, even where that path is a link; the file the link leads to stays its
identity, the file its cycle check keys and its read opens. A relative include in a document a memory
source served, a layer that serves bytes, is asked of that layer under the document's package and
directory, with or without a `..` element, so it resolves the same whatever an earlier include made
the layer write. Where nothing is beside a document a directory, bundle or ROS layer served, its
sibling is asked of the layer that served it, except where the spelling holds a `..` element, because
the spelling's lexical reduction need not name the directory the operating system read; such a miss
refuses. A filename holding `..`, whether it climbs back inside the document's directory or above
it, is joined as written and judged where the operating system resolves it: under an admitted root it
is read; on an existing file outside every root it refuses under `uncontained_asset`; and on nothing
it is a missing include, refused under `unresolved_include` or skipped when optional. Measured on a
document whose included file includes `../include_parent_directory.leaf.xacro`, which lands in the
top-level document's directory, the load renders what xacro renders; that is the
`include_parent_directory` agreement. Where xacro reads any file a climb names, this evaluator refuses
one outside every admitted root; register its directory as a root to read it. A climb in a document a
memory source served has an entry of its own below.

**On Windows a path element that ends in a dot or a space refuses as a missing file.** An element
other than `.` and `..` ending so is refused for an include, a mesh and an auxiliary document alike, because the Windows path
interfaces drop those trailing characters and would read a different file: `$(find p)./urdf/c.xacro`
would read `p/urdf/c.xacro`. The reason is that a description gets the same answer on every host; a
POSIX system keeps such a name and reads the element as written, so where no directory of that name
exists both answer with the same diagnostic code and message. Spell the element without the trailing
character. The `load_trailing_spelling` and `io_trimmed_element` cases pin the rule; the Windows reading is
reasoned from the path interfaces and simulated on Linux, and no Windows host has run it.

**A climb out of a byte-served document's package refuses, whatever was included before it.** A byte-served document is one served by a layer whose type names no paths: such a
layer holds the document only as the bytes it materialized. Whether a layer names paths is read from
its type, and the layer is asked nothing to decide it. A memory source names none. A directory, bundle
or ROS layer names paths, so a document one of them served is not byte-served, whatever is at the path
it was served from. The layer that served a byte-served document is the only place a climb in that
document is answered. Inside the document's package the layer resolves
it; out of the package the include refuses under `xacro_structural_error`, naming the spelling and the
package, and never reads what an earlier lookup left in the source's scratch tree. Without that rule
the answer would depend on whether an earlier include had made the layer write the file. xacro has no
source layers, so this has no counterpart there to compare against.

**A link whose target lies under no admitted root refuses, for an include, an auxiliary document or a
mesh.** xacro opens an include or an auxiliary document beside its document wherever a link standing
there points. Here a link is judged by where it canonically leads, as every path is: under an admitted
root, a directory of the document or of the top-level document, a configured package root or a
directory a source layer was configured with, it is read, and anywhere else it refuses, an include,
an auxiliary document and a mesh alike, under `uncontained_asset` at the `file:line` that names it.
No configured root's same-named copy stands in, and a `package://` lookup ends at the layer that finds
its file linked out of every directory it admits, so no lower layer's copy of the same name is read
either. A colcon `--symlink-install` tree opened through `install/` resolves its siblings with the
default options, because they link into the directory the document really lives in or into a found
package's sources. To read a link's target elsewhere, register its directory as a package root or a
layer root; no setting follows a link further. Measured on a document whose included file includes
`part.xacro`, a link to a file outside the document's directories with no root configured: the load
refuses and xacro renders the property that file binds; that is the `include_outside_link` row the
manifest carries, a declared difference from upstream. An include whose pattern matches a file outside
every admitted directory refuses whole, at the include element, before any match is read. A dangling link is an absent file: an include
of one refuses as not found beside its document and an auxiliary document of one as unreachable, even
where a configured root holds the name, and a mesh of one is a missing asset.

**A source written with `locate` alone does not end a lookup at a refusal.** Such a source has no way to
report a refusal, so what it declines is a miss: a lower layer holding the same name answers in its place,
and with none a `package://` mesh or auxiliary document it declines refuses under `unresolved_asset`
rather than `uncontained_asset`. Give the source `try_locate` as well, failing with
`operation_kind::contain` for a file it refuses, and it ends the lookup as the library's own layers do: a
`package://` include, mesh or auxiliary document through it refuses under `uncontained_asset` at its
`file:line`. A failure with `operation_kind::unpack`, for an archive or a package that could not be
unpacked, ends the lookup too, as `ends_lookup` answers for both; the load then refuses with the failure's
own words, under `unresolved_asset` for a mesh, `cannot_open` for an auxiliary document, `unresolved_find`
for a `$(find p)` elsewhere and `unresolved_include` for an include. The built-in lookups end at a
refusal: where the first layer naming a package `p` finds `p`'s directory outside every directory it
admits, a `$(find p)` anywhere but in an include's filename fails under `unresolved_find` at its line, and
an include there, find-led or `package://p/…`, refuses under `uncontained_asset` at its `file:line`,
optional or not and whether or not the file is there, and no lower layer's copy is read; a package
directory that is a link to nothing is not found, so the next layer holding `p` answers.

**A relative auxiliary document is read beside the document that reads it, and nowhere else.**
`xacro.load_yaml('c.yaml')` is joined onto the directory of the document that reads it, held to
the [containment](asset-resolution.md#containment) rule, and read there; with nothing there it refuses
as unreachable, even where a configured package root holds a `c.yaml`, as a relative include with
nothing beside it refuses. A leading `..` is judged where it lands, so a spec landing under a
configured root or a layer's root loads. A spec is judged once, over the directories of the reading
document and of the top-level document, the configured package roots and the directories the source
layers were configured with; no root is asked for a copy of its own. A spelling through a path element
that is not a directory, `f.txt/c.yaml`, refuses as unreachable. A document expanded under no name reads a relative auxiliary document beside the directory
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
links into a found package's sources reads, as the symlink-install entry above states, and one whose
file links to a file under no found package's `package.xml` or `manifest.xml` refuses under
`uncontained_asset`, as its mesh does, with `optional="true"` too. An optional one whose target does
not exist is skipped with a note wherever its spelling leads, through a link out of its package's
directory too, unless the layer answering it finds the package's own directory outside every directory
it admits, where it refuses under `uncontained_asset`. The path is looked up as written, so a `..` is
resolved where the operating system resolves it, as the [containment](asset-resolution.md#containment)
rule states: where `p/sub` is a link the include reads on POSIX the file the operating system opens
through it, the one `$(find p)/sub/../a.xacro` and a mesh of the same spelling name. A package directory
that is itself a link is read through that link.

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

**`$(find)` writes a package's directory as its root was configured, and a filename the find leads is
read under the package the find located.** Through a configured root that is itself a link, `$(find p)`
renders `<root>/p` with the link as it was written, not the directory it leads to: measured with `Rl`
a link to `R`, it renders `<…>/Rl/p`. A relative root renders relative, so `--package-path R` given
from the directory holding `R` renders `R/p`, and a root's `.` element is kept, so `<…>/./R` renders
`<…>/./R/p`. Through the ROS layer the text is likewise the root as configured: a `ROS_PACKAGE_PATH`
entry that is a link renders the spelling the crawl found the package at, `<…>/Rl/p`, a relative crawl
root `R` renders `R/p`, a relative ament prefix `W` renders `W/share/p`, and a dotted prefix keeps its
`.` element. A `ROS_PACKAGE_PATH` entry that is itself a package is the exception: its find is
written as its absolute path, as rospkg writes it, so an entry spelled `.` cannot lead a find-led
include or mesh to a same-named file beside the document. That a relative `AMENT_PREFIX_PATH` entry is written as configured rests on reading the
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
`R/p/meshes/a.stl` under `--package-path R`, is a relative mesh path: it is read beside the file that
writes it, then beside the top-level document, and where nothing is there and a relative root leads the
path, under that root made absolute against the working directory, with the same containment, the first configured relative root
that leads it answering; the [asset resolution](asset-resolution.md#base-context) page states this
extension. Measured with the documents in `doc/` and the working directory at the workspace's top,
the mesh resolves to `<workspace>/R/p/meshes/a.stl`, and to `doc/R/p/meshes/a.stl` where that copy
exists. An auxiliary document, `xacro.load_yaml('$(find p)/config/v.yaml')`, is a relative auxiliary
document, read beside its reader and nowhere else, so from a document outside the working directory it
refuses as unreachable. Either of two remedies serves it: give the package root as an absolute path,
or read the document from the working directory the relative root was given in.

**A source that serves bytes or a zip leaks its scratch tree on a platform that will not delete an open
file.** Such a source writes its assets into a scratch directory it owns and removes the tree when it is
destroyed. Removal stops at the first error, so a still-open handle to a file inside the tree leaves
the directory behind rather than corrupting or half-deleting it. What you see is an abandoned
temporary directory, not a damaged one. A process that is killed leaves the tree behind on any
platform.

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
library's canonicalization normalized first — and no test exercises it on any platform. The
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

**The bundle checks where it writes, not what it copies.** The bundle writer confines every
destination to its output directory and refuses one that escapes before anything is written. It does
not judge the files it copies against the roots again: they were contained when the load resolved
them, and a file swapped in since is outside the [threat model](security.md).

**A file that a mesh names by a relative path is left out of a bundle where the mesh itself is not
referenced through a package.** With a scanner for the mesh's format built in, `bundle` follows what a
mesh names, an OBJ's `.mtl` for example, and looks it up in the package of the mesh. A mesh referenced by
a relative path, an absolute path or a `file://` URI has no package, so the bundler composes a name under
the bundle's own, such as `package://<bundle>/meshes/a.mtl`, or `package://<bundle>-<hash>/a.mtl` for a
path outside the document's directory, which no source holds. The mesh is copied, the file it names is
not, an `unresolved_asset` warning names the composed reference, and the `bundle` verb exits 1; `deps`
reports the same. Where the bundle carries the name of a package a source does hold, as `deps` assumes
whenever the document's stem is that name, the package's file is used only if it is the one beside the
mesh, for example with the document at the package's root; any other file is left out and reported the
same way. Write the mesh as `package://` or `model://` and both are copied. A relative path in an
included file that belongs to another package is usually held as `package://` already and is then
unaffected. Measured with an OBJ and its `.mtl` in each form. One gap is left for a `package://` mesh: an
image that the `.mtl` names by a relative path is copied below `textures/`, and the copied `.mtl` still
names it as before, so that name does not lead to the copy.

**A bundle of a document served as bytes can name a directory differently on every run.** A reference that
climbs above the document's directory, `../a.stl` say, bundles under `<bundle>-<hash>/`, and the hash is taken
from the path of the file. For a source that serves bytes that file is a temporary copy in a directory with a
random name, so two runs write two names. The bundle holds no temporary path and loads, but two such bundles do
not compare equal. Such a reference in a document out of a zip does the same. Only a program that loads
through a source stack of its own meets this, not the command line.

**On Windows, `$(find)`, `$(dirname)` and `abs_filename` throw where the active code page cannot spell the
directory they write.** `load_urdf` then ends with a `std::system_error` instead of a diagnostic, whether the text
names a mesh or an include. Write the reference as `package://` or as a relative path: an include is then read,
and a mesh is [reported as absent](asset-resolution.md#missing-resource-policy). Measured on Linux with a
standard library changed to throw as the Windows one does, not on Windows.

**An archive holding a symbolic link is refused whole.** The [zip source](zip-source.md#what-is-refused) opens
no archive with a link in it, wherever the link lies and whether or not your description leads there. The
archives that source hosts make of some public repositories hold links, so those do not open. Unpack such an
archive yourself and serve the directory.

**A refused archive, or a damaged package in one, is not replaced by a lower layer's copy.** The lookup ends
there and the load refuses, also where a layer below holds the same package whole. Put the layer you trust
more above the zip, or take the zip out of the stack.

**On Windows an unpacked path can pass the length the system allows, and its package then refuses.** A
package is unpacked below the temporary directory, under a name of some fifty characters, so an entry whose
name is long in the archive can pass 260 characters on disk. The package refuses with `asset_write_failed`,
naming the entry. A package name longer than a file system stores refuses the same way on any system, at the
first lookup and not when the archive opens. Point `TMP` at a shorter directory, or unpack the archive
yourself. The Windows half is read from the code.

**An archive opened from a file stays open while its source lives, which on Windows can keep it from being
replaced.** The source reads a package when it is first asked for it. A file rewritten in between is read as
damaged where the two do not agree. Destroy the source before you replace the file, or open the archive from
bytes. That Windows holds on to the file is read from the code.

**By manifest, a file inside two nested packages is unpacked for each.** Only a package at the archive's root
can hold another, and its directory then holds that package's files too. `total_bytes` bounds what the
archive declares, each file once, and `entries` its files and folders, each once, so the disk can take up to
twice as much.

**Two names of an archive that differ only in Unicode normalization are served or refused as the temporary
disk keeps them.** `é` can be written as one character or as two. meios compares names by their bytes and
does not normalize them, so such an archive opens. On a disk that keeps the two apart both are served. On one
that takes them for one file, their package refuses with `archive_entry_refused`, or with
`asset_write_failed` where the two are the names of packages. Letters outside ASCII that differ in case
behave alike.

**On Windows a reference passes through the code page before it is compared with an entry's name.** The text
of a document becomes a path there, as it does for a directory, and a path is narrowed in the active code
page. A reference holding a character the code page cannot spell can so miss an entry whose bytes it matches.
Name the files of an archive in ASCII, or run your program under the UTF-8 code page. Read from the code.

**A location that names an entry of an archive is a name to show, and opens no file.** It reads
`robot.zip!/arm/urdf/arm.xacro:12`, in a diagnostic and in a delivered record alike, so a program that opens
`origin_loc.file` finds nothing. It also differs from the location the same description gives from a
directory: in the part before the package, and for xacro input in the column, which counts in the expanded
text and so moves with the length of a directory a `$(find)` wrote before it.

**A piece you drive yourself without the sources shows the path it was given.** `package_writer`,
`zip_writer`, `scan_args`, `read_asset_text`, a scanner and an evaluator are handed a path and no source
stack, and cannot tell that it came out of an archive. What they log names that path, which for a file out of
a zip lies in the temporary directory.

**A bundle whose file names hold a colon does not open again from its zip.** The writer allows a colon that is
not part of a drive letter, and the zip source refuses every colon, since Windows cannot store one. Rename the
file, or unpack the bundle and serve the directory.

**By manifest, a `../` from one package into another follows the packages' names, not the archive's folders.**
Packages are unpacked side by side, each under the name its manifest gives. `../../hand/a.stl` in a package
therefore finds the package `hand` wherever it lies in the archive, and misses a folder that lies beside this
one in the archive but is no package, or is one under another name. Write `package://` between packages, or
open the archive by folder.

## Diagnostics

**A successful `load_urdf()` does not mean a clean load.** A value on the success arm tells you meios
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

**Extensions are carried as element trees, not interpreted.** `<gazebo>`, `<ros2_control>`,
`<transmission>` and `<sensor>` blocks, and elements in a foreign namespace, are delivered as located
extensions anchored to the element that holds them, kept in the model's `extensions` list, and written
back by `flatten` and `bundle`. A foreign attribute on a URDF element, such as `bb8:source` on `<mass>`,
is delivered the same way, as an extension of its own. meios gives them no meaning: a consumer that
needs simulator, controller, transmission or sensor configuration reads it out of the tree. The tree is
not the source text either. Comments and processing instructions are left out, text is trimmed at both
ends, and where text and child elements alternate, the text is joined into one string and its position
among the children is lost. A carriage return in text, written `&#13;`, is kept, and `flatten` and
`bundle` write it back that way. In a xacro document it is a line feed before the URDF reader sees it:
the expansion writes the raw byte, as xacro does, and an XML parser reads that as a line feed.

Some content is dropped, each time with a located warning: an element or attribute whose prefix no
declaration binds, xacro left unexpanded, and a tree deeper than 128 levels. So is one of the four
blocks whose own `xmlns` names a xacro namespace or `http://www.w3.org/2000/xmlns/`. Where several
visuals define one material inline, the material keeps the first value of each foreign attribute, and a
differing later value is dropped with a `foreign_element_dropped` warning. Each extension inside a
repeated element the reader ignores, or inside a shape it passes over, is dropped with an
`ignored_extension_dropped` warning, as the repeated-element entry below says. The writer refuses an extension it could not write faithfully,
and it skips, with a warning, one whose anchor names an element the written file does not have or whose
path leads into another record. The [engine guide](engine-guide.md#extensions) lists what is dropped and
what the writer refuses.

**For xacro input, an extension's location names a line of the expanded text, not the line you
wrote.** The reader sees the document after expansion, so the line and column are those of the
expanded text, and the path is the top-level document's, also for content that came from an included
file. The expanded text is not written anywhere, so the line cannot be looked up in a file. There is no
mapping back to the authored line. The URDF reader's own diagnostics on xacro input have the same limit;
in a document without xacro both name the authored line.

**Asset references inside extensions are neither collected nor rewritten by `bundle`.** meios does not
know which text or attribute of an extension is a path, so it writes all of it as delivered. A mesh that
only a `<gazebo>` or a vendor element names is not copied into the bundle, does not appear in the
manifest, and is not reported as missing, and a `package://` reference to it still names the original
package. A bundle that needs such a file has to have it added by hand, and its reference changed.

**The SDF reader refuses second parents that close no loop, and joints with two axes or a screw.** A joint
that holds a link another joint holds already, and closes no [loop](sdf-profile.md#loops), and the types
`universal`, `revolute2`, `gearbox` and `screw` refuse the whole document at the joint. So a robot with a gear
between two joints does not load at all. Take the joint out of the document to read the rest. The [SDF
profile](sdf-profile.md#joints) lists what is read.

**Joints that follow each other in a ring arrive as written.** A `<mimic>` may name a joint that itself
follows another, and nothing looks for a ring among them, in SDF as in URDF. Each joint names its own leader
and no diagnostic is logged, so a program that goes from leader to leader has to look out for a joint it has
met. Only a joint that follows itself is refused.

**The pose of an SDF sensor arrives as text, and is not moved with the rest of its link.** So does every other
pose in an extension. It is measured in the link as SDF has it, while the visuals of the link are in the frame
of the joint that holds it. The two differ if a pose stands between the joint and the link, and the sensor is
then misplaced unless you compose the `offset` of the link's frame record with its pose. The [SDF
profile](sdf-profile.md#the-frame-a-record-is-expressed-in) has the rule for each kind of content.

**`flatten` and `bundle` refuse a floating root and a joint that URDF cannot hold, though a sink receives
both.** A floating root has a place in the world, for which URDF has no element, so no model that has one is
written, wherever the root stands. That is nearly every model from SDF, and one with floating roots that you
built by hand. The joints are a ball joint, a joint with a spring, and one with a limit that is not finite. Only
a continuous joint may lack its position limits, or all four limits, and an SDF joint gives an infinite limit for
each one its author left out. The error names the link or the joint, and `flatten`, `bundle_to_folder` and
`bundle_to_zip` write nothing. The codes and what to do are in [troubleshooting](troubleshooting.md).

**Nothing converts between SDF and URDF, and xacro in an SDF document is not expanded.** `meios flatten` and
`meios bundle` refuse every SDF file, and nothing writes SDF. The library's `flatten` and bundle writers do not know
where a model came from. They write one from SDF if URDF can hold its links and joints and it has no floating root,
but that is no conversion: the frames are left out with an info record, and the friction of a collision with a
warning for each link. A xacro element or attribute in an SDF document is dropped with a warning, and `load_sdf` evaluates no `${...}`.

**The names of SDF visuals and collisions are checked and then lost.** Each has to have a name, unique in its
link and not reserved by the format, and diagnostics use it, but the records have no member for it. A program
that finds a collision by its name has to go by its position in `link::collisions` instead.

**An SDF extension of `<sdf>` cannot be told from one of its `<model>`.** Both belong to the robot, with the
same anchor, so a foreign element beside the model and one directly inside it look alike. Only the location
tells them apart.

**An unreadable `<axis>` on a `fixed` or `floating` joint leaves a zero vector in a field nothing
reads.** The wiki states those two kinds do not use the axis, so this profile applies no rule to it
there. An `xyz` whose component count is wrong is reported under the document-validity policy and
withdraws the parse claim, but the joint keeps the zero vector the reader seeded, which is
indistinguishable from the `<axis xyz="0 0 0"/>` this profile accepts on those kinds. On the four
kinds that do use the axis the same zeros reach the zero-axis rule, and the joint loads with one
located `zero_axis` warning that its axis has no direction, so what passes without a word is confined to
a field the profile already states nothing reads.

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
reader has never counted. The silence is about the element itself. An extension it holds is not
delivered either, but it is named: each foreign element, each foreign attribute and each block such as
`<gazebo>` in a second `<axis>` is dropped with a located `ignored_extension_dropped` warning, which
withdraws the parse claim. The same holds for a shape the reader passes over where one `<geometry>`
holds several. An unrecognized element or an unbound prefix in there still raises its usual warning.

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

**`load_urdf_into` stages the model before it pushes.** The facade that drives your own `model_sink` from
a path loads into meios's `model` first and walks that into your sink only once the load has
succeeded. That is what makes the atomicity guarantee free — a failed load never touches your sink —
but it means peak memory holds both representations at once, and a description large enough for that
to matter is better served by loading and walking in two explicit steps you control.

**The Python evaluator runs a restricted subset, and the restriction has false refusals.**
`meios::eval-python` refuses an expression that reaches past arithmetic, comprehensions, the
mathematics names, twenty-one builtins and xacro's own `math.`, `python.` and `xacro.` names. Its
rules refuse each known route from an expression to the import machinery, the filesystem and the
process, which is not every route there may be: they are a guard against an expression reaching further
than its author meant, not a sandbox, and a description from an author you do not trust is not to be
loaded under this backend at all. `vars` is bound nowhere, and `python.type` answers the type of one
value, never of a class, and refuses any other number of arguments. That costs coverage: every use of
the string formatting method is refused including an innocent one, a description property named
`format` is refused the moment it enters a composed expression, and an attribute whose name opens
`f_`, `co_`, `tb_`, `gi_`, `cr_` or `ag_` is refused whatever object it is read from. This backend is
off by default and nothing reaches it unless a build asks for it: the [evaluation
guide](evaluation.md) leads with the built-in grammar that actually runs, and carries this backend's
subset, its five refusal rules and `meios::unrestricted_python_evaluator` — which applies none of
those rules and is reachable only from C++ — in a section of its own at the end. The built-in
evaluator has no such exposure. Its grammar is closed rather than restricted: it has no interpreter to
widen, no object protocol and no way to name a file, and it loud-fails on anything outside what it
carries.

**The Python evaluator renders `sum`.** `sum` is among the twenty-one builtins `meios::eval-python`
binds, so `${sum(x*k for x in range(3))}` with `k` bound to `3` renders `9` under this backend; xacro's
expression globals hold no name of that spelling, so a description written with it does not load under
xacro. `abs` is another builtin this backend binds that xacro's table lacks. The built-in evaluator
refuses `${sum([1, 2])}`, for a cause of its own: it calls no function `sum`, so it refuses the
expression as unsupported. That difference is a row of the divergence manifest; the Python backend's
rendering has none, because the differential renders meios through the built-in evaluator.

**The Python backend has no bound on resource exhaustion.** Under `meios::eval-python` an expression
such as `${10**10**10}` or `${[0]*10**12}` is refused by nothing — it names no withheld builtin,
traverses no attribute and touches no file — and will burn processor time and memory. The
restriction above is about authority (the filesystem, the network, the process), never about
availability. A real bound needs a per-expression watchdog against an embedded interpreter holding
the interpreter lock, portable across macOS, Linux and Windows; there is none today. The built-in
evaluator, which is the default path, does not share this: eleven finite ceilings bound one load, and
both expressions above fail loudly there — the first on its 4300-digit integer ceiling before any work,
the second on its ceiling of 100 000 elements, before a list is built. One thing is bounded under the
Python backend too: an auxiliary document that nests a list or a mapping deeper than 128 levels refuses.

**Python xacro expressions are recovered by literal re-parsing.** With the Python evaluation
enrichment enabled, the result of a Python expression is re-hydrated by re-parsing its literal form.
A result that is not expressible as a Python literal is therefore not representable through this seam,
apart from a real that is not finite and the null value, which each cross as a marker, and a set, whose
display is read back as a set. A non-finite real crosses into a condition as well, so
`xacro:if value="${1e999}"` takes its body; inside a container the re-parse reads it by name. Any other
such result, a frozenset among them, refuses as a value with no text form; the principled opaque-value
path is not yet in place.

## Expression evaluation

**Thirty-four ways this evaluator differs from xacro are measured, and further ones no row can carry
are written down beside them.** That is not a claim that the list is complete. The reviewed manifest
carries thirty-four rows and the differential drives them on every push in both directions, so a
divergence that quietly stopped reproducing fails the comparison as loudly as a new one does.
Twenty-two of them are the grammar record's, set out after this list. Of the rest, five are constructs
xacro renders and this evaluator refuses — the three the two entries below name, the mapping key an
auxiliary document did not write as text, which has an entry of its own further down, and a link beside
a document leading out of its directory, whose entry is under sources and resolution:

- The mapping constructor built from a sequence of pairs, and from a positional argument mixed with
  keyword ones. `dict(a=1, b=2)` is the one admitted shape, and the other two are among the constructs
  the built-in evaluator leaves to `meios::eval-python`, which have an entry of their own further down.
- An auxiliary document whose anchor holds an alias to itself, inside the node the anchor names. A
  value here never contains itself, so such an alias refuses, and the refusal is located at the
  expression that loads the document. An anchor reused by aliases anywhere outside the node it names
  loads, within the bounds on depth and on alias expansion, each alias reading the value the anchor
  holds. PyYAML builds a value that contains itself.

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
a newline ends the comment and lets the span run on to its own closing brace. Both evaluators read the
comment, so that spelling renders `1'}` under either. No row of the manifest compares it. The third is
a difference in what the evaluator itself carries: xacro's expression globals hold the mathematics
module and the two reducers and no builtins at all, so `${abs(-3)}` renders `3` here and refuses as an
undefined name under xacro, while every other name on this grammar's mathematics list renders under
both. The next two have entries of their own further down, the sixth has one under sources and
resolution, and the last has one further down.

Two kinds of difference the manifest cannot carry have entries of their own further down. A value with
no text form is one: xacro writes it with an object's own address in the running process, so its text
differs from one run to the next and no row can match it. A member name that spells a mapping
operation, `${config.keys}` and the ten others like it, which xacro's mapping wrapper answers before it
consults the document, is of that kind: here it has no text form, and the refusal names
`${config['keys']}`, which reads a key of that name. The colliding names are checked against a
committed measurement of what xacro's wrapper answers. The separator a located path is written with is
the other: it is observable on Windows alone, and the job that renders a fresh xacro to compare against
runs on Linux, where meios and xacro write the same character.

Twenty of the thirty-four are rows meios keeps by decision, as an extension, as the meaning a construct
evidently has where xacro does otherwise, or as a bound of its own. Nineteen of them are paired with
their constructs under the reviewed standing rather than the open one. The twentieth, the raw `<` in an
attribute value, named above, is kept by decision as well and carries no pairing, since no construct of
xacro's grammar carries it. The nineteen are five named above, the closing brace inside a string
literal, the nested span, the argument declared without a default, `$(dirname)` and the `package://`
include filename, and fourteen of the grammar record's; each but the two span rows has an entry of its
own further down or under sources and resolution. Of those fourteen, six more render here where xacro
refuses: a condition written `1.0`, a condition padding one span with spaces, an include whose
`optional` attribute an expression yields, an `xacro:attribute` whose value is not text, an evaluated
name that is not text, and an include a find leads through a relative root, read from a document
outside the working directory. Five render under both with different answers. Four of them are an
`xacro:attribute` under a conditional, a macro's body, an included document's root or a block's
wrapper, each a node the output drops, which sets its attribute on an element here and is lost under
xacro. The fifth is an included file whose root binds a namespace prefix to another value than the
element its content lands in, whose content keeps its own binding here and takes the outer one under
xacro. Three refuse here where xacro renders: a missing include inside a file that an optional include
read, an integer of more than 4300 digits computed inside an expression, which is the bound meios
keeps, and a file a symlink install links in from where the build generated it.

**The grammar record lists twenty-two measured differences in xacro's own grammar, eight of them not
yet closed.** Each is a construct of the element grammar, the attribute lists, the substitution lexer
or its commands, measured against the pinned xacro on a minimized document both read, and each is a row
of the divergence manifest held in both directions; none is claimed to agree. Not yet closed means not
paired under the reviewed standing, on this page wherever it is used. Fourteen of them are paired under
that standing, each a row meios keeps by decision with an entry of its own further down or under
sources and resolution: a condition written `1.0`, `xacro:attribute` under a conditional, a macro's
body, an included document's root and a block's wrapper, an `xacro:attribute` value that is not text,
an include whose `optional` attribute an expression yields, a missing include inside a file an optional
include read, an integer of more than 4300 digits computed inside an expression, a condition padding
one span with spaces, an evaluated name that is not text, a file a symlink install links in from where
the build generated it, an include a find leads through a relative root, read from a document outside
the working directory, and an included file whose root binds a namespace prefix to another value than
the element its content lands in. The eight not yet closed are, in the manifest's order, comments and
processing instructions, which meios does not parse, so none reaches its expansion: a comment, which
xacro keeps; the comments after one holding `xacro:eval-comments`, which xacro evaluates until an
element, non-empty text or the marker that switches evaluation off; a comment directly before an
element of xacro's grammar, which xacro deletes; and processing instructions, which xacro also keeps.
They are also a comment after one holding `xacro:eval-comments:off`, which xacro keeps verbatim since
its evaluation stops there, and a find read with no package index. The pinned install ships none, so
there xacro refuses every find as a substitution it cannot support, where meios refuses a find no
configured source answers as unresolved; that probe alone is rendered without the package index
vendored beside the oracle. They are also a call to `sum`, which the built-in evaluator refuses because
it calls no function of that name, while xacro, whose expression globals do not bind `sum`, refuses
`${sum([1, 2])}` as an undefined name, and an imaginary literal, which refuses here as unsupported and
xacro renders; both are among the constructs the built-in evaluator leaves to `meios::eval-python`. A
probe marked to keep comments is compared on its comments and processing instructions as well, which
the canonical text drops. Its probes can be handed caller arguments, ordered package roots, their stage
as working directory and one fixed environment, so that held finds, root precedence and the command
layer are measured on equal terms. An attribute a property, an argument, a macro, an include, a block
insertion or a conditional does not use warns here; the differential compares no warning, so a unit
case pins it.

**Every construct of the pinned xacro grammar is paired with what measures it, or with the evidence
that no document reaches it; four still have recorded differences not yet closed, and fifteen only
reviewed ones.** The grammar is the derived record `grammar_constructs.cases`: ninety-seven constructs,
one per element branch, attribute list, lexer token, substitution command, special form, raise site and
warning site of the pinned source. Eighty-five are measured, and each is counted by its least settled
standing: an open difference outranks a reviewed one, and either outranks agreement. Two of them have
at least one open recorded difference on which meios renders something other than xacro; two more have
open differences only where meios refuses; fifteen more have only reviewed differences, all of them
ones meios keeps by decision, which are `xacro:if` and its attribute list, the raise site for a
condition that is not a boolean, `xacro:macro`, `xacro:insert_block`, `xacro:element`,
`xacro:attribute` and its attribute list, `xacro:include` and its attribute list, the attribute list of
`xacro:arg`, the `dirname` and `find` commands, the raise site for a directory command that has no file
to name and the warning for a namespace prefix redeclared with another value; and sixty-six are carried
by measurements on which meios and xacro agree, three of them warning sites carried by a unit case
alone, since the differential compares no warning. The seven constructs of the `${}` expression surface
and the command-line driver are left to the boundary rather than measured here. The five sites no
document reaches under the pinned install are four raise sites, a filename read without a symbol table
and three value conversions no caller requests, and the warning for a parent scope at the top, since
every table has a parent there; each is paired with that evidence instead of a measurement, and its
standing stays open. Of the three warning sites a unit case alone carries, one is raised here. An
attribute that a property, an argument, a macro, an include, a block insertion or a conditional does
not use warns at that element, and the warning is raised without a code, like the other warnings of the
structural constructs, so a load whose document renders keeps its claims. The other two are not raised
here: an include's child elements are ignored without a warning, and a `default` written beside a
`scope` binds without one. An include redeclaring a namespace prefix with another value warns on both
sides, and is a reviewed difference because the rendered documents differ. A macro name written with
the `xacro:` prefix warns and defines the rest of the name, which the `macro_name_with_xacro_prefix`
agreement probe compares against xacro and a unit case pins with its warning. The two warnings for
built-in names are raised here: a property, a macro parameter or an include namespace named after a
built-in redefines it with a warning, and removing a built-in keeps it with a warning. The
`property_shadows_pi` and `property_removes_builtin` agreement probes compare the documents against
xacro, and unit cases pin each warning, which the differential does not compare.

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
helpers, the boolean spellings `true` and `false` and the mathematics names, which shadow an argument of
the same name, and with no property visible. The digits, the spaces and the mathematics names are tables
taken from Python 3.14 and its Unicode 16.0 data; xacro running on another interpreter reads whatever
that interpreter's tables hold, so a name or a digit added or retired between versions is read here as
3.14 reads it. A body holding a double underscore refuses before anything is evaluated. Its body ends at
the first closing parenthesis, so a call, a parenthesized subexpression or a `$(arg n)` written inside
it refuses. Every other command ends at its first closing parenthesis too, and a `(` or a `$` left in
its text once its spans are resolved refuses: `$(arg zz $(arg q))`, `$(arg p $(arg q))` over a bound
`p`, `$(find $(arg pkg))`, `$(optenv NAME (a))`, `$(optenv NAME x$y)` and an `$(optenv NAME ${w})` whose
property holds `a(b` refuse, and `$(arg ${w})` reads the argument `w` names: a span-built name is
resolved before its words are counted, and a second word, written or produced, refuses under
`unresolved_arg` before any argument is looked up. Measured against the pinned xacro, which renders each
the same way: an argument `q` defaulted to `3` beside a property `q` written `10` renders `$(eval q +
1)` as `4`; an argument `p` defaulted to `A` renders `$(eval p + 'arm')` as `Aarm`, and as `Carm` with
the caller argument `p:=C`; a conditional testing `$(eval flag == 'yes')` over a `yes` default takes its
branch; the defaults `1.50`, `TRUE`, `1e3`, `1_000` and ` 7 ` evaluate to `1.5`, `True`, `1e3`, `1000`
and, plus one, `8`; arguments named `e`, `true` and `len` evaluate to the mathematics constant, `True`
and the argument; `١٢` plus one is `13`, `١.٥` is `1.5`, a `7` padded with a no-break space and an
ideographic space is, plus one, `8`, and `²`, which is no decimal digit, stays text; `$(eval a__b)` over
an argument `a__b` refuses; and a name only a property binds refuses. An argument's integer of any size
up to 4300 digits is read as an integer, so `$(eval q + 1)` over a `q` defaulted to
`99999999999999999999` renders `100000000000000000000`. The names `inf` and `nan` read as the constants,
and an argument whose real is beyond the double range, such as `1.0e400`, reads as infinity, as xacro
reads both. One form xacro reads refuses here instead, measured but not carried by the manifest: a name
xacro binds to a function, read without a call, which xacro writes as the function's own text and which
has no text form here, as the entry on such values states. That apart, the pinned xacro was measured
above to give the same result for every form this entry names; the sixteen documents the corpus pinned
when the change was made flattened byte for byte as they did before it, and none of the twenty-one
pinned corpus documents reaches `$(eval)`. There is no shim, alias or migration note: this project is
pre-release and the behavior was changed outright.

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
is the `attribute_value_not_text` row. A real and a boolean value, `${0.5}` and `${True}`, were
measured refusing under xacro as well and write their text here, and so does a list or a mapping,
`${[1, 2]}` as `[1, 2]`; no row carries them.

**A mapping key an auxiliary document wrote as a boolean, a real or an integer within 64 bits loads, and
no subscript reads it.** Such a key is admitted, it counts toward the mapping's extent, and it collides
with another key exactly as Python's key comparison would have it collide. The key itself is given back
as under xacro: with the document `1: a` loaded as `d`, `${list(d)}`, `${list(d.keys())}` and
`${[k for k in d]}` are `[1]`, `${1 in d.keys()}` is `True`, and `${d}` writes `{1: 'a'}`. What refuses
is a look-up in the mapping by such a key, which takes text alone: `${d[1]}` and `${1 in d}` refuse
under `expression_error`, where xacro answers both. So a description that needs the value stored under
one by itself needs the explicit backend. An integer key outside 64 bits refuses where the document is
read. An empty scalar written as a key, the explicit-key form with nothing after it, `? ` then `: v`,
is the null key, as `~` written as a key is, in block and in flow form, so the document loads and the
keys beside it read as written; like the other kinds, the null key is listed and no subscript reads it.
A mapping written where a key belongs still refuses, at its own line and column, as a mapping used as a
key. A value written with no key at all, a `:` opening an entry with nothing before it, as the line
`: x` after `b: 1` or `{b: 1, : x}` in flow form, refuses under `expression_error` at that `:`'s line and column, in
block and flow form and nested, while the explicit empty key beside it still reads. The refusal holds in
every encoding an auxiliary document may arrive in, UTF-8, UTF-16 and UTF-32, at the same line and
column, and in a UTF-8 document carrying a second byte-order mark, which is read as part of the first
key rather than as a further mark. An ill-formed UTF-16 or UTF-32 unit, a final unit cut short included,
reads as U+FFFD with the text after it kept, as the document's UTF-8 spelling reads, and ill-formed
UTF-8 reads one U+FFFD for each maximal subpart of an ill-formed sequence, so every encoding yields
well-formed text. A C0 control character other than tab, line feed and carriage return, DEL (U+007F), a
C1 control other than next line (U+0080 to U+009F less U+0085) and the noncharacters U+FFFE and U+FFFF
refuse the document as one that does not parse, under `expression_error`, with the same message naming
the character as U+XXXX and its line and column in every encoding; written as an escape in a
double-quoted scalar, a control character reads. Next line, U+0085, reads as a line break, as YAML 1.1
counts it, wherever a line feed would, so `k: a` followed by U+0085 loads `k` = `a` and `a: 1`, U+0085,
`b: 2` loads both keys; a carriage return directly before it is a line break of its own, and the escapes
`\N` and `\x85` in a double-quoted scalar still write U+0085 itself. Line separator, U+2028, and
paragraph separator, U+2029, read as line breaks too, wherever a line feed would, as next line does: `a:
1`, U+2028, `b: 2` loads both keys and a comment ends at one. Inside a flow scalar, plain or quoted, a
fold keeps a separator in place of the space a line feed would give, so `k: a`, U+2028, ` z` loads `a`,
U+2028, `z`. Inside a block scalar, literal or folded, a separator is kept as the line break it is, a
folded block scalar never folds one into a space, and a final break that chomping clips or keeps is kept
as written, so `k: >`, a line feed, `  a`, U+2028, `  b` loads `a`, U+2028, `b`. The escapes `\L` and
`\P` in a double-quoted scalar still write the separators. A document with no byte-order mark is read in
a wider encoding only when the zero bytes of its first character recur in its second, so `a`, a zero
byte, `: 1` is read as UTF-8 and refuses for its U+0000.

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
real directory, not the link. A document expanded under no name gives the command no file to name, and one
that a source layer serves as bytes only a temporary copy, so it refuses in both under
`unknown_substitution`. Inside a macro body it names the directory of the document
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

**Four string operations work over bytes rather than code points, and no description can tell the
difference.** Substring containment, the named split with a separator given, the addition of two strings
and a string's truth value all work over bytes. The others read code points, as Python does: one string
ordered against another compares code points, the split with no separator splits on every space Python's
`isspace()` holds, and a `%` field's width and precision count code points. That was written down here
as an unmeasured risk; it has since been measured, by driving all four through meios and xacro over text
carrying multi-byte characters, and the two agree character for character. They have to. Well-formed
UTF-8 is self-synchronizing, so a byte-wise search for a well-formed needle cannot match across a
character boundary and a byte-wise split cannot cut one in half; byte equality and code-point equality
coincide exactly; and none of the four operations exposes a length or an index. What does expose one
counts code points, as Python does: `len` and `list` of a string, the characters a comprehension runs
over, and the places `replace` finds an empty text. A string's own index refuses, in an entry below. A
byte sequence that is not well-formed text cannot be written into an XML document in the first place.
The difference is real in the implementation and has no spelling that reaches it from a description.

**A chain of properties, each reading the next, renders at any length the load's ceilings admit; xacro
refuses one longer than one hundred and sixty-five.** A property is evaluated at its first read, and a
property whose value reads another does not nest that read inside its own: both evaluators resolve
such a chain one property at a time, whether a value reads the next bare, inside arithmetic or inside
parentheses, and charge each property they evaluate one evaluation step. The chain therefore meets no
nesting bound, and a chain of two thousand renders under the default ceilings; one long enough to cross
the evaluation step ceiling, or another of the load's ceilings, refuses with
`expansion_budget_exceeded`. xacro bounds the same chain by its interpreter's recursion limit: measured
against the pinned xacro 2.1.1, it renders a chain of one hundred and sixty-five properties, read bare
or inside arithmetic, and refuses one of one hundred and sixty-six, which meios renders. The longer
chain is kept by decision, as an extension, and no row of the manifest carries it. The
`property_chain_deeper_than_depth_ceiling` and `property_chain_arithmetic_deep` agreement probes compare
a bare chain of thirty-two and an arithmetic chain of one hundred and sixty-five through both
implementations.

**An integer of more than 4300 digits arising inside an expression refuses here; xacro computes it.**
`${10**5000 // 10**4990}`, `${10**4300 // 10}`, `${2**20000 > 1}`, `${(2**20000) % 7}` and
`${1 << 20000 >> 19999}` render under xacro, as `10000000000`, a 4300-digit power of ten, `True`, `4`
and `2`, and refuse here with
`expansion_budget_exceeded`: an integer holds at most 4300 digits, and an operation whose result has
more crosses that ceiling and halts the load, whatever the result is then used for. A `0x`, `0o` or
`0b` literal whose value has more than 4300 digits refuses too, under `expression_error`, where xacro
reads it, so `${0x<3600 f digits> > 0}` renders `True` there. xacro computes
integers of any size and refuses only to write one of more than 4300 digits as text, so a result that
long written into the document refuses under both. The ceiling is kept by decision, to bound what one
expression can demand, and no pinned description reaches it. The
`integer_intermediate_past_digit_ceiling` row of the divergence manifest compares the first shape
through both implementations, so a change to either side fails the differential.

**A `%` field longer than the produced-string ceiling refuses here; xacro builds it.**
`${'%.2000000f' % 1.0}` and `${'%2000000f' % 1.0}` render under xacro as text two million characters
long, and refuse here with `expansion_budget_exceeded` before the field is built: a field's width and
precision are charged against the ceiling on a produced string's length, as a string repetition is, so
a field longer than that ceiling halts the load. The ceiling is kept by decision, to bound what one
expression can demand, and no pinned description reaches it. No row of the manifest carries the
difference.

**An imaginary literal refuses here as unsupported; xacro renders it.** `${07j}` and `${1.5j}` render
under xacro as `7j` and `1.5j`, and refuse here with `unsupported_expression`: an imaginary literal
names a complex number, which the built-in evaluator does not hold, and complex arithmetic is left out
of it by decision. The refusal is an unsupported construct rather than a fault, so `--eval-policy skip`
and `warn` leave the span as written, `l_${07j}`. `meios::eval-python` evaluates the literal, so an
expression that turns it into a number or text renders there (`${abs(3+4j)}` is `5.0`, `${str(7j)}` is
`7j`), while a complex result has no text form there either and refuses. The
`number_literal_imaginary` row of the divergence manifest compares `${07j}` through both
implementations.

**The built-in evaluator leaves the constructs whose meaning only Python gives to `meios::eval-python`,
and refuses each, most of them with a message that says to use eval-python.** Its grammar is closed,
and these are left out of it by decision rather than overlooked; under `meios::eval-python` they are
Python's to evaluate. They are:

- a function outside the eighteen the built-in evaluator calls, which are `abs`, `acos`, `asin`,
  `atan`, `atan2`, `ceil`, `cos`, `degrees`, `floor`, `max`, `min`, `radians`, `sin`, `sqrt` and `tan`
  from mathematics, and `len`, `str` and `list`: among those left out are `log`, `pow`, `int`, `float`,
  `bool`, `round`, `sorted`, `range`, `map`, `filter`, `sum` and the other mathematics functions,
  called bare or under `math.` or `python.`. The `math.` head calls the fifteen of mathematics and
  reads every constant, and the `python.` head calls `min`, `max`, `abs` and `dict`, so `python.len`,
  `python.str` and `python.list` are left out as well;
- a backslash escape in a string literal, in either quote style;
- every comprehension but a list comprehension with one `for` and one plain variable: a second `for`, a
  target that is not one plain name, as the one that unpacks its item in `${[a for a, b in l]}`, a
  generator expression, and a set or mapping comprehension;
- `is` and `is not` against anything but `None`;
- a tuple, a set or mapping literal in braces, and `lambda`; a parenthesized comma list is read only as
  the argument list a string's `%` formats against. xacro ends a `${}` span at its first `}`, so it
  reads the brace forms only in `$(eval)`;
- a slice of a string, `${'abcd'[1:]}`, and every member of a string but `split`, `lower` and
  `replace`;
- a mapping operation called, such as `${config.get('l')}`, but for `keys()`;
- a raw, triple-quoted or implicitly concatenated string literal;
- the union of two mappings, `${dict(a=1) | dict(b=2)}`;
- the mapping constructor built from a sequence of pairs, or from a positional argument beside keyword
  ones;
- `%r` and `%a` of a string, which write it in quotes;
- an imaginary literal.

Each refuses with a message naming the construct and ending in `use eval-python`. Inside an expression
span the code is `unsupported_expression`, so `--eval-policy skip` and `warn` leave the span as
written, the comprehension forms, a `lambda` and the three literal spellings included. The one
exception is a called `values` or `items` of a loaded mapping, `${config.values()}`: it refuses under
`unsupported_expression` with a message pointing at the subscript spelling, `['values']`, and does not
name the backend, because the view it returns has no text form under `meios::eval-python` either. That
backend reads a view only inside an expression, as in `${1 in config.values()}`, which the built-in
evaluator refuses in the same words. Every other construct `meios::eval-python` renders as xacro does,
and xacro writes the view as Python prints it. Three string operations are not among these constructs:
a string added to another kind, repeated by a count that is not an integer, or ordered against another
kind. Python refuses each of them as well, so the built-in evaluator refuses them under
`expression_error`, at every policy, without naming the backend. The refusal of the comprehension forms
comes before anything is evaluated and looks at the `for` alone, so three spellings Python calls
malformed refuse as unsupported too: a bare `x for x in l`, `(x, y for x in l)` and a call as the
target, `[x for f(x) in l]`. The comprehension forms, a `lambda` and string literals written side by
side also refuse in a part nothing evaluates, such as an arm not taken, unless a character the
evaluator does not read comes before them: `${2 if True else a | (lambda: 1)}` and
`${2 if True else (x | 1 for x in b)}` refuse, where xacro renders `2`, and
`${2 if True else a @ (lambda: 1)}` renders `2` here too. An unpacking `*` or `**`, a `:=`, a `...` and
an f-string refuse there under `expression_error`. `$(eval)` checks the names of such a part as well:
`math`, `xacro`, `python` and a function such as `arg` named without a call refuse under
`expression_error`, so `$(eval 2 if True else 1 | math.pi)` refuses, where xacro renders `2`. Where a
list, a string or a mapping is read here but not in every way
xacro reads it, an entry below says so. The constructs are spelled as a description writes them for
xacro, and a bare name xacro's expression globals do not bind, such as `sum`, refuses there too. The
two constructor shapes, the call to `sum` and the imaginary literal are the `div_dict_pair_sequence`,
`div_dict_mixed_arguments`, `sum_not_a_reference_global` and `number_literal_imaginary` rows of the
divergence manifest; no row carries the rest.

**A list or a mapping holding a non-ASCII string refuses where it is written as text; xacro writes
it.** `${['é']}` and `${dict(a='é')}` render under xacro as `['é']` and `{'a': 'é'}`, and refuse here
under `unsupported_expression`, whether the string is an element or a key and at any depth. Inside a
container Python writes a character it counts printable as itself and any other as an escape, and the
built-in evaluator carries no table of which characters those are, so it refuses rather than guess a
spelling. The table is open work. Every list or mapping without such a string is written as xacro
writes it, in an attribute and in element text, alone and between other text, under `%s`, `%r` and
`%a`, by `str(...)` and in what `xacro.message` and its siblings log. The refusal is of the text alone:
`${['é'][0]}` renders `é`, and such a list is counted, compared, sliced and looped over like any other.
An argument holding one refuses under `unresolved_arg` where `$(arg)` writes it and under
`expression_error` where `$(eval)` does.

**Two lists in an order comparison refuse as unsupported, and so does membership in a list inside a
chain of comparisons; xacro evaluates both.** `${[1] < [2]}` renders `True` under xacro and refuses
here under `unsupported_expression`, left to `meios::eval-python`; so does `${[1] < ['a']}`, whose
elements xacro cannot order either. `==` and `!=` between two lists or two mappings answer by content.
Python reads `2 == 2 in [2]` as `2 == 2 and 2 in [2]`, which xacro renders `True`. A membership test in
a list, a split result or the result of `keys()` is not read that way here, so a chain holding one
refuses under `unsupported_expression`. Written out with `and`, or with one of the two tests in
parentheses, the expression is read.

**The result of `keys()` has no text and no equality here; xacro writes it and compares it.**
`${dict(a=1).keys()}` renders `dict_keys(['a'])` under xacro and refuses here under
`unsupported_expression`, with a message that asks for `list(...)` around it;
`${list(dict(a=1).keys())}` renders `['a']` under both. Under `==` and `!=` it refuses whatever stands
on the other side, a number or `None` included, where xacro answers `False`. The order of two such
results, `-`, `&`, `|` and `^` between one and anything Python can walk, `isdisjoint`, and `min` or
`max` over one
refuse as left to `meios::eval-python`; `max` of two of them, which xacro answers with one of the two,
refuses under `expression_error`. An index, a slice, `+` and `*` refuse as errors on both sides.
`list`, `len`, `in`, a condition and a comprehension read the result as xacro does. An include
namespace has no `keys()` here, so `${list(n.keys())}` refuses as an undefined name, where xacro lists
the names the namespace binds.

**A string's index refuses as an error and its slice as unsupported; xacro answers both.**
`${'abcd'[0]}` renders `a` under xacro and refuses here under `expression_error`, at every policy, and
the message does not name `meios::eval-python`, though that backend reads it. `${'abcd'[1:]}` renders
`bcd` under xacro and refuses under `unsupported_expression`, so `skip` and `warn` leave the span as
written. `${list('abcd')[0]}` renders `a` under both.

**`lower()` refuses a string holding a non-ASCII character; xacro lowers it.** `${'É'.lower()}` renders
`é` under xacro and refuses here under `unsupported_expression`, left to `meios::eval-python`. The
built-in evaluator lowers the ASCII letters and carries no case table beyond them, so a character
without a case, as in `${'日'.lower()}`, refuses as well.

**`min` and `max` of a single list, mapping or longer string refuse; xacro reads its elements.**
`${max([1, 2])}` renders `2`, `${max(dict(a=1))}` `a` and `${max('abc')}` `c` under xacro, and each
refuses here under `unsupported_expression`, naming the kind of the argument. An empty one refuses
under both. A string of exactly one character answers that character under both, and two or more
numbers are compared with one another.

**`min` and `max` of a single number, boolean or `None` answer it; xacro refuses it.** `${max(5)}`
renders `5` here, `${min(True)}` `True` and `${max(None)}` `None`; Python cannot walk any of them, so
xacro refuses the document. The answer is kept so that no description that loads here stops loading,
and a description relying on it does not load under xacro.

**A list or a mapping nested deeper than 128 levels, and a list, a loop or a search past a ceiling,
refuse here; xacro computes them.** An expression that would build a list or a `dict(...)` more than
128 levels deep, as one property holding the one before it can, refuses with
`expansion_budget_exceeded` at every policy; the bound is fixed and keeps such a value from exhausting
the stack. Both evaluators hold an auxiliary document to the same bound. Under the built-in evaluator a
document may write 64 levels inside one another, but an anchor that wraps an alias to the one before it
adds levels without nesting them in the text, so a chain of anchors can build a deeper value. A
document in which a list or a mapping would nest deeper than 128 levels, the outermost one counted,
refuses the same way at the expression that loads it, also when nothing reads the deep part.
Brackets written inside one another in one expression meet the expression-depth ceiling first, which
admits thirteen. The load's ceilings hold the rest. Every element a list literal, a slice, a sum, a
repetition, `list(...)` or a comprehension produces counts toward the 100 000 elements of one load, so
`${len([0] * 100001)}`, which xacro renders, refuses; a comprehension over text or over a mapping is
charged each character or key once more, also when a condition drops it. The text and the long integers
each copy keeps count toward the bytes. Each item a comprehension visits, each pair a comparison reads
and the places a searched text can start are charged evaluation steps, so a test for a text of 400 000
characters in a text of 900 000 refuses, where xacro answers it. The
[evaluation
guide](evaluation.md#what-refuses-and-by-which-rule) lists the ceilings.

**A not-a-number inside a list or a mapping reads otherwise than under xacro.** Inside a
container Python takes an object as equal to itself before it compares, so `${nan in [nan]}`,
`${[nan] == [nan]}` and `${dict(a=nan) == dict(a=nan)}` render `True` under xacro; here a not-a-number
equals nothing, inside a container as outside one, and each renders `False`. Nothing refuses.

**A date or a time from an auxiliary document compares and writes as under xacro, and is computed on only under eval-python.**
An unquoted scalar of YAML's timestamp shape, such as `2020-01-02` or `2020-01-02T03:04:05Z`, reads as a
date or a datetime at any depth of the document, as under xacro. Written alone it takes Python's `str`
form, `2020-01-02` and `2020-01-02 03:04:05+00:00`, and so it does under `str` and the `%s` conversion;
inside a list or a mapping, and under `%r`, it takes the `repr` form, `[datetime.date(2020, 1, 2)]`. Two
dates are equal when their fields are, and so are two datetimes without an offset; two datetimes with
offsets are equal when they name the same instant, so `03:00:00+01:00` equals `02:00:00Z`. A date equals
no datetime and no text: `${c['d'] == '2020-01-02'}` and `${'2020-01-02' in [c['d']]}` render `False`,
as under xacro. A date or a datetime tested for membership in a mapping answers `False`, as under xacro,
since no mapping here holds a date key. Dates order among dates, datetimes without an offset among themselves and datetimes with
offsets by instant, and `min` and `max` of two or more read that order. A date ordered against a
datetime, a datetime without an offset against one with an offset, or either against text, a number or
`None` refuses as an error, where Python raises. A scalar of the shape whose date or time does not
exist, `2020-02-30`, refuses the load, as under xacro, and a quoted or `!!str`-tagged one stays text. A
date used as a mapping key refuses as unsupported, where xacro reads it as a date key. A member such as
`.year`, a method such as `.strftime('%Y')` and the difference of two dates, or of two datetimes of one
sort, refuse as unsupported, naming `meios::eval-python`, where Python computes them; the string
formatting method refuses as it does for every operand. Every use Python refuses with a type error, among
them `len`, `list`, `int`, `float`, a subscript, iteration, a sign, `abs`, arithmetic with a number,
`min` or `max` of a date alone and membership in a date, refuses as an error under every policy, as
under xacro. Under `meios::eval-python` an expression that loads the document reaches Python's own date, so
`${xacro.load_yaml('d.yaml')['d'].year}` renders `2020` and a list holding the date is written as above;
a date or a datetime written alone there refuses as having no text form, and a date a consumer binds
into the scope refuses as an error at the expression that reads it. A loaded list or mapping holding a
date, once a property or a macro argument carries it, comes back under `meios::eval-python` as its
written text. With `c` bound to a loaded list holding a date and `m` to a loaded mapping holding one,
`${c}` is written as the container is, `[datetime.date(2020, 1, 2)]`, but `${len(c)}` counts the
characters of that text, `27`, and `${c[0]}` gives `[`, both without a diagnostic, and a key read such
as `${m['name']}` refuses with a `TypeError`; xacro answers `1`, the date and the value. This stays so
until values cross into Python with their types rather than as text.

**Under a lenient policy, a property written with an unsupported expression keeps its source text, and no expression computes on it; xacro evaluates it.**
A property, an argument or a macro parameter written with an unsupported expression keeps its source text
under `--eval-policy skip` or `warn`, and no expression computes on that text. With `p` written
`${(1,2)}`, `${p}` alone writes `${(1,2)}`, but every other expression that reads `p`, such as
`${len(p)}`, `${p == 'x'}` or `${[p]}`, is unsupported itself: in text or an attribute it is left as
written, `warn` naming it, and a condition refuses. A member of an include namespace is such a read even
alone, so `${n.p}` stays `${n.p}`. xacro evaluates each of these. Malformed text after a construct only
Python reads is not reached, so `${lambda: (1]}` keeps its span under these policies, where xacro refuses
it. Under `fail`, the default, the load refuses at the unsupported expression.

**A value with no text form refuses where it is written into a document, under either evaluator; xacro
writes its Python representation.** A namespace, whether an include binds it or it is one of the global
heads `math`, `python` and `xacro`; a function or a mapping operation named without a call, such as
`${sin}`, `${math.sqrt}`, `${xacro.arg}` or `${config.keys}` over a loaded mapping; a name the `$(eval)`
command binds to a function, such as `$(eval env)` or `$(eval sin)`; and a bytes literal, `${b'a'}`:
none of these has a text form here. Written into a document, each refuses under `expression_error` at
every evaluation policy, with a message naming what the spelling holds and saying it has no text form. A
namespace's refusal names the spelling `n.<name>` that reads one of its names, and a mapping operation's
the subscript that reads a key of its name; a read that stops at a namespace inside another, `${a.b}`,
refuses the same way. Under `meios::eval-python` a namespace, a function, a bound operation and a bytes
value refuse in the same words; a type and a `lambda` refuse in a function's words, a frozenset and a
complex number as values with no text form, and no refusal writes an address. xacro writes each as its
Python representation. For a `lambda`, a mapping operation such as `${config.keys}`, `xacro.arg`,
`$(eval env)` and an include namespace, written as the table of its names and of every scope above it,
that text holds an object's address in the running process, which differs from one run to the next and
cannot be recorded; `${b'a'}` is written `b'a'`, `${1j}` `1j`, a frozenset `frozenset({1, 2})`, a type
`<class 'int'>`, a built-in function `<built-in function sin>` and the `math` head as the table of its
names. Used rather than written, these values read as they do under xacro: called, or read through a
name they bind, they render alike, and as an operand of arithmetic or of an ordering comparison they
refuse on both sides. Under the built-in evaluator a namespace read for its truth is true when it
binds at least one property, and the global heads are true, as under xacro. Its truth is read as a
condition, under `not`, as the condition of a conditional expression, and as the left operand of
`and` or `or` when that operand does not end up as the
expression's value: `${'a' if n else 'b'}` renders `a` and `${n and 1}` renders `1` over a namespace
holding a property. A namespace inside another reads the same way through its dotted spelling,
`<xacro:if value="${o.i}">` or `${'a' if o.i else 'b'}`. An include namespace also compares under `==`
and `!=` as xacro compares the mapping of its names, wherever no bound value has to be compared: it
equals itself, equals another namespace when neither binds a name and differs from it when only one
does, and equals no value that is not a mapping, so `${'a' if n == 1 else 'b'}` renders `b`. Two
namespaces that both bind names, or a namespace beside a mapping, are equal only when their contents
are, which the built-in evaluator does not decide: it refuses such a comparison under
`unsupported_expression`, without naming the backend. A namespace that becomes the value of an `and` or
an `or`, as in `${n or 1}`, is written into text and refuses as above. Under `meios::eval-python` a whole
`xacro:if` or `xacro:unless` value naming an include namespace, `${n}` or `${o.i}`, takes its truth the
same way.

**A document load written inside a unit-tagged scalar refuses here; xacro reads it.** An auxiliary
document's scalar tagged `!radians`, `!degrees` or another of the six unit tags is evaluated as an
expression over the global names and the arguments, with no loader in reach. So
`r: !radians xacro.load_yaml('values.yaml').r` refuses under the built-in evaluator with
`expression_error`, stating that no auxiliary document is loaded inside a unit-tagged value, and so does
the same load written bare, `load_yaml('values.yaml')`; under `meios::eval-python` it refuses with
`expression_error` as well, as a tagged text that does not evaluate to a number, while xacro loads the
further document and converts its value. No row of the manifest carries the difference.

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

**A namespace prefix that an included file or a macro definition binds to another value than the
element its content lands in is declared on each element it inserts, where xacro keeps the outer value
alone.** Such a declaration is otherwise lifted onto the element the content lands in. Under xacro, an
element that binds the prefix already keeps its value, so the inserted content's prefix names the
includer's URI. Here the declaration is written on each inserted element that does not declare the
prefix itself, with one located warning, so the content keeps the URI its own file gave it. In that
conflict a block the call passes, and a macro or a block property written outside the included file,
keep the binding of the place they were written in. They do not where only an element above the
landing element binds the prefix, the first case below. Measured on a root binding `a` to `urn:1` that
includes a file binding it to `urn:2` and holding one link: the link carries `xmlns:a="urn:2"` here
and no declaration under xacro, which is the `include_redeclared_prefix_kept_locally` row. meios keeps
this by decision. Each declaration written this way counts against the output-node ceiling. These
cases render as they do under xacro, and the content can then be read under another URI than its file
meant, with no warning of its own. A prefix bound only by an element above the one the content lands
in is not consulted, so the declaration is lifted onto the landing element and covers all of its
content: what follows the include or the call, a block the call passes, and what a macro written
outside the file inserts there. An element that a macro's body or an included file writes with its own
declaration of the prefix can give that value to a block or a macro's content inserted in it. A
declaration whose content lands directly under a conditional, among the arguments of a call or in a
`**` block's content is dropped, unless an include or a call around it is in conflict on the prefix
already. A macro or a block property whose own file binds the prefix to another value than the element
that file's content lands in, used after that include has ended, takes the binding of the place it is
used in; a declaration on the macro definition itself avoids this. And an `xacro:attribute` that sets
the prefix on the landing element after the include or the call overwrites the lifted declaration. A
prefixed attribute can take the other URI too: an `xacro:attribute` directly under such a file's root, or
directly in such a macro's body, sets its attribute on the element that content lands in, so the prefix
names that element's URI and not its own file's. This case does not render as under xacro, which loses
the attribute, as the entry on an `xacro:attribute` whose parent the output drops says.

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
`unbound_prefix` warning. Text the production refuses, such as `a b` or `1x`, refuses here under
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
policy and still prints what it can, unless `--root` names a link on a cycle: that is an error. An *undeclared* link is not in that set: it is reported outside
the policy tiers and returns from the reader before any record is emitted, so it defeats `tree` too,
at every setting. In an SDF file a second parent that closes no loop refuses the document, so `tree`
prints nothing of it either.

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
constraints are then the same constraint; URDF does not forbid that shape. A URDF model that `info`
reports is a tree, because a broken topology fails the verb. An SDF model may have
[loops](sdf-profile.md#loops), and a joint that closes one is not counted in either number: they are
those of the tree. What a loop takes away from them depends on the geometry and is not subtracted, so
neither is the mobility of a mechanism with loops.
Actuation is declared in `<transmission>`, outside URDF's kinematic tree, which is why neither count
is called actuated: a passive joint and a driven one count alike.

## What the description corpus proves

**The blocking corpus reaches seven vendors, plus one description this project wrote itself.** Every
rule about what a description may say is held against pinned, real robot descriptions, and a rule that
refuses one of them turns a pull request red. What that gate covers, exactly, is twenty-five top-level
documents named outright in the build, never found by globbing a directory:
`ros-industrial/kuka_experimental`'s `kr6r900sixx.xacro` and the four pre-expanded descriptions beside
it, six documents of `UniversalRobots/Universal_Robots_ROS2_Description` — five variants of its main
entry point and a second entry point the same package ships — the single entry point
`lbr-stack/med14_r820_description` carries, all eight `frankarobotics/franka_description` ships, the
seven-joint variant of `Kinovarobotics/ros2_kortex`, the `Rizon4` and `AICO1-4-V2` models of
`flexivrobotics/flexiv_description`, `enactic/openarm_description`'s `openarm_v20.urdf.xacro`, and a
two-file gantry authored in this repository because no surveyed vendor writes a merge key into a file a
description loads. Four of those twenty-five — the pre-expanded KUKA set — sit behind a breadth option
that the blocking job turns on and a plain local build does not, so a developer running the corpus by
hand sees twenty-one. Seven vendors is not every authoring style, and a description written in some
other house style can still meet a refusal that nothing here would have caught.

**The corpus exercises two of the asset reference forms.** Nearly every asset reference in it is a
`package://` URI or a `$(find …)` substitution. The absolute `file://` form is covered by one
document — the Universal Robots entry point loaded with `force_abs_paths=true`, whose recorded mesh
rows are `file://` throughout — and no shipping document carries a relative reference at all. So
what the corpus leaves to crafted documents is the containment rule, the relative base and the
`model://` form, not the whole URI contract.

**The comparison against a fresh xacro render is confined to Linux, and so is the corpus that feeds
it.** Every corpus document the built-in evaluator handles is expanded by it, with the interpreter
binding switched off, and both that comparison and the pinned corpus run on every push — on Linux.
Producing a fresh xacro render needs the pinned xacro tooling and only the Linux workflow installs it,
which is the older half of this. The other half is that the corpus tier is a Linux gate too. What macOS
and Windows fetch the corpus for is the `clean-consumer` job, and that job loads two of the twenty-five
documents — the `ur3e` variant and the KR6 — through a consumer that takes meios both by `find_package`
against an installed package and by `FetchContent` from the source tree, checking them against the same
recorded facts. So on those two platforms twenty-three of the twenty-five pinned documents are not
loaded at all, and no statement here that a pinned entry point loads on three platforms reaches further
than that pair.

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

## Documented exceptions and accepted differences

The built-in evaluator is Python-free: a construct whose meaning only Python gives refuses there,
loudly, and is evaluated under `meios::eval-python` instead. The two lists below name where meios
refuses a document xacro renders, or renders it otherwise, and keeps doing so: a documented exception
follows from a rule meios holds throughout, and an accepted difference is one behavior kept by decision
or until it is revisited. Each bullet points at its fuller entry above where there is one. The
differences in how an include filename is globbed are named in the [evaluation
guide](evaluation.md#where-meios-and-xacro-differ) instead.

### Documented exceptions

- A file reached outside every admitted root, through an include, an auxiliary document or a mesh,
  refuses where xacro reads it; see the entries above on a colcon `--symlink-install` workspace, on a
  relative include and on a link whose target lies under no admitted root.
- A construct whose meaning only Python gives refuses under the built-in evaluator, as the boundary
  above says, among them the mapping constructor built from pairs, a look-up by a mapping key an auxiliary
  document did not write as text, an imaginary literal, and the comprehension forms that entry names,
  each with an entry above.
- A value with no text form, such as a namespace, a function named without a call or a bytes literal,
  refuses where it is written into a document under either evaluator, where xacro writes its Python
  representation; see its entry above.
- An auxiliary document whose anchor holds an alias to itself refuses at the expression that loads it,
  since a value here never contains itself; see the list under the measured differences above.

### Accepted differences

- On Windows a path element that ends in a dot or a space refuses as a missing file, so that a
  description gets the same answer on every host; see its entry above.
- The Python evaluator's restricted subset refuses some expressions xacro renders, every use of the
  string formatting method among them; see its entry above.
- A missing include inside a file that an optional include read refuses here, where xacro renders the
  document without that file's content; see its entry above.
- An integer of more than 4300 digits arising inside an expression refuses here, where xacro computes
  it; see its entry above.
- A `%` field longer than the produced-string ceiling refuses here, where xacro builds it; see its entry
  above.
- A document load written inside a unit-tagged scalar refuses here, where xacro reads it; see its entry
  above.
- An evaluated element or attribute name that is not an XML 1.0 Name refuses here, where xacro writes
  output that is not XML; see its entry above.
- A mapping key an auxiliary document writes as an integer outside 64 bits refuses as the document is
  read, where xacro reads the key by its number; see the entry on mapping keys above.
- A power whose finite real operand is beyond the magnitude ceiling on an exponentiation's operands
  refuses here, `${1e13 ** 1}` among them, where xacro renders it.
- `xacro.abs_filename` over a `package://` spelling refuses here, since that spelling names a file in a
  package rather than beside the document, where xacro joins it onto the document's directory as text.
  A relative name refuses in a document that a source layer serves as bytes, since the only directory
  there is a temporary copy's; xacro reads no such document.
- A `xacro.tokenize` separator set that a regular-expression class reads as syntax, such as a range, a
  `]` or a leading `^`, refuses under the built-in evaluator, where xacro splits on it as a class.
- `${'%s%s' % ((1, 2))}` refuses under the built-in evaluator, which reads the doubled parentheses as a
  tuple inside the argument list, where xacro and `meios::eval-python` render `12`.
- Under `meios::eval-python` a loaded mapping nested inside a plain container loses its dotted access
  once the container crosses a property, so a dotted read of one of its keys refuses where xacro reads
  it.
- Under `meios::eval-python` a property bound to text that joins a container's display to other text,
  `x${b}` over a list `b`, reads back with the characters that delimit the display, so its length and
  its equality to other text differ from xacro's.
- Under `meios::eval-python` an argument `$(eval)` names after a character the built-in evaluator does
  not read, such as `{` or `@`, or inside an f-string, is not bound, so the command refuses where
  xacro reads it.
- Comments and processing instructions are not carried into the expansion, so the comments xacro keeps,
  the comments it evaluates and its processing instructions do not appear in the output; see the
  grammar record above.
- Under `meios::eval-python` the code points U+0001 to U+0004 an evaluation writes are taken out of the
  output rather than refused, U+0003 written as `None`, where the built-in evaluator refuses them, as
  the [evaluation guide](evaluation.md#reading-a-loaded-configuration) says.
- A list or a mapping holding a string with a non-ASCII character refuses where it is written as text,
  where xacro writes it; see its entry above.
- Two lists in an order comparison, and membership in a list inside a chain of comparisons, refuse as
  unsupported, where xacro evaluates both; see the entry above.
- The result of `keys()` refuses as text and under `==` and `!=`, where xacro writes and compares it;
  see its entry above.
- A string's index and slice refuse, where xacro answers both; see the entry above.
- `lower()` of a string holding a non-ASCII character refuses, where xacro lowers it; see its entry
  above.
- `min` and `max` of a single list, mapping or string of more than one character refuse, where xacro
  reads the elements; see the entry above.
- `min` and `max` of a single number, boolean or `None` answer the argument, where xacro refuses it;
  see the entry above.
- A list or a mapping nested deeper than 128 levels, built by an expression or through an auxiliary
  document's aliases, and a list, a loop or a search past one of the load's ceilings, refuse here,
  where xacro computes them; see the entry above.
- A not-a-number inside a list or a mapping compares otherwise than under xacro; see the entry above.
- A date or a time from an auxiliary document is computed on only under `meios::eval-python`, where
  xacro computes on it; see the entry above.

## What carries each claim

This page makes one hundred and twenty-six claims — the bold sentence that opens each entry above — and this
table says, for every one of them, what would fail if the claim stopped being true. A claim is carried
by a case (named by the stem it lives in and its own wording), by a row in a committed record, or by
nothing at all. **Nothing at all is a legitimate answer here and it is written as one**, because a good
half of this page exists to say what is *not* measured; what is not legitimate is leaving a reader to
guess which kind a sentence is. Where an entry says *nothing*, the sentence above it is the claim that
nothing measures it, and the entry says what would have to be written to change that.

The pairing is not enforced by a test. It is checked by reading, and it is written down so the
reading can be repeated rather than redone from scratch by whoever next doubts a sentence.

### Sources and resolution

| Claim | Carried by |
|---|---|
| No runtime remote fetch | Nothing, and that is the claim: it is an absent capability. Every source the library has is driven by `io_sources.*` and `io_source_stack.*`, and none of them takes a URL. |
| A colcon `--symlink-install` workspace loads through `install/`, and a generated file refuses | The manifest admission, over a test-built tree laid out as the measured colcon one, absolute per-file links and `package.xml` linked: `load_package_link.a find include into another package of a merged symlink install loads through that package's link`, `load_package_link.a held find names an included file of a merged symlink install that loads`, `load_package_link.a find climbing into a sibling package of a merged symlink install reads that package's file`, `load_package_link.an auxiliary document a find names in a merged symlink install loads`, `load_package_link.a package include of a merged symlink install loads through its package's own link`, `load_package_link.a package mesh of a merged symlink install resolves to the file its find spelling names`, the last asserting that the two spellings name one file, and `load_containment.a package mesh of a merged symlink install resolves into its package's sources through the install's share`; through the ament index, `ros_package_install.a find include of an isolated symlink install loads through the ament index with no package root`, `ros_package_install.an auxiliary document a find of the ament index names loads through its package's link with no package root`, `ros_package_install.a package mesh of an isolated symlink install resolves through the ament index into its package's sources` and `ros_package_install.a find-led mesh the ROS layer answers resolves its symlink-installed file with no package root, as its package reference does`; a source layer alone, `load_package_link.a find a directory layer answers reads its symlink-installed file with no package root, an include, a held find and an auxiliary document alike`, `ros_package_install.a find the ROS layer answers reads its symlink-installed file with no package root, an include, a held find and an auxiliary document alike` and `load_layer_package.a find-led mesh of a symlink install a directory layer answers resolves with no package root to the file its package reference resolves to`; held against xacro by the `install_link_find_include`, `install_link_find_auxiliary` and `install_link_find_climb` agreement verdicts of `native_differential`, over a committed `install/share` tree of links, whose expansion side is handed that tree as a source layer alone, which carries the `meios::expand` sentence. The isolated climb: `load_package_link.a find climbing out of its prefix of an isolated symlink install finds nothing there`. The refusals: `load_package_link.an installed link to a file under no package manifest refuses as uncontained`, `ros_package_install.a find include linked into sources whose manifest names a directory of the package refuses through the ament index as uncontained` and `ros_package_install.a file beside the target of a ROS package directory that is a link refuses as uncontained, an include and an auxiliary document alike`. The generated file: the `install_link_generated_file` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `load_package_link.an installed link to a file the build generated refuses as uncontained` and `load_containment.a package mesh the build generated and the install links to refuses as uncontained`; the package-root remedy by the measurement the entry states, the `meios` command line with that directory added as a package path. The bundle: `load_package_link.a bundle refuses its file linked into the package's own sources, which a directory layer over the same tree reads`, `load_package_link.a package mesh linked out of the only bundle fails the load as uncontained, while a file the bundle holds itself resolves`, `load_package_link.a bundle says it does not hold a file linked out of its root and names no path for it`, `load_package_link.a find a bundle answers refuses a file linked out of the bundle as its package reference does, an include, a held find and an auxiliary document alike` and `load_layer_package.a find-led mesh of a symlink install a bundle answers refuses as uncontained, as its package reference does`; a source written outside the library, `load_package_link.a find a caller's own layer answers refuses a file linked out of its root as its package reference does, though the layer reports itself a directory layer`. A layer's answers agreeing with its lookup: `load_package_link.a directory layer says it holds a symlink-installed file and names it where its lookup reads it, and says no for a link out of every package's sources`, `load_package_link.a lower directory layer holding the same symlink-installed file is named in the shadow note` and `ros_package_install.the ROS layer says it holds a symlink-installed file and names it where its lookup reads it, and says no for a link out of every package's sources`. The colcon layouts by the measurement the entry states; an `ament_python` layout by nothing, which is the claim. The install whose `package.xml` is real: `load_package_link.an install whose manifest is real and whose file links into its sources refuses as uncontained, and loads with the sources as a package root`, which asserts the refusal and the load with the sources registered. A package whose only manifest is a `manifest.xml`, reached through a link out of every root: through a `ROS_PACKAGE_PATH` entry, `ros_package_link.a ROS_PACKAGE_PATH entry linking to a package outside every root whose only manifest is a manifest.xml loads its package mesh, both includes and auxiliary document, and its lookups hit`, refused where that manifest is itself a link elsewhere, `ros_package_link.a ROS_PACKAGE_PATH entry linking to a package outside every root whose manifest.xml is itself a link elsewhere refuses its package mesh and include as uncontained at their line`; through a directory layer and a package root, `load_containment.a directory layer and a configured package root holding a link to a package outside every root whose only manifest is a manifest.xml resolve its package mesh into the package's real directory`; and a manifest name that is a link to a directory, which admits nothing, `load_containment.a package manifest that is a link to a directory admits nothing, so a directory layer's package mesh linked out of every root refuses as uncontained at its line`. Which manifest admits, and the name it gives: a `package.xml` leading to a regular file before a `manifest.xml` linked elsewhere, through a `ROS_PACKAGE_PATH` entry, `ros_package_link.a ROS_PACKAGE_PATH entry linking to a package outside every root that holds a package.xml and a manifest.xml linked elsewhere admits the package's own directory alone`, and through a directory layer and a package root, `load_containment.a package linked out of every root that holds a package.xml and a manifest.xml linked elsewhere admits its own directory alone, through a directory layer and a configured package root`; a `package.xml` that dangles, loops or links to a directory, which leaves the `manifest.xml` to admit, `load_containment.a package.xml that dangles, loops or links to a directory leaves a regular manifest.xml beside it to admit the package's real directory, through a directory layer and a configured package root`; a package found by its `manifest.xml`, named after its directory directly under an entry, `ros_package_link.packages directly under a ROS_PACKAGE_PATH entry whose only manifest is a manifest.xml are found by their directory's name, whether the manifest has no name element or a different one, and a package mesh loads`, and through a link, `ros_package_link.a package a ROS_PACKAGE_PATH entry reaches through a directory link, whose only manifest is a manifest.xml, is named after the link`; and a `manifest.xml` that does not parse, which names no package, `ros_package_link.a directory under a ROS_PACKAGE_PATH entry whose manifest.xml does not parse is not listed, and discovery warns that it could not parse it`. |
| ROS package discovery names packages as rospkg does, and walks a ROS_PACKAGE_PATH entry by a few rules of its own | The pass-over with a warning naming the file: `ros_package_link.a package.xml that does not parse names no package, even beside a manifest.xml, and discovery warns naming the file`, `ros_package_link.a package.xml with no name element, or an empty one, names no package, and discovery warns naming the file` and, for a `manifest.xml`, `ros_package_link.a directory under a ROS_PACKAGE_PATH entry whose manifest.xml does not parse is not listed, and discovery warns that it could not parse it`. The names, and the order the two manifests are probed in: `ros_package_link.a package found by its package.xml is named after the name element it holds, whether or not that matches its directory`, `ros_package_link.a package directory holding a package.xml and a manifest.xml is named after the package.xml's name element, not after its directory`, `ros_package_link.a package.xml that dangles or links to a directory leaves the manifest.xml beside it to name the package after its directory` and `ros_package_link.packages directly under a ROS_PACKAGE_PATH entry whose only manifest is a manifest.xml are found by their directory's name, whether the manifest has no name element or a different one, and a package mesh loads`. Links: `ros_package_link.a package directory a ROS_PACKAGE_PATH entry reaches under two names, itself and a link to it, is listed under both when found by its manifest.xml, and once under its name element when found by its package.xml`, `ros_package_link.a link inside a package directory is not followed, so the package it leads to is not listed through it`, `ros_package_link.a link out of a ROS_PACKAGE_PATH entry to a directory of packages lists each package under it by its own name, and their files load` and `ros_package_link.a link cycle among the plain directories under a ROS_PACKAGE_PATH entry ends the walk, and the package beside it is listed once`. Duplicates and precedence: `ros_package_link.of two package directories of one name under one ROS_PACKAGE_PATH entry, the one in the directory the entry lists first is served`, `ros_package_link.of a package nested below a plain directory and a package of the same name directly under a ROS_PACKAGE_PATH entry, the one a depth-first walk in listing order reaches first is served`, `ros_package_link.of two ROS_PACKAGE_PATH entries holding the same package name, the first lists it, in either order` and `ros_package_link.an ament prefix's package wins over a ROS_PACKAGE_PATH entry's package of the same name, and of two prefixes the first wins, in either order`. The walk's own rules: `ros_package_link.a ROS1 walk lists a package under a hidden directory, under a rospack_nosubdirs directory and under an entry holding CATKIN_IGNORE, and a metapackage, and none under a CATKIN_IGNORE directory below the entry or nested in a package`, `ros_source.a ROS1 crawl names packages from the manifest and authorizes the hit` and, for the entry that is itself a package and `AMENT_IGNORE`, `ros_package_link.a ROS_PACKAGE_PATH entry that is itself a package is listed, as are the packages below it, and so is a package under an AMENT_IGNORE directory`. The entry spelled with dot elements, named and found by its absolute path: `ros_package_link.a ROS_PACKAGE_PATH entry spelled with a dot element that is itself a package found by its manifest.xml is named after its directory, and a find under it is absolute` and `ros_package_link.a ROS_PACKAGE_PATH entry spelled with a dot element that is itself a package found by its package.xml is named after its name element, and a find under it is absolute`. An entry spelled with `..` after a link: `ros_package_link.a ROS_PACKAGE_PATH entry spelled with .. after a link is read and named at the directory its text leads to, and the walk below it goes where the link leads`. An entry with no last element, through the naming step alone, since a walk of it is not run: `ros_package_link.a ROS package directory whose absolute path has no last element, the filesystem root, has no name to list it under, and discovery warns`. `CATKIN_IGNORE` on the entry, and its kinds below it: `ros_package_link.a ROS_PACKAGE_PATH entry that is itself a package and holds a CATKIN_IGNORE file is not listed, while the packages below it are, and a CATKIN_IGNORE directory hides nothing` and `ros_package_link.a CATKIN_IGNORE below a ROS_PACKAGE_PATH entry hides its directory when it is a regular file or a link to one, and not when it is a directory or a dangling link`. On POSIX hosts, a directory the walk cannot read and the descriptor bound: `ros_package_link.a directory under a ROS_PACKAGE_PATH entry that cannot be read is passed over with a warning naming it, and the walk lists every package beside it` and `ros_package_link.a ROS_PACKAGE_PATH walk holds one directory open at a time, so a deep tree does not run it out of descriptors`. The ament index markers: `ros_package_link.an ament index marker that is a directory, a dangling link or named with a leading dot names no package, so a later prefix's package of that name is found, and a link to a regular file names one`. An index that cannot be listed, on POSIX hosts, and a prefix with none: `ros_package_link.an ament prefix whose index path holds a regular file is passed over, discovery warns naming the index, and a later prefix's packages are listed` and `ros_package_link.an ament prefix that holds no ament index is passed over without a warning, and a later prefix's packages are listed`. Names and paths with no narrow spelling, on the Windows leg only: `ros_package_link.on Windows a package directory or an ament index entry whose name the active code page cannot spell is passed over with a warning, and the rest are listed` and `ros_package_link.on Windows a ROS_PACKAGE_PATH or AMENT_PREFIX_PATH element holding a character no code page can spell is read in full, and the packages under it are listed`. |
| A relative include resolves beside its document, and a `..` in it is judged by where it lands | The `include_parent_directory` agreement verdict of `native_differential`, driven as a whole document through both implementations, beside `xacro_include_resolution.a relative include climbing above a nested document's directory into the top-level document's directory reads`. Where a `..` lands: `load_containment.an include whose parent step lands under a configured package root or a layer's root reads`, `load_containment.an include whose parent step lands on a file outside every root refuses as uncontained at its line, and on nothing is a missing include`, `load_beside_root.an include's leading .. landing under a configured root reads`, `load_include_options.a climb that names nothing refuses and consults no source`, `load_include_options.a climb that stays inside the document's directory takes the ordinary lookup` and `xacro_include_read.an optional include climbing above its document's directory onto a file outside every root refuses as uncontained`. The resolution itself is held against xacro by five of the `include_` agreement verdicts (a file beside its document, a nested include, the same nested include with a configured root holding a same-named file, an include in a macro body, and a document opened through a link, whose includes resolve beside the link), beside the other `xacro_include_resolution`, `xacro_include_precedence` and `xacro_include_identity` cases. The anchor of a package-served document: `load_package_anchor.a document a package lookup served through an in-root link anchors its includes where it was named` and `load_package_anchor.a document a package lookup served through an in-root link anchors its auxiliary documents where it was named`, with `load_package_anchor.a package-served document reached through an in-root link is keyed by its canonical file` for the identity and `ros_package_link.a document the ROS layer served through an in-package link anchors its includes where it was named` for the ROS layer; xacro's reading through `$(find)` is carried by the measurement the entry states. The served document: `xacro_include_served.a relative include in a document a byte source served resolves through that source`, `xacro_include_served.a served document's sibling resolves the same whether or not an earlier include wrote it`, `load_served_layer.a byte-served document's sibling spelled through a parent element is still asked of the layer that served it` and `load_served_layer.a byte-served document's sibling spelled through a parent element resolves in the layer that served it whatever an earlier include wrote, and no lower layer's file stands in`; a sibling where nothing is beside the named path, `load_served_layer.a sibling of a document served through an in-root link refuses where nothing is beside its named path`; a spelling with no `..` keeping the record, `load_served_layer.a sibling spelled without a parent element keeps the served record, so the serving layer answers its miss`. The miss spelled through `..` beside a document a path-naming layer served, not asked of that layer, is carried by nothing. The miss found neither beside the document nor in its serving layer: `xacro_include_resolution.a relative include with nothing beside its document refuses though a configured source holds that path`, `xacro_include_served.a sibling the serving layer lacks refuses though a configured source holds that path`, `load_served_layer.a byte-served document's miss names the package that served it alone` and `xacro_include_resolution.a relative include found nowhere names the spelling written and the place looked`. The document named by a relative path: `xacro_include_resolution.a document named by a relative path anchors its relative includes at the working directory`. The document expanded under no name: `xacro_include_unnamed.a relative include in a document expanded under no name is read beside the directory its caller gives`, `xacro_include_unnamed.a relative include in a document expanded under no name and no directory refuses, whatever the working directory or a configured source holds`, `xacro_include_unnamed.a relative include climbing above the given directory reads under a configured root and refuses as uncontained outside every root`, `xacro_include_unnamed.a link in the given directory that leads out of every admitting directory refuses as uncontained`, `xacro_include_unnamed.an absolute include inside the directory given for a document expanded under no name is read, and refuses with no directory given` and `xacro_include_unnamed.a named document reads beside itself whatever directory is given for an unnamed one`. |
| On Windows a path element that ends in a dot or a space refuses as a missing file | `load_trailing_spelling.an include through an element ending in a dot or a space reads nothing on any host`, `load_trailing_spelling.a mesh through an element ending in a dot or a space resolves nothing on any host` and `load_trailing_spelling.an auxiliary document through an element ending in a dot or a space reads nothing on any host` for the three readers, and the four `io_trimmed_element` cases for the rule, which drive it with the host's trimming given, so the Windows reading is simulated on Linux. |
| A climb out of a byte-served document's package refuses | `load_include_options.a served document's climb out of its package refuses whatever was included first`, which asserts the refusal in both include orders over a memory source, and `xacro_include_read.an optional include a served document writes, climbing out of its package, refuses`; inside the package, `load_include_options.a served document's climb inside its package resolves through its layer whatever was included first`. The definition, read from a layer's type: `load_served_layer.a layer's type alone says whether it names paths`, which asserts that a directory and a bundle source name paths, that a memory source and a test-local source with no paths do not, and that asking logs nothing. A bundle source's document read from disk: `load_include_options.a bundle-served document's climb reads where the operating system resolves it`; a directory source's, through a beside link: `load_served_layer.a beside link into a second configured root climbs from its named path, with no record naming a path the description never wrote`. The ROS layer is carried by the measurement the relative-include entry states. |
| A link whose target lies under no admitted root refuses, for an include, an auxiliary document or a mesh | The `include_outside_link` row of the divergence manifest, driven as a whole document through both implementations and declared there, beside `xacro_include_resolution.a link beside the document that escapes it refuses without falling through`. The fixture's link is a committed symbolic link, so the comparison runs where the fresh-render job runs, on Linux. The refusal in all three, with no configured root's copy read: `load_containment.an include linked beside its document out of every root refuses as uncontained and no root's copy is read`, `load_containment.a mesh linked beside its document out of every root refuses as uncontained, and a configured root's copy of the same name is not read` and `load_containment.an auxiliary document linked beside its document out of every root refuses as uncontained, and a configured root's copy of the same name is not read`, beside `load_linked_mesh.a mesh linked into neither directory of its document refuses with the default options`, `yaml_resource_containment.a link whose real target escapes the document directory is refused` and `yaml_resource_containment.an escaping link beside the document refuses even where a configured root holds the name`. A link into a configured root: `load_containment.an include linked beside its document into a configured package root reads`, `load_containment.a mesh linked beside its document into a configured root resolves to its target`, `load_containment.an auxiliary document linked beside its document into a configured root loads its target`, `load_beside_root.an include linked beside its description into a configured root loads`, `load_beside_root.an auxiliary document linked beside its description into a configured root loads`, `load_beside_root.a mesh linked beside its description into a configured root resolves` and `yaml_resource_containment.a configured root reached through a link reads the resource it contains`; the roots an expansion is handed, and none, `load_beside_root.a beside include linking into the roots an expansion is given is read, and refused with none`. A link out of a layer's directories: `load_layer_package.a link directly in a directory layer's root out of it refuses`, `load_layer_package.a link in a subdirectory of a directory layer's root out of it refuses`, `ros_package_link.a link directly in an ament prefix's share directory out of it refuses`, `ros_package_link.a link leading out of its ROS package still refuses as uncontained`, `xacro_include_landing.an absolute include filename a link carries out of every admitting directory refuses as uncontained` and `load_containment.a file linked out of the directory a caller's own layer's find located refuses as uncontained`. The include's refusal at its line: `load_containment.an include whose parent step lands on a file outside every root refuses as uncontained at its line, and on nothing is a missing include`. A `package://` lookup ending at the answering layer refuses, at the reference's line, with no lower layer's copy read: `load_containment.a package include its answering layer refuses as uncontained refuses at its line through expand, and no lower layer's copy is read`, `load_containment.a package include its answering layer refuses as uncontained refuses at its line through load`, `load_containment.a package mesh its answering layer refuses as uncontained refuses at its line, and no lower layer's copy is read` and `load_containment.a package auxiliary document its answering layer refuses as uncontained refuses at its line, and no lower layer's copy is read`, over two directory layers, and `ros_package_link.a ROS layer's package file linked out of every root ends the lookup, and a lower layer's copy is not read`, a ROS layer over a directory layer; the stack's own lookups, `io_source_stack.a typed stack lookup ends at a layer's containment refusal` and `io_source_stack.a logging stack lookup ends at a layer's containment refusal with the layer's own record`. The colcon sentence: the include and auxiliary-document cases of `load_linked_install` and the two `load_linked_mesh` cases over a linked install directory and per-file install links. The dangling link: for a mesh, `load_linked_mesh.a dangling mesh link beside its document is a missing asset, never a root's copy`; a miss through a link that stays inside the document's directory, `load_beside_root.a miss through a link that stays inside the document's directory refuses as a miss beside the document` and `load_beside_root.an auxiliary document's miss through a link that stays inside the document's directory is final`; a dangling include or auxiliary document by nothing. That a link out of every root refuses on Windows when it is a junction: `load_containment.an include and a mesh through a junction beside their document out of every root refuse as uncontained`, which runs only on Windows. Through a ROS layer whose package directory is a link out of every root, the ament arm `ros_package_link.a ROS layer whose ament share directory for a package links out of every root refuses its package mesh, include and auxiliary document as uncontained at their line, and no lower layer's copy is read` and the `ROS_PACKAGE_PATH` arm `ros_package_link.a ROS_PACKAGE_PATH entry whose package directory links out of every root refuses its package mesh and include as uncontained at their line, though its manifest names the package`, with the ROS layer's typed verdicts held against a directory layer's over the same link, `ros_package_link.a ROS layer judges a package lookup against the share directory it found the package under, as a directory layer judges one against its root`. |
| A source written with `locate` alone does not end a lookup at a refusal | A source with `locate` alone: `load_package_link.a find a caller's own layer answers refuses a file linked out of its root as its package reference does, though the layer reports itself a directory layer`, whose auxiliary-document row pins `unresolved_asset` for the `package://` form; the lower layer answering in its place by nothing. A source that also answers `try_locate`, failing with `operation_kind::contain`: `load_containment.a package include a caller's own layer refuses as uncontained refuses at its line, though no other layer holds the package` for its include, and `load_containment.a caller's own typed layer ends a package lookup at its refusal of a file or of the package directory, and a mesh missing there is read from the lower layer` for its mesh and auxiliary document. The built-in lookups ending at a refusal: the find outside an include, `load_containment.a find outside an include ends at its answering layer's containment refusal, and no lower layer's directory is named`; the `package://` include, `load_containment.a package include whose only layer finds its package directory linked out of every root refuses as uncontained at its line through load, optional or not`, `load_containment.a package include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line through load, though a lower layer holds the package without the file`, `load_containment.an optional package include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line through load, though a lower layer holds the package without the file` and, with nothing at the package's directory, through expand and load, `load_containment.a package include whose higher layer finds its package directory linked out of every root to an empty directory refuses as uncontained at its line through expand and load, optional or not, and no lower copy is read`; the find-led include, `load_containment.a find-led include whose only layer finds its package directory linked out of every root refuses as uncontained at its line, optional or not`, `load_containment.a find-led include whose higher layer finds its package directory linked out of every root refuses as uncontained at its line, and no lower layer's copy is read`, `load_containment.a find-led include whose higher layer's package directory links out of every root to nothing refuses as uncontained at its line, though a lower layer holds the file` and, over a layer below it that serves only bytes, `load_containment.a find-led include whose path-naming layer finds its package directory linked out of every root to an empty directory refuses as uncontained at its line, though a byte layer ranked below holds the file`; a package directory link to nothing answered by the next layer, `load_containment.a package directory link that names nothing is not found, so the next layer holding the package answers its include, its find-led include and its mesh`; over a ROS layer, both includes, `ros_package_link.a ROS layer whose ament share directory for a package links out of every root to an empty directory refuses a package include and a find-led include as uncontained at their line through expand and load, optional or not, and no lower layer's copy is read`, and a package directory link to nothing, `ros_package_link.a ROS layer whose ament share directory for a package is a link to nothing is not found, so the next layer answers the package include, the find-led include and the mesh`. |
| A relative auxiliary document is read beside the document that reads it, and nowhere else | `yaml_resource_relative.a relative spec with nothing beside the document refuses where a configured root holds the name`, `yaml_resource_relative.a relative spec through a directory with nothing beside the document refuses where a configured root holds it`, `yaml_resource_relative.a relative spec beside the document reads its own copy where a configured root holds another` and `yaml_resource_relative.an absolute spec under a configured root still reads`, held against xacro by the `auxiliary_document_not_beside` agreement verdict of `native_differential`. The absolute spec through a layer's package directory: `load_layer_package.an auxiliary document a find names through a directory layer with no package root loads`. The path element that is not a directory: `yaml_resource.a spelling through a file that is not a directory with no parent element is a missing resource, and no configured root's copy stands in`. The leading `..`: `load_beside_root.an auxiliary document's leading .. landing under a configured root loads, and refuses with none` and `load_containment.an auxiliary document whose leading .. lands under a configured root or a directory layer's root loads, and one landing outside every root refuses as uncontained`. The document under no name: `yaml_resource_unnamed.with no directory given a relative auxiliary document is read nowhere, even where a configured root holds it` and `yaml_resource_unnamed.a document expanded under no name reads an auxiliary document beside the directory its caller gives`. The include that refuses alike: `xacro_include_resolution.a relative include with nothing beside its document refuses though a configured source holds that path` and `xacro_include_served.a sibling the serving layer lacks refuses though a configured source holds that path`. |
| A relative auxiliary document in a byte-served description resolves only once its source has written the file | `yaml_resource.a relative spec in a byte-served document resolves only once its source has written the file`, which asserts both the refusal before the file is written and the text after. |
| A `package://` include filename names a package's file and resolves through the configured sources | The `include_package_filename` row of the divergence manifest, driven as a whole document through both implementations, meios serving the fixture directory as a configured source for that probe alone, and paired under the reviewed standing, beside `xacro_include_identity.an include found through the sources expands the same from any working directory`, which reads its first file through a `package://` filename, and `xacro_include_read.a package include of a link pointing inside its configured root is read through the root`. The escape out of the package: `load_include_options.a climbing spelling with a package refuses as escaping its source root`. The auxiliary-document sentence is carried by the measurement the entry states, the `meios` command line with `--package-path` on one crafted tree; no manifest row compares the auxiliary document, because the document probes read auxiliary documents through a loader that consults no source. The symlink-install tree: `load_package_link.a package include of a merged symlink install loads through its package's own link` and `load_package_link.a find include into another package of a merged symlink install loads through that package's link`; the optional include whose missing target leaves its package through a link, skipped: `load_containment.an optional package include whose missing target leaves its package through a link is skipped, and a required one is a missing include` and `load_containment.an optional package include whose missing target leaves its package through a link out of every root is skipped`. The path looked up as written: `load_package_link.a package include through a linked package directory reads its file, a parent step included`, and the agreement probe `include_package_parent_after_link`, both sides refusing, this side under `unresolved_include`. The link out of the package refusing under `uncontained_asset`: the symlink-install case above, `xacro_include_read.a package include of a link pointing out of its configured root refuses as uncontained` and `xacro_include_read.an optional package include of a link out of its source root refuses`. |
| A find written with a backslash in its package name reads the directory of that name on POSIX, while a `package://` reference refuses such a name on every platform | `load_package_name.a find written with a backslash in its package name reads the directory of that name where a backslash does not separate paths, while its package reference refuses on every platform`, which asserts the written find's rendering and its include on POSIX, its refusal under `unresolved_find` where a backslash separates paths, and the `package://` include's refusal on every platform; the mesh and the auxiliary document: `load_package_name.a mesh whose package URL holds a backslash in its package name is a malformed URL on every host` and `load_package_name.an auxiliary document whose package URL holds a backslash in its package name is malformed, held or computed`. |
| `$(find)` writes a package's directory as its root was configured, and a filename the find leads is read under the package the find located | The linked root: `load_package_anchor.the find command through a linked root renders the root as it was configured`, and at the command line `cli_package_path: the find command through a linked root renders the root as it was configured`. The relative and dotted roots: the `find_relative_root` and `find_dotted_root` agreement verdicts of `native_differential`, each probe handing meios and xacro the same root spelling from the same directory, beside `load_find_spelling.the find command through a relative package root renders the root as it was configured`, `load_package_anchor.a configured root's current-directory elements reach the find command's text` and, at the command line for a package path and a ROS package path, `cli_package_path: a relative package path or ROS package path renders the find command's directory as it was configured`. The ROS layer: `ros_source.a ROS1 crawl through a linked root names its packages where they were crawled`, `cli_package_path: the find command through a linked ROS package path renders the crawled spelling` and `ros_package_install.the find command through a relative or dotted ament prefix renders the prefix as it was configured`; the reading of the real index by nothing, which the entry says. That the lookup, containment and the cycle check go by the absolute directory: `load_find_spelling.a directory root's hit is looked up absolute and carries the root as it was configured`, `ros_prefix.a relative ROS root's and ament prefix's hits are looked up absolute and carry the spelling as configured`, `ros_source.a ROS root's current-directory elements do not reach a located package's name`, `load_find_spelling.a document a find reads under a relative root reads beside itself and is named by its absolute path` and `load_package_anchor.a package-served document reached through an in-root link is keyed by its canonical file`. The filename a find leads: the `include_find_relative_root_elsewhere` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `load_find_spelling.an include the find command leads under a relative or dotted root reads its file` and `ros_package_install.an include the find command leads through a relative ament prefix reads its file from a document outside the working directory`. The package name of dots alone: `xacro_include_find.a find naming its package by dots alone names no package, neither a configured root nor its parent`, held against xacro by the `find_package_name_only_dots` agreement verdict of `native_differential`, beside `load_package_name.an include whose package URL names its package by dots alone names neither a root nor its parent`, `load_package_name.a mesh whose package URL names its package by dots alone is a malformed URL` and `load_package_name.an auxiliary document whose package URL names its package by dots alone is a malformed URL`. The layer serving bytes above the find's layer: `xacro_include_bytes.a memory layer above the directory layer that answers a find serves the file it holds`, `xacro_include_bytes.a memory layer above the directory layer that answers a find leaves a file it does not hold to that directory` and `xacro_include_bytes.a held find reads the directory layer's file under a memory layer above it that holds the file too`, `xacro_include_bytes.a find nested in a span reads the directory layer's file under a memory layer above it that holds the file too`, `xacro_include_bytes.a composed find and a find whose rest climbs leave the file to the find's layer under a memory layer above it`, `load_served_layer.a find-led mesh under a memory layer above the find's layer resolves the directory layer's file` and `load_served_layer.a find-led auxiliary document under a memory layer above the find's layer reads the directory layer's file`, both through a stack with no package root, the mesh's admission by `load_layer_package.a find-led mesh through a directory layer with no package root resolves the layer's file, as does an absolute mesh anywhere under its root` too, through a relative or dotted layer root by `load_layer_package.a find-led mesh through a directory layer configured with a relative or dotted root resolves the layer's file, as its include reads` and the auxiliary document there by `load_layer_package.a find-led auxiliary document through a directory layer configured with a relative root is looked for beside the document that reads it only, and reads through an absolute root`, through a layer or a package root spelled `.` by `load_layer_package.a find-led mesh through a directory layer or a package root spelled as the working directory resolves the file its include reads, and a copy beside the document is read first`, `load_layer_package.a relative mesh text without a leading dot is not led by a root spelled as the working directory`, `load_layer_package.a relative mesh text written with a leading dot is led by a root spelled as the working directory only where it names a package directory holding a manifest` and `load_layer_package.a find-led auxiliary document through a directory layer or a package root spelled as the working directory is looked for beside the document that reads it only`, and at the command line by `cli_package_path: a find-led mesh under a package path spelled as the working directory resolves, as the find's include reads` and `cli_package_path: a mesh text written with a leading dot that names no package directory is not read under a package path spelled as the working directory`, through the ROS layer by `ros_package_link.a find-led mesh through a ROS layer whose package path entry is relative or the working directory resolves the file its include reads`, `ros_package_link.a find-led mesh through a ROS layer whose ament prefix is relative resolves the file the find's directory holds`, `ros_package_link.a relative mesh text a relative ROS package path entry does not lead is not read under the entry`, `ros_package_link.a relative mesh text written with a leading dot that names no package directory is not read under a ROS package path entry spelled as the working directory` and `ros_package_link.a find-led auxiliary document through a ROS layer whose package path entry is relative is looked for beside the document that reads it only, and reads through an absolute entry`, and at the command line by `cli_package_path: a find-led mesh under a relative ROS package path entry resolves, as the find's include reads`, beside `xacro_include_bytes.a memory layer's find composed with text or nested in a span refuses naming the package` for the same spelling rule with the memory layer alone. The notes: `ros_package_link.a find-led include notes once the lower layer that holds the same package path` and `ros_package_link.a find-led include whose rest climbs notes no lower layer`. The mesh a relative root leads: `load_relative_root_reads.a mesh the find writes under a relative root reads under that root from a document outside the working directory`, `load_relative_root_reads.a mesh the find writes under a relative root reads the copy beside the document where one is there`, `load_relative_root_reads.a relative mesh no relative root leads reads beside its document` and `load_relative_root_reads.a relative mesh that exists neither beside its document nor under the root leading it is unresolved`; the command-line paths by the measurement the entry states. The auxiliary document and its remedies: `load_relative_root_reads.an auxiliary document the find writes under a relative root refuses from a document outside the working directory`, `load_relative_root_reads.an auxiliary document the find writes loads when the package root is given absolute` and `load_relative_root_reads.an auxiliary document the find writes under a relative root loads when the document is in the working directory`. The entry that is itself a package, its find written absolute: `ros_package_link.a find-led include and mesh through a ROS_PACKAGE_PATH entry spelled as the working directory, which is itself the package, read the package's files and not same-named files beside the document` and `ros_package_link.a ROS_PACKAGE_PATH entry spelled with a dot element that is itself a package found by its package.xml is named after its name element, and a find under it is absolute`. |
| A source that serves bytes or a zip leaks its scratch tree where an open file cannot be deleted | `io_sources.the scratch tree is removed when the source that owns it dies` and the `scratch_teardown.*` stems, which drive removal stopping at its first error. The platform that will not delete an open file is not one the suite runs on. |
| A narrow window between creating a scratch root and narrowing it | Nothing drives the window itself. Its two ends are carried: `scratch_setup.the candidate loop takes the first free name and exhausts at its bound` and `scratch_setup.a root that could not be narrowed is removed and refused`. |
| Narrowing replaces permission bits, and not every platform decides access that way | `io_sources.the scratch root is reachable by its owner alone`, on the platforms whose access decision *is* a permission bit. Nothing drives an access-control-list platform, which is the claim. |
| The staging-directory guard folds ASCII case, and that fold has run on no case-folding filesystem | `scratch_case_fold.a differently-cased package reaching one file is refused` — which now runs where case folds — and `scratch_alias.a publication onto a vanished entry's file is refused rather than silently taken` for the absence half. The combination of the two is what nothing drives. |
| Creation beneath a resolved temporary directory is not driven through a source | `scratch_unusable.*` drives the outer branch through a source; `scratch_setup.a collision ahead of a permanent creation failure reports the permanent cause` drives the narrower one against the creation step alone. The claim is the seam between them. |
| A byte-backed source resolves the temporary directory once | `scratch_symlinked.a resolution lies under the scratch root it reports when the temporary directory is a symbolic link` and `scratch_symlinked.the reported scratch root resolves the link rather than repeating it`. |
| What has been driven natively, and where | The `install-test` job in the three platform workflows, which builds the consumer under `tests/integration/consumer` against an installed package and runs it directly. The sentence about the resolution being observed on one platform only is carried by nothing, and says so. |
| Whether a held-open replacement succeeds is a platform fact, measured on POSIX only | `scratch_publish.a replacement with the destination held open is measured, not assumed` — it asserts whichever branch its host takes, which is why no native refusal value exists. |
| Whether containment over-refuses on Windows is unmeasured | Nothing, on any platform. A case would hand the containment check a candidate differing from its root only in case, or in short form, and assert the verdict. |
| On Windows, the second open of a reparse point that is not a link runs in no test | **Nothing.** `text_reader_reparse.a file compressed behind a reparse point reads its content under a root` would carry it, and it skips on the `windows-2022` runner. |
| The bundle checks where it writes, not what it copies | `bundle_writer_pkg.a destination escaping the bundle root is rejected with no write`, `bundle_writer_pkg.a relative output root writes under itself and still refuses an escape` and `load_containment.a bundle destination escaping the output directory refuses as uncontained, and one inside it names a path under it`. That the writer does not judge the files it copies again is carried by nothing, and that is the claim. |
| A file that a mesh names by a relative path is left out of a bundle where the mesh is not referenced through a package | `bundle_closure.a file a relative mesh names by a relative path is reported and not bundled, where a package reference bundles both`, for a relative path below the document and one climbing above it. The exit code of `bundle` and `deps` is carried by `cli_exit_rule: deps and bundle over a mesh whose material library does not resolve exit 1 and say why`, which skips where the OBJ scanner is not built. The absolute and `file://` forms and the place of an image were measured with the tool while this page was written and are pinned by nothing. |
| A bundle of a document served as bytes can name a directory differently on every run | **Nothing.** A case would bundle one served document twice and compare the two directory names. |
| On Windows, `$(find)`, `$(dirname)` and `abs_filename` throw where the active code page cannot spell the directory they write | **Nothing.** The cases in `flatten_rebased` that use such a directory name the mesh by a relative path or a package reference. |
| An archive holding a symbolic link is refused whole | `zip_source_hostile.a hostile archive is refused whole at open, naming the entry`, whose rows hold a link stored as one and a link declared by an archive of a DOS host, and `zip_source_hostile.one hostile entry refuses the archive wherever it stands and whichever package holds it`. That archives of public repositories hold links is an observation and carried by nothing. |
| A refused archive, or a damaged package in one, is not replaced by a lower layer's copy | `zip_source_stack.a refused archive refuses every load above a directory layer that holds the package complete`, `zip_source_hostile.a hostile archive refuses the load above a complete copy of the package` and `zip_source_damage.one damaged entry no document names refuses its package above a complete copy, and leaves nothing on disk`. |
| On Windows an unpacked path can pass the length the system allows, and its package then refuses | `zip_source_accepted.two names that differ past their first 511 bytes are two files` asks the disk first whether it takes such a name and asserts the outcome that goes with its answer, the files served or the package refused; which one a platform gave is not kept. The refusal's own code and cause: `zip_source_damage.a package that cannot be written is refused with the system's cause and not as damage`. The over-long package name is carried by nothing. |
| An archive opened from a file stays open while its source lives, which on Windows can keep it from being replaced | **Nothing.** A case would open a source, rename another file over its archive, and assert what each platform answers. |
| By manifest, a file inside two nested packages is unpacked for each | That one below a package at the root is listed: `zip_source_manifest.a manifest below a package makes no package, except below one at the archive's root`. The bytes on disk are carried by nothing. |
| Two names that differ only in Unicode normalization are served or refused as the temporary disk keeps them | `zip_source_folding.two names a disk takes for one refuse their package there and are two elsewhere`, which asks the disk first and asserts the outcome that goes with its answer, for the two spellings of one letter and for the two cases of a letter outside ASCII. Two packages of such names are carried by nothing. |
| On Windows a reference passes through the code page before it is compared with an entry's name | **Nothing.** A case would name an entry outside the code page from a document and assert the miss. |
| A location that names an entry of an archive is a name to show, and opens no file | `zip_source_display_records.every location of a model from a zip names the entry, and its assets are files to open` and `zip_source_display.each record of a load from a zip names the archive, the entry and the line`. The difference from a directory's: `zip_source_equivalence.a description gives equal records from a directory and from its zip, in every layout`, which compares file and line; the moved column is carried by nothing. |
| A piece you drive yourself without the sources shows the path it was given | `zip_source_display_direct.a manifest builder a caller drives names the entries, and a writer handed a path alone names that path`, for `package_writer`. The others are carried by nothing. |
| A bundle whose file names hold a colon does not open again from its zip | The two halves apart: the `colon` row of `zip_source_hostile.a hostile archive is refused whole at open, naming the entry`, and `zip_writer.an entry name with a colon past its first two bytes is written as spelled`. |
| By manifest, a `../` from one package into another follows the packages' names, not the archive's folders | `zip_source_tree.a zip's tree answers for a path from the archive's names, stepping between packages`, by folder. That packages by manifest lie under the names their manifests give: `zip_source_manifest.a folder with a manifest is a package of the name it gives, at any depth`. |

### Diagnostics

| Claim | Carried by |
|---|---|
| A successful `load_urdf()` does not mean a clean load | `load_report.a successful load returns every diagnostic the document raised, not the first`, `model_diag.a document that said nothing wrong claims everything`, and the duplicate-material exception by `urdf_profile`'s `duplicate_material_name` row. |
| Two of the five policies leave their claim standing under `skip` | Half carried: `load_report.a document the reader could not read whole still reports a valid topology` pins the topology half. The evaluation half — `parsed` surviving a span left verbatim — is asserted by no case; `eval_policy.a leading python-only span is left verbatim under skip and warn` drives the span but not the claim. |
| Nothing is printed unless you ask | `silent_default.a default load writes nothing to cerr or cout`, and `model_diag.default log_sink is a silent no-op on both overloads`. |

### Modeling gaps

| Claim | Carried by |
|---|---|
| Extensions are carried as element trees, not interpreted | `urdf_vocabulary.each recognized extension block is delivered as an extension and warns nothing`, `urdf_material.the three robot-level blocks are delivered in document order and none is dropped`, and `urdf_extension.*` over the anchors, the order and what is dropped with a warning. The shape of a captured tree is carried by `xml_namespace.*`, and the write-back by `bundle_extension.*`. The first value of an inline material's attribute: `urdf_extension.an inline material written again with another attribute value keeps the first and names the second`. **Nothing** for a block whose own `xmlns` names a xacro or the `xmlns` namespace: it was measured on one document of each, and no case drives it. The carriage return: `bundle_extension.a carriage return in extension text survives a write and a second load`; that a xacro document's becomes a line feed was measured on one document through both implementations, and no case holds it. |
| For xacro input, an extension's location names a line of the expanded text | `urdf_extension.an extension of a xacro document is located in the expanded text of the top-level file`, which also pins that an included file's content names the top-level document and that an `unknown_element` warning beside it names the same line. |
| Asset references inside extensions are neither collected nor rewritten by `bundle` | `bundle_extension.a folder bundle keeps every extension and leaves the assets they name alone`, whose `<gazebo>` block names a file that exists in the package and is absent from the manifest. |
| The SDF reader refuses second parents that close no loop, and joints with two axes or a screw | The `joint_second_parent.sdf`, `joint_universal.sdf`, `joint_revolute2.sdf`, `joint_gearbox.sdf` and `joint_screw.sdf` rows of `tests/golden/sdf/profile.cases`, driven by `sdf_profile.a refusing row gives an error with its code at a line, and the sink no call`, beside `sdf_joint_graph.a second parent of a link is refused at the later joint`, `sdf_loop.a second parent is refused where no link leads to all others` and `sdf_joint.a type of joint that no record holds is refused by its name, and nothing in it is reported`. |
| Joints that follow each other in a ring arrive as written | For SDF `sdf_mimic.joints that follow each other arrive as written`, and for the joint that follows itself `sdf_mimic_fault.a joint that follows itself is refused at the attribute` and `urdf_identity.a mimic naming an undeclared joint or its own joint is refused`. **Nothing** for a ring in URDF, which was measured on one document of two joints. |
| The pose of an SDF sensor arrives as text, and is not moved with the rest of its link | `sdf_pose.the pose of a sensor or of an unmodeled element is delivered and not judged`, and `sdf_re_express.a pose that arrives as text is placed through the frame record of the link`, which composes the two and compares with a visual written at the same place. |
| `flatten` and `bundle` refuse a floating root and a joint that URDF cannot hold, though a sink receives both | The refusals of a floating root: `bundle_writer_joint.a model with a floating root is not flattened, wherever the root stands`, `bundle_writer_joint.a model with a floating root is not flattened with its sources either`, `bundle_writer_joint.each floating root is refused in the order of the model`, `bundle_writer_joint.a model with floating roots is not bundled, and no folder is made` and `zip_writer.bundle_to_zip refuses a model with floating roots and writes no archive`. Those of a joint: `bundle_writer_joint.a ball joint keeps the code and the words of its refusal`, `bundle_writer_joint.a spring is refused, by its stiffness or its reference alone`, `bundle_writer_joint.a sprung joint is not bundled, and no folder is made`, `bundle_writer_joint.a bound that is not finite is refused by its name` and `bundle_writer_joint.a continuous joint is refused where only some of its bounds are missing`. What a sink receives: `sdf_floating_root_sink.the floating roots come after the extensions and before the end`, `sdf_joint_content.a ball joint arrives whole, and the sensor in it beside it`, `sdf_dynamics.each term of the dynamics arrives alone, and the others are zero` and `sdf_limit.a bound that is not written is infinite and says so`. The writers are driven over models built in the test. **Nothing** takes an SDF document through a load to the writers. |
| Nothing converts between SDF and URDF, and xacro in an SDF document is not expanded | For the two verbs `cli_sdf: flatten and bundle refuse every SDF document and leave nothing behind`. For xacro `sdf_vocabulary.content xacro should have expanded is unknown` and `cli_sdf: an SDF document that declares the namespace of xacro is not expanded`. **Nothing** for what the library writes of a model from SDF, which was tried on one model that a joint holds to the world, or for the absence of a writer of SDF. |
| The names of SDF visuals and collisions are checked and then lost | The check: `sdf_name.an absent, an empty and a blank name refuse at the element`, `sdf_name.a name used twice among siblings of one kind refuses at the second one` and `sdf_name.a name the format reserves refuses at the element`. **Nothing** for the loss, which is the absence of a member. |
| An SDF extension of `<sdf>` cannot be told from one of its `<model>` | `sdf_anchor.content of the document and of the model belongs to the robot`, which pins one anchor for three pieces of each. |
| An unreadable `<axis>` on a `fixed` or `floating` joint leaves a zero vector | `urdf_axis.a zero axis on a fixed joint loads clean through the whole entry point`, against `urdf_axis.a zero axis on a turning joint loads with one warning at a real location` and `urdf_axis.every joint kind that uses its axis loads a zero one with one warning`. |
| An inertia tensor is checked for admissibility, never for plausibility | `urdf_inertia.*` — six cases over the tensor rules, including `a real tensor sits orders of magnitude inside the boundary`. That plausibility is unchecked is the absence those six leave. |
| A repeated element is silently ignored | **Nothing** for the silence: the published rule table carries no row for it, because a row states a diagnostic and this raises none, and no case asserts the silent acceptance either. The warning for what it holds, and that none of it is delivered: a foreign element and a block in a second `<axis>` and a foreign element in a passed-over shape by `urdf_extension.foreign content of a repeated element the reader ignores is named with its line and not delivered`, a foreign attribute by `urdf_extension.a foreign attribute on or inside a repeated element is named at its value and not delivered`, a second `<origin>`, `<material>`, `<color>` and `<mass>` and a passed-over `<mesh>` by `urdf_extension.foreign content of any repeated element or passed-over shape is named once and not delivered`, and the usual warnings by `urdf_extension.xacro, unknown and unbound content of an ignored element keeps its own warning`. |
| An empty fixed-length numeric attribute is silently accepted | **Nothing**, for the same reason. The wrong-*count* half is carried by `urdf_fields.a non-finite value is refused under a code rather than under none` and the profile table's own rows; the empty case is not. |
| Under a permissive setting a partially-valid element is lost whole | `profile_permissive.a visual whose origin the reader refuses is dropped whole` and `urdf_fields.a required part that is missing drops its containing element at every setting`. |
| `load_urdf_into` stages the model before it pushes | `load_into.a failed load leaves every counter on the sink at zero`, `load_into.an unopenable path leaves the sink untouched too`, `load_into.the success summary agrees with the entry point it delegates to`. |
| The Python evaluator runs a restricted subset with false refusals | `eval_python_refusal.a scope-bound name spelled format is refused all the same`, `eval_python_refusal.an expression reaching past arithmetic refuses under a named rule`, the `eval_python_abuse.*` stem, `eval_python_refusal.map is bound bare and a map object fails only where Python fails it`, `eval_python_refusal.vars is bound nowhere and bare type stays withheld`, `eval_python_refusal.python.type answers the type of one argument and refuses any other arity`, `eval_python_refusal.python.type refuses the type of a class, which is the metaclass`, `eval_python_refusal.a property walking a generator's frame to the evaluator's own globals refuses with its line`, `eval_python_refusal.an attribute reaching a frame, code object, traceback, generator or coroutine refuses by its name`, `eval_python_refusal.a name or a mapping key spelled with a frame attribute's prefix still reads` and `eval_python_refusal.the unrestricted class still reads a generator's frame`. |
| The Python evaluator renders `sum` | `eval_python_scope.a name read inside a generator expression reads the property`, which pins `l9` for the generator sum, and `eval_python_refusal.the allowlisted names a description actually uses still evaluate`, which pins `sum(range(4))` and `abs(-3.5)`. xacro's refusal is the `upstream` column of the `sum_not_a_reference_global` row of the divergence manifest, driven as a whole document through both implementations, whose other column is the built-in evaluator's refusal. |
| The Python backend has no bound on resource exhaustion | **Nothing** for what an expression spends — there is no bound to drive. The depth of an auxiliary document is carried: the three `eval_python_yaml` cases the depth bound's own row names. The contrast is carried: `native_ceilings.*` and `native_limits.*` drive the built-in evaluator's eleven, and `xacro_depth.*` and `xacro_budget.*` the expansion three. |
| Python xacro expressions are recovered by literal re-parsing | `eval_python_container.an authored literal-shaped property value stays a string under subscript`, `eval_python_container.a frozenset is refused rather than emitted as a container it is not`, and the `eval_python_container_table` stem. The values the seam carries besides a literal: the non-finite real, `eval_python_container.a container holding non-finite reals crosses a property as a container`, `eval_python_container.a real literal too large for a double reads as infinity inside a Python expression and renders as one`, `eval_python_container.a condition over a non-finite real takes its body`, `eval_python_container.a property bound to a non-finite real is taken by a condition and compares as a real` and `eval_python_container.a macro parameter passed a non-finite real is taken by a condition`; the null, `eval_python_container.a null result renders None and reports nothing` and `eval_python_container.a null bound to a lazy property stays null`; the set, `eval_python_container.a set bound to a property answers a membership test`, `eval_python_container.a macro parameter passed a set answers a membership test`, `eval_python_container.an empty set crosses as an empty set` and `eval_python_container.a set writes its display and keeps the kinds of its elements`. |

### Expression evaluation

| Claim | Carried by |
|---|---|
| Thirty-four measured differences | The thirty-four rows of `tests/golden/oracle/differential_divergences.cases`, driven in both directions by `native_differential`. The count on the page and the row count of that file are the same number and are meant to be compared. The twenty kept by decision are the rows the entry names; nineteen are paired under the reviewed standing in `tests/unit/grammar_construct_pairs.h`, `grammar_construct_lexical.h` or `grammar_construct_sites.h`, and the `attribute_value_raw_less_than` row, whose construct is none of the grammar's, carries no pairing. The span spelling holding a `#`: `xacro_span_comment.a brace inside a comment closes the span the comment sits in`, `xacro_span_comment.a newline ends a comment and the span runs on to its own closing brace` and `xacro_span_comment.the core evaluator renders a span a comment's brace closes, and the text after the brace follows it`, and under `meios::eval-python` `eval_python.a single-quoted brace inside a comment closes the span and the rest renders as text`. The alias inside the node it names is the `div_self_reference` row, and its located refusal through `xacro.load_yaml` is pinned by `native_load_yaml.an alias inside the node it names refuses at the line of the expression that loads it`, beside `native_yaml_alias.an alias to an anchor that is not yet complete refuses by name` at the reader; the reused anchor by `native_load_yaml.an anchor reused by an alias outside the node it names loads as the value it holds`, its bound on depth by `native_yaml_depth.a chain of anchors loads at the depth bound and refuses one level past it` and its bound on alias expansion by `native_yaml_alias.the alias ceiling admits the level below the one it refuses`. The colliding member names are checked against the committed measurement `tests/golden/oracle/collisions.cases` by `native_member_collision.the refusing member set is the measured one, name for name` and `native_member_collision.every measured collision refuses as a member and reads as a subscript`, and their refusal for want of a text form by `xacro_text_form.a mapping operation named without a call has no text form`. |
| Twenty-two measured differences of the grammar record, eight not yet closed | The twenty-two entries of `differential::grammar_document_probes` in `tests/integration/grammar_document_probes.h`, listed at the same positions in `tests/tools/oracle/grammar_probes.py`, each a row of `tests/golden/oracle/differential_divergences.cases` driven in both directions by `native_differential.the divergence manifest matches the measured divergences and no others`. The count on the page and the length of that table are the same number. The fourteen reviewed among them are the rows whose pairings carry `standing::deliberate` in `tests/unit/grammar_construct_pairs.h`, `grammar_construct_lexical.h` and `grammar_construct_sites.h`, and the eight not yet closed are the rest. The arguments, ordered roots, working directory, relative root and document opened inside a probe's tree are the `args`, `roots`, `in_stage`, `relative_root` and `tree_document` members of `differential::document_probe`, mirrored by `GRAMMAR_PROBE_ARGUMENTS`, `GRAMMAR_PROBE_ROOTS`, `GRAMMAR_PROBES_IN_STAGE`, `RELATIVE_ROOT_PROBES` and `TREE_DOCUMENT_PROBES`, and the fixed environment is the `ENVIRONMENT` and `ENVIRONMENT_MODIFICATION` of `native_differential` in `tests/cmake/integration_tests.cmake`, set alike by `probe_environment()`. The comment comparison is the `keeps_comments` member of `differential::document_probe` and `differential::comments_and_instructions` in `tests/integration/differential_document.h`. The probe rendered without the package index is `GRAMMAR_PROBES_WITHOUT_PACKAGE_INDEX`, taken off the import path by `without_package_index()` in `tests/tools/oracle/grammar_probes.py`. The warning sentence is carried by `xacro_property.an attribute outside a property's attribute list warns at the property`. |
| Each construct of the pinned xacro grammar paired with what measures it, or with the evidence that no document reaches it | `grammar_constructs.every construct the derived enumeration lists is paired, and by its scope` and `grammar_constructs.every pairing names a construct the record lists and a carrier its record holds`, over `grammar::element_pairings` in `tests/unit/grammar_construct_pairs.h`, `grammar::lexical_pairings` in `tests/unit/grammar_construct_lexical.h` and `grammar::site_pairings` in `tests/unit/grammar_construct_sites.h`, held against `tests/golden/oracle/grammar_constructs.cases` in both directions. Each standing is checked against the record its keys name: an agreeing construct points only at an agreement probe, a corpus document, a generated case with no reviewed row, an expression case with no reviewed row or a unit case of the named stem's own sources, and a recorded difference at a row of `differential_divergences.cases` or `generated_divergences.cases` whose column for meios reads `REFUSED` exactly where the standing says it refuses, and a reviewed difference, `standing::deliberate`, at a row the divergence manifest holds, whatever its columns read; `grammar_constructs.a deliberate pairing holds only where the manifest keeps its row` pins that last arm. The counts on the page are each construct's least settled standing across its pairings, counted from the three tables, a pairing standing open outranking one that refuses, either outranking a deliberate one, and that outranking agreement. The five unreached sites are paired with their evidence in `grammar::unreached_sites`, standing open, and no other pairing names them. The warning sentences are carried by the `xacro_property` and `xacro_include_read` cases tagged `[warning]`, the warning for an attribute an element does not use by `xacro_property.an attribute outside a property's attribute list warns at the property`, and the claims a load keeps beside it by `load_report.a load keeps every claim beside the warning for an attribute a xacro element does not read`; by the `macro_name_with_xacro_prefix` agreement probe beside `xacro_macro_redeclared.a macro name opening with the xacro prefix warns and defines the rest of the name`; by the `include_glob_matching_nothing` agreement probe beside `xacro_include_glob_miss.a pattern matching nothing warns at the include and includes nothing`; and by the `property_shadows_pi` and `property_removes_builtin` agreement probes beside the `xacro_property` cases that pin the two warnings for the built-in names. |
| On Linux no generated case differs from the pinned xacro, and a host that reduces a parent step holds one reviewed row | `generated_differential.every generated case agrees with the pinned reference or is a reviewed divergence` over `tests/golden/oracle/generated_divergences.cases`, which holds its header and the `include_102` row marked for a reducing host, beside `generated_differential.every reviewed generated divergence still disagrees as recorded` and `generated_differential.the record holds the committed count in every family`; on Linux the marked row is set aside before either case reads the record. The row's Windows verdicts and `include_161`'s agreement there by nothing measured on a Windows host, as the entry says. |
| A block argument's contents take effect where the caller wrote them | The `block_property_never_inserted`, `block_global_call_never_inserted`, `block_emitting_call_never_inserted`, `block_include_never_inserted`, `block_unbound_never_inserted` and `block_unbound_discarded` agreement verdicts of `native_differential`, each a minimized document loaded here and compared whole against a fresh xacro render, beside `xacro_block.a property written inside a block the macro never inserts takes effect at the call site` and `xacro_block.a block argument naming an unbound property fails the load where the macro discards it`. The include sentence is carried by `block_include_never_inserted`, one of the six. The insertion walked again in the inserting scope is held against xacro by the `block_evaluated_where_inserted`, `block_inserted_twice_evaluated_each_time`, `block_reads_inserting_scope`, `block_wrapper_attribute_evaluated` and `block_parameter_seen_by_nested_call` agreement verdicts. |
| An argument is read only through the substitution commands | Thirty-five of the agreement verdicts of `native_differential`: thirty-two minimized binding documents, three of them driven again with a caller argument, each loaded as a consumer loads it and compared whole against a fresh xacro render, a refusal by both agreeing only where meios's diagnostic code is the one the cause xacro raised maps to. Beside them `xacro_property.the minimized binding documents render each name by its property, argument and parameter precedence`, `xacro_property.a read of an argument other than through the argument command refuses and names it`, `xacro_arg_domain.an argument read by its bare name refuses and names the argument command`, `xacro_arg_domain.a conditional testing an argument by its bare name refuses and names the argument command`, `xacro_arg_domain.a bare name computing on an argument refuses as the plain read does`, `xacro_arg_domain.a dotted read whose head is an argument refuses and names the argument command`, `load_arg_domain.a property default binds over an argument of the same name`, `load_arg_domain.a property default binds over a caller argument of the same name` and `load_arg_domain.a property defaulting to its argument reads the caller's value`. The python evaluator's refusal is carried by `eval_python.an argument read by its bare name refuses and names the argument command`, and on an interpreter that attaches no name to the error by `eval_python_argument.the argument hint is read from the error itself, whether or not the interpreter names the unbound name`. The one-word sentence is carried by the `argument_command_second_word`, `argument_command_second_word_bound`, `argument_command_expression_name` and `argument_command_expression_words` agreement verdicts, beside `xacro_subst_command.substitution command dispatch resolves find, arg, eval and dirname`. The sentences on the other commands are carried by the seven `command_` agreement verdicts and the `xacro_command_body` cases over the same documents. The `$(eval)` sentences are carried by twelve of the fifteen `eval_` agreement verdicts beside them, by the `xacro_eval_command` cases over the same documents, by `load_arg_domain.the evaluation command reads a caller's argument`, and under the python evaluator by the `eval_python_argument` cases. An argument's integer wider than 64 bits is carried by `xacro_eval_command.the evaluation command reads an argument's integer wider than 64 bits`. The constants and the real beyond the double range are carried by the `eval_command_constants` agreement verdict and `xacro_eval_command.the evaluation command reads an argument's real beyond the double range as infinity`, and the one form that refuses here by `xacro_text_form.a function the evaluation command binds, read without a call, has no text form`. The corpus sentence was measured when the change was made, by flattening each of the sixteen documents pinned then before and after it; the corpus arm of `native_differential` compares each against a fresh xacro render on every run, so a later change to their output surfaces there as a disagreement. |
| An argument declared without a default is a required argument | The `argument_without_default` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_arg_declaration.a declaration without a default is a required argument whose unsupplied use refuses naming it`, which pins the code, the line and the message, and `xacro_arg_declaration.a required argument renders where a caller supplies it or nothing uses it`. |
| A condition written as a real number is read by its truth | The `conditional_real_one` row of the divergence manifest, driven as a whole document through both implementations, beside `native_boolean_value.a finite real spelling reads by whether it is nonzero` and `xacro_condition.a zero real takes an unless branch and an empty produced text refuses`. |
| An include's `optional` attribute is evaluated before it is read | The `include_optional_from_expression` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_read.optional is read by the boolean rule once evaluated` and, for the note, `xacro_include_read.an optional include of a missing file includes nothing and notes it at the include`. |
| A missing include inside a file that an optional include read refuses here | The `include_optional_nested_missing` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_read.an include missing inside a file an optional include read refuses`. The files `optional` skips: `xacro_include_read.an optional include of a missing file includes nothing and notes it at the include`, `xacro_include_read.an optional include of a directory includes nothing and notes it` and `xacro_include_read.an optional include of a file this process may not read is skipped`. |
| An `xacro:attribute` whose parent the output drops sets its attribute on the element that parent's content lands in | The `attribute_under_conditional`, `attribute_under_macro_body`, `attribute_under_included_root` and `attribute_under_block_wrapper` rows of the divergence manifest, each driven as a whole document through both implementations, beside `xacro_attribute_place.an attribute under a conditional is placed on the element the conditional's content lands in`, `xacro_attribute_place.an attribute under a macro's body is placed on the element holding the call`, `xacro_attribute_place.an attribute under an included root is placed on the element holding the include` and `xacro_attribute_place.an attribute under a block's wrapper is placed where the block's content is inserted`, each asserting the one located note. The block property's body: `xacro_attribute_place.an attribute under a block property's body is placed where the property is inserted`, and xacro's loss of it by the measurement the entry states. The call's arguments: `xacro_attribute_place.an attribute among a call's arguments sets nothing and says so`. The overwrite: `xacro_attribute_place.xacro:attribute overwrites a value its element already holds`. |
| An `xacro:attribute` value that is not text is written as its text | The `attribute_value_not_text` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_attribute_place.xacro:attribute evaluates its name and its value as text`. The real, boolean, list and mapping values are carried by the measurement the entry states. |
| A non-text mapping key loads and no subscript reads it | The `non_text_mapping_key` row of the divergence manifest, driven as a whole document through both implementations, plus `native_yaml.a key is read in any of the scalar kinds a document can write`; the forms that give the key back and the look-ups that refuse, `native_yaml.a key that is not text is listed and found, and no look-up in the mapping takes it`; the key outside 64 bits by `native_yaml_nonfinite.an integer outside 64 bits as a mapping key is refused`. The empty-scalar sentence beside it: `native_yaml_empty_key.an explicit empty key reads as the null key beside the other keys`, `native_yaml_empty_key.an explicit empty key, a tilde key and an explicit tilde key read alike`, `native_yaml_empty_key.an explicit empty key reads in flow, valueless, repeated and nested forms` and `native_yaml_empty_key.a mapping written in key position still refuses as a mapping key`, held against xacro by the `yaml_empty_scalar_key` agreement verdict of `native_differential`. The value with no key: `native_yaml_empty_key.a value with no key refuses at its position while an explicit empty key still reads`, held against xacro by the `yaml_value_without_key` agreement verdict of `native_differential`; in the wider encodings, `native_yaml_empty_key.a value with no key refuses at its position in a UTF-16 or UTF-32 document` and `native_yaml_empty_key.an explicit empty key reads as the null key in a UTF-16 or UTF-32 document`; with a doubled mark, `native_yaml_empty_key.a second UTF-8 byte-order mark is read as the first key's text, so a value with no key after it refuses`, beside `native_yaml_empty_key.a UTF-8 document reads alike with one byte-order mark and with none` and `native_yaml_empty_key.a zero byte right after a UTF-8 byte-order mark is read as UTF-8 text, never as UTF-16`; the ill-formed units, `native_yaml_empty_key.an unpaired surrogate or an out-of-range unit reads as U+FFFD and keeps the unit after it, as its UTF-8 spelling reads` and `native_yaml_empty_key.ill-formed UTF-8 reads as U+FFFD for each maximal subpart, as the same text in UTF-16 reads`; the cut-short final unit, `native_yaml_empty_key.a final UTF-16 or UTF-32 unit cut short reads as U+FFFD, as a truncated UTF-8 sequence reads, marked or unmarked`; the control characters, `native_yaml_empty_key.a C0 control character refuses as a document that does not parse, with the same message in every encoding` and `native_yaml_empty_key.DEL, a C1 control other than next line, U+FFFE and U+FFFF refuse as a document that does not parse, with the same message in every encoding` beside `native_yaml_empty_key.tab, line feed and carriage return read in every encoding`; next line, `native_yaml_empty_key.next line reads as a line break wherever a line feed reads, in every encoding` and `native_yaml_empty_key.the next line escapes write the character itself, as the no-break space escape does, and a refused character after a raw next line is named on the next line`; the unmarked encodings, `native_yaml_empty_key.an unmarked document whose second character is not narrow is read as UTF-8, so a zero byte in it refuses, while genuine unmarked UTF-16 and UTF-32 documents read`. |
| `$(dirname)` renders the absolute directory of the document it is evaluated in, the calling document's inside a macro body | The `dirname_command` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `xacro_include_identity.the directory command names the located directory of the file it is written in`, which pins the value inside a package include and a beside include and at the top, from two working directories, `xacro_dirname_command.the directory command names the absolute directory of a document named by a bare file name`, `xacro_dirname_command.the directory command names the parent of a document named by an absolute path` and `xacro_dirname_command.the directory command refuses in a document expanded without a file name`. The folded `.` and `..` elements: `xacro_dirname_command.the directory command names the normalized directory of a document named by a relative path with dot or parent elements` and `xacro_dirname_command.the directory command names the normalized directory of a document named by an absolute path with parent elements`; the spelling through a link: nothing, since the fold reads no file. The macro-body value: `xacro_dirname_command.the directory command in a macro body defined in an included file names the calling document's directory`; the linked-directory value by the measurement the entry states. |
| A located path is written with generic separators | The assertions in `xacro_subst_command` that compose an expected path in the generic spelling, and `xacro_arg.a nested arg default resolves at declaration`, which is where the last native spelling was found. No manifest row is possible, and the entry says why. |
| Four string operations work over bytes | Measured through both implementations over multi-byte text while this page was swept: the four operations agree, so there is no divergence for a row to carry. `native_string.membership against a string haystack tests substring containment` and `native_split.the named split yields the fields between separators, the empty ones included` carry meios's behavior. The operations that read code points: `native_string_ops.two strings order by their code points, in a chain too`, `native_split_forms.the whitespace split reads every space Python's isspace() holds, beyond ASCII` and `native_format_operator.s writes the text a substitution writes, its width and precision counting code points`, `native_builtin.len counts characters, elements and entries`, `native_builtin.list gives the characters, the elements or the keys of its argument` and `native_text_member.replace of an empty text inserts at every character boundary`. |
| A chain of properties, each reading the next, renders at any length the load's ceilings admit; xacro refuses one longer than one hundred and sixty-five | The `property_chain_deeper_than_depth_ceiling` and `property_chain_arithmetic_deep` agreement verdicts of `native_differential`, each a whole document compared against a fresh xacro render, beside `xacro_deferred.a bare chain of 164 deferred properties renders, defined forward and backward, and so does one of 2 000`, `xacro_deferred.an arithmetic and a parenthesized chain of 164 deferred properties render`, `native_span_depth.a chain of deferred reads renders past the levels the depth ceiling admits nested`, `native_span_depth.a chain resolved on demand charges every counter but steps as one pass would` and `native_span_depth.a chain of 2 000 deferred reads refuses as exhausted under a lowered step ceiling, and renders under the default`, and the Python backend's by `eval_python_scope.a bare and an arithmetic chain of 164 render under the python backend`, `eval_python_scope.a deferred chain read by the backend renders past the levels the shared ceiling admits nested` and `eval_python_scope.a chain of 2 000 under a lowered step ceiling refuses as exhausted under the python backend`. xacro's refusal of one hundred and sixty-six was measured while this page was written and is carried by nothing. |
| An integer of more than 4300 digits arising inside an expression refuses here; xacro computes it | The `integer_intermediate_past_digit_ceiling` row of the divergence manifest, driven as a whole document through both implementations, beside `native_ceilings.an integer past its digit ceiling is a crossed ceiling wherever an expression computes it`, which pins the exhausted refusal of the intermediate shapes and of a power past the ceiling, `native_ceilings.each new ceiling is terminal under every evaluation policy`, which pins it terminal under every policy, and `native_bitwise.a left shift past the digit ceiling halts before its work, and one just past it on its result`, which pins the shifted shape. The prefixed literal's refusal is pinned by `native_prefixed_literal.a prefixed literal whose value is past the digit ceiling refuses`. xacro's renders of the other four shapes and of the prefixed literal, and its refusal of a result that long written as text, were measured while this page was written and are carried by nothing. |
| A `%` field longer than the produced-string ceiling refuses here; xacro builds it | `native_format_real.a field is charged against the string-length ceiling before it is built`, `native_format_operator.an integer, string or character field is charged before it is built` and `native_format_arguments.a star width is charged against the string-length ceiling before its field is built`, which pin the refusal before the field is built. xacro's two-million-character renders were measured while this page was written and are carried by nothing. |
| An imaginary literal refuses here as unsupported; xacro renders it | The `number_literal_imaginary` row of the divergence manifest, driven as a whole document through both implementations, beside `native_number_literal.an imaginary literal refuses as unsupported, naming a complex number`, which pins the refusal of seven spellings, and `native_number_literal.a lenient policy leaves an imaginary literal's span as written`, which pins the span kept under `skip` and `warn`. xacro's render of `${1.5j}` was measured while this page was written and is carried by nothing; the `meios::eval-python` renders of `${str(7j)}` and of a complex magnitude by `eval_python.an imaginary literal renders under the python evaluator where its result has a text form`. |
| The built-in evaluator leaves the constructs whose meaning only Python gives to `meios::eval-python` | `native_expression.a construct outside the measured surface refuses by name`, which also pins a generator expression's refusal by name and a string slice's, `native_constants.a name either namespace holds that the built-in evaluator does not call is left to the python evaluator`, `native_string_literal.a backslash in either quote style refuses as left to eval-python`, `native_null.an identity test against anything but None is left to the python evaluator`, `native_format_operator.a sequence or mapping under s writes its text, and a string under r or a is left to eval-python`, `native_format_arguments.r or a of a string and a tuple outside the operand of percent are left to eval-python`, `xacro_text_form.a called mapping operation that is not a view is left to eval-python`, `xacro_text_form.a called mapping view refuses without naming eval-python`, `native_builtin.every other function and the python spellings keep refusing by name`, `native_text_member.every other member of a string and the uncalled spellings keep refusing by name`, `native_expression_constructor.every constructor argument shape but the keyword one refuses naming what it met`, `native_bitwise.the union of two mappings is left to Python` and `native_number_literal.an imaginary literal refuses as unsupported, naming a complex number`, beside the `div_dict_pair_sequence`, `div_dict_mixed_arguments`, `sum_not_a_reference_global` and `number_literal_imaginary` rows of the divergence manifest, each driven as a whole document through both implementations. That `meios::eval-python` renders each construct is carried by the cases of `tests/unit/eval_python_python_only_test.cpp`, registered under the `eval_python` stem, among them `eval_python.a comprehension, a generator expression and a lambda render under the python evaluator`, and its refusal of a mapping's view by `eval_python_container.a dict view is refused without dumping the configuration it would have rendered`; xacro's renders were measured while this page was written. The refusals of the comprehension forms are carried by `native_comprehension_refusal.each comprehension form the built-in evaluator leaves unread refuses by its own name`, `native_comprehension_refusal.an unread comprehension form refuses before anything is evaluated, in a branch not taken too`, `native_comprehension_refusal.a set or mapping comprehension refuses by name` and `native_comprehension_refusal.a lexical failure, a lambda and a tuple beside a comprehension keep their own refusals`; that three malformed spellings refuse as unsupported by the measurement the entry states. The refusals of a generator expression, of `lambda` and of the raw, triple-quoted and side-by-side literals are carried by `native_python_only_construct.a generator expression refuses as unsupported and suggests eval-python`, `native_python_only_construct.a lambda refuses as unsupported and suggests eval-python`, `native_python_only_construct.a raw string literal refuses as unsupported and suggests eval-python`, `native_python_only_construct.a triple-quoted literal refuses as unsupported and suggests eval-python` and `native_python_only_construct.string literals written side by side refuse as unsupported and suggest eval-python`, the span each leaves under `skip` and `warn` by `native_python_only_construct.a lenient policy leaves a Python-only form in the output`, and the line a second `for` refuses at by `xacro_unsupported_location.a nested comprehension clause refuses as unsupported at the line it sits on`. The refusals in a part nothing evaluates are carried by `native_bitwise.a construct only Python reads beside an operator refuses in an arm not taken, as beside a sum` and `xacro_eval_command.the evaluation command checks the names beside an operator in an arm not taken`. The three string operations refused without the backend's name: `native_string.a string added to any other kind refuses as an error, naming the kind it met`, `native_string_ops.a string repeated by a count that is not an integer refuses as an error, naming the count's kind` and `native_string_ops.a string ordered against another kind refuses as an error, while equality still answers`. |
| A list or a mapping holding a non-ASCII string refuses where it is written as text | `native_collection_text.a non-ASCII string at any depth of a container refuses by name and is never printed`, which also pins the same string written alone and taken out of its list, `native_collection_text.an argument holding a non-ASCII string in a container refuses under the code of each way to read it` and `native_collection_text.a conversion and a message helper refuse a container holding a non-ASCII string`. The text of every other container: `native_collection_text.a list and a mapping are written with Python's spelling, whole and between other text`, `native_collection_text.a string in a container takes the quote and the escapes Python gives it`, the `container_text_seams` agreement verdict of `native_differential`, driven as a whole document through both implementations, and the `expression` rows of `tests/golden/oracle/expressions.cases`. xacro's text of the two refused shapes was measured while this page was written and is carried by nothing. |
| Two lists in an order comparison refuse as unsupported, and so does membership in a list inside a chain of comparisons | `native_container_equality.an ordering of two lists is left to Python, and one Python refuses is an error`, `native_container_equality.an ordering of two lists leaves its span as written under the skip policy` and `native_container_equality.a membership test in a list refuses inside a chain of comparisons`, which also pins the spellings that are read; the result of `keys()` in a chain by `native_keys_view.membership in a keys view refuses a container, and a chain of comparisons`. Equality by content: `native_container_equality.two containers are equal when their contents are`. xacro's answers were measured while this page was written and are carried by nothing. |
| The result of `keys()` has no text and no equality here | `native_keys_view.a keys view has no text at any depth`, `native_keys_view.an equality test that meets a keys view refuses by name`, `native_keys_view.an order or a difference refuses as Python does, and by name where Python answers a set`, `native_keys_view.min and max over a keys view refuse by name` and `native_keys_view.a keys view is never read as a list`; what is read, `native_keys_view.a keys view counts, lists and tests the keys of a mapping in stored order` and `native_keys_view.a keys view is true when the mapping holds a key`. `max` of two such results and `keys()` of an include namespace by the measurement the entry states; no case drives either. xacro's answers were measured while this page was written; those that take the result through `list`, `len`, `in` or a condition are rows of `tests/golden/oracle/expressions.cases`. |
| A string's index refuses as an error and its slice as unsupported | The slice: `native_slice.a slice of a string refuses by name and is left as written` and `native_expression.a construct outside the measured surface refuses by name`. The index: **nothing**; its code and its message were measured while this page was written. xacro's answers were measured while this page was written and are carried by nothing. |
| `lower()` refuses a string holding a non-ASCII character | `native_text_member.lower of a string holding a non-ASCII character refuses by name`, beside `native_text_member.lower maps the ASCII letters of a string`. xacro's answer was measured while this page was written and is carried by nothing. |
| `min` and `max` of a single list, mapping or longer string refuse | `native_list.min and max refuse a single argument whose elements they would have to read`, which also pins the one-character string, and `native_keys_view.min and max over a keys view refuse by name`. xacro's answers were measured while this page was written and are carried by nothing. |
| `min` and `max` of a single number, boolean or `None` answer it | `native_list.min and max refuse a single argument whose elements they would have to read`, whose last lines pin the answers. xacro's refusals were measured while this page was written and are carried by nothing. |
| A list or a mapping nested deeper than 128 levels, and a list, a loop or a search past a ceiling, refuse here | The depth: `native_list_bounds.a container nested past the depth bound refuses under every policy` and `native_span_depth.a container at the deepest level admitted is built, compared, written and destroyed on a 512 KiB thread`; a loaded value by `native_yaml_depth.a chain of anchors loads at the depth bound and refuses one level past it`, `native_yaml_depth.levels opened around an alias count toward the depth bound, and a merge adds none`, `native_yaml_depth.a document's own nesting meets its ceiling first, and raising that ceiling does not raise the depth bound`, `native_yaml_depth.a document past the depth bound refuses at the expression that loads it, under every policy`, and under the Python evaluator by `eval_python_yaml.a chain of yaml anchors loads at 128 levels and refuses one level past it`, `eval_python_yaml.the yaml depth bound holds where the deepest value is walked first` and `eval_python_yaml.a yaml document past the depth bound refuses under every policy`, `native_span_depth.a loaded value at the depth bound is compared, written and destroyed on a 512 KiB thread` and `native_span_depth.an alias chain past the depth bound refuses on a 512 KiB thread`; that an operation on a loaded value adds no level by `native_yaml_depth.what an expression makes of a loaded value adds no level to it`; the thirteen brackets by `native_span_depth.nested list literals keep ninefold headroom at the deepest the ceiling admits`. The elements: `native_list_arith.a joined or repeated list past the element ceiling refuses before it is built`, `native_slice.a slice is charged its elements and the text they hold before it is built`, `native_builtin.the functions are held by the ceilings before they build` and `native_comprehension_refusal.a kept element is charged its place and its bytes, and a discarded one neither`. The bytes: `native_list_bounds.a container is charged the bytes of every string it keeps` and `native_list_arith.a repeated integer past 64 bits is charged the digits each copy holds`. The steps: `native_comprehension_refusal.a loop is charged a step for each item and refuses at the step ceiling`, `native_list_bounds.a comparison is charged the text it reads and the keys it searches` and `native_comprehension_refusal.a search in text is charged for the places its pattern can start`, which pins the text of 400 000 characters. That a dropped character or key stays charged by nothing. |
| A not-a-number inside a list or a mapping reads otherwise than under xacro | `native_container_equality.a not-a-number is unequal to itself inside a container too`; xacro's answer was measured while this page was written and is carried by nothing. |
| A date or a time from an auxiliary document compares and writes as under xacro, and is computed on only under eval-python | `native_timestamp_ops.two dates are equal when their fields are, and a date equals no text`, `native_timestamp_ops.two aware datetimes are equal when they name one instant, and a naive datetime equals neither`, `native_timestamp_ops.dates order among dates, naive datetimes among naive ones and aware datetimes by instant`, `native_timestamp_ops.a timestamp ordered against another kind refuses as an error under every policy`, `native_timestamp_ops.a date or a datetime is in no mapping, and in none whose text key spells it`, `native_timestamp_ops.a timestamp writes its str form wherever text is asked for`, `native_timestamp_ops.a use Python refuses with a type error refuses as an error under every policy` and `native_timestamp_ops.a member, a method and the difference of two of one sort refuse as unsupported, naming eval-python`; the reading by `native_timestamp_text.every measured timestamp renders its str form at the top level`, `native_timestamp_text.a timestamp inside a list is written in its repr form and read back as at the top level` and `native_timestamp_text.a timestamp held by a mapping inside a container is written in its repr form`; the refused load, the text kept and the refused key by `native_yaml_timestamp.a timestamp-shaped scalar whose calendar does not exist refuses the load`, `native_yaml_timestamp.a quoted or str-tagged date stays text` and `native_yaml_timestamp.a date or a datetime as a mapping key refuses as unsupported`. A date bound into the scope under `meios::eval-python`: `eval_python_container.a date bound natively refuses at its expression rather than cross into Python as None`. xacro's answers and the other `meios::eval-python` answers were measured while this page was written and are carried by nothing. |
| Under a lenient policy, a property written with an unsupported expression keeps its source text, and no expression computes on it; xacro evaluates it | The `xacro_kept_source` cases and `xacro_namespace.a member that is kept source is left as its dotted spelling`; `native_syntax_untaken.an accepted divergence: text only Python reads, or an operator out of place past an unread character, is left as before`, which pins `${lambda: (1]}` refused as `unsupported_expression` under `fail` and its span kept under `skip` and `warn`. xacro's answers were measured when this entry was written and are carried by nothing. |
| A value with no text form refuses where it is written into a document, under either evaluator | `xacro_text_form.a global namespace written as text has no text form`, `xacro_text_form.an include namespace written as text has no text form`, `xacro_text_form.a function named without a call has no text form`, `xacro_text_form.a mapping operation named without a call has no text form`, `xacro_text_form.a function the evaluation command binds, read without a call, has no text form`, `xacro_text_form.a bytes literal has no text form`, `xacro_arg_helper.xacro.arg named without a call has no text form`, `xacro_namespace.a namespace read as a value refuses under every policy, naming the dotted spelling` and `xacro_namespace.a namespace an expression stops at inside another refuses with its dotted spelling`; under `meios::eval-python` the cases of `tests/unit/eval_python_text_form_test.cpp`, registered under the `eval_python_container` stem, among them `eval_python_container.a refusal for a value with no text form writes no memory address`, and `eval_python_container.a frozenset is refused rather than emitted as a container it is not`. The truth of a namespace: `xacro_namespace_truth.a condition over a namespace is taken when the namespace binds a property`, `xacro_namespace_truth.the global namespaces are true unless a property shadows the name`, `xacro_namespace_truth.not reads a bare namespace by its truth` and `xacro_namespace_truth.a conditional expression reads a bare namespace by its truth`; through a dotted spelling, `xacro_namespace_truth_operand.a whole condition naming a nested namespace takes its truth` and `xacro_namespace_truth_operand.a conditional expression and not read a nested namespace by its truth`; under `and` and `or`, `xacro_namespace_truth_operand.the left operand of and and or takes a namespace's truth` and `xacro_namespace_truth_operand.a namespace that becomes the result of and or or still refuses`; under a comparison, `xacro_namespace_truth_operand.equality compares a namespace as xacro compares it`, `xacro_namespace_truth_operand.a namespace equal to another only by the names both bind is refused, not guessed` and `xacro_namespace_truth_operand.ordering a namespace refuses as an expression error`; under `meios::eval-python`, `eval_python_refusal.a whole condition over an include namespace takes its truth` and `eval_python_refusal.a whole condition over a nested include namespace takes its truth`; held against xacro by the `include_namespace_read_as_value` and `include_namespace_truth` agreement verdicts of `native_differential`. xacro's printed forms were measured while this page was written and are carried by nothing. |
| A document load written inside a unit-tagged scalar refuses here; xacro reads it | `native_unit_expression.a tagged text loading a further document refuses as an error naming that no document loads there`, which pins the prefixed and the bare load, and, under `meios::eval-python`, `eval_python.a unit-tagged scalar reads no property and loads no further document under the python evaluator`. xacro's render was measured while this page was written and is carried by nothing. |
| An integer wider than 64 bits that a property or a macro argument forwards keeps its digits | The `property_wide_integer_forwarded`, `property_wide_integer_forwarded_eager` and `macro_argument_wide_integer_forwarded` agreement verdicts of `native_differential`, each compared whole against a fresh xacro render, beside `xacro_literal_read.a lazy property forwarding a wide integer renders its digits`, `xacro_literal_read.an eager property and a macro argument forwarding a wide integer render its digits` and the `xacro_wide_integer` cases, which compute on a forwarded wide integer. |
| An `xacro:arg` whose `name` is written empty loads | The `argument_empty_name` agreement verdict of `native_differential`, beside `xacro_attribute_table.an argument declaration refuses without a name, binds an empty name, and binds nothing without a default`, which pins the render and the refusal of a default that fails. |
| Every attribute of an included root and of a macro definition is evaluated, and one that fails refuses | The `included_root_attribute_evaluated`, `included_root_attribute_before_content`, `macro_definition_attribute_evaluated` and `macro_definition_attribute_uncalled` agreement verdicts of `native_differential`, the first three refusing on both sides on the same cause, beside `xacro_output_shape.an included root's attributes are evaluated before its content, in the including scope`, `xacro_output_shape.an included root whose attribute fails to evaluate refuses the load at that root` and `xacro_output_shape.a macro definition's attributes are evaluated on each call with its parameters bound`. |
| A namespace prefix an included file or a macro definition binds to another value is declared on each element it inserts | The `include_redeclared_prefix_kept_locally` row of the divergence manifest, driven as a whole document through both implementations, beside `xacro_include_read.an include redeclaring a namespace prefix with another value declares it on each element it inserts and warns`, `xacro_output_shape.a nested include's declaration is written on its content where its includer's root holds another value`, `xacro_output_shape.a macro definition's conflicting declaration is written on each element its body inserts` and, for the URI a consumer receives, `urdf_extension.a foreign element of an included file keeps the namespace that file binds its prefix to`. The passed block: `xacro_output_shape.a block a call passes keeps the binding of the call under a conflicting definition`. The macro from outside: `xacro_output_shape.a macro the including file defines keeps that file's binding when an included file calls it`. The ceiling: `xacro_output_shape.the declarations written on inserted elements count against the output budget`. The four cases that render as under xacro: `xacro_output_shape.a prefix bound only above the landing element does not hold a declaration back`, `xacro_output_shape.a declaration lifted inside a conditional or a block inserted by its content is dropped`, `xacro_output_shape.a macro an included file defines takes the binding of a later call` and `xacro_attribute_place.a namespace declaration set by xacro:attribute meets a lifted one`, and xacro's rendering of each by a measurement no row carries. The prefixed attribute: `urdf_extension.a prefixed attribute set by xacro:attribute takes the binding of the element it lands on`. |
| `xmlns:xacro` is evaluated wherever it is written | The `xacro_namespace_declaration_evaluated` agreement verdict of `native_differential`, refusing on both sides on the same cause, beside `xacro_output_shape.an element's or the top root's xacro namespace declaration is evaluated`, `xacro_output_shape.a block's element and a block wrapper evaluate their xacro namespace declaration`, `xacro_output_shape.an included root's xacro namespace declaration is evaluated`, `xacro_output_shape.a called macro definition's xacro namespace declaration is evaluated` and `xacro_output_shape.the xacro namespace declaration never reaches the output`. |
| An evaluated name is checked as an XML 1.0 Name, not as a qualified name | `xacro_element_construct.xacro:element accepts any XML name, a non-ASCII or a prefixed one among them`, `xacro_element_construct.xacro:element refuses an evaluated name that is not an XML name, naming the text`, which pins `a b`, `1x` and the other spellings a stricter check would refuse, and `xacro_attribute_place.xacro:attribute refuses a name that is empty or not an XML name`; the `element_name_not_text` agreement verdict of `native_differential` holds the refusal of `${1}` on both sides. The `:a`, `a::b` and `a:b:c` spellings, and xacro's output for `a b` and `1x`, are carried by the measurement the entry states; no case names them. |
| White space around an evaluated name is removed, with a warning | The `element_padded_name` and `attribute_padded_name` agreement verdicts of `native_differential`, beside `xacro_element_construct.xacro:element removes the whitespace around its evaluated name and warns`, which also pins the padded `xacro:if`, and `xacro_attribute_place.xacro:attribute removes the whitespace around its evaluated name and warns`, which pin the warning the differential does not compare. xacro's refusal of the padded `xacro:if` is carried by the measurement the entry states. |
| A condition padding one expression span is read by what the span yields | The `conditional_padded_expression` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `xacro_condition.a condition padding one expression span with spaces is read by what the span yields`. The `${0}` shape is carried by that case and the measurement the entry states. The padded span bound as text everywhere else: `xacro_padded_span.a property holding one span beside spaces binds the spaces as part of its text`, `xacro_padded_span.an eager property holding one span beside spaces keeps the spaces`, `xacro_padded_span.a macro argument holding one span beside spaces keeps the spaces`, `xacro_padded_span.an argument default holding one span beside spaces keeps the spaces`, `xacro_padded_span.a padded span yielding a number still binds a number` and `xacro_padded_span.a condition reads a padded span by what it yields`, held against xacro by the `property_padded_span` agreement verdict of `native_differential`; the unspanned `" true "`: `xacro_padded_span.a padded boolean spelled without a span refuses as a condition`. |
| An evaluated name that is not text is written as its text | The `element_name_boolean` row of the divergence manifest, driven as a whole document through both implementations and paired under the reviewed standing, beside `xacro_element_construct.an evaluated name that is not text is written as its text, which must still be an XML name`, which pins the element and the attribute name. xacro's refusal of the attribute name is carried by the measurement the entry states. |
| A raw `<` in an attribute value is read as the character | The `attribute_value_raw_less_than` row of the divergence manifest, driven as a whole document through both implementations; it carries no construct pairing, and the entry says why. |

### Command-line behavior

| Claim | Carried by |
|---|---|
| `info` and the completion engine fail loudly on a broken topology | `cli_verbs: info exits nonzero and prints each failure's typed code exactly once`, `cli_tree: tree exits nonzero and prints each failure's typed code exactly once`, and `cli_tree: an unknown --root link exits nonzero and renders nothing`. For SDF `cli_sdf: validate tells a second parent as a fault of connectivity` holds that such a document is refused, and `cli_sdf: a plugin refuses the document` that `tree` prints nothing of a refused one. |
| Unresolved meshes do not stop the reporting verbs | Half carried. `cli_golden: info prints a mesh that is not found as recorded` drives `info` for URDF, and `cli_sdf: validate finds a sound SDF model sound, with several floating roots or a mesh that is not found` drives `validate` for SDF. `cli_sdf: deps names no file that is missing or lies outside every root` holds that `deps` refuses, and `cli_table_drift: resolve names every accepted asset form and deps carries the override surface` holds the surface. No case drives `tree` or the completion engine over a document whose mesh does not resolve. |
| The completion engine is not a verb you can type | `cli_verbs: completion bash equals the golden and calls __complete`, `cli_table_drift: the completion verb is part of the shared surface`, and the three `completion_emit` golden cases. |
| `info` counts degrees of freedom by each joint's motion group | `cli_info: info reports the total and the independent degrees of freedom`, `cli_info: info --format json carries both counts and drops the single count`, `cli_info: a floating, a planar and two revolute joints, one mimicking the other, report eleven and ten`, `cli_info: a mimic removes one coordinate from a planar joint and none from a fixed one`, and, for the joint that closes a loop, `cli_sdf_loop: info names the kind of each loop, and counts no closing joint in the degrees of freedom`. The sentence on two joints that each mimic the other is carried by nothing; no case drives that shape. |

### What the description corpus proves

| Claim | Carried by |
|---|---|
| Seven vendors, twenty-five documents | `cmake/corpus_documents.cmake`, which names every one outright, and the twenty-one rows of `tests/golden/oracle/compatibility_ledger.cases`, which the ledger test pairs against the listfile in both directions — a pinned document with no row fails, and a row naming no pinned document fails. |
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
