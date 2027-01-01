#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_KEYS_VIEW_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_KEYS_VIEW_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <string>
#include <vector>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The kind with its article, as a refusal names it; a keys view is named by the call that made it, since it is a sequence
// that no list operation reads.
std::string named_kind(const value &one);

// Reads the call from its '(' on.
value parse_keys(parser &p, const value &mapping);

// A mapping's keys as values in stored order, charged before they are kept.
std::optional<std::vector<value>> keys_of(parser &p, const value &mapping);

value refuse_view_member(parser &p, std::string_view member);
value refuse_view_operator(parser &p, const value &a, const value &b, std::string_view spelling);

}

#endif
