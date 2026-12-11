#ifndef HPP_GUARD_MEIOS_XACRO_DEFERRED_READ_H
#define HPP_GUARD_MEIOS_XACRO_DEFERRED_READ_H

#include "eval_session.h"
#include "macro_tables.h"

#include "meios/xacro/detail/scope_entry.h"

#include "meios/diagnostic/log_sink.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

struct expand_ctx;

// A deferred level's own substitution and resolution, in grammar entries, on top of the reader's
// carried nesting; so charged, every deferred chain keeps ninefold headroom on a 512 KiB thread.
inline constexpr std::size_t deferred_read_cost = 19;

// Lets an evaluation report a refusal inside the text where it was written. The name is the one the name attribute
// evaluated to, as the table holds it.
struct deferred_origin
{
    pugi::xml_node host;
    std::optional<std::size_t> attr_index;
    emit_origin origin;
    std::filesystem::path document;
    std::string name;
};

std::size_t record_origin(expand_ctx &ctx, pugi::xml_node host, const char *attribute,
                          const std::filesystem::path &document, std::string_view name);

name_read report_level(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried,
                       const std::optional<read_anchor> &reader, log_sink &to);

// Lets the scope evaluate deferred texts for as long as one expansion runs. The scope outlives the
// context the evaluation needs, so every return from expand has to detach it, and it leaves the
// document table current with no table opened beneath it.
class resolver_guard
{
public:
    explicit resolver_guard(expand_ctx &ctx);
    resolver_guard(const resolver_guard &) = delete;
    resolver_guard &operator=(const resolver_guard &) = delete;
    ~resolver_guard();

private:
    expand_ctx &m_ctx;
};

}

#endif
