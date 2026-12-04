#ifndef HPP_GUARD_MEIOS_XACRO_STRUCTURAL_H
#define HPP_GUARD_MEIOS_XACRO_STRUCTURAL_H

#include "meios/xacro/budget.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/eval_policy.h"
#include "meios/xacro/include_options.h"
#include "meios/xacro/evaluator_constructs.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/expansion_error.h"

#include "meios/expected.h"

#include <memory>
#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

namespace meios
{

class source_stack;
class evaluator_handle;

struct expansion
{
    std::string document;
    // Which constructs the load exercised, marked where each was exercised rather than declared
    // anywhere; a load that exercised none leaves it empty.
    construct_set exercised;
};

// Expands a xacro document into a flat URDF string using only pugixml: recursive
// xacro:include, xacro:property, xacro:macro with params and defaults, *block/**block
// insertion, and xacro:if/xacro:unless, bounded by limits and an include cycle guard. A
// relative xacro:include resolves beside the document that writes it (inside a macro body,
// the document that calls the macro) or, when nothing is there, from the package of the layer
// that served that document, for a layer serving bytes from that layer alone; a document a layer
// that names paths served under a spelling holding `..` has no such fallback. A
// package-qualified one resolves through sources. An absolute one is read where it lands, which
// must lie inside the document's directories, a package root, the directory the find leading it
// located, a package's directory a layer that names paths holds, or anywhere under a directory
// such a layer was configured with or found a package directory in: its root, a ROS_PACKAGE_PATH
// entry, the directory under one a package directory was found in, a directory between the two, or
// an ament prefix's share, each by its target where it is a link.
// A link out of the find's directory or a package's directory is admitted only through a directory
// or ROS layer, and only into the sources of that package. No other layer is asked, save a layer
// serving bytes ranked above a find's layer, which serves a filename that find leads outside any span.
// document is the path they resolve beside, as given: a relative path anchors at the working
// directory, and an empty one reads beside the directory includes.unnamed_document_directory names,
// which then admits an absolute include as the document's directories do, and beside nothing when
// that is empty; it also seeds $(dirname) and diagnostics. includes lifts the boundaries its
// members name, a climb above the document's directory and a link that leads out of a directory
// admitting its spelling: beside the document, or for an absolute or find-led include, and for an
// absolute or find-led auxiliary document and mesh or a mesh a package root leads that a load reads
// under the same includes, also the document's directories, a package root, the find's directory or a
// directory a source layer admits as above; left at its default, both refuse. package_roots are the
// directories, beside the document's own two, where a file beside the document or an absolute include may lie, as
// load_options::package_roots are for a load; none by default. eval_policy and an optional injected
// backend govern how an unsupported ${}/$(eval) construct is resolved; the delegating overload uses
// fail policy, the core evaluator, the default includes and no package roots. A terminal failure is
// reported once through the supplied sink and returned on the error arm; on the value arm the
// flattened text arrives beside the observation of what this one load exercised.
expected<expansion, expansion_error> expand(std::string_view source, eval_scope &scope,
                                            source_stack &sources,
                                            const std::filesystem::path &document,
                                            const expansion_limits &limits, eval_policy policy,
                                            const std::shared_ptr<evaluator_handle> &backend,
                                            log_sink &log,
                                            const include_options &includes = include_options(),
                                            const std::vector<std::filesystem::path> &package_roots = {});

expected<expansion, expansion_error> expand(std::string_view source, eval_scope &scope,
                                            source_stack &sources,
                                            const std::filesystem::path &document,
                                            const expansion_limits &limits, log_sink &log);

// Reserializes XML into a canonical form (sorted attributes, collapsed
// insignificant whitespace) so a golden comparison ignores trivial formatting.
std::string canonical_xml(std::string_view xml);

namespace detail
{

// Recovers a number or a boolean from text that crossed the substitution boundary, keeping any
// other text as a string. A property or a macro argument binds through the literal reading
// instead, which has its own rules for quotes, underscores and padding.
value classify(std::string_view text);

// Only the evaluator may mint a container marker, so a marker present in text an author wrote is a
// forgery and is erased before that text can become a bound value. Apply this to raw authored text
// only, never to a substitution result: that result legitimately carries the markers the evaluator
// minted, and erasing them there would break the container round-trip.
std::string strip_authored_markers(std::string text);

}

}

#endif
