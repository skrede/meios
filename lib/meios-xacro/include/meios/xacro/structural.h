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
    // Marked where a construct is exercised, not where it is declared.
    construct_set exercised;
};

// An include resolves beside the document that writes it, else through the package of the layer that served it; an
// absolute one must lie in a directory the document, a package or a layer admits, unless includes lifts that boundary.
// A failure is reported once through log and returned on the error arm.
expected<expansion, expansion_error> expand(std::string_view source, eval_scope &scope,
                                            source_stack &sources,
                                            const std::filesystem::path &document,
                                            const expansion_limits &limits, eval_policy policy,
                                            const std::shared_ptr<evaluator_handle> &backend,
                                            log_sink &log,
                                            const include_options &includes = include_options(),
                                            const std::vector<std::filesystem::path> &package_roots = {});

// Fail policy, the core evaluator, the default includes and no package roots.
expected<expansion, expansion_error> expand(std::string_view source, eval_scope &scope,
                                            source_stack &sources,
                                            const std::filesystem::path &document,
                                            const expansion_limits &limits, log_sink &log);

// Sorts attributes and collapses insignificant whitespace, so a golden comparison ignores trivial formatting.
std::string canonical_xml(std::string_view xml);

namespace detail
{

// Recovers a number or a boolean from substituted text, keeping any other text a string. A property or a macro argument
// binds through the literal reading instead.
value classify(std::string_view text);

// For raw authored text only: only the evaluator mints a container marker, so an authored one is a forgery, while a
// substitution result carries the evaluator's own markers and must keep them.
std::string strip_authored_markers(std::string text);

}

}

#endif
