# Loading from a zip archive

`meios::zip_source` puts a zip archive into a source stack. The packages in it answer `package://`,
`model://` and `$(find)` as a directory of packages does, xacro and YAML files in it are read, and every
mesh and texture reaches your program as a file on disk. The archive is only read, never changed.

It is a target of its own, `meios::source-zip`, off by default. `MEIOS_SOURCE_ZIP_SUPPORT` builds it, and
its one dependency beyond the core is miniz. [CMake integration](cmake-integration.md) has the option,
the installed component and what an install needs.

The archive is for programs that use the library. The `meios` command line opens none: a command that
reads the document fails on one and says why, and for a `--package-path` that is a file it warns. Unpack the archive for it.

## Opening one

<!-- meios:snippet name=zip-load tu needs=source-zip -->
```cpp
#include <meios/urdf.h>

#include <meios/source_zip/zip_source.h>

#include <meios/io/source_stack.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <iostream>

int main()
{
    meios::log_sink_s out{std::cerr};
    meios::capturing_log_sink capture{out};
    meios::source_stack sources{meios::zip_source{meios::zip_input::file("arm_description-1a2b.zip"),
                                                  meios::zip_layout::one_package("arm_description", "arm_description-1a2b"),
                                                  capture}};

    const meios::served_reference document{"arm_description", "urdf/arm.urdf.xacro"};
    const auto loaded = meios::load_urdf(document, meios::urdf_load_options{}, sources, capture);
    if (!loaded)
        return 1;
    std::cout << loaded->robot.links.size() << " links\n";
}
```

A `served_reference` names the document by its package and its path in it. The stack may hold other
layers too, a directory say, and a description on disk may use packages of the zip: load its path with
the same stack.

An SDF description loads from an archive in the same way, with `load_sdf`:

<!-- meios:snippet name=zip-load-sdf tu needs=source-zip -->
```cpp
#include <meios/sdf.h>

#include <meios/source_zip/zip_source.h>

#include <meios/io/source_stack.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <iostream>

int main()
{
    meios::log_sink_s out{std::cerr};
    meios::capturing_log_sink capture{out};
    meios::source_stack sources{meios::zip_source{meios::zip_input::file("models.zip"), meios::zip_layout::by_folder(), capture}};

    const meios::served_reference document{"rover", "model.sdf"};
    const auto loaded = meios::load_sdf(document, meios::sdf_load_options{}, sources, capture);
    if (!loaded)
        return 1;
    std::cout << loaded->robot.links.size() << " links, " << loaded->robot.floating_roots.size() << " of them free\n";
}
```

A mesh that the document names as `model://rover/meshes/hull.dae` is found in the archive, since the source holds
the package `rover`, and so is a relative one. The model is the one that the unpacked directory gives. Only the
paths differ, those of the files and those in the locations.

An archive in memory opens with `zip_input::bytes(data, "robot.zip")`. The source keeps the bytes it is
handed, and the name stands in every diagnostic where a file's path would.

**Ask `opened()` when you want to know before you load.** An archive that cannot be read, or that is
refused, is reported once, when the source is constructed, through the log you gave it. The source then
fails every lookup, so a load over it refuses.

[`examples/sources/zip_source.cpp`](../examples/sources/zip_source.cpp) is a whole program.

## Which folders are packages

You always say so. There is no default, and meios does not guess from what the archive looks like.

| Layout | What it serves | When to use it |
|---|---|---|
| `zip_layout::by_folder()` | Each folder at the top of the archive is a package of that folder's name. | You zipped a directory of packages. |
| `zip_layout::by_folder("ws/src")` | Each folder directly inside `ws/src` is a package. | The packages lie deeper. |
| `zip_layout::one_package("arm")` | The whole archive is the package `arm`. | You zipped the contents of one package, or [`bundle`](asset-resolution.md#serialization) wrote the archive. |
| `zip_layout::one_package("arm", "arm-1a2b")` | The folder `arm-1a2b` is the package `arm`. | The archive a source host makes of a repository holding one package. |
| `zip_layout::by_manifest()` | Each folder holding a `package.xml` is a package of the `<name>` in it. | A workspace, or the archive of a repository holding several packages. |

**An archive downloaded from a source host has one folder at its top, named after the repository and a
commit or a tag.** By folder, that name would be the package, and no `package://arm_description/...`
would find it. Name the package yourself with `one_package`, or use `by_manifest()`, which reads the names
and so does not depend on the commit.

A bundle opens with `one_package` under the bundle's name, and its document is the file of that name:
`one_package("bot")` and `served_reference{"bot", "bot.urdf"}`.

An inner folder is written with `/` and found by its exact name. One that the archive does not hold
refuses the archive. A file outside every package is never served.

By manifest, the rules are close to those of a ROS workspace:

- Nothing below a package is looked at for further packages, except below one at the archive's root.
- A `CATKIN_IGNORE` file hides its folder and all below it; at the archive's root it hides only a package
  there.
- Two packages with one name, or with names differing only in ASCII letter case, refuse the archive, and
  the message names both folders.
- A `package.xml` that does not parse, or gives no name, is one warning and lists no package. One that is
  damaged, is larger than 8 MiB or gives a name that cannot name a folder on every system refuses the
  archive.
- Only `package.xml` counts. The older `manifest.xml`, which `ros_package_source` accepts, makes no
  package here.
- The packages lie side by side under their names, wherever they lie in the archive, so
  `$(find arm)/../hand` is the package `hand`.

## Names

A file is found by the exact bytes of its name, on every operating system. `Meshes/a.stl` does not find
`meshes/a.stl`, also where the disk would. That holds for a `package://`, for a path below a `$(find)`,
for a relative path and for an include pattern such as `parts/*.xacro`, which matches the names the
archive holds.

`$(find arm)` gives the directory the package was unpacked to, `$(dirname)` and a relative
`xacro.load_yaml` work, and a relative mesh is read beside the file that writes it.

## How long a path lives

**A path the source handed out is readable until the source is destroyed.** The first lookup into a
package unpacks the whole package into a directory of its own under the system's temporary directory,
and the source removes that directory with itself. A source in a stack lives as long as the stack.

So keep the stack for as long as you read the files a model names. A model that outlives its stack is
still a complete model, but its `resolved_path` and `resolved_texture` name files that are gone. To keep
an asset for longer, read it or copy it while the stack lives, or write the robot out with `bundle`.

The directory stays behind where a file in it cannot be deleted, as on Windows while a program holds it open,
and where the process is killed before the source is destroyed.

Two sources over one archive unpack twice, each into its own directory. Use one source from one thread at
a time, as every other source.

An archive opened from a file stays open while its source lives. Do not rewrite it in that time: what was
unpacked is unaffected, and what was not is likely to read as damaged.

## What is refused

### The whole archive

One entry that breaks a rule refuses the archive, whichever package holds it and whether or not your
description names it. The answer is the same on every operating system. The code is
`archive_entry_refused`, and the message names the archive and the entry.

- **A name that could leave its folder:** absolute, with a `..`, `.` or empty element, with a backslash or
  with a drive letter. A leading `./` is dropped and accepted.
- **A name that some system cannot store:** a colon, any of `< > " | ? *`, a control character, an element
  ending in a dot or a space, a name Windows reserves such as `con` or `nul.stl`, or bytes that are not
  UTF-8.
- **Two names that are one:** equal, differing only in ASCII letter case, folders included, or one name
  that is a file and a folder.
- **Anything but a file or a folder.** A symbolic link is refused here, so an archive of a repository that
  holds one does not open. Unpack such an archive yourself and use a `directory_source`.
- **A name of more than 128 elements,** the folders and the file counted. This one is refused with
  `archive_limit_exceeded`, and no option changes the limit: the source could not be sure to remove a deeper
  tree again.
- **More compressed data than the archive holds.** The compressed sizes in the list may not add up to more than
  the size of the archive. They do only where entries share data, which would be unpacked again and again.
- **Data meios does not read:** an encrypted entry, or one stored by a method other than deflate or none.

An archive that is no zip, is cut off or cannot be opened or read is refused with `unreadable_archive`.

### One package

These come up when a package is unpacked. The package refuses, and the archive's other packages are still
served.

- A file whose data is damaged: `unreadable_archive`.
- An archive file that can no longer be read, on a share that went away say: `unreadable_archive`, with a
  message that says so. Nothing is known about the file inside, so this is not damage.
- A file that holds more data than it declares: `archive_limit_exceeded`. Unpacking stops at the declared
  size.
- Two names that the disk takes for one, on a disk that folds more than ASCII letters:
  `archive_entry_refused`.
- A file or a folder that cannot be written, because the disk is full or the path is too long:
  `asset_write_failed`.

The message names the entry at fault. Where no one entry is, it names the package's folder in the archive, or
the archive alone for a package at its root.

**A refusal ends the lookup.** No lower layer's copy of the package is used in place of a refused one, no
file of the same name beside your document is, and an include marked `optional` refuses too. A package that
an opened archive does not hold is another matter: the next layer is asked for it, as always.

The `operation_failure` behind such a refusal holds a `meios::zip_errc`, or the operating system's own code
where the archive could not be read or a file could not be written.

`answers()` says whether the archive holds the name, also for a package that was refused.

### One file

A file the package does not hold is a missing file. It is graded by the missing-asset policy, as it is in
a directory.

## Ceilings

An archive is refused with `archive_limit_exceeded`, before anything is written, when it declares more
than this:

| Member of `zip_options` | Default | What it bounds |
|---|---|---|
| `file_bytes` | 1 GiB | one file, unpacked |
| `total_bytes` | 4 GiB | all files of the archive together, unpacked |
| `entries` | 65,536 | entries, the folders it lists among them, and separately the folders that names imply |

```cpp
meios::zip_options options;
options.total_bytes = 256 * 1024 * 1024;
meios::zip_source zip{meios::zip_input::file("robot.zip"), meios::zip_layout::by_folder(), options, log};
```

A value equal to a ceiling is accepted. A ceiling set to zero takes its default, so none can be turned off
by accident; for more, set a larger number.

An entry `arm/meshes/a.stl` implies the folders `arm` and `arm/meshes`, which are made on disk whether or not
the archive lists them. Those it does not list are counted apart from the entries, each once however many
names share it, and held to the same number. So its packages hold at most twice `entries` files and folders,
and one that lists exactly `entries` entries opens as long as its names imply no more folders than that.

`total_bytes` counts each file once, and `entries` each file and folder. With `by_manifest()`, a package
at the archive's root also holds what the packages below it hold, so that is unpacked twice and can take
up to twice both on disk. The list of entries is read into memory before it is counted, so its size is
bounded by the size of the archive and not by `entries`.

## Damaged files

A file is damaged when its data does not inflate, ends early or fails its checksum. By default it refuses
its whole package, also where no document names the file.

To use the rest of such a package, set `options.damage = meios::zip_damage::refuses_entry`. The package is
then served without the damaged files:

- Unpacking logs one `unreadable_archive` warning for each of them.
- The load that unpacks the package gets those warnings too, and no longer claims
  `completeness::parsed`. A later load over the same source that does not use such a file is clean.
- A load that uses such a file refuses, through an optional include, a pattern that matches it and a
  lowered missing-asset policy too.
- `answers()` says yes for a damaged file until its package is unpacked, since nothing has read the data
  before then.
- With `by_manifest()`, a damaged `package.xml` lists no package, so a lower layer may answer for that name.

The option covers damage alone. Everything else on this page refuses as it does without it.

## What a diagnostic says

A diagnostic about a file from an archive names it as `robot.zip!/arm/urdf/arm.xacro:12`: the archive as
you spelled it, the entry's whole name in the archive, and the line. The temporary directory does not
appear. So does the location in each record a load delivers.

**Such a location is a name to show, not a path to open.** To open a file, use the resolved path of the
mesh or the texture.

For xacro input the line and the column count in the expanded text, as for a directory, so a column can
also differ from the one the same description gives from a directory, where a `$(find)` stands before it on
the line.

A piece of the library that you drive yourself, with a path in hand and no source stack, repeats the path
it was given: `package_writer`, `zip_writer`, `scan_args`, `read_asset_text`, a scanner or an evaluator.
For a file from an archive that path lies in the temporary directory.

## Writing the robot back out

This section is about a robot from a URDF or xacro file. The writers refuse an SDF model with a
[floating root](sdf-profile.md#links-that-nothing-holds), and so nearly every one.

**Flatten a robot from a zip with the stack you loaded it with:**
`meios::flatten(robot, sources, out, log)`. Every mesh and texture that is a file of the archive is then
written as `package://<package>/<path>`, also where the description names it by a relative path, and so is
each path of the archive's files in an extension. The document can be saved
anywhere, and loads again with the same archive in the stack.

The overload without the sources refuses such a robot with `unwritable_model` and writes nothing, in two
cases:

- The document would hold a path of the temporary directory, as an extension can, which names nothing once
  the source is gone.
- A relative reference was answered by a file of the archive. Beside the written document there is no such
  file.

It has to be the same stack. A new source over the same archive has another temporary directory and does
not recognize the paths. A name of a link or a joint that holds such a path is refused by both.

`bundle_to_folder` and `bundle_to_zip` take the sources already and copy the files, so a bundle needs
nothing more. A bundle written to a zip opens again, unless a file name in it holds a colon: the writer
allows one, and this reader refuses it.

The details of what is written are in [asset resolution](asset-resolution.md#serialization).

## Whom you trust

The archive is not trusted, whoever wrote it. The robot description in it is trusted as any other
description is, and coming out of an archive makes it no safer. The
[security page](security.md#zip-archives) says what that means.
