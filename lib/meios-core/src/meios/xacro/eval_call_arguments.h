#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_CALL_ARGUMENTS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_CALL_ARGUMENTS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <span>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct call_arguments
{
    std::vector<value> positional;
    std::vector<std::pair<std::string, value>> keywords;
};

using bound_arguments = std::vector<std::optional<value>>;

std::nullopt_t refused_call(parser &p, const std::string &message);

bool at_keyword(const parser &p);

std::optional<call_arguments> read_call_arguments(parser &p, std::string_view spelling);

std::optional<value> keyword_value(const call_arguments &arguments, std::string_view name);

// Places each argument in its parameter's slot as Python binds a call; a slot no argument reached stays empty.
std::optional<bound_arguments> bound_parameters(parser &p, const call_arguments &arguments, std::span<const std::string_view> parameters, std::string_view spelling);

}

#endif
