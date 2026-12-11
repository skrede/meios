#include "literal_read.h"

#include "meios/xacro/value.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/container_marker.h"

#include "meios/xacro/detail/numeric.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The number kinds are tried before the boolean spellings, so "1" stays an integer, and a text an exact span yields
// means what the same characters mean in mixed text. Digits past the digit ceiling stay text, so a forwarded integer
// renders as written, not as a rounded real.
value classify(std::string_view text)
{
    if(marks_null(text))
        return value{};
    if(marks_nonfinite(text))
        return value{ nonfinite_real(text) };
    if(std::optional<value> integer = integer_literal(text))
        return *integer;
    bool ok = false;
    const double real = parse_double(text, ok);
    if(ok)
        if(std::optional<value> number = value::make_real(real))
            return *number;
    if(text == "true" || text == "True")
        return value{ true };
    if(text == "false" || text == "False")
        return value{ false };
    return value{ std::string(text) };
}

}
