#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_XACRO_MESSAGES_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_XACRO_MESSAGES_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <string_view>

namespace meios::detail
{

value logged_message(parser &p, std::string_view spelling);

value logged_warning(parser &p, std::string_view spelling);

value logged_location(parser &p, std::string_view spelling);

value fatal_stop(parser &p, std::string_view spelling);

value tokenized_text(parser &p, std::string_view spelling);

}

#endif
