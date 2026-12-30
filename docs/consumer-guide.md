# Consumer guide: `load_urdf()` → `model`

The consumer tier is a single call. Hand `load_urdf()` a path to a URDF or xacro description; it reads the
file, expands xacro through the native evaluator compiled into the library, resolves `package://` and
`$(find)` references, builds a global material table, and reconstructs the kinematic topology. The
call needs no interpreter and no capability you have to switch on — a default `urdf_load_options` already
carries the reader that answers an expression asking for an auxiliary configuration document. What
you get back is an
`expected<load_result, load_error>`: on success a `load_result` carrying the fully resolved `robot`,
every diagnostic the load raised, and the completeness claims the result is willing to make; on
failure a typed `file:line` diagnostic on the error channel, alongside that same diagnostic list.
There is no intermediate serialization format and no silent partial result — a description that
cannot be resolved fails loudly, and that includes one whose `package://` meshes are not there. The
[resources guide](resources-guide.md) covers how to opt into loading a description without its
assets, and what the result tells you when you do.

A description in SDF has a call of the same shape, `load_sdf()`, and the
[last section](#loading-an-sdf-description) is about it. What the sections before it say of the result, the
meshes and the failure channel holds for both.

## Loading a description and reading the model

A successful load hands back a `load_result` whose `robot` is the model, alongside the full
`diagnostics` list and the completeness `claims` derived from it. The `model` carries the flattened
`links`, `joints`, and `materials`, plus a reconstructed `topo` whose `order` is the root-first
visitation sequence and whose `parent_of` gives each link's parent by index (a root reports `-1`).
The program below loads a description, reports the diagnostic on failure, and walks the topology on
success.

<!-- meios:snippet name=load-and-read tu -->
```cpp
#include <meios/urdf.h>

#include <cstddef>
#include <iostream>

int main()
{
    const auto loaded = meios::load_urdf("two_link.urdf");
    if (!loaded)
    {
        const meios::load_error &err = loaded.error();
        std::cout << "load failed at " << meios::to_string(err.loc) << ": " << err.message << '\n';
        return 1;
    }

    const meios::model<double> &robot = loaded->robot;

    std::cout << "loaded " << robot.links.size() << " links\n";

    std::cout << "root-first order:";
    for (const int index : robot.topo.order)
        std::cout << ' ' << robot.links[static_cast<std::size_t>(index)].name;
    std::cout << '\n';

    for (std::size_t i = 0; i < robot.links.size(); ++i)
    {
        const int parent = robot.topo.parent_of[i];
        if (parent < 0)
            std::cout << robot.links[i].name << " is the root\n";
        else
            std::cout << robot.links[i].name << " descends from "
                      << robot.links[static_cast<std::size_t>(parent)].name << '\n';
    }
}
```

## Opening a mesh or a texture

Open `mesh::resolved_path`, and for a material `resolved_texture`. Each names the file the reference
resolved to. It is empty where the file was not found, or on Windows where the active code page cannot spell
its path, and you lowered the missing-asset policy to let the load succeed all the same.

`mesh::filename` and `material::texture` are the reference as text, for writing a document or showing to a
person, and not a path to open. The text is the authored one in most cases, `package://` and `model://`
references among them. A relative path that an included file writes, and that was found beside that file, is
held as the top-level document would name the file: `meshes/a.stl` in `parts/part.xacro` becomes
`parts/meshes/a.stl`, or a `package://` reference where the included file belongs to another package. Do
not compare it with the text of the source files. The rule is in
[asset resolution](asset-resolution.md#serialization).

## The failure channel is not optional

`load_urdf()` returns `expected`, not a `load_result`, precisely so that a broken description cannot
masquerade as an empty-but-valid robot. Check the result before dereferencing it. On failure the
`load_error` carries a `loc` (the `file:line:column` where resolution gave up), a human-readable
`message`, a typed `code` you can switch on instead of matching message text, and the same
`diagnostics` list the success arm carries — the primary error names where resolution gave up, the
list says everything else the document raised on the way there.

## A caveat consumers must know

`load_urdf(path).has_value() == true` does **not** mean the description resolved without complaint. The
convenience overload is silent by default: it surfaces the first fatal error through the `load_error`
channel and drops every `level::warn` diagnostic — an unresolved `package://` reference, a
`<visual>` naming a material nothing defines under a `warn` material policy, a topology issue under a
`warn` policy. (A material name *collision* is not one of these: it fails the load outright at every
setting.) If you need to see those
warnings, inject a `log_sink` using the three-argument overload. The engine guide shows how to
capture diagnostics into your own record type; the same sink works for a pure consumer. The result's
`diagnostics` list holds them too, with no sink at all.

Two warnings are about a load that found every asset, and are worth showing to whoever maintains the
description, because the file used may not be the one they meant:

- `ambiguous_asset_base`: a relative path in an included file was found beside the top-level document
  instead, or names a different file in each of the two places. It withdraws no claim. The code has one
  more use: no text is sure to lead a document written from the model to the same file.
- `unresolved_asset` at warning level, with a message saying `passed over in layer`: a source layer failed
  on the file, on a link that loops or a permission denied say, and a lower layer's copy was used. **This
  withdraws `deployment_complete` although every asset resolved**, since the layer you configured could not
  be read. A program that refuses to run without the claim refuses here too. A message saying
  `cannot be resolved beside that file` reports the same of the directory of an included file.

## Loading an SDF description

`meios::load_sdf` in `meios/sdf.h` reads an SDF file into the same `model`. Link `meios::sdf`, which
`meios::urdf` does not bring along:

<!-- meios:snippet name=load-sdf-model tu -->
```cpp
#include <meios/sdf.h>

#include <iostream>

int main()
{
    meios::sdf_load_options opts;
    opts.package_roots = {"/opt/gazebo/models"};

    const auto loaded = meios::load_sdf("/opt/gazebo/models/rover/model.sdf", opts);
    if (!loaded)
    {
        std::cerr << meios::to_string(loaded.error().loc) << ": " << loaded.error().message << '\n';
        return 1;
    }

    const meios::model<double> &robot = loaded->robot;
    for (const meios::link<double> &node : robot.links)
        std::cout << node.name << '\n';
    for (const meios::floating_root<double> &item : robot.floating_roots)
        std::cout << item.link << " moves freely and starts at a height of " << item.initial.translation.z << '\n';
}
```

**`robot.floating_roots` lists the links that no joint holds**, each with its place in the world as `initial`.
Read it before you place anything: a mobile robot stands free in its description, and the
height at which it starts is there and in no joint. The list is empty after a URDF load, and where the
[world holds](sdf-profile.md#a-robot-joined-to-the-world) the whole model. Each floating root is a root in
`robot.topo` too, and so is the link `world` if a joint names it, so an SDF model may have several roots.

**`robot.loops` lists the loops of a closed mechanism**, such as a four-bar linkage. The joints of `robot.topo` form a tree,
and each loop is cut at one joint that is not part of it. That joint is in `robot.joints` as well, after all others and with
`closes_loop` set, so **a walk along `robot.joints` has to skip the ones with `closes_loop`**, or it meets a link a second
time. The constraint in `loops` says where the joint sits on each of its two links, and your solver has to keep the two places
together. [Where a loop was cut](engine-guide.md#where-a-loop-was-cut) shows how. A model without loops, as every one from a
URDF load is, has an empty list and `structure::tree` as its `kind`, and one with loops has `structure::closed_chain`.

`robot.frames` has the named frames, and `robot.extensions` the sensors and all that the model has no other place for.

**The options of the two formats are separate types with a common base,** `common_load_options`:

| Member | `urdf_load_options` | `sdf_load_options` |
|---|---|---|
| `on_missing`, `strict`, `package_roots` | yes | yes |
| `plugins` | no | yes: a `<plugin>` refuses the load unless you set `plugin_policy::drop` |
| `topology`, `materials`, `eval`, `includes`, `backend`, `yaml`, `args` | yes | no, since SDF has neither xacro nor these policies |

**A file that names its own package needs a package root, too.** Gazebo models often write
`model://rover/meshes/hull.dae` for a mesh beside them. The path you load does not say which package it lies in, so
name the directory above it in `package_roots`, as the example does. Without it the load refuses with
`unresolved_asset`.

Which parts of SDF are read, and which refuse, is the [SDF profile](sdf-profile.md).
