#include "eval_parser.h"
#include "eval_keys_view.h"
#include "eval_numeric_ops.h"
#include "eval_timestamp_use.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/wide_integer.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstdint>
#include <cstddef>
#include <optional>

namespace meios::detail
{
namespace
{

// The container's own contents never reach a message: a description author is told which key or
// which index was asked for, not what the auxiliary document holds.
value key_into(parser &p, const value &container, const value &key)
{
    const std::optional<std::string> name = key.text();
    if(!name)
        return p.fail(named_kind(key) + " is not a subscript key here");
    const std::optional<value> found = container.at(*name);
    if(!found)
        return p.fail("key '" + *name + "' is not present", diagnostic_code::undefined_property);
    return read_copy(p, *found);
}

// A negative index counts back from the end. A real is refused rather than truncated, since xacro reads it as a type
// error.
value position_into(parser &p, const value &container, const value &key)
{
    if(const std::optional<wide_integer> wide = key.wide())
        return p.fail("index " + wide->spelling() + " is outside the sequence", diagnostic_code::undefined_property);
    if(!is_int(key))
        return p.fail("a sequence index must be an integer, not " + named_kind(key));
    const std::int64_t asked = *as_int(key);
    const std::int64_t extent = static_cast<std::int64_t>(container.size());
    const std::int64_t at = asked < 0 ? asked + extent : asked;
    if(at < 0 || at >= extent)
        return p.fail("index " + std::to_string(asked) + " is outside the sequence",
                      diagnostic_code::undefined_property);
    p.exercised(evaluator_construct::sequence_subscript);
    if(asked < 0)
        p.exercised(evaluator_construct::negative_index);
    return read_copy(p, *container.at(static_cast<std::size_t>(at)));
}

}

value index_into(parser &p, const value &container, const value &key)
{
    if(container.kind() == value_kind::mapping)
        return key_into(p, container, key);
    if(container.kind() == value_kind::sequence && !container.is_keys_view())
        return position_into(p, container, key);
    if(container.kind() == value_kind::timestamp)
        return refuse_timestamp_misuse(p, "a subscript of");
    return p.fail(named_kind(container) + " cannot be subscripted here");
}

}
