#ifndef HPP_GUARD_MEIOS_XACRO_DETAIL_TEXT_FORM_H
#define HPP_GUARD_MEIOS_XACRO_DETAIL_TEXT_FORM_H

#include <string>
#include <string_view>

namespace meios
{

namespace detail
{

// xacro writes a namespace, a function or a bound operation as its Python representation, which carries a memory
// address that differs from run to run, so both evaluators refuse such a value in this one wording.
inline constexpr std::string_view no_text_form = "has no text form";

inline std::string named_without_text(std::string_view spelling, std::string_view what)
{
    return "'" + std::string(spelling) + "' names " + std::string(what) + ", which " + std::string(no_text_form);
}

}

}

#endif
