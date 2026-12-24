#ifndef HPP_GUARD_MEIOS_XACRO_EXPAND_DOCUMENT_H
#define HPP_GUARD_MEIOS_XACRO_EXPAND_DOCUMENT_H

#include "meios/xacro/budget.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/eval_policy.h"
#include "meios/xacro/include_options.h"

#include "meios/detail/writing_file.h"
#include "meios/detail/asset_origins.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/expansion_error.h"

#include "meios/expected.h"

#include <memory>
#include <vector>
#include <filesystem>
#include <string_view>

namespace meios
{
class source_stack;
class evaluator_handle;
}

namespace meios::detail
{

struct document_expansion
{
    expansion expanded;
    asset_origins origins;
};

// Expands as the public entry does; a served record makes the document's own includes ask the layer that served it.
expected<document_expansion, expansion_error> expand_document(std::string_view source, eval_scope &scope, source_stack &sources, const writing_file &document,
                                                              const expansion_limits &limits, eval_policy policy, const std::shared_ptr<evaluator_handle> &backend, log_sink &log,
                                                              const include_options &includes, const std::vector<std::filesystem::path> &package_roots);

}

#endif
