# Asset resolution: what an asset URI may name, and what meios will reach

Every asset a description references is a string somebody authored and a file meios has to find: a
`<mesh filename="…">`, a `<texture filename="…">`. This page is the contract for that step. It answers
which spellings are accepted, what a relative one is measured against, what normalization is applied
before anything touches the filesystem, what meios declines to reach, how long a resolved path stays
valid, what happens when the file is simply absent, and what a document written back out carries.

**An SDF mesh follows the same rules.** Its reference is the text of the `<uri>` in the `<mesh>`. An SDF
document includes no other file here, so a relative one is looked for beside the document itself.

- `load_sdf` and `load_sdf_into` add a source layer for each directory in `sdf_load_options::package_roots`,
  as the functions for URDF do. A file that names its own package, `model://arm/meshes/base.stl` in the model
  `arm`, needs the directory above that package there: the path of the file does not make it a package.
- With a source stack of yours, only the layers in it are asked for a package, and `package_roots` adds none. In
  an SDF load a root then only says where a path may lie.
- The SDF parser, which you give a context, asks only the layers of that context too, as the
  [SDF profile](sdf-profile.md#text-that-your-program-holds) says.

One boundary, one page. What the surrounding document may legally contain is the
[URDF profile](urdf-profile.md) or the [SDF profile](sdf-profile.md); what a `${…}` may evaluate to, and how `load_yaml` finds a
configuration file, is [evaluation](evaluation.md). Acquiring a description package during your build
is an unrelated mechanism for a different audience and shares nothing with anything described here —
that is the [resource guide](resources-guide.md).

Each rule is published with a bare slug, in the table at the end. Those slugs are the executable half
of this page: `tests/golden/urdf/uri.cases` names exactly the same set, one row per rule, and a check
compares the two sets on every build. A rule published here with no case, or a case with no rule
published here, is a red build rather than an omission nobody notices.

## Accepted forms

Five forms are accepted, and a single test decides which one a string is: **a scheme followed by two
slashes**.

meios finds the first `://`. What stands before it is a scheme when it is non-empty, begins with an
alphabetic character, and otherwise contains only letters, digits, `+`, `-` and `.` — RFC 3986 section
3.1, read at its stricter end. `package` and `model` select the package form, `file` the absolute one,
and any other scheme is refused by name under `unsupported_uri_scheme`. The scheme is matched in lower
case, so `MODEL://` is refused too. A string with no scheme is an absolute path when the platform says it
is one, and a relative path otherwise.

**An empty reference is not one of the forms.** A `<mesh filename="">`, and a `<texture>` element
carrying no `filename` attribute at all, name no asset, and both are refused by name under
`malformed_asset_uri` before anything is classified. The guard is worth stating because the failure it
replaces is silent: an empty reference joined onto its document's directory normalizes back to
that directory, which is contained and which exists, so unguarded it yields a resolved path naming a
directory rather than a diagnostic.

| Form | Example | How it is resolved |
|---|---|---|
| `package://<package>/<path>` | `package://arm_description/meshes/base.stl` | handed to the source stack, which locates it inside the source carrying that package |
| `model://<name>/<path>` | `model://arm_description/meshes/base.stl` | exactly as `package://<name>/<path>` |
| relative path | `meshes/base.stl` | looked for beside the file it is written in, then beside the top-level document, as [Base context](#base-context) states |
| absolute path | `/opt/arm/meshes/base.stl` | taken as authored |
| `file://` URI | `file:///opt/arm/meshes/base.stl` | stripped and decoded to a plain absolute path, then treated as one |

**`model://` is a second spelling of `package://`, the one SDF and Gazebo use.** `model://name/rest` asks
the same source layers in the same order, under the same name rules, and gives the same file, the same
note of a lower layer that also holds it, and the same refusals, whose messages name the scheme the
description wrote. What this page says of a `package://` mesh or texture holds for a `model://` one. A
layer answers by its own rule for package names, so the ROS layer answers `model://name` by the name in
`package.xml`. A directory holding Gazebo models, one directory per model, is added as a package root or
as a `directory_source`, as the [resource guide](resources-guide.md#gazebo-models) shows. meios reads no
Gazebo environment variable, `GZ_SIM_RESOURCE_PATH` and `SDF_PATH` included. Only a mesh or a texture
reference takes the scheme: `xacro:include` and `xacro.load_yaml` do not accept it, and refuse a
`model://` name also where a configured root holds the file.

**The test is `://` and never a bare colon before the first separator.** `C:/meshes/arm.dae` carries no
double slash after its colon, so it is not read as a one-letter scheme. Refusing on the colon alone
would misread every Windows absolute path as a scheme and break one of the three supported platforms.

**A scheme's first character must be alphabetic**, so a name opening with a digit is a path and not a
scheme, however many slashes follow it.

**The classification is identical on all three platforms. The load verdict for a drive-letter path is
not.** `C:/meshes/arm.dae` is never a scheme anywhere. Whether it is an *absolute* path or a *relative*
one is the platform's own answer: on Windows it is absolute and is held to the containment rule as
authored, while on a POSIX host it is a relative path whose first component happens to contain a colon,
and it is looked for as any relative path is. Nothing normalizes that divergence away, and no
case table can portably name a Windows path, so it is stated here rather than asserted there.

## Base context

A relative asset path, a mesh's or a texture's, is looked for in up to three places, and the first that
holds a regular file answers:

1. the directory of the file the path is written in;
2. the directory of the top-level document, the path you handed `load_urdf()`;
3. a relative root your program configured, where that root leads the path, as stated below.

A document's directory is the one it was named in, made absolute before anything is joined onto it, so a
document named by a bare filename has the directory it really sits in rather than an empty one, which
`uri_cases.uri relative base survives a document named relatively` holds. It is also a containment root,
which is what lets a self-contained description work with no configuration at all. Where the writing
file is the top-level document, or lies in the same directory once links are resolved, the first two
places are one.

**No reference falls back to the working directory.** A relative path found neither beside the file that
writes it nor, with a warning, beside the top-level document is refused with a located diagnostic, or
graded as the [missing-asset policy](#missing-resource-policy) says where you lowered it. A relative root is
your program's own configuration: the third place is read against the working directory because your
program spelled the root that way, and only for a path that root leads.

**The file a path is written in is the one holding the `filename` attribute**, whatever its `${}` values
came from. A mesh in a macro body is looked for beside the file that defines the macro, not the one that
calls it. A mesh in a block handed to a macro is looked for beside the file the block is written in, and
a `filename` that `xacro:attribute` sets, beside the file that element stands in. A mesh and an include
written in one macro body therefore anchor to different files, since a relative include is read beside
the file that calls the macro. A program that expands the text itself, through `meios::expand`, and
parses the result has no record of which file wrote what, so there the top-level document counts as the
writer of every path.

**An answer that may surprise is a located warning, `ambiguous_asset_base`.** It clears no completeness
claim, since the asset resolved. Two such warnings are about which file was used, and a third, about the
text a written document carries, is stated under [Serialization](#serialization):

- The file is not beside the writing file and is beside the top-level document. The latter is used, and
  the warning names it and the writing file. Move the file beside the one that writes the path, or write
  the path as `package://`.
- Both directories hold a file of that name, and they are two files once links are resolved. The writing
  file's copy is used, and the warning names both and says which one was used.

One hit beside the top-level document is not warned about: where a relative root your program configured
leads the path to that very file. That is `$(find p)/meshes/a.stl` written in an included file under
`--package-path R`, in a document in the working directory. A relative root leading the path to another
file, or to nothing, does not silence the warning, and neither does an absolute root, which leads no
relative path.

**A path that exists beside the writing file and cannot be used is never passed over silently.** One that
lands outside every admitted directory, a link leading out of the tree say, refuses under
`uncontained_asset`, and no other copy is used, a valid one beside the top-level document included. A path
the operating system fails on there, a link that loops or a permission denied say, is a located
`unresolved_asset` warning with that failure as its cause where a later place answers, which withdraws the
deployment-completeness claim, and an error with the same cause where none does. Anything there that is
not a regular file, a directory say, counts as absent. A path found in no place is one `unresolved_asset`,
graded by the missing-asset policy, and its message names every place looked in.

**A relative mesh or texture path that a relative package root or a source layer's root leads is read
under that root where nothing is beside the documents.** This place is tried last, and it is the lookup's
only use of the working directory: with absolute roots and an absolute document path, a load gives the
same result from any working directory. Where nothing is beside the writing file or the top-level
document, and a package root configured as a relative path leads the asset's path element by element, `.`
and empty elements aside, the rest of the path is read under that root made absolute against the working
directory, held to the containment below; the first configured relative root that leads the path answers,
and a document loaded with no path goes straight to that read. That is the text `$(find p)/meshes/a.stl`
writes under `--package-path R`, `R/p/meshes/a.stl`, so the file it names resolves from a document outside
the working directory, while a copy beside the document still wins. Where no package root leads the path,
the root of a source layer that joins packages under one root leads it the same way, as the caller spelled
it when building the stack: a `directory_source` given `ws` or `./ws/../ws` makes the find write
`ws/p/meshes/a.stl` or `./ws/../ws/p/meshes/a.stl`, and that path is read under the root made absolute and
admitted through the layers' directories, as an absolute mesh is. The ROS layer leads it by each
`ROS_PACKAGE_PATH` entry as configured and by each ament prefix joined with `share`, so the entry `ws/src`
leads `ws/src/grp/p/meshes/a.stl`; an entry that is itself a package still leads the paths written under
it, the finds of the packages below it among them, though its own find is written absolute. Under a root
of dots alone, `.` or `./`, a mesh text written with a leading `.` is read under that root only where its
leading elements reach a directory holding a `package.xml` or a `manifest.xml`; every other such text is
read beside its document. So `./p/meshes/a.stl`, the text a find of that root writes, is led where `p`
holds its `package.xml`, and for the ROS layer `./grp/p/meshes/a.stl` where `grp/p` holds it, while
`./meshes/a.stl` stays relative to the document and refuses under `unresolved_asset` when nothing is
there. A package directory without a `package.xml` or a `manifest.xml` under such a root is still found by
`$(find)`, but the mesh text the find writes there is read beside the document, so give a package meant to
be read that way its `package.xml`. It is an extension, and it reads only where the caller's own root
spelling points, for a mesh or a texture alone: an auxiliary document of that text stays a path relative
to the document that reads it, as the [evaluation guide](evaluation.md) states.

An auxiliary document's relative path follows a rule of its own: `xacro.load_yaml` reads it beside the
document that reads it and nowhere else.

### Documents a source layer serves

`load_urdf`, `load_urdf_into`, `load_sdf` and `load_sdf_into` also take a document by its package and its path in
it, through a `source_stack` your program owns:

```cpp
const meios::served_reference document{"arm_description", "urdf/arm.urdf.xacro"};
const auto loaded = meios::load_urdf(document, meios::urdf_load_options{}, sources, capture);
```

The stack is asked in layer order, as for `package://arm_description/urdf/arm.urdf.xacro`. Name the type,
as here: a bare `{"p", "a"}` would be ambiguous with a path. The [engine
guide](engine-guide.md#loading-a-document-that-is-not-on-disk) holds a whole program. Keep the stack as
long as the model, since a layer holding bytes, a `memory_source` say, owns the files the model names.

**A relative path in a served document is asked of the layer that served it, and of no other layer.** That
holds for the document `served_reference` names and for every included file a layer served, and for a mesh,
a texture and an include alike. A file of the same name in another layer, above or below, is never used
for it. Under *beside the file* a layer means this:

- A layer that serves only bytes is asked for the path in the document's own package, and nothing on disk
  is looked at. A `..` may climb anywhere inside that package. One that leaves the package refuses, a mesh
  or a texture under `uncontained_asset`, whatever the other package holds. The one exception is a mesh or
  texture path that a relative root your program configured leads to a file, which is what
  `$(find p)/meshes/a.stl` writes under a root such as `../ws`.
- A layer that names paths, a directory, a bundle, a ROS layer or a [zip](zip-source.md), is read on disk
  beside the document, under the [containment](#containment) below, so a `..` may reach any admitted
  directory. Where nothing is there and the path holds no `..`, the layer is asked for it. For a zip,
  whether a file is there is judged by the archive's names, never by the disk it was unpacked to.

A mesh or texture of an *included* served file that its layer lacks is then looked for beside the
top-level document, with the `ambiguous_asset_base` warning, and is refused only where neither place holds
it. A path that would leave the package of a top-level document served as bytes counts as absent there. A
path in the top-level document itself has no such second place. The relative roots your program configured
are tried last in every case. A message about a document served as bytes names its package and its path
there, while the location of a diagnostic in its text is that of a temporary copy, and so is the one the
bundler gives a failed lookup of a file that a mesh served as bytes names.

**A relative `xacro.load_yaml` in a document a layer serves as bytes is outside this rule**, whether
`served_reference` names the document or an include reads it. It is read beside the temporary copy of the
document and not asked of the layer, so whether it finds a file depends on what was read before. Write
`package://` there, `xacro.load_yaml('package://arm_description/config/limits.yaml')`, which the stack
answers.

**`$(dirname)` refuses in such a document**, under `unknown_substitution`, since the only directory it
could name is that of the temporary copy. That holds wherever the command is written: in a mesh, in the
text of a `<gazebo>` plugin, or in a property that another file reads. Write `package://` instead,
`package://arm_description/meshes/a.stl`.

**`xacro.abs_filename` of a relative name refuses there too**, under `expression_error` and for the same
reason. The document that decides is the one being read when the name is joined: a property or a macro
written in a served document joins with the directory of a file on disk that uses it, and one written on
disk refuses in a served document. An absolute name is answered as it is.

## Normalization

The `file://` form is normalized before anything else looks at it, and after normalization it is
indistinguishable from a bare absolute path — one normalization rule, one containment decision, one
outcome.

Normalization is three steps, in order: strip the `file://` prefix; strip a single leading separator
when the three characters after it are an alphabetic character, a colon and a further separator;
percent-decode the remainder.

The second step is RFC 8089 appendix E.2, which spells an authority-less DOS drive as `file:///c:/path`
— the separator ahead of the drive letter belongs to the URI grammar and not to the path. meios
recognizes it by the shape of the text and not by a platform macro, so the rule is the same everywhere.
On a POSIX host `/opt/...` is untouched, because `/o` is not a drive letter followed by a colon. The
separator after the colon is part of that shape, so a colon inside a path component is not read as a
drive and a name such as `/x:data/mesh.stl` keeps its leading separator whichever way it is spelled.
That name takes a classifier assertion on every platform and a fixture row on none, because it cannot
be created on one of the three.

**Three `file://` spellings are therefore recognized here, and the two drive spellings normalize to
one and the same path.** Whether a spelling is then allowed to resolve is a different question, and it
is the one the paragraph beneath the table answers.

| Spelling | Example |
|---|---|
| POSIX, authority-less | `file:///opt/arm/meshes/base.stl` |
| DOS drive, lenient | `file://c:/arm/meshes/base.stl` |
| DOS drive, strict (RFC 8089 appendix E.2) | `file:///c:/arm/meshes/base.stl` |

**The two drive spellings name an absolute path only where a drive letter is absolute.** Both
normalize to `c:/arm/meshes/base.stl`, which is an absolute path on Windows and a relative one on a
POSIX host. A normalized `file://` candidate that is not absolute is refused under
`malformed_asset_uri` rather than joined onto the document's directory, so on a POSIX host the two
drive spellings are refused and on Windows they are held to the containment rule as authored. That is
the same platform split drawn for a bare drive-letter path in [Accepted forms](#accepted-forms), and
it is drawn the same way: nothing normalizes the divergence away, and no case table can portably name
a Windows path.

Percent-decoding is applied to the `file://` form and to nothing else. A bare relative or absolute path
is used exactly as authored, so `%20` in one of those names a directory whose name really contains
those three characters.

**A `file://` URI carrying a host is refused under a code that names the authority.** meios reads the
authority as the text between `file://` and the next separator, and decides it before the path reaches
the containment rule. An empty authority is the local filesystem. So is `localhost` — RFC 8089 section
2 names the two as equivalent — and it is matched without regard to ASCII case, stripped, and resolved
to exactly the path the authority-less spelling names. Any other authority names a host this library
will not reach, and `file://host/share/base.stl` is refused under `unsupported_uri_authority`.

Deciding the authority there rather than letting it fall through is what makes the refusal a statement
about the URI. Read as the first component of a relative path instead, the host would be measured
against the process's own working directory, and the same document would resolve or refuse depending
on where it was loaded from.

**A two-character drive prefix is not an authority.** `file://c:/arm/meshes/base.stl` carries `c:`
where an authority would sit, and that shape is exempted by the same text test that recognizes a drive
elsewhere on this page. Without the exemption the lenient spelling in the table above would be refused
as though `c:` named a host.

**The single-separator form RFC 8089 also permits is not accepted.** `file:/opt/arm/base.stl` carries
no `://`, so by the test above it names no scheme at all: it is read as a relative path whose first
component is the literal directory name `file:`, and it ends as an unresolved asset. Keeping the `://`
test is what stops a drive-letter path being misread as a one-letter scheme, and the single-separator
spelling is vanishingly rare in descriptions, so it is named here rather than accepted.

## Containment

**A path that reaches the filesystem must lie, once the operating system resolves it, under a root
your program admitted.** The candidate is canonicalized, every link and parent step on it resolved by
the operating system, and it is contained when it lies under the canonical form of an admitted root.
The check is on that canonical form, never on the spelling, so a climb-out spelled through a real
subdirectory and a link whose target leaves the root are caught where a textual prefix test would
miss them. A path that ends in a separator names a directory, so one that ends in a separator after
a file, a mesh `meshes/m.stl/` or an include `$(find p)/urdf/c.xacro/`, refuses on every platform,
macOS included, where the operating system's canonical form of such a path is the file itself. The
[threat model](security.md) states what this rule defends and what it does not.

**The admitted roots are the documents' directories, the package roots and the layers' roots.** They
are the directory of the document that reads the path, as it was named and as it really lives, which
for a relative mesh or texture is the file the path is written in, for the lookup beside that file
alone, and the top-level document's; each configured package root, `package_roots` in the options of
`meios::load_urdf` and `meios::load_sdf` and the trailing `package_roots` of `meios::expand`; and each directory a source layer
was configured with: a directory or bundle layer's root, each `ROS_PACKAGE_PATH` entry and each ament
prefix's `share`. A [zip source](zip-source.md) admits the directory it unpacks its packages into, as a
directory layer admits its root. A layer that lists its directories is judged by them alone; a source your program
writes against the `package_source` concept lists none, so it admits only the directory its find
located, for the include that find leads. A document expanded under no name has a directory only
where `include_options::unnamed_document_directory` gives one; left empty, nothing is beside it. A
root the operating system cannot resolve, a link that loops say, admits nothing; a path that would lie
under it as spelled, or as the operating system resolves the path, refuses under `unresolved_asset`,
naming that failure, and any other path is judged by the remaining roots.

**A symlink install loads through `install/`.** Each package a directory or ROS layer finds, and each
package directly under a configured package root, also admits the real directory holding its
`package.xml`, or its `manifest.xml` where its `package.xml` does not lead to a regular file. A
manifest name that does not lead to a regular file admits nothing. ROS package discovery looks for the
same two manifests in the same order. It names a package found by its `package.xml` after the `<name>`
that file holds, and one found by its `manifest.xml` after its directory, as rospack and rospkg do, so
a package directory reached under several names, itself and links to it, is listed under each. A
manifest of either name that does not parse names no package, and neither does a `package.xml` with
no `<name>`; discovery warns, naming the file. A `ROS_PACKAGE_PATH` entry that is itself a package
has its `$(find)` written as its absolute path, as rospkg writes it, so an entry spelled `.` never
leads a find to a file beside the including document. A directory under an entry that cannot be read
is passed over with a warning naming it, unless reading it is not permitted, and the walk goes on
with the rest. An ament index entry names a package only when it is a regular file, or a link to
one, whose name does not begin with a dot, as ament_index_python reads it. A colcon
`--symlink-install` tree links every installed file, `package.xml` included, into `src/<package>/`, so
the tree loads through `install/` with the default options. A file the build generated into
`build/<package>/` lies under no such directory and refuses until its directory is registered as a
root. A bundle admits nothing outside its own root, since it is meant to hold every
file it serves.

**An include, an auxiliary document and a mesh follow the same rule**, written relative, absolute,
through `$(find)` or with a leading `..`. A relative spelling is joined onto its anchor as written and
judged where it lands, so an include climbing above its document is read where it lands under an
admitted root, and a relative mesh landing under a layer's root resolves there. A file that exists
but lies outside every root refuses under `uncontained_asset` at its `file:line`, and no other root's
copy of the same name is read in its place. A target that does not exist is a miss for every reader,
wherever its spelling would land, outside every root included: a mesh or an auxiliary document is a
missing asset graded by the missing-asset policy, and an include written beside its document,
climbing above it with a leading `..`, landing absolute or find-led, or named through `package://` is
a missing include, refused under `unresolved_include` or skipped with a note when `optional="true"`.
The one exception is an include, `package://` or find-led, whose layer finds the package's own
directory outside every directory it admits, below.

**The `package://` form is contained by the source that answers it.** The layer that holds the
package judges its answer by the same rule against its own roots, under the same code, and a root
that is itself a link is judged where it leads. What a source answers is not judged again against the
other roots. A layer that finds the file outside every directory it admits ends the lookup there: no
lower layer's copy of the same name is read, and the reference refuses under `uncontained_asset` at
its `file:line`. A name the layer finds nothing at is a miss there, and the next layer is asked,
except for an include: where the layer finds the package's own directory outside every directory it
admits, a `package://` include refuses under `uncontained_asset` at its `file:line`, optional or not
and whether or not the file is there, and no lower layer's copy is read. A package directory that is
a link to nothing is not found, so the next layer holding the package answers. A `$(find p)` that
leads an include's filename ends at the first layer naming `p` as well; where that layer finds `p`'s
directory outside every directory it admits, the include refuses under `uncontained_asset` at its
`file:line`, optional or not and whether or not the file is there, and no lower layer's copy is
read; a layer that serves only bytes and is ranked above it still answers the file.

**One platform difference is accepted.** Each platform resolves a parent step its own way:
`nonexist/../m.stl`, through a directory that does not exist, and `file.txt/../m.stl`, through a
regular file, resolve nothing on POSIX, where the operating system cannot open them, and read the
`m.stl` beside the document on Windows, whose path interfaces reduce the step first; a parent step
after a link is likewise taken from the link's target on POSIX and reduced away on Windows. Write such
a path without the extra element and its `..`. The Windows reading is reasoned from its path
interfaces, not measured on a Windows host. On Windows a path element that ends in a dot or a space,
other than `.` and `..`, is refused as a missing file, because those interfaces would drop the
character and read a file other than the one written. A reparse point that is not a link, such as a
cloud placeholder or a compressed file, is read as the file it is, through a second open kept only
when both opens name the same file.

**The escape is configuration, not a policy knob.** A consumer who wants a directory reachable
registers it as a package root or a layer root, so authority is granted per directory and named,
rather than wholesale by lowering a setting. There is no option that turns containment off.

**No policy setting softens a containment refusal.** `uncontained_asset` is logged at error level
unconditionally and refuses the load at every value of the missing-asset policy. That policy governs
assets that are *absent*; it does not govern assets meios declines to reach. Conflating the two would
let a lowered setting quietly grant reach that was never granted.

**The bundle checks only where it writes.** The bundle writer confines every destination to its
output directory and refuses one that escapes before anything is written. It does not judge the files
it copies again, since the load already contained them.

## Ownership

**A resolved path is valid for exactly as long as the source stack you constructed is alive.** That is
the whole lifetime rule. Sources that name files already on disk hand back paths that outlive
everything; a source with no file on disk is what makes the rule necessary. That is a source holding bytes,
and a [zip source](zip-source.md#how-long-a-path-lives), whose files go away with it.

**A source holding bytes materializes them into a scratch area it owns.** It creates a directory under
the system temporary directory with an unpredictable name, narrows it to its owner, and writes the
asset beneath it *mirroring the requested relative path* — which preserves the original extension by
construction and lets a sibling reference from inside the asset resolve. The scratch tree is removed
when the source is destroyed. Keep the source stack alive for as long as you intend to read the paths
it produced.

**A publication stages in one place and renames from there.** The new bytes are written to a
fixed-name staging file in a single staging directory directly under the scratch root — a sibling of
the mirrored package directories, never a child of any of them — and that file is renamed onto the
entry's path. Both ends stay inside the root, so the rename never crosses a filesystem; the mirrored
directory holds one file per entry throughout, so a sibling reference still resolves by a plain
relative join; and no staging path can be another entry's materialized path. The staging name is a
fixed length rather than the entry's name plus a suffix, so an entry close to a filesystem's
per-component length limit stays publishable. A publication that fails removes the staging file and
nothing else.

**An entry is the file it names, not the text it was spelled with.** A source holding bytes decides
which entry an offer is from its package and relative halves composed and normalized, so two
spellings that name one file are one entry: the second is refused as a duplicate at the default
behavior, and published through the one entry where the source was built to replace. A publication
that would reach a file another entry already holds is refused before anything is written, which
closes the spellings — a differently-cased package on a volume that folds case, a link resolving
onto an entry's directory — that no reading of the text alone can tell apart. It compares the files
where both are present and the canonicalized paths where they are not, so the shape it still cannot
see is a spelling a canonicalization keeps distinct whose entry's file was removed from outside the
source; the [known limitations](known-limitations.md) record it.

**An entry offered into the staging directory is refused when it is offered**, and the refusal names
the package and the relative. The check reads the leading component of the normalized path the two
halves compose, so a spelling that climbs into the staging directory is refused by the same rule as
the direct one. It happens at the offer rather than at the publication because the collision is
created by the offer, and the file that would prove it does not exist until a later lookup.

**A source that could not obtain a scratch area serves nothing.** It says so once, at error level and
carrying the system's own reason for the failure, and then declines every lookup with the same code
rather than writing somewhere it did not intend to. A load through such a source is refused whatever
the missing-resource policy is set to, because the failure is meios's own environment and not the
description's.

**A lookup whose relative half is empty asks where a package is**, not which file inside it, which is
what `$(find <pkg>)` asks. A source rooted at a directory answers it with the package directory
beneath that root, which already exists and already holds whatever was put there. A zip source answers it
too, with the directory it unpacked the whole package into. **A source holding bytes declines it.** Such a source writes an entry only when that entry is asked for by name, so a
directory it named would be empty at the moment it named it, and every path a description composed
beneath that answer would name nothing. Declining sends the lookup on to a layer that really holds the
package; where no layer does, the `$(find)` fails loudly under `unresolved_find` rather than
substituting a directory nothing was written into. A source holding bytes still refuses an entry
offered under that same empty relative, which names a directory and therefore cannot also name a file.

**The asset-URI layer takes the opposite position, deliberately, and not only for that one spelling.**
A `package://` URI with nothing after the package name is malformed and is refused, and any path a
source answers with which the filesystem does not hold as a regular file is graded by the missing-asset
policy exactly as an absent one is — because a `<mesh>` or a `<texture>` asks for a file and a
directory is not one. The two positions do not contradict each other: a source answers where a package
is, and the asset layer never resolves a directory into an asset, whichever spelling named it.

Four residuals are real and are not smoothed over:

- **A platform that refuses to delete a file with an open handle leaks the scratch tree.** Removal
  stops at the first error rather than corrupting or partially deleting anything, so what is left
  behind is a temporary directory, not a damaged one.
- **A narrow window exists between creating the scratch root and narrowing its permissions.** The
  directory is created first and its permissions tightened immediately after; a process watching the
  temporary directory in that interval sees a directory with default permissions and an unpredictable
  name. It is that interval and nothing longer: a root whose permissions could not be narrowed at all
  is removed and refused rather than served from.
- **The branches inside the creation step are driven; what stays undriven is that step reached through
  a source.** What a source does when the temporary directory itself does not exist — the diagnostic it
  raises, carrying the system's reason, and the refusal that follows at every missing-resource setting —
  is driven end to end, by pointing the temporary-directory environment at a path that does not exist.
  The narrower branch, where the temporary directory resolves and the root creation beneath it fails, is
  driven against the creation step directly rather than through a source. Inside that step both
  branches run: an injectable operations seam scripts the candidate names and the narrowing outcome, so
  the retry that tells a name collision apart from a permanent failure is exercised at both edges of its
  bound — the last attempt below it takes a free name, the attempt at it exhausts — and a root whose
  permissions could not be narrowed is observed to be gone from the filesystem afterwards. Four
  occupancy forms are told apart at a candidate name where the platform has symbolic links — a
  directory, a regular file, a symlink to a directory, and a dangling symlink; where it does not, the
  two symlink forms are compiled out rather than skipped and two occupancy forms are driven. The
  step's cases number ten on Linux, ten on macOS and eight on Windows, all passing, and no case is
  reported as skipped on any of the three.
- **Narrowing the root to its owner replaces permission bits, and not every platform decides access
  that way.** Where the system's real access decision is an access-control list, the call leaves that
  list untouched and narrows nothing; the root's protection there rests instead on the per-user
  temporary directory it was created inside, together with the unpredictable name. The refusal path is
  the same everywhere: a root the step reports as unnarrowable is removed and refused rather than
  served from.

### Where this diverges from the recommended asset lease

A review of this library asked for materialized-asset ownership to be made part of the returned model
or load result, or for resolution to return a stable owned asset object instead of a bare path. meios
diverges from that in letter, and the divergence is a position rather than an oversight.

**The source owns the scratch.** The complaint the recommendation answers is a resolved path naming a
file that has already been deleted — a temporary owned by a value that died at the end of the function
that produced it. Binding the scratch to the source removes that failure rather than managing it: there
is no shorter-lived owner left to outlive, because the object whose lifetime governs every resolved
path is the object the consumer built and already holds. A lease attached to the load result would make
the same paths valid for a *different* span, and a consumer holding a model would then have to reason
about two lifetimes instead of one.

The cost is stated plainly: a consumer that destroys its source stack and keeps the model still holds
paths that may no longer name files. That is a rule you can state in one sentence and check by reading
a scope, which is why it was chosen over an owned-asset wrapper that every consumer would have to
thread through its own types.

## Missing-resource policy

The missing-asset policy governs a path that meios is *allowed* to reach and that the filesystem does
not hold, a `package://` reference no configured source can supply, and, on Windows, a file whose path the
active code page cannot spell. Nothing else is routed through it.

| Setting | What happens to an absent asset | Claim consequence |
|---|---|---|
| `fail` (default) | `unresolved_asset` at error level; the load fails | the deployment-completeness claim is withdrawn |
| `warn` | `unresolved_asset` at warning level; the load succeeds with no resolved path recorded | the deployment-completeness claim is withdrawn |
| `skip` | no diagnostic at all; the load succeeds with no resolved path recorded | the deployment-completeness claim is withdrawn |

The claim answers for the document rather than for the log, so silencing the diagnostic does not
restore the asset: all three settings withdraw the same claim, and `skip` records what it would have
withdrawn rather than leaving the claim standing. Branch on the claim, not on the presence of a
warning.

**Absent is not the same as unreachable.** A file that exists under no root is refused under
`uncontained_asset` at every setting, as described above. A path at which the filesystem holds
nothing is absent wherever it would lie, and only that one is the policy's business.

**A path that is not a regular file is absent.** A candidate a root contains which the filesystem
holds as a directory, a device or a broken link is graded by this policy exactly as a wholly absent one
is: the reference is well formed and the root is permitted, and what is wrong is only that there is no
asset there. The three are deliberately not told apart. Requiring a regular file rather than mere
existence is what stops a directory from becoming a resolved path that a later file copy would open
and read as empty geometry. **The `package://` form is held to this too**: a path a source answers with
is put to the same test before it leaves the resolver, so the same directory is graded absent whether
it was named relatively or through a package.

**On Windows, a file whose path the active code page cannot spell is graded as absent.** A resolved path is
a narrow string, and none spells that file. The message names the path in UTF-8 and says that the
code page cannot spell it. Under `warn` and `skip` the reference still carries the text
[Serialization](#serialization) gives it, so a flattened document may load where the path can be spelled.
This holds for a relative path, an absolute path and a URI. `$(find)`, `$(dirname)` and `abs_filename`
write the directory into the text before any asset is looked up, and `load_urdf` ends with a `std::system_error`
there, as [known limitations](known-limitations.md#sources-and-resolution) says.

**Absent is not the same as meios failing.** When a byte-backed source cannot create its scratch
directory or cannot write an asset into it, that is meios's own environment failing — a full disk, a
temporary directory it may not write. It is reported under `asset_write_failed` at error level and
refuses the load at every setting, and it is deliberately never routed through the missing-asset
policy. Doing so would misattribute the fault to the description's author, and would let a lowered
setting turn a full disk into a merely unresolved asset.

**A source layer that fails is passed over when a lower layer answers.** Where a layer cannot decide on
a file for a reason other than containment, a link that loops or a permission denied say, and a layer
below it holds the file, the lower layer's file is used and the load goes on. For each reference, each
layer that failed is reported once under `unresolved_asset` at warning level, whatever the setting. The
warning names the layer's rank, 0 being the highest, the operation that failed and the package path, and
carries the operating system's error as its cause. It is located at the element holding the mesh or
texture reference, at the loaded document for an auxiliary document, and at the mesh file for a file a
mesh names, which `bundle` follows. The
deployment-completeness claim is withdrawn although the asset resolved, because a layer you configured
could not be read and the copy used may not be the one you meant. Where no layer answers, the first
failure refuses the reference. A containment refusal is never passed over, nor is an archive or a
package in one that could not be unpacked: either ends the lookup and no lower layer's file is used. An
`xacro:include` does not pass a failing layer over either, and refuses.

**A refusal that is the offering program's own doing carries its own code.** `asset_write_failed` is
for a filesystem failure. An entry offered a second time to a source built to reject the second offer
says something about the program's configuration and nothing about the filesystem, so it is reported
under `duplicate_asset_entry` instead, and the first bytes keep resolving. The split matters to
anyone counting: a consumer tallying write failures is not handed a policy refusal in the same total.

Several refusals are unconditional and belong to no policy. An empty reference, a `file://` authority
naming a host, and a `file://` candidate that does not normalize to an absolute path are three, each
described in its own section above. Two more are worth naming here, beside the policy they are not part
of. **A `package://` URI must carry both halves at this layer** — a package name and a relative path
beneath it — so the spelling that names a package and nothing after it, the spelling whose package name
is empty or made of dots alone, `package://./meshes/a.stl`, which would name a root itself or the
directory above it, the spelling that ends at the separator immediately after the package name, and the
spelling whose segment below that name is empty are all malformed under `malformed_asset_uri`. That
guard measures the separator immediately after the package name and the character following it, and no
deeper one; what
a reference ending at a separator further down does depends on what precedes that separator. Where a
directory below the package name is named, the reference carries a relative half, the lookup happens, and
a directory it resolves to is graded absent by the policy above under `unresolved_asset` rather than
being called malformed. Where that segment is empty — `package://<pkg>//` — the relative half opens with
a separator and names no asset beneath the package, so the spelling is decided by shape at the grammar
stage, before any source is asked, any containment decision is made or the missing-asset policy is
consulted. A relative half rooted some other way passes that shape check, on Windows a drive
(`package://<pkg>/D:/…`) or a backslash, and the source then refuses it as escaping the root, under
`uncontained_asset`, as it refuses a rooted relative half on every platform. On Windows a package half
opening with a drive, as in `package://C:/…`, is refused as escaping the root as well; on POSIX a package
half is never rooted, since its first `/` ends the package name. A package half holding a backslash
anywhere, as in `package://a\b/…` or `package://\a/…`, never reaches a source: it is refused by its shape
on every platform under `malformed_asset_uri`, before any source is asked, so the Windows reading of such a
half as a nested or rooted directory never happens (`load_package_name.a mesh whose package URL holds a
backslash in its package name is a malformed URL on every host`). So neither half replaces the root it is
joined onto, even where the path it names lies inside that root, and a folder bundle refuses a rooted
destination name the same way. `io_package_join.a rooted relative part names no candidate under the
Windows grammar, a drive or a backslash included` and `io_package_join.a rooted package part names no
candidate under the Windows grammar, a drive or a backslash included` assert the drive and backslash
readings of each half on every host, and `io_package_join.a directory or bundle source refuses a rooted
relative part as an escape, even one naming a file inside its root`, `io_package_join.a directory or
bundle source refuses a rooted package part as an escape, even one naming a package inside its root` and
`io_package_join.a folder bundle refuses a rooted destination name, even one inside its root, and writes
nothing there` the refusals. The archive writer refuses an entry name by its own guard, in a write and in
a dry run alike, in five cases: on every host, a name holding a backslash, and a name whose first
element, once normalized, begins with an ASCII letter and a colon, a leading `./` included, since a ZIP
entry name holds no drive letter and separates its elements by forward slashes alone (APPNOTE 4.4.17); a
name with a root as the platform building the archive reads it, which on Windows includes a lone leading
separator; a name that is empty, that leads out with `..` once normalized, or that is `.` once
normalized, as `x/..` is; and a name that ends in a separator once normalized, as `x/`, `x/.` and
`a/b/..` do, since such a name is a directory entry and an extractor would create an empty directory in
place of the file. A refusal fails the write as a whole: the other entries are still checked, the writer
reports `io_error`, and a real write leaves no archive. A colon later in a name is not refused, though the
[zip source](zip-source.md#the-whole-archive) refuses one, so a bundle holding such a name does not open
there again. The writer's own cases "an entry name holding a backslash is rejected on every platform, in a write and in a
dry run" and "an entry name beginning with a drive letter and colon is rejected on every platform, in a
write and in a dry run" assert the first two on every host, Linux included, and "an entry name with a
root as the platform reads it is rejected by the containment guard, in a write and in a dry run" pins the
third; on POSIX a root and an absolute path coincide, so that case cannot show the Windows reading of a
lone separator there. The writer's case "an entry name that names the archive root itself is rejected on
every platform, in a write and in a dry run" asserts on every host, Linux included, that an empty name
and a name normalizing to `.` are refused, and "an entry name that names a directory is rejected on every
platform, in a write and in a dry run" does the same for a name normalizing to a directory. On Windows a
reference written with backslash separators, `package://p/meshes\base.stl`, resolves, since a backslash
there separates elements, but its entry name keeps the relative half as written,
`meshes/p/meshes\base.stl`, so the archive writer refuses the bundle, the whole archive as every refusal
does, while the folder writer writes it; on POSIX the backslash is part of a file name, so such a
reference resolves only where a file is named so, and the archive writer refuses it there too. Write
asset references with forward slashes; the Windows outcome here is reasoned from the code, not run. A
`<mesh>` and a `<texture>` ask for a file, and a package directory is not one. At the source layer, the
genuinely empty relative used by the bare `$(find <pkg>)` substitution command is answered with the
package directory by a directory-rooted source holding the package, while a source holding bytes declines
it; that split is deliberate, and its halves are stated in [Ownership](#ownership) so none of them is met
without the others. And a resolved asset whose contents are an unsmudged Git-LFS pointer rather than
geometry is refused under `lfs_pointer_asset`, which reaches meshes and textures alike.

## Serialization

**A flattened document names the files its description resolved to, in the authored words wherever those
still mean the same file.** A flattened document is one file, so a relative path in it is looked for
beside that file alone. Where the description was one file, or the reference does not depend on the file
that writes it, the text is written byte for byte as authored: that holds for every path the top-level
document writes, for every `package://`, `model://`, `file://` and absolute reference, and for a relative
path that was found beside the top-level document, or under a relative root your program configured where
the top-level document would find it there too. The one exception is a file out of a
[zip archive](#a-robot-from-a-zip-archive).

**A relative path that an included file writes, and that was found beside that file, is written as the
top-level document would name the file.** `parts/part.xacro` writing `meshes/a.stl` becomes
`parts/meshes/a.stl`. The first of these that leads a reload to the same file is used:

1. `package://<package>/<path>`, where a source layer or a package root served the included file from
   another package than the top-level document's;
2. a path relative to the top-level document's directory, climbing with `..` where it must;
3. `package://<package>/<path>` where the included file was served from the same package;
4. the file's absolute path, for a file on disk.

An included file reached through a `..`, as `../common/part.xacro` is, counts as one no package served
where it lies on disk, so its meshes get a relative or an absolute path. Nothing is percent-encoded or
decoded on the way: a space, a `%20` or a letter outside ASCII stays as it is in the name.

**Each such text is tried before it is used**, by looking it up as a load of the top-level document
would, with the sources and options of the load at hand. Where none reaches the file, the load logs a
located `ambiguous_asset_base` warning that names the reference and the text it now carries, and a reload
may find another file or none. That is the case for a file a layer serves as bytes while a layer above it
holds another one under the same name: the text is `package://`, which the upper layer answers. For a file
on disk that no reload may reach, it is the absolute path.

**The rewriting happens while the description loads**, so a loaded model's `mesh::filename` and
`material::texture`, and what a sink receives, already hold that text, beside the resolved path. An asset
that was not found keeps the authored text, and so does a reference inside an extension, which meios
does not interpret.

To load a flattened document again, put it in the directory of the top-level document it came from, or for
one a layer served, at that place in the package, and give the load the same sources and options. A
document you opened through a symbolic link also admitted the directory the link leads to. A flattened
copy is no link, so give that directory as a package root if assets lie there.

**The path of a temporary copy is not written.** A file that a layer serves as bytes lies in a temporary
directory, valid on one machine for one run. Where a relative reference to such a file needs another text
it becomes a relative or a `package://` one, and `$(dirname)` and `xacro.abs_filename` of a relative name
[refuse](#documents-a-source-layer-serves) in a document served as bytes.

### A robot from a zip archive

A file out of a [zip source](zip-source.md) lies in the source's scratch directory, which is gone with the
source. So no written document names it there: a reference to it is written as `package://<package>/<path>`,
which the same archive answers when the document is loaded again.

- **An absolute path or a `file://` URI into an unpacked package** becomes a `package://` reference while
  the description loads, which is what `$(find arm)/meshes/a.stl` amounts to. The model and your sink hold
  that text already, beside the resolved path. The path of a `file://` URI is decoded on the way.
- **A relative reference that a file of the archive answered** keeps its text in the model. `flatten` with
  the sources, `flatten(robot, sources, out, log)`, writes it as `package://`.
- **An extension** keeps its text in the model too, the scratch path included, since meios does not
  interpret it. `flatten` with the sources and both bundle writers write each such path in it as
  `package://`. What follows a `file://` there stays percent-encoded, as meios does not know what the text
  is.

`flatten` without the sources refuses a robot for which one of the last two is needed, with
`unwritable_model`, and writes nothing. Give it the stack the robot was loaded with: another source over the
same archive unpacks somewhere else and does not know the paths.

Where another layer answers the written text with another file, an `ambiguous_asset_base` warning says so.
There is no such warning for a file that was missing when the robot was loaded: its `package://` text may
be answered by a lower layer on the next load.

### What a bundle writes

A bundle goes further, and deliberately: it carries copies of the assets, so its writer
rewrites every reference it copied a file for to `package://<bundle>/<copy>`, one URI for another and
still no resolved path. The copy's place under the bundle's directory follows from how the file is
referenced, below `meshes/` for a mesh and `textures/` for a texture:

| Reference | Copied to |
|---|---|
| `package://<pkg>/<path>` or `model://<pkg>/<path>` | `<pkg>/<path>` |
| a relative path below the document's directory | `<bundle>/<path>`, with `.` and inner `..` elements resolved; `<bundle>-<hash>/<path>` where a symbolic link leads it elsewhere than an earlier one |
| a relative path climbing above the document's directory, an absolute path or a `file://` URI | `<bundle>-<hash>/<file name>`, the hash being eight hexadecimal digits taken from the path of the resolved file |

For a file that a layer serves as bytes, or that comes out of a zip, that path is a temporary one, so the
digits, and with them the bundled URDF, differ from one run to the next.

One file is copied once, however often and in whatever forms it is referenced: the first reference
decides where the copy goes, and every other one is rewritten to it. Two different files never share a
destination. A bundle in which they would, or in which one reference text stands for two files, is
refused with an error naming both.

The last two rows of the table have a limit: a file that such a mesh names by a relative path, an OBJ's
material library say, is reported as unresolved and not copied. A `package://` or `model://` mesh takes
those files along. [Known limitations](known-limitations.md#sources-and-resolution) states it.

## Rules

| Element | Situation | Verdict | Diagnostic code | Rule id |
|---|---|---|---|---|
| `<mesh>` | `package://<pkg>/<path>` naming a file a configured source holds | accept | — | `rule:package-uri-resolves` |
| `<mesh>` | `package://<pkg>` with nothing after the package name | refuse | `malformed_asset_uri` | `rule:package-uri-names-a-path` |
| `<mesh>` | `package:///<path>` whose package name is empty | refuse | `malformed_asset_uri` | `rule:package-uri-names-a-package` |
| `<mesh>` | `package://./<path>` whose package name is made of dots alone (`.`, `..` or more) | refuse | `malformed_asset_uri` | `rule:package-uri-name-not-only-dots` |
| `<mesh>` | `package://a\b/<path>` whose package name holds a backslash, on every platform | refuse | `malformed_asset_uri` | `rule:package-uri-name-holds-no-separator` |
| `<mesh>` | `package://<pkg>/` ending at the separator | refuse | `malformed_asset_uri` | `rule:package-uri-carries-a-relative-half` |
| `<mesh>` | `package://<pkg>//` whose segment below the package name is empty | refuse | `malformed_asset_uri` | `rule:package-reference-empty-segment` |
| `<mesh>` | `package://` naming a package no configured source holds | graded by the missing-asset policy | `unresolved_asset` | `rule:package-uri-backed-by-a-source` |
| `<mesh>` | a `filename` attribute present and empty | refuse | `malformed_asset_uri` | `rule:empty-reference-refused` |
| `<mesh>` | a relative path resolving under the directory of the document it is written in | accept | — | `rule:relative-path-against-document-base` |
| `<mesh>` | a path a root contains which is not a regular file | graded by the missing-asset policy | `unresolved_asset` | `rule:reference-is-a-regular-file` |
| `<mesh>` | `package://` naming something a source holds which is not a regular file | graded by the missing-asset policy | `unresolved_asset` | `rule:package-reference-is-a-regular-file` |
| `<mesh>` | `package://` ending at a separator after a named directory below the package, which the lookup resolves | graded by the missing-asset policy | `unresolved_asset` | `rule:package-reference-below-the-name` |
| `<mesh>` | a relative path climbing out of every root to a file that does not exist | graded by the missing-asset policy | `unresolved_asset` | `rule:relative-path-contained` |
| `<mesh>` | a relative path climbing out of every root to a file that exists | refuse | `uncontained_asset` | `rule:relative-climb-to-a-file-contained` |
| `<mesh>` | an absolute path inside a registered package root | accept | — | `rule:absolute-path-inside-a-root` |
| `<mesh>` | an absolute path inside no root, naming a file that exists | refuse | `uncontained_asset` | `rule:absolute-path-contained` |
| `<mesh>` | a `file://` URI naming a file inside a root | accept | — | `rule:file-uri-normalized` |
| `<mesh>` | a `file://` URI whose path carries a percent-encoded byte | accept | — | `rule:file-uri-percent-decoded` |
| `<mesh>` | a `file://` URI carrying a host name | refuse | `unsupported_uri_authority` | `rule:file-uri-authority-refused` |
| `<mesh>` | a `file://` URI naming the local host explicitly | accept | — | `rule:file-uri-local-host-accepted` |
| `<mesh>` | an `http://` URI | refuse | `unsupported_uri_scheme` | `rule:foreign-scheme-refused` |
| `<mesh>` | `model://<name>/<path>` naming a file a configured source holds | accept | — | `rule:model-uri-resolves` |
| `<mesh>` | `model://<name>` with nothing after the name | refuse | `malformed_asset_uri` | `rule:model-uri-names-a-path` |
| `<mesh>` | `model://` naming a package no configured source holds | graded by the missing-asset policy | `unresolved_asset` | `rule:model-uri-backed-by-a-source` |
| `<texture>` | `package://<pkg>/<path>` naming a file a configured source holds | accept | — | `rule:texture-uri-resolves` |
| `<texture>` | `model://<name>/<path>` naming a file a configured source holds | accept | — | `rule:texture-model-uri-resolves` |
| `<texture>` | a relative path climbing out of every root to a file that does not exist | graded by the missing-asset policy | `unresolved_asset` | `rule:texture-path-contained` |
| `<texture>` | an `http://` URI | refuse | `unsupported_uri_scheme` | `rule:texture-foreign-scheme-refused` |
| `<texture>` | a `<texture>` element carrying no `filename` attribute | refuse | `malformed_asset_uri` | `rule:texture-empty-reference-refused` |

Each row is a single document written into one directory. The order in which an included file's relative
path is looked for, and its warnings, are stated in [Base context](#base-context).

**A texture takes the mesh's vocabulary exactly.** The same classifier, the same base, the same
normalization, the same containment rule, the same policy and the same claim consequence. Containment
is a property of the path, so the element carrying it cannot change the answer; the five texture rows
above exist to hold that claim rather than to state a different one.

**There is no dropping situation in this contract, and the set is empty rather than unpopulated.** The
verdict vocabulary the case table uses has three values — refuse, drop, accept — and only two of them
occur here. A foreign scheme is a loud typed refusal; a containment escape is a structural refusal no
setting softens; a malformed `package://` URI is a refusal; an unbacked package is graded by the
missing-asset policy, which is not a drop either. A drop — the load succeeds, a warning discloses the
code, the parse claim still stands — has no member in that set, and the case that would drive one
reports itself skipped with that reason rather than passing on zero rows.

## What the description corpus does and does not prove

The pinned description corpus gates every change here, and it is worth being exact about what that
gate covers. Classifying every asset reference in it gives **the `package://` form and the
`$(find …)` substitution nearly throughout, and no relative reference anywhere.** Real descriptions
in the wild use the package form and essentially nothing else. The absolute `file://` form is the
exception: one corpus document is loaded specifically to produce it, and every mesh row in that
document's recorded facts is a `file://` URI.

So the corpus confirms that the rules on this page cause no regression on the package form, which is
the form that matters most in practice, and it exercises the `file://` normalization through that one
document. It does **not** exercise `model://`, containment, the relative base, or any refusal on this
page. Those are held by the case table and by tests over crafted documents, which is why the drift check
between this page and that table is worth having.
