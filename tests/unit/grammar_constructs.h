#ifndef HPP_GUARD_MEIOS_UNIT_GRAMMAR_CONSTRUCTS_H
#define HPP_GUARD_MEIOS_UNIT_GRAMMAR_CONSTRUCTS_H

#include <string_view>

namespace grammar
{

enum class carrier
{
    agreement,
    corpus,
    manifest,
    generated,
    expression,
    unit,
    boundary,
    unreachable,
};

enum class standing
{
    agrees,
    refuses_listed,
    open,
    deliberate,
};

// Paired both ways against the derived record, so either half missing fails. Keys are space-separated, except that a
// unit key is one whole test name and a boundary key names the scope left unmeasured. A unit pairing claims agrees,
// since only upstream warns; a deliberate one names a manifest row kept by decision.
struct pairing
{
    std::string_view construct;
    carrier by;
    std::string_view keys;
    standing now;
};

struct unreached_site
{
    std::string_view construct;
    std::string_view evidence;
};

}

#endif
