#ifndef HPP_GUARD_MEIOS_XACRO_MACRO_TABLES_H
#define HPP_GUARD_MEIOS_XACRO_MACRO_TABLES_H

#include "kept_binding.h"

#include "meios/xacro/detail/table_chain.h"

#include <pugixml.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <variant>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios
{
class eval_scope;
}

namespace meios::detail
{

class document_index;

struct emit_origin
{
    std::filesystem::path path;
    // Shared, since a definition, a block or a deferred read outlasts the include that made it.
    std::shared_ptr<document_index> index;
    std::uint32_t file;
};

struct macro_def
{
    std::vector<std::string> params;
    std::vector<std::optional<std::string>> defaults;
    std::vector<bool> writes_default;
    std::vector<std::string> block_params;
    std::vector<bool> block_children;
    pugi::xml_node body;
    emit_origin origin;
    // Shared, since a definition is copied at each call of it.
    std::shared_ptr<const binding_marks> kept;
};

struct macro_namespace
{
    std::size_t table;
};

using macro_entry = std::variant<macro_def, macro_namespace>;

struct macro_table
{
    std::optional<std::size_t> parent;
    std::map<std::string, macro_entry, std::less<>> macros;
};

// Copied before the call's children run, so a redefinition of the running macro does not reach the call. `macros` and
// `symbols` index the parents of the call's own tables.
struct resolved_macro
{
    macro_def def;
    std::size_t macros;
    std::size_t symbols;
};

// A macro its body defines is dropped with the call while every macro the caller could name stays reachable. Index 0
// is the document table and is never dropped.
class macro_chain
{
public:
    macro_chain();

    std::size_t cursor() const;
    table_mark mark() const;
    std::size_t push(std::size_t parent);
    void pop_to(table_mark at);
    std::size_t enter(std::size_t table);
    void define(std::string name, macro_def def);

    // The table has no parent, so a macro its file defines cannot call one of the including file. It is bound in the
    // current table, and the cursor stays where it was.
    std::size_t open_namespace(std::string name);

    const macro_entry *find(std::size_t from, std::string_view name) const;

private:
    std::size_t m_cursor;
    std::vector<std::unique_ptr<macro_table>> m_tables;
};

// The name is tried as written before it is split at its dots; a head bound as a namespace in only one of the macro
// and symbol chains names no macro.
std::optional<resolved_macro> resolve_macro(const macro_chain &macros, const eval_scope &scope, std::string_view name);

}

#endif
