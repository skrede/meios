#ifndef HPP_GUARD_MEIOS_XACRO_SCOPE_CHAIN_H
#define HPP_GUARD_MEIOS_XACRO_SCOPE_CHAIN_H

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/scope_namespace.h"

#include "meios/xacro/detail/scope_entry.h"
#include "meios/xacro/detail/table_chain.h"

#include <string>
#include <cstddef>
#include <utility>
#include <variant>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The expansion layer's only door to the tables behind a scope: a consumer holding an eval_scope
// reads and writes names but cannot open or drop a table.
struct chain_access
{
    static constexpr std::size_t document_table = 0;

    static std::size_t cursor(const eval_scope &scope)
    {
        return scope.m_chain.cursor();
    }

    static std::optional<std::size_t> parent(const eval_scope &scope, std::size_t table)
    {
        return scope.m_chain.table(table).parent();
    }

    static bool is_namespace(const eval_scope &scope, std::size_t table)
    {
        return scope.m_chain.table(table).is_namespace();
    }

    static std::optional<std::size_t> namespace_table(const eval_scope &scope, std::size_t from, std::string_view name)
    {
        const std::optional<namespace_entry> found = scope.m_chain.namespace_at(from, name);
        return found ? std::optional(found->table) : std::nullopt;
    }

    static bool holds_names(const eval_scope &scope, std::size_t table)
    {
        return !scope.m_chain.table(table).empty();
    }

    static bool holds_names(const eval_scope &scope, const scope_namespace &space)
    {
        return scope.m_chain.live(space.m_entry) && holds_names(scope, space.m_entry.table);
    }

    static table_mark mark(const eval_scope &scope)
    {
        return scope.m_chain.mark();
    }

    static std::size_t push(eval_scope &scope, std::size_t parent)
    {
        return scope.m_chain.push(parent);
    }

    static void pop_to(eval_scope &scope, table_mark at)
    {
        scope.m_chain.pop_to(at);
    }

    static std::size_t enter(eval_scope &scope, std::size_t table)
    {
        return scope.m_chain.enter(table);
    }

    static std::size_t open_namespace(eval_scope &scope, std::string_view name)
    {
        return scope.m_chain.open_namespace(name);
    }

    static void define(eval_scope &scope, std::size_t table, std::string_view name, value entry)
    {
        scope.m_chain.table(table).set(name, std::move(entry));
    }

    static void remove(eval_scope &scope, std::string_view name)
    {
        for(std::optional<std::size_t> at = scope.m_chain.cursor(); at; at = scope.m_chain.table(*at).parent())
            scope.m_chain.table(*at).erase(name);
    }

    static void define_deferred(eval_scope &scope, std::size_t table, std::string_view name,
                                std::string text, std::size_t origin)
    {
        scope.m_chain.table(table).set(name, deferred_text{ std::move(text), origin });
    }

    static void define_block(eval_scope &scope, std::size_t table, std::string_view key, std::size_t block)
    {
        scope.m_chain.table(table).set(key, block_entry{ block });
    }

    // A name is looked up as a content-only block across the whole chain before it is looked up as
    // a single one, so a nearer `*name` does not hide a farther `**name`.
    static std::optional<std::size_t> find_block(const eval_scope &scope, std::string_view name)
    {
        if(const std::optional<std::size_t> content = block_under(scope, "**" + std::string(name)))
            return content;
        return block_under(scope, "*" + std::string(name));
    }

    static void install(eval_scope &scope, deferred_resolve resolve, deferred_cycle cycle, deferred_replay replay)
    {
        scope.m_chain.install(std::move(resolve), std::move(cycle), std::move(replay));
    }

    static deferred_resolver &resolver(eval_scope &scope)
    {
        return scope.m_chain.resolver();
    }

    static name_read read_at(eval_scope &scope, std::size_t table, std::string_view name, std::size_t carried)
    {
        return scope.m_chain.read(table, name, carried);
    }

    static void hold_record(eval_scope &scope, std::size_t table, std::string_view name, std::size_t record)
    {
        name_table &holding = scope.m_chain.table(table);
        if(const failed_read *failed = std::get_if<failed_read>(holding.find(name)))
            holding.set(name, failed_read{ failed->kind, record });
    }

    static void uninstall(eval_scope &scope)
    {
        scope.m_chain.uninstall();
    }

private:
    static std::optional<std::size_t> block_under(const eval_scope &scope, const std::string &key)
    {
        const std::optional<std::size_t> at = scope.m_chain.holder(scope.m_chain.cursor(), key);
        const block_entry *found = at ? std::get_if<block_entry>(scope.m_chain.table(*at).find(key)) : nullptr;
        if(!found)
            return std::nullopt;
        return found->block;
    }
};

}

#endif
