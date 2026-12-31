# Security: what path containment and the zip reader defend, and what they do not

meios reads the files a robot description names: the documents an `<xacro:include>` pulls in, the
auxiliary documents `xacro.load_yaml` reads, and the meshes and textures a URDF or an SDF references. The bundle
writer then copies those files into an output directory. This page states what the library promises
about which files those paths can reach, and what it leaves to you. It also states what holds for a
[zip archive](#zip-archives) from someone you do not trust. It covers no more than that. What an
expression may run, `$(env)` and `$(optenv)`, the command layer and the Python evaluator, is a separate
surface this page does not cover; the [evaluation guide](evaluation.md) states those rules.

## The threat model

**The author of a description is trusted.** Containment exists to stop accidental reach: a stray
`../`, an absolute path copied from another machine, or a link in a workspace that leads somewhere
else, pulling a host file into a load or a bundle that nobody meant to include. It is not a sandbox
for a description written by someone you do not trust, and it is not designed to be one.

**What is defended.** At load, an include, an auxiliary document and a mesh are held to one rule: the
path, as the operating system resolves it, must lie under a root your program admitted. A `../`, an
absolute path or a link that would lead the load to a file under no admitted root is refused with
`uncontained_asset` at the `file:line` that names it, and no other root's copy of the same name is
read in its place.

The directory of a document counts as such a root, as it is named and as it really lives: the top-level
document's for every path, and an included file's for the relative paths written in it. An include may
pass through a directory outside every other root, where the file it names there is a link leading back
into one. That outside directory then counts as the included file's own, so a relative mesh or texture
written in it is read from there or from below, with an `ambiguous_asset_base` warning. A `../` out of
that directory, an absolute path into it, and a link into it from beside the top-level document are
still refused.

One lookup falls short of this. A source your program writes with `locate` alone has no way to report a
refusal, so what it declines is a miss: a lower layer holding the name answers, and with none a mesh or
an auxiliary document refuses under `unresolved_asset`. Give such a source `try_locate`, and the lookup
ends where it fails with a refusal: `operation_kind::contain` for a file outside its directories,
`operation_kind::unpack` for an archive, or a package in one, that could not be unpacked. A source or a
driver of your own that asks layers in turn asks `ends_lookup` whether a failure is one of these; after
any other failure the next layer is asked. [Known limitations](known-limitations.md#sources-and-resolution)
states it.

**An SDF document is held to the same rule.** Its meshes are the only files it can make meios
look for. An `<include>` is never followed, wherever it stands: in an element the reader reads it refuses the
document, and in a sensor or other content that is delivered and not read it arrives as written, in valid SDF
with an `unknown_element` warning. A `<plugin>`, which names a library, is refused or dropped, as
you [choose](sdf-profile.md#settings), and never loaded. An entity the document declares is not expanded; a
reference to it stays as text.

When the bundle writer writes, every destination must lie inside the output directory; one that does
not is refused with a located diagnostic and nothing is written. The rule, the roots and the one way
to widen them are stated in [asset resolution](asset-resolution.md#containment).

### Zip archives

**A zip archive given to `zip_source` is untrusted.** Whoever wrote it and whatever its bytes are, the
archive:

- writes nothing outside the source's own scratch directory. A name that is absolute, climbs, or holds a
  backslash or a drive letter refuses the archive before anything is written, and a file is only ever
  created new, never written over another;
- plants no link. An entry that is anything but a plain file or a folder refuses the archive;
- unpacks no more than your ceilings allow: 1 GiB for one file, 4 GiB in total and 65,536 entries, unless
  you set others. The folders that names imply and the archive does not list are held to the number of
  entries once more. A file is stopped at the size it declares, whatever its data holds. With
  `by_manifest()` a file below two nested packages is written for each, so the disk can take twice the total;
- costs no more time than its size and your ceilings account for. Entries that share compressed data are
  each inflated, so an archive whose entries claim more of it together than the archive holds is refused;
- cannot keep its scratch directory from being removed with the source. A name of more than 128 elements
  refuses the archive, since removing a deep enough tree can fail for want of open files.

A load that needs a refused archive, or a package that could not be unpacked, refuses too. No other copy of
the package is quietly used in its place.

**The description inside is not made safer by this. It is trusted as any other description is.** Its
expressions are evaluated under the same [rules](evaluation.md), its paths are held to the same
containment, and everything under "What is not defended" below applies to it. Do not load a robot from an
archive whose author you would not trust with a plain directory.

A crash, a hang or a write outside the scratch directory that an archive's bytes can cause is a defect and
is fixed. Two things are outside the promise: another program running as you that changes the scratch
directory or the archive file meanwhile, and the memory that the list of entries takes, which is bounded by
the size of the archive and not by a ceiling.

The promise is held by tests. `tests/fixtures/zip/hostile` holds archives with an escaping name, a link
and the other kinds of refused entry, and `zip_source_hostile` requires each refusal. `zip_source_limits`
and `zip_source_folders` judge every ceiling at its value and one above, and `zip_source_overlap` does the
same for the compressed bytes. `zip_source_fuzz` opens arbitrary bytes under the address sanitizer. It
requires that nothing appears in the temporary directory beside the source's scratch directory, that a
package holds no link and nothing over a ceiling, in bytes or in number, and that nothing is left behind.
`zip_source_stack` and `zip_source_damage` hold a whole copy of the package below a refused one and
require that the load refuses. What is refused, and how to change the ceilings, is in [loading from a zip
archive](zip-source.md#what-is-refused).

### Accepted risks

**What is not defended.** Each of these is an accepted risk, not a defect:

- **Time of check to time of use.** A path is judged when it is resolved and opened afterwards, and a
  file or a link swapped in between is not seen by the check. Where meios opens an include or an
  auxiliary document under the root that admitted it, the open walks down from that root and refuses
  to follow a link on the way, which narrows that window without closing it. A mesh is handed to your
  program as a path, and what your program later opens there is outside the check.
- **Links swapped during a load.** A link that changes between two reads of the same load can make
  the two reads disagree.
- **Memory that grows with long names.** A record repeats the name of the link, frame or joint it belongs
  to, so a document with one very long name and many items that refer to it takes far more memory than its
  size. An SDF file of 392 KB took 905 MB. Error messages are shortened and do not grow that way.
- **Hostile or racing filesystems.** A filesystem that answers differently from one question to the
  next, or another process rewriting the tree while it is read, is outside the model.
- **A description written to escape on purpose.** A description built to probe for a way past the
  rule is the case the trusted-author assumption excludes.
- **The non-path surfaces.** `$(env)`, `$(optenv)`, the command layer and the Python evaluator are
  not covered here. The Python evaluator's restricted class checks an expression's syntax tree
  against named rules and refuses a double-underscore name, a traversal through string formatting, a
  builtin outside its table, a frame or code attribute and an auxiliary path outside containment; its
  table withholds names as well, leaving `vars` unbound and admitting `type` with one argument only.
  That check is a guard against an expression reaching further than its author meant.
  It is not a sandbox: a list of refused shapes cannot be shown to cover every route through the
  interpreter, so a description from an author you do not trust is not to be loaded under
  `meios::eval-python` at all, under either class. The
  [evaluation guide](evaluation.md#meioseval-python-an-explicit-backend) states the rules.

## Review policy

**A finding outside this model is recorded as accepted, not fixed.** A review that reports a way to
reach a file through a race, a swapped link, a hostile filesystem or a description built to escape is
answered by pointing here. A finding inside the model, an accidental `../`, absolute path or link
that loads a file under no admitted root, is a defect and is fixed. So is any way for the bytes of a zip
archive to break the promise [above](#zip-archives).

**A file v0.2.2 loaded that now refuses as uncontained is refused on purpose.** Such a file, refused
under `uncontained_asset` only because its path reaches outside every admitted root, is the rule at
work, not a defect, and a review does not reopen it. Registering the file's directory as a package
root, or as a directory layer's root, admits it again. This covers only refusals the containment rule
causes: a package that discovery no longer finds, or finds under another name, is a defect and is
fixed.
