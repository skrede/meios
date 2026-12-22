# Troubleshooting: a diagnostic code, or a message that stopped your build

This page is keyed on what you have in front of you — the code the library handed you, or the line
your configure stopped on. Each entry says what it means in your terms, what to do about it, and
which guide owns the rule behind it. Those guides state the rules; this page does not repeat them.

## Where a diagnostic comes from

meios installs no output stream of its own, so nothing is printed unless you ask. Every diagnostic is
handed to a `log_sink` you supply, and the same diagnostics are carried on the result of the load
whether it succeeded or failed. A program that injects no sink sees nothing at the moment a
diagnostic is raised and reads them off the result afterwards instead.

A `capturing_log_sink` forwards every record to an inner sink and keeps all of them; a
`capture_window` taken over that sink answers for one load only, so one sink can serve several loads
without a later one inheriting an earlier one's errors. Each record carries the code, the
`file:line:column` it was raised at, the message, and — where the operating system was involved — the
cause it reported.

The stream sink `log_sink_s`, which the command line writes through, writes each record on one line
whatever its text holds: in the location and the message a tab, a carriage return or a line feed is
written `\t`, `\r` or `\n`, a backslash `\\`, any other control byte, and a byte that begins no UTF-8
sequence and lies in 0x80..0x9F, as `\x` and two hex digits, and a C1 control, U+2028 or U+2029 as
`\u` and four hex digits; a byte above 0x9F that begins no sequence is copied as it is. A record
therefore holds no raw control, so text an author writes or an expression yields cannot split a record
or forge one, and every backslash in it begins an escape, so a record can be read back to the text
raised. On Windows, where meios writes a path in the ANSI code page with backslash separators, a path's
separators appear doubled in a record, and a code-page character whose byte lies in 0x80..0x9F, such
as `’` in Windows-1252, appears as `\x` and two hex digits. A sink your program supplies receives each
message as raised, control characters included.

**A successful load is not the same as a clean load.** A value on the success arm says meios produced
a model, not that the document was clean. Branch on the three completeness claims the result carries
rather than on the presence of a value; the reasons are in
[known limitations](known-limitations.md#diagnostics).

The programs under `examples/diagnostics/` capture diagnostics, print them, and branch on the claims,
end to end.

## Reading the diagnostics of one load

<!-- meios:snippet name=read-diagnostics tu -->

```cpp
#include <meios/urdf.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <iostream>

int main()
{
    meios::log_sink_s stream(std::cerr);
    meios::capturing_log_sink capture(stream);
    const meios::capture_window window(capture);

    meios::load("arm.urdf", meios::load_options{}, window.log());

    for(const meios::captured_diagnostic &record : window.records())
        std::cout << meios::to_string(record.loc) << ": " << meios::to_string(record.code) << ": "
                  << record.message << '\n';

    return 0;
}
```

`to_string` on the code gives you the spelling used throughout this page, so the entry you need is
the one whose row names it.

## Diagnostic codes

Search for the code you were handed. Codes that share a cause and an action share a row, and every
row names each code it covers, so grouping never hides one.

### meios could not read a file

| Code | What it means | What to do |
|---|---|---|
| `cannot_open` | A file could not be read: the document you handed `load()`, a resource an expression asked for, or an asset being copied into a bundle. The record carries the operating system's own reason as its cause. | Check the path exists and that the process may read it. A `package://` reference that reached no file is a different code — see [meios could not find an asset](#meios-could-not-find-an-asset). |

### The bytes are not a document meios reads

| Code | What it means | What to do |
|---|---|---|
| `xml_parse_error` | The XML did not parse. The message carries the parser's own description, anchored at the offset where it gave up. A character reference naming a character XML 1.0 does not allow (a C0 control other than tab, line feed and carriage return, NUL, a surrogate, U+FFFE or U+FFFF, or a value past U+10FFFF) refuses here too, at its own `file:line`, whatever the document-validity setting. | Fix the markup at the reported `file:line`. Replace a refused character reference with the character it should be, or drop it. |
| `non_robot_root` | The root element is something other than `<robot>`. | Hand `load()` a URDF document. An SDF or a launch file is not one. |
| `no_links` | The `<robot>` element declares no `<link>` at all. | A description with no links describes no robot; see [the profile](urdf-profile.md#rules). |

### XML the document should not contain

| Codes | What it means | What to do |
|---|---|---|
| `duplicate_attribute`, `additional_root_element`, `trailing_content`, `comment_interrupting` | The document is not well-formed in a way the XML parser tolerated but the profile does not: an attribute written twice, a second root element, text after the root, or a comment interrupting an element's text. | Fix the markup. These four are graded together by the document-validity setting — refused under the strict default, disclosed at warning level under the permissive ones. What each setting does is in [the profile](urdf-profile.md#where-this-profile-decides-on-its-own-authority). |
| No code | A raw `<` inside an attribute value, as in `name="l_${c < 2}"`. meios reads it as the character and raises no diagnostic, while a stricter XML reader, xacro's among them, refuses the whole document. The `attribute_value_raw_less_than` row of the divergence manifest holds the difference. | To have a document every reader accepts, write it `&lt;`, as in `name="l_${c &lt; 2}"`. |

### Content meios does not read

| Codes | What it means | What to do |
|---|---|---|
| `unknown_element`, `unknown_attribute` | Content the profile does not describe. It is not read into the model, and the drop is named at its own `file:line` rather than passed over. It never fails a load, and it withdraws the parse claim so you can branch on it. Both codes belong to the URDF reader; an attribute a xacro element does not use warns without a code, as the table of the expansion's notes and warnings below states. | Nothing, if you did not need that content in the model. [The profile](urdf-profile.md#rules) states what is described. |
| `extension_ignored` | A URDF element declares a default namespace, `xmlns="..."`, which is ignored: URDF elements are in no namespace, so the element and its unprefixed children are read as if it were not there. The message names the URI. **This is not an error**, and it clears no completeness claim. | Nothing, or remove the declaration. If it is meant for a foreign element, move it onto that element. |
| `unbound_prefix` | An element or an attribute was dropped because its name leads to no namespace: no declaration in scope binds its prefix, the declaration that does is illegal, such as `xmlns:p=""`, or the name is malformed, such as `a:b:c`. The same code names an illegal declaration itself, on a URDF element or inside a delivered extension. It is located, never fails a load, and withdraws the parse claim. | Declare the prefix with `xmlns:prefix="..."` on the element or above it, or remove the content. |
| `duplicate_expanded_attribute` | One element carries two attributes with the same namespace URI and local name under different prefixes, such as `a:part` and `b:part` with `a` and `b` bound to one URI. The load fails at **every** policy setting, wherever in the document the element is, and nothing is delivered. | Remove one of the two, or bind the prefixes to different URIs. |
| `foreign_element_dropped` | Foreign content was dropped although its name resolves: an extension tree nests deeper than 128 levels, or an inline `<material>` defined again under one name gives a namespaced attribute another value than the definition the model keeps. It never fails a load and clears no completeness claim. | Flatten the tree, or give the definitions the same value or different names. |
| `undelivered_data` | An info record: the model holds frames, extensions, floating roots or loop constraints, and your sink has no callback for that stream (`on_frame`, `on_extension`, `on_floating_root` or `on_loop`). One record per stream gives the count and the callback, logged before the sink's `finish`; the data is not delivered. **This is not an error** and it clears no completeness claim. | Add the callback the record names to your sink, and `static_assert(meios::takes_frames<your_sink>)` or its sibling for that stream to catch a misspelled one. Nothing, if you do not want that stream. [The engine guide](engine-guide.md#optional-callbacks-for-the-rest-of-the-model) lists the callbacks. |
| `unsupported_version` | A `<robot>` carries a `version` attribute other than `1.0`. | Remove the attribute or set it to `1.0`. |

### A name or a reference that does not hold

| Codes | What it means | What to do |
|---|---|---|
| `empty_name`, `duplicate_name`, `undeclared_link`, `dangling_mimic` | An identity or a reference in the document does not hold: a name absent, empty or blank; a name a second element already carries; a `<parent>` or `<child>` naming a link the document never declares; a `<mimic>` whose target is undeclared or is the joint itself. | Fix the document. These are refused at **every** policy setting — no setting softens them, because a reference to something never declared is exactly the input that turns into plausible physics if it is read anyway. [The profile](urdf-profile.md#rules) names the rule behind each one. |

### A field meios could not read

| Codes | What it means | What to do |
|---|---|---|
| `missing_required_field`, `missing_joint_type`, `missing_geometry`, `missing_limit` | A part the profile requires is absent — a `<mass>`, a joint `type`, a `<geometry>`, a `<limit>` on a bounded joint, or one of the attributes those carry. The containing element is dropped rather than completed with a value nobody wrote. | Supply the missing part. [The profile's rule table](urdf-profile.md#rules) names the element and the attribute for each code, and states exactly where the drop stops. |
| `invalid_number`, `vector_arity`, `unknown_joint_type`, `unknown_geometry_shape`, `invalid_mass`, `invalid_inertia` | A value is present and meios refuses it: text that is not a finite number, a fixed-length vector with the wrong count, a joint type or geometry shape outside the declared set, a negative mass, or an inertia tensor that cannot describe a rigid body. | Correct the value. The verdict and the reasoning for each are in [the profile](urdf-profile.md#rules). |
| `zero_axis` | A `revolute`, `continuous`, `prismatic` or `planar` joint has an `<axis>` of all zeros, or one with no `xyz`, so it moves about no direction. **This is a warning, not a refusal**: the joint loads with the zero vector the document wrote, as urdfdom loads it, and no completeness claim is cleared. On a `fixed` or `floating` joint the same axis loads silently. | Write the direction the joint moves about. A consumer that normalizes the axis must branch on this code first, since the zero vector has no direction to normalize. |

### The robot's graph

| Codes | What it means | What to do |
|---|---|---|
| `additional_root`, `no_root_cycle`, `link_on_cycle`, `multiple_parents`, `unreachable_link` | Properties of the assembled graph rather than of the document text: more than one root link, no root at all, a link lying on a cycle, a link with two parent joints, a link no path reaches. These are what the graph policy grades. | Fix the joints. Do not set the graph policy to `skip` and then branch on the topology claim — that combination leaves the claim standing on a graph that was never checked, and it is a live defect recorded in [known limitations](known-limitations.md#diagnostics). |
| `invalid_topology` | A joint names a link that is absent from the model. The load rules refuse an undeclared reference long before this point, so this can only come from a model assembled by hand outside them. No policy grades it. | The model did not come from `load()`. Fix the code that built it; see the [engine guide](engine-guide.md). |

### A material nothing defines

| Code | What it means | What to do |
|---|---|---|
| `undefined_material` | A `<visual>` names a material that neither defines a color or texture of its own nor matches any robot-level `<material>`. | Define the material at robot level, or give the visual its own. The material policy grades this one. |

### meios could not find an asset

| Code | What it means | What to do |
|---|---|---|
| `unresolved_asset` | The reference is well formed and names a location meios is allowed to reach, and there is no regular file there — a missing mesh, a directory where a file was expected, or a `package://` no configured source supplies. On POSIX a directory that does not exist before a `..` in the path leaves it unresolved too, beside the document and in a `package://` path alike; Windows reduces the pair before the filesystem is asked and reads the file the spelling names. The missing-asset policy grades it. A mesh or an auxiliary document whose path names nothing lands here wherever the path would lie, under an admitted root or outside every one. So does a path that would lie under a configured root the operating system cannot resolve, a link that loops say; the cause names that failure. An auxiliary document that cannot be reached ends the load under this code as well: a relative `xacro.load_yaml` path is read beside the document that reads it and nowhere else, so a file that lies only under a configured root is not found. Under a root of dots alone, a mesh text written with a leading `.` is read under that root only where its leading elements reach a directory holding a `package.xml` or a `manifest.xml`; every other such text is read beside its document, so `./meshes/a.stl` lands here when nothing is beside the document, and so does the mesh text a find writes for a package directory without a `package.xml` or a `manifest.xml` under such a root. A `package://` mesh or auxiliary document that a source your program writes with `locate` alone declines lands here too, since such a source has no way to report a refusal. | Put the file where the reference names it, or register a source that holds the package. For a root that cannot be resolved, repair or remove it. A relative mesh path that a relative package root leads, the text `$(find p)` writes under `--package-path R`, is read under that root where nothing is beside the document. For a package found under a root of dots alone, give its directory a `package.xml`. For an auxiliary document, write the path as it lies from the reading document, or name it by its package, `package://p/v.yaml` or `$(find p)/v.yaml`; a find's text under a relative package root is itself a relative path, so from a document outside the working directory give the root as an absolute path, or read the document from the working directory. Note that silencing the diagnostic does not restore the asset: every setting of that policy withdraws the same deployment-completeness claim, so branch on the claim rather than on whether a warning appeared. If a relative mesh path written inside an *included* file will not resolve, that is a known defect and not your document — see [known limitations](known-limitations.md#sources-and-resolution) and [asset resolution](asset-resolution.md#base-context). |
| `lfs_pointer_asset` | The file resolved, and its contents are an unsmudged Git-LFS pointer rather than geometry. | Fetch the LFS objects for that checkout before the description is loaded. |
| `malformed_asset_uri` | The reference names no asset at all: a `filename` present and empty, a `<texture>` carrying no `filename`, or a `package://` URI missing its package name or its relative half. A package name made of dots alone, `package://./meshes/a.stl` or `package://../R/v.yaml`, names no package either, since it would name a root itself or the directory above it, and its message says `a package is named by its name alone, and this name is only dots`. An auxiliary document named `$(find <pkg>)/<rel>` whose package half is made of dots alone or holds a path separator, as a spec computed at run time can be, `'$' + '(find a/b)/v.yaml'`, is refused the same way, the second with a message saying `this name holds a path separator`. A `package://` mesh or auxiliary document whose package half holds a backslash, `package://a\b/meshes/a.stl` or `package://a\b/v.yaml`, written or computed at run time, is refused the same way on every platform, with the same message, since such a name would be a nested directory where a backslash separates paths. An auxiliary document of any of these shapes records this code, and the load then refuses under `unresolved_asset`, as unreachable. | Write both halves of the reference, and name the package by its name alone, with no separator in it, dividing it from the path with `/`. The accepted spellings are in [asset resolution](asset-resolution.md#accepted-forms). |
| `asset_write_failed` | meios's own environment failed — a source holding bytes could not create its scratch directory or could not write an asset into it. A full disk, or a temporary directory it may not write. It refuses the load at every setting and is deliberately never routed through the missing-asset policy, so a lowered setting cannot turn a full disk into a merely unresolved asset. | Check free space and that the temporary directory is writable. |
| `duplicate_asset_entry` | Your program offered the same file to a source twice, and the source is built to refuse the second offer. The first bytes keep resolving, every path already handed out still names that file, and nothing was left undeployed. | This says something about your program's configuration and nothing about the description. Offer each entry once. |

### meios will not reach an asset

These three are traversal controls. The reference is intelligible and meios declines to follow it;
that is the library working, not an obstacle between you and a load. Each has a lawful way to express
the same intent.

| Code | What it means | What to do |
|---|---|---|
| `uncontained_asset` | The path, as the operating system resolves it, lands under no admitted root: the directories of the document that reads it and of the top-level document, each configured package root, and each directory a source layer was configured with, the real directory of each found package's `package.xml` or `manifest.xml` among them. A `..`, an absolute path or a link leading outside them lands here, for an include, an auxiliary document and a mesh alike, a file the build generated into `build/<package>/` included, and no other root's copy of the same name is read instead. A path that names nothing lands under `unresolved_asset` or `unresolved_include` instead, wherever it would lie, except a `package://` include whose source layer finds the package's own directory outside every directory it admits, which refuses here whether or not the file is there, and no lower layer's copy is read. So does an include whose filename a `$(find p)` leads, where the first layer naming `p` finds `p`'s directory outside every directory it admits, optional or not, whether or not the file is there. A `package://` reference whose source layer finds the file outside every directory that layer admits refuses here too, and no lower layer's copy is read. The refusal names the reference's `file:line`; a bundle destination outside the output directory refuses here as well. | If the path was never meant to leave the tree, the reference itself is wrong. Otherwise register the directory holding the file as a package root or a source layer's root: authority is granted per directory and by name, and no setting turns containment off. See [containment](asset-resolution.md#containment) and the [threat model](security.md). |
| `unsupported_uri_scheme` | The reference carries a scheme meios does not follow — `http://`, `model://`, or any other. Only `package://` and `file://` are followed. | Express the reference as `package://` backed by a configured source, or as a path inside a root. |
| `unsupported_uri_authority` | A `file://` URI names a host. | Name a local file. Both the authority-less form and the explicit local-host form resolve; the rules are in [accepted forms](asset-resolution.md#accepted-forms). |

### An expression or a substitution did not evaluate

A property's value is evaluated when something first reads it, so a failure inside it is reported
where the value was written, not where the read was. The record's `file:line` is the failing span in
the innermost property's own value, and its message then names each property the read passed
through, innermost first, with where it was defined and where it was read:
`nothing in scope binds 'nope' when evaluating 'q' (defined at robot.xacro:3), read at robot.xacro:4
when evaluating 'p' (defined at robot.xacro:4), read at robot.xacro:5`. The last `read at` is the
line that first read the outermost property. A read with no site of its own, a macro parameter's `^`
default, names no `read at` for its step. Every code in this table, and `expansion_budget_exceeded`
below, reads this way when it is raised inside a property's value.

| Code | What it means | What to do |
|---|---|---|
| `undefined_property` | `${name}` names nothing the description bound. | Declare the property, or pass it as an argument. |
| `unresolved_arg` | `$(arg name)` has no value where the expansion reads it, or the command was given a second word, written or produced by a span. An argument binds where the expansion first reaches its declaration, so the message `$(arg name) has no value here: no caller supplied it, and no declaration the expansion has reached gives it a default` means one of three things: the use stands above every declaration of the argument, as the root of the Universal Robots `ur.urdf.xacro` reads `$(arg name)` before declaring it; the declaration the expansion reached has no `default`, which makes it a required argument; or the only declaration sits in a branch not taken or a macro never called, which binds nothing. | Pass the argument from the caller, `name:=ur` for `ur.urdf.xacro`; or give the declaration a default and write it above the first use, outside any conditional. Pass the command one argument name. |
| `unresolved_env` | `$(env VAR)` names an environment variable that is not set, or was given a second word, `$(env VAR x)`, which refuses before the variable is read. `$(cwd)` also refuses here where the working directory cannot be read. | Set it, or use `$(optenv VAR fallback)`, which is the form that tolerates absence. Give `$(env)` the variable's name alone. |
| `unresolved_find` | `$(find pkg)` names a package no configured source holds, names none, or was given more than one package name. A package name written as a rooted path, `$(find /opt/ws/p)`, names no package, even where that directory is a package inside a configured root. Nor does a name holding a path separator anywhere, `$(find a/b)`: it refuses before any source is asked, even where a configured root holds a package directory at `a/b`. A backslash is a separator only on Windows, so `$(find a\b)` written into a document refuses here on Windows alone; on POSIX it names the package directory `a\b`, while a `package://a\b/...` spelling refuses on every platform. Nor does a name made of dots alone, `$(find .)`, `$(find ..)` or `$(find ...)`, which refuses before any source is asked rather than name a configured root or the directory above it; its message says `a package is named by its name alone, and this name is only dots`. The command takes exactly one package name wherever it is written, so `$(find p q)` and `$(find p urdf)` refuse here, naming the second word. A tab after the package name is part of the name, since a command's words are separated by spaces alone, so `$(find p&#9;)` names a package no source holds and refuses here. In an include filename a find's package is resolved when the lexer reaches it, so a missing package refuses before the rest of the filename is read. Where a layer that serves only bytes, a memory source, is configured, a find as the filename's first token is instead decided by the lookup of the whole filename once the rest is read, so a refusal later in the filename comes first and a missing package then refuses under `unresolved_include`. | Add a source that holds the package, and write the package's name rather than a path to it. Give the command one package name and write the path within the package after its closing parenthesis and a separator, `$(find p)/urdf/c.xacro`. The source stack is described in the [evaluation guide](evaluation.md). |
| `unknown_substitution` | A `$(...)` command meios does not implement. A known command whose name a tab follows instead of a space, `$(find&#9;p)` or `$(arg&#9;y)`, is unknown too, since a command's words are separated by spaces alone. Three commands are recognized only in their exact form: the evaluation command where the text begins with `eval` and one space, so `$( eval 1)` and `$(eval)` are unknown under every evaluation policy; `$(cwd)`, so `$( cwd)`, `$(cwd )` and `$(cwd x)` are unknown; and the empty `$()`, so `$( )` is unknown. `$(dirname)` in a document expanded under no name refuses here too, since there is no file whose directory it could name. | The commands that are implemented are listed in the [evaluation guide](evaluation.md#what-evaluates). Separate a command's words with spaces, and write `$(eval expr)`, `$(cwd)` and `$()` with no space after the opening parenthesis. Give a document that uses `$(dirname)` a name. |
| `unterminated_substitution` | A `${` or a `$(` with no closing delimiter. | Close it. |
| `expression_error` | The expression was evaluated and failed — or the evaluator **refused** it under one of its five rules, in which case the message reads `meios refused the expression '<expr>': <rule>`. A refusal is a distinct failure kind that hard-fails under every policy, and the refused span is never copied verbatim into flattened output. A `$$` before anything but `{` or `(`, or ending the text, refuses here, with the message `a run of '$' escapes only a '{' or '(' that follows it: <rest>`, under every policy too: in an argument's default as well, at the declaration whether or not the argument is read, and straight after a span, before the span is evaluated. For a property's value the text is lexed only when something reads the property, so a stray `$$` in a property nothing reads does not refuse. The evaluation command with nothing after its space, `$(eval )`, refuses here: the command has no expression. An auxiliary document `xacro.load_yaml` reads that holds a value with no key, a `:` opening an entry with nothing before it, as the line `: x` after `b: 1` or `{b: 1, : x}`, refuses here, naming the line and column of that `:`, whether the document is written in UTF-8, UTF-16 or UTF-32. An auxiliary document holding a control character other than tab, line feed and carriage return, U+0000 to U+001F, DEL (U+007F), a C1 control other than next line (U+0080 to U+009F less U+0085), or the noncharacters U+FFFE and U+FFFF refuses here as one that does not parse, naming the character as U+XXXX with its line and column, in every encoding; a zero byte in a document with no byte-order mark is such a character unless the document is UTF-16 or UTF-32 throughout its first two characters. | For a failure, fix the expression. For a stray `$$`, remove it: a run of dollars is an escape only before `{` or `(`, where it writes one `$` fewer and the opener. For a value with no key, give it its key, or, where the null key is meant, write the explicit empty key, `? ` on the line before the `:`. For a control character, U+FFFE or U+FFFF, remove it, or, where a value needs a control character, write it as an escape in a double-quoted scalar, as `"a\x04z"`; for a UTF-16 or UTF-32 document read as UTF-8, write its byte-order mark. For a refusal, express the value without the refused construct: [what refuses, and by which rule](evaluation.md#what-refuses-and-by-which-rule) states each rule, and [what this costs](evaluation.md#what-this-costs) gives the lawful spellings for the three refusals that bite an innocent description. |
| `unsupported_expression` | A construct the core evaluator does not implement. Under a lenient evaluation policy the span is left in the output verbatim instead of failing. | Write the expression in the fixed grammar the core evaluator implements, or build with the evaluation enrichment, `meios::eval-python`, which evaluates the expression as Python and so carries constructs the fixed grammar does not, such as a generator expression or an f-string — see the [evaluation guide](evaluation.md). If you lower the evaluation policy, do not then branch on the parse claim: that combination leaves the claim standing on a document still carrying an unevaluated expression, and it is recorded in [known limitations](known-limitations.md#diagnostics). |

Two `expression_error` messages under `meios::eval-python` are about the interpreter, not the
expression, and follow `python evaluation of "<expr>" failed:`:

| Message | What it means | What to do |
|---|---|---|
| `the embedded Python interpreter did not start: <reason>` | The backend could not start CPython, most often because `PYTHONHOME` names a directory that does not hold the standard library of the interpreter the build found; CPython prints its path configuration to standard error beside it. The start is tried once, so every Python evaluation of the process refuses with this message. | Unset `PYTHONHOME`, or point it at the installation the build found, and run the program again. |
| `the interpreter's integer digit limit could not be held at 4300 digits, so a longer result is not refused: <reason>` | The backend started the interpreter and could not set its integer-to-text limit, typically because something the interpreter ran at startup, a `sitecustomize` module, replaced `sys.set_int_max_str_digits`. Only the process's first Python evaluation refuses with it; later ones run under the interpreter's own limit. | Find what replaces the function at startup (`python3 -c "import sys; print(sys.set_int_max_str_digits)"` in the same environment) and remove it. |

### A xacro construct

| Code | What it means | What to do |
|---|---|---|
| `unresolved_include` | An `<xacro:include>` names a file that could not be read. The cause carries the operating system's reason. | Check the path. A directory that does not exist before a `..`, `nonexist/../a.xacro`, refuses here on POSIX, beside the document, after a find and in a `package://` filename alike, naming the path it looked at; Windows reduces the pair before the filesystem is asked and reads the file the spelling names. Drop the missing element and its `..`. A `package://` filename holding `..` is opened as written, so through a link before the `..` it reads the file the platform opens, the one its mesh and its `$(find)` of the same spelling name, and a package directory that is itself a link is read through that link. Where such a filename finds nothing, the miss names it as written, `package://p/sub/../c.xacro`, rather than by its package and path. A relative filename is read beside the document that writes it (inside a macro body, the document that calls the macro), or, in a document a layer served, from that layer, and nowhere else: a configured source holding the same path does not stand in. Write the path as it lies from the including document, or name the file by its package. A package-qualified one needs its package held by a configured source. A document expanded under no name reads beside nothing unless your program sets `include_options::unnamed_document_directory` to the directory its relative includes lie in; its miss says that the document has no name and no directory was given for it. A `package://` filename whose package no source holds refuses here, and so does one whose package name is made of dots alone, `package://./a.xacro`, naming it as only dots, or holds a backslash, `package://a\b/a.xacro`, on every platform, naming it as holding a path separator: write the package's name and divide it from the path with `/`; a `$(find …)` one refuses under `unresolved_find` when the lexer reaches the find, except as the first token with a layer that serves only bytes configured, where it refuses here, naming the package and the path after it. A filename holding a find is substituted whole and read as a path. A filename absolute once substituted is read where it lands: an absolute spelling, a find held in a property or an argument and then written into the filename, `${d}/urdf/c.xacro` or `$(arg d)/urdf/c.xacro`, and a find composed with text that is not a separator, `$(find p)urdf/c.xacro`, which names the directory `purdf` beside the package rather than a file in it. Where nothing is there it refuses here, naming the path. A filename a find leads is read under the directory the layer that answered the find located, so a file only a later root's copy of the package holds refuses here, and so does a trailing separator after the file, `$(find p)/c.xacro/`. Where the first layer naming the package finds its directory outside every directory it admits, a find-led filename refuses under `uncontained_asset` instead, optional or not. Write a separator after the find and the path as it lies in the package. An isolated colcon install keeps each package under its own prefix, so `$(find p)/../q/a.xacro` lands where nothing is: write `$(find q)/a.xacro`. With a layer that serves only bytes configured, a find of a package only that layer holds refuses here anywhere but as the filename's first token followed by a separator, naming the package and saying that no layer naming paths holds it. A miss names the lookups its route made: for a relative filename in a document no layer served, "looked for it beside the document that writes it"; in a document a directory, bundle or ROS layer served, "looked for it beside the document that writes it, then in the package "p" that served that document"; and in a document a layer that serves bytes served, "looked for it in the package "p" that served the document that writes it", since nothing beside such a document is looked at. A `package://` include of a file that is a link leading out of its configured root reads where the link's target lies in the directory holding a found package's `package.xml` or `manifest.xml`, as a colcon `--symlink-install` tree lays it out; a link anywhere else refuses under `uncontained_asset` instead. A relative include climbing above its document with a leading `..`, and an absolute or find-led one, whose target does not exist refuses here too, and is skipped when optional; an optional `package://` include whose target does not exist is skipped too, wherever its spelling leads, unless its source layer finds the package's own directory outside every directory it admits, where it refuses under `uncontained_asset`, as a find-led one does where the first layer naming its package finds that directory there. A link that stays inside its root is read through the root, and so is a root that is itself a link. A beside include whose link leads to nothing, a dangling link included, refuses here as a miss beside the document, and a configured root's same-named copy does not stand in. An include marked `optional="true"` whose own file is not found, is a directory or may not be read does not refuse: it includes nothing and logs a note, below. Every other failure refuses under `optional` too: among them a path the reader refuses to follow because a name on it is a link or a step leads out of the directory it is read under, which a link swapped in after the file was found also produces, and a file that was opened and then failed to read or to close. So does an include missing inside a file an optional include read, since `optional` covers the include's own file and nothing it reads. |
| `unmatched_include_glob` (a warning) | An include filename holding `*`, `?` or `[` names no file of that exact name, and its pattern matched no file either, so nothing was included and the document went on without it. The warning names the pattern at the include's `file:line`; under `optional="true"` the include is skipped with the note below instead. | Check the pattern against the files it should match: a wildcard does not match a name opening with a dot, a part before the last separator matches directories only, and case counts except on Windows. If matching nothing is expected, mark the include `optional="true"`. |
| `xacro_parse_error` | A xacro element or one of its attributes did not parse. A character reference naming a character XML 1.0 does not allow (a C0 control other than tab, line feed and carriage return, NUL, a surrogate, U+FFFE or U+FFFF, or a value past U+10FFFF) refuses here too, at its own `file:line`, in the document, in an included document and in the argument scan. | Fix the markup at the reported `file:line`. Replace a refused character reference with the character it should be, or drop it. |
| `xacro_structural_error` | A xacro element is used where the grammar does not allow it — a macro call that does not match its definition (an attribute naming no parameter the macro declares; an element no block parameter takes; a block parameter the call leaves without an element, refused even when the macro never inserts the block; or a parameter left without a value), a macro whose `params` attribute holds only whitespace, refused at its definition once the expansion reaches it, called or not, a block outside the scope it belongs to, a `package://` include whose path climbs out of its package, `package://p/../q/a.xacro`, refused as escaping the source root, or a relative include climbing out of the package of a document served by a layer whose type names no paths, such as a memory source. It is also raised for: a xacro element missing an attribute it requires, as `<xacro:macro> needs a name attribute`; a condition or another boolean attribute whose value is not a boolean, as `xacro:if value="TRUE" evaluates to "TRUE", which is not a boolean` (the same for `xacro:unless`, an include's `optional` and a property's `remove` and `lazy_eval`); a name `xacro:element` or `xacro:attribute` evaluates that is not an XML name, as `<xacro:element> evaluates its xacro:name to 'a b', which is not an XML name`; a macro named `call`, or a macro name holding a `.`; a construct that renames itself, an `xacro:call` whose `macro` is `call` or an `xacro:element` whose `xacro:name` is `xacro:element`, as `<xacro:element> renames itself to xacro:element, which names no element`; and an `xacro:call` whose `macro` names no macro in scope, as `<xacro:call> names 'nope', which is not a macro in scope`. | The constructs and their shapes are in the [evaluation guide](evaluation.md). Supply the attribute the message names; an attribute written empty counts as present. Write a boolean as `true`, `True`, `false`, `False` or a number: letter case is not folded, so `TRUE` and `yes` refuse, and an empty `xacro:if`, `xacro:unless` or `optional` value refuses too. Write an evaluated element or attribute name with no space inside it and no markup character; check what the expression yields. White space around an evaluated name is removed with a warning rather than refused, but white space inside one, or a name of white space alone, refuses. Rename a macro called `call` or holding a dot, which separates a namespace from a name, and give `xacro:call` and `xacro:element` the name of a macro or an element rather than their own. Name another package's file by its own package, `package://q/a.xacro` or `$(find q)/a.xacro`. |
| `expansion_budget_exceeded` | Expansion ran past its budget, which in practice means a macro or an include that recurses. An integer of more than 4300 digits computed inside an expression is the other cause: it crosses the integer ceiling, wherever the expression then uses it. Arithmetic over very long integers also spends the evaluation step ceiling, each operation in proportion to the digits it reads. A long chain of properties, each one's value reading the next, reaches the budget only through these ceilings: both evaluators resolve the chain without nesting one read inside another, bare or inside arithmetic, and charge each property it evaluates one evaluation step, so its length meets no nesting bound. xacro refuses a chain of more than one hundred and sixty-five properties, which meios renders as an extension. | Break the cycle. A budget is reached by recursion far more often than by size. Keep every integer an expression computes within 4300 digits, intermediate results included. [Known limitations](known-limitations.md#expression-evaluation) records both differences. |

### A model URDF cannot express

| Code | What it means | What to do |
|---|---|---|
| `unwritable_joint_kind` | An error from `flatten` or `bundle`: the model holds a joint of a kind URDF has no type for, such as a ball joint. The message names the joint. Nothing is written, and the status is `unwritable`. | Keep the model in a format that has the kind, or change the joint to one URDF has. |

### A record carrying no code

| Code | What it means | What to do |
|---|---|---|
| `unspecified` | The record reached your sink through a `log_sink` overload that carries no code. Sources and callers log this way, and one evaluator warning is left uncoded deliberately, so that a warning cannot retract a completeness claim on a load that succeeded. The notes and warnings of the structural constructs carry no code either; the next table names them by their message. One expansion warning does carry a code: a substitution left verbatim under the `warn` evaluation policy warns under `unsupported_expression`, which withdraws the `parsed` claim. | The message text is all there is. How diagnostics reach a sink you wrote is in the [engine guide](engine-guide.md). |

### A note or a warning the expansion raised

Each of these is located at the element that raised it, carries no code, and leaves the load and its
claims standing.

| Message | What it means | What to do |
|---|---|---|
| `optional include "<filename>" was not read: <reason>; nothing was included` (a note) | An include marked `optional` named a file that is not there, is a directory, or may not be read, so the include was skipped and the rest of the document rendered without it. | Nothing, if the file is meant to be optional. If it is not, remove `optional` so its absence refuses under `unresolved_include`. |
| `attribute '<name>' placed on <<element>>, the element its parent's content lands in` (a note) | An `xacro:attribute` stood inside an element the output does not keep — a conditional, a macro body, an included document's root, a `**` block's wrapper or a block property's body — so it was set on the element that content lands in. | Nothing, if that element is the one you meant. Otherwise move the `xacro:attribute` inside the element it should set. The rule is in the [evaluation guide](evaluation.md#where-meios-and-xacro-differ). |
| `attribute '<name>' is not set: the block holding it was passed whole into another call, which inserts only its content` (a note) | An `xacro:attribute` stood inside a block one call took through a `*` parameter and passed whole to another call's `**` parameter. That insertion keeps only the block's content, so the element holding the attribute is dropped and the attribute is set nowhere. | Insert the block by its element, through a `*` parameter, if that element should carry the attribute. Otherwise set the attribute on the element that receives the block's content. |
| `attribute '<name>' is written where no element receives it, so it is not set` (a warning) | An `xacro:attribute` stood directly among a macro call's arguments, or where the content lands in no output element, so it set nothing. | Move it into the macro body, or inside the element it should set. |
| `namespace prefix '<prefix>' is already bound to "<value>" on <<element>>, so its declaration as "<other>" here is written on each element the include or macro inserts` (a warning) | An included document's root or a macro definition declares a namespace prefix that the element its content lands in already declares with another value. That element keeps its value, and the other one is declared on each element the include or the call inserts, so the inserted content keeps the URI its own file gave the prefix. | Declare the prefix with one value throughout, or use a different prefix. |
| `<<element>> carries an attribute '<name>' it does not read` (a warning) | An `xacro:include`, `xacro:property`, `xacro:arg`, `xacro:insert_block`, `xacro:if` or `xacro:unless` carries an attribute it does not use, once per attribute in document order. The expansion goes on as if the attribute were absent; a namespace declaration on one never warns. A macro definition evaluates such an attribute on each call, so a failing one refuses, and its warning reads `<xacro:macro> carries an attribute '<name>' it evaluates on each call but does not use`; an attribute in the xacro namespace, such as `xacro:doc`, it never reads, so that one warns as it does on the other elements. | Remove the attribute or correct its spelling; the attributes each element reads are listed in the [evaluation guide](evaluation.md#where-meios-and-xacro-differ). |
| `macro name 'xacro:<name>' is defined as '<name>'` (a warning) | A macro's name was written with the `xacro:` prefix, which is dropped. | Write the name without the prefix. |
| `<<element>> evaluates its <attribute> to '<text>' and uses '<name>', without the white space around it` (a warning) | The name an `xacro:element` evaluates from `xacro:name`, or an `xacro:attribute` from `name`, had a space, tab, carriage return or line feed at either end. It was removed, and the element or attribute was handled under the name that is left; a name that strips to an xacro element's name, such as `xacro:if`, is handled as that element. | Remove the white space from the name or from the expression that yields it, so the name is used as written. |

## Messages from the build

CMake prefixes a failure with `CMake Error` and stops. A line beginning with `--` is a **status
message**: it is the build telling you what it decided, the configure is still running, and there is
nothing to fix. Both kinds are below, separately, because mistaking one for the other sends you
looking for a problem that is not there.

CMake rewraps a long message across lines, so the text you see may be broken differently from the
text quoted here. Every option named below is defined once, with its default, in
[CMake integration](cmake-integration.md#options).

### The configure stopped

| Message | What it means | What to do |
|---|---|---|
| `meios: MEIOS_REQUIRE_EVAL_PYTHON is ON but Python3 3.11 or later with Development.Embed was not found, so meios::eval-python would have been skipped.` | You asked for the Python evaluation enrichment to be mandatory, and the embeddable interpreter is not discoverable. The interpreter is a found environment resource; it is never fetched. A CPython older than 3.11 is not found. | Install the Python development package that provides the embeddable library, or turn `MEIOS_REQUIRE_EVAL_PYTHON` off and accept the enrichment being skipped. |
| `meios: MEIOS_REQUIRE_EVAL_PYTHON is ON but meios::eval-python did not materialize.` | The interpreter was found, and the target still was not created — which means the module's sources were not in the tree. A found interpreter says nothing about that, so a required build asks about the target rather than about discovery. | Check the checkout is complete. |
| `meios: <target> is marked NOT_EXPORTABLE with no reason. State why the module cannot join the installed export, or remove the marker.` | Reached only when editing this project's own build files. A module the installed export cannot carry must record why, because the error that stops an installing configure names that reason. | Give the marker a reason string, or remove it. |
| `meios: <target> cannot join the installed export, because <reason>. Configure with MEIOS_INSTALL=OFF, or leave the module out.` | The build would install, and one module it builds cannot be carried by the installed package. Installing without it would hand a consumer a package that lacks a component it was built with, so the configure stops rather than leaving the module out quietly. No module in this project carries the marker today; the message is reached only when editing its build files. | Configure with `MEIOS_INSTALL` off to use the module in-tree, or turn off the option that builds it. |
| `the eval-python component was built against CPython <X.Y>, and this project found CPython <A.B>; configure with that interpreter or rebuild meios against this one`, or `found no CPython`, given as `meios_NOT_FOUND_MESSAGE` for a component under `COMPONENTS`, and as a status line, `meios: marking eval-python not found: …`, for one under `OPTIONAL_COMPONENTS` | Your project requested the `eval-python` component, and the package records the CPython minor version its archive was linked against. The CPython your project finds with its embeddable library (`Development.Embed`) is another minor version, or there is none, so the link or the first run would fail. Versions are compared by their parts, so `3.1` is not `3.14`. A request naming no component, or only other components, never asks for Python. | Configure with the interpreter the message names, for example by setting `Python3_EXECUTABLE`, or rebuild meios against yours, or drop `eval-python` from the request. For an optional request, check `meios_eval-python_FOUND` before linking the target. |
| `the cli component was built against CPython <X.Y>, and this project found CPython <A.B>; …`, or `found no CPython`, given as `meios_NOT_FOUND_MESSAGE` for a component under `COMPONENTS`, and as a status line for one under `OPTIONAL_COMPONENTS` | Your project requested the `cli` component, and that `meios` binary embeds the Python evaluator, so it runs only beside the CPython minor version it was built against. Only the interpreter is looked for, not its development files, because running the tool needs no more. A package whose tool was built without the evaluator never asks. | Configure with the interpreter the message names, or rebuild meios against yours. For an optional request, check `meios_cli_FOUND`. |
| `Documentation snippet extraction failed:` followed by the extractor's own message | A snippet sentinel in the documentation is malformed. The extractor's message names the file, the line, and the rule that was broken — a missing name, an unknown attribute, prose between the sentinel and the fence, or a fence tagged as something other than `cpp`. | Fix the sentinel the message names. |
| `Documentation snippet gate is enabled but no snippets were extracted.` | The documentation gate is on and nothing in the corpus is marked for compilation. Reached when editing the documentation, not when consuming meios. | Restore the sentinel that went missing, or turn `MEIOS_BUILD_DOCS` off. |
| `meios_target_flatten_resource(<target>): EVAL '<value>' is not an evaluator backend. Pass one of: core, python.` | The flatten helper was passed an `EVAL` that names no backend. | Pass `core` or `python`. |
| `meios_target_flatten_resource(<target>): EVAL python needs a meios binary built with the python evaluator, and this one is not. Configure with MEIOS_EVAL_PYTHON_SUPPORT=ON, or pass EVAL core.` | You asked to flatten with the Python evaluator, and the `meios` binary this build will run was not built with it. | Do what the message says. The two backends are not interchangeable and the choice is stated at configure time on purpose; see the [resource guide](resources-guide.md#meios_target_flatten_resource). |
| `meios_target_flatten_resource(<target>): EVAL python runs a meios binary built against CPython <X.Y>, and this project found CPython <A.B>. Configure with that interpreter, or rebuild meios against this one.`, or `found no CPython` | You asked to flatten with the Python evaluator, and the `meios` binary the build would run embeds another CPython minor version than the one your project finds, or your project finds none. The step would fail when it runs, so it is refused at configure, whatever components your `find_package` requested. | Configure with the interpreter the message names, or rebuild meios against yours, or pass `EVAL core`. |
| `meios_target_deploy_resources(<target>): must be called in the directory that defines '<target>' (<its directory>), not <the calling directory>. …` (`meios_target_flatten_resource` says the same) | The call is in a listfile in another directory. Both calls add to a build step of the target, and CMake builds such a step only for a target defined in the directory that issued it, so from anywhere else it would configure, build, and never run. | Move the call into the listfile that defines the target; the declaration can stay where it is. |
| `meios_target_deploy_resources(<target>): resource '<name>' is already flattened on '<target>' by an earlier call. …` | The step runs the calls in order, so this deploy would write the tree over the document. | Move the deploy call above the flatten call. |
| `meios_target_flatten_resource(<target>): OUTPUT '<path>' is already written by an earlier flatten call on '<target>'; …` | Two calls would publish to one file. Spellings that differ only by `.` components or by case count as one, because Windows and macOS file systems fold case by default. | Give each document its own `OUTPUT`. |
| `meios: MEIOS_STEP_LOCK_TIMEOUT is '<value>', which is not a whole number of seconds. …` | The variable bounds how long a deploy or flatten step waits for another step writing into the same runtime directory, and it takes whole seconds. | Set a number, or clear it to wait without a bound. |

### The configure kept going

| Message | What it is telling you |
|---|---|
| `meios: installing meios and its CMake resource modules into the install prefix.` | meios will install. This is the default at top level. |
| `meios: not installing, because MEIOS_INSTALL is off. …` | You turned installing off. Nothing meios builds reaches your prefix, the CMake resource modules included. |
| `meios: not installing, because meios was added as a subproject and MEIOS_INSTALL is not on. …` | meios was added with `add_subdirectory` and the toggle defaults off there. Set `MEIOS_INSTALL` **before** that call; setting it afterwards is too late. On this path the toggle never reaches the cache, so this line is the only signal either way. |
| `meios: not installing, because a fetched dependency declines to install itself and so belongs to no export set: pugixml (turn PUGIXML_INSTALL on). …` | A dependency was fetched from pinned source rather than found, and it will not install itself, so meios cannot export against it. Supply a discoverable version of that dependency instead, or turn the named option on before adding meios. |
| `meios: Python3 3.11 or later with Development.Embed not found; skipping meios::eval-python.` | The Python evaluation enrichment was requested and the embeddable interpreter is absent or older than 3.11, so that one target is skipped. The rest of the build proceeds. This is the line that becomes a hard error if you also set `MEIOS_REQUIRE_EVAL_PYTHON`. |

One warning is worth naming, because it appears in this project's own test build and looks alarming:

```
CMake Warning:
  meios: no tracked-listfile manifest could be derived from git, so the listfile-scope
  case will skip rather than scan an unknown set.
```

The listfiles this repository answers for are the ones it tracks, and it asks git rather than
walking the working copy. Where git is unavailable, the case that scans them reports the absent
manifest and skips, rather than passing on an empty scan. Nothing is wrong with your build.

### The build stopped

| Message | What it means | What to do |
|---|---|---|
| `meios: waited <n> seconds for another step writing into '<runtime directory>' to release <lock file>. …` | Targets built into one directory take turns placing resources there, and this step gave up after `MEIOS_STEP_LOCK_TIMEOUT` seconds. The other step is still running, because a lock is released when its process exits. | Raise `MEIOS_STEP_LOCK_TIMEOUT`, or clear it to wait for as long as the other step takes. If no other step should be running, look for a second build running in the same build tree. |

## Where to go next

- [The URDF profile](urdf-profile.md) — every rule meios enforces, and the code each one carries.
- [Asset resolution](asset-resolution.md) — what a reference may name, and what meios will reach.
- [Evaluation](evaluation.md) — what a description's expressions may run, and what refuses.
- [Known limitations](known-limitations.md) — the live defects, described by the effect you will see.
- [CMake integration](cmake-integration.md) — every option, both acquisition paths, and the export.
