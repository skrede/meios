#ifndef HPP_GUARD_MEIOS_EVAL_GUARD_PRELUDE_H
#define HPP_GUARD_MEIOS_EVAL_GUARD_PRELUDE_H

#include <string>
#include <string_view>

namespace meios::detail
{

std::string global_tables_source();

std::string scope_prelude_source();

std::string_view guard_prelude_source();

}

#endif
