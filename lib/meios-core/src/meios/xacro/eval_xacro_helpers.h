#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_XACRO_HELPERS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_XACRO_HELPERS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <string_view>

namespace meios::detail
{

bool xacro_helper_named(std::string_view member);

// xacro still binds these helpers bare, as deprecated spellings of their xacro. forms.
bool bare_helper_named(std::string_view name);

value xacro_helper_member(parser &p, std::string_view member);

value bare_helper_call(parser &p, std::string_view name);

value load_yaml_value(parser &p, const value &argument);

value argument_text(parser &p, const value &argument);

value joined_filename(parser &p, const value &argument);

value dotted_mapping(parser &p, const value &argument);

}

#endif
