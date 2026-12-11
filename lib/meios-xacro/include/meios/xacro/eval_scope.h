#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_SCOPE_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_SCOPE_H

#include "meios/xacro/value.h"
#include "meios/xacro/argument_table.h"
#include "meios/xacro/scope_namespace.h"
#include "meios/xacro/eval_failure_kind.h"
#include "meios/xacro/evaluator_limits.h"
#include "meios/xacro/yaml_parser_handle.h"
#include "meios/xacro/text_resource_loader.h"

#include "meios/xacro/detail/table_chain.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <memory>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

class eval_scope;

namespace detail
{
struct chain_access;
inline name_read read_name(const eval_scope &scope, std::string_view name, std::size_t carried = 0);
}

// A write and an erase act on the current table; a read walks from it outward through the tables
// of the enclosing calls to the document's, so the innermost binding of a name is the one read.
class eval_scope
{
    friend struct detail::chain_access;
    friend detail::name_read detail::read_name(const eval_scope &scope, std::string_view name, std::size_t carried);
    friend detail::name_read detail::read_member(const eval_scope &scope, const scope_namespace &space,
                                                 std::string_view name, std::size_t carried);

public:
    eval_scope()
            : m_load_text_cb()
            , m_parse_yaml_cb()
            , m_arguments()
            , m_chain()
            , m_active_document()
            , m_unnamed_document_directory()
    {
    }

    void set(std::string_view name, value entry)
    {
        m_chain.table(m_chain.cursor()).set(name, std::move(entry));
    }

    std::optional<value> lookup(std::string_view name) const
    {
        return m_chain.read(m_chain.cursor(), name).bound;
    }

    bool contains(std::string_view name) const
    {
        return m_chain.holder(m_chain.cursor(), name).has_value();
    }

    void erase(std::string_view name)
    {
        m_chain.table(m_chain.cursor()).erase(name);
    }

    // A read through a namespace walks from its table outward to the table the include was read
    // in, so a name the namespace lacks is read there. Finding a namespace evaluates nothing.
    std::optional<scope_namespace> namespace_of(std::string_view name) const
    {
        const std::optional<detail::namespace_entry> found = m_chain.namespace_at(m_chain.cursor(), name);
        return found ? std::optional(scope_namespace(*found)) : std::nullopt;
    }

    std::optional<scope_namespace> namespace_of(const scope_namespace &space, std::string_view name) const
    {
        if(!m_chain.live(space.m_entry))
            return std::nullopt;
        const std::optional<detail::namespace_entry> found = m_chain.namespace_at(space.m_entry.table, name);
        return found ? std::optional(scope_namespace(*found)) : std::nullopt;
    }

    std::optional<value> lookup(const scope_namespace &space, std::string_view name) const
    {
        return m_chain.read_in(space.m_entry, name).bound;
    }

    // A refused deferred read answers nothing and sets the failure, whose record is already logged,
    // so an evaluator returns that kind unchanged instead of reporting the name again.
    std::optional<value> lookup(std::string_view name, eval_failure_kind &failure) const
    {
        detail::name_read read = m_chain.read(m_chain.cursor(), name);
        failure                = read.failure;
        return std::move(read.bound);
    }

    std::optional<value> lookup(const scope_namespace &space, std::string_view name, eval_failure_kind &failure) const
    {
        detail::name_read read = m_chain.read_in(space.m_entry, name);
        failure                = read.failure;
        return std::move(read.bound);
    }

    // $(arg n) reads this table and an expression reads the other, so a property of an
    // argument's name is a second binding beside the argument, never a write to it.
    argument_table &arguments()
    {
        return m_arguments;
    }

    const argument_table &arguments() const
    {
        return m_arguments;
    }

    void install_text_loader(text_resource_loader loader)
    {
        m_load_text_cb = std::move(loader);
    }

    // Installed beside the text loader so a parse is reachable only for bytes the contained loader produced.
    void install_yaml_parser(std::shared_ptr<const yaml_parser_handle> parser)
    {
        m_parse_yaml_cb = std::move(parser);
    }

    // Set on entering an include, restored on leaving; a macro call leaves it, so a macro body sees the caller's file.
    std::filesystem::path set_active_document(std::filesystem::path document)
    {
        return std::exchange(m_active_document, std::move(document));
    }

    const std::filesystem::path &active_document() const
    {
        return m_active_document;
    }

    // The directory a document expanded under no name reads beside, set from the expansion's include options.
    void set_unnamed_document_directory(std::filesystem::path directory)
    {
        m_unnamed_document_directory = std::move(directory);
    }

    const std::filesystem::path &unnamed_document_directory() const
    {
        return m_unnamed_document_directory;
    }

    text_resource_result load_text(std::string_view spec) const
    {
        if(!m_load_text_cb.valid())
            return unexpected<text_resource_failure>(text_resource_failure::unreachable);
        return m_load_text_cb(spec, m_active_document);
    }

    yaml_outcome parse_yaml(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at) const
    {
        return m_parse_yaml_cb && m_parse_yaml_cb->valid() ? (*m_parse_yaml_cb)(bytes, limits, counters, log, at) : refuse_without_yaml_parser(log, at);
    }

    yaml_outcome parse_yaml(std::string_view bytes, const evaluator_limits &limits, evaluator_counters &counters, log_sink &log, const source_location &at,
                            const unit_operand_evaluator &operands) const
    {
        return m_parse_yaml_cb && m_parse_yaml_cb->valid() ? (*m_parse_yaml_cb)(bytes, limits, counters, log, at, operands) : refuse_without_yaml_parser(log, at);
    }

private:
    text_resource_loader m_load_text_cb;
    std::shared_ptr<const yaml_parser_handle> m_parse_yaml_cb;
    argument_table m_arguments;
    // Single-threaded: a read may evaluate a property's deferred text and cache it in place. Once expand returns only
    // plain values remain, so contains and lookup agree.
    mutable detail::table_chain m_chain;
    std::filesystem::path m_active_document;
    std::filesystem::path m_unnamed_document_directory;

    static yaml_outcome refuse_without_yaml_parser(log_sink &log, const source_location &at)
    {
        log.log(level::error, diagnostic_code::unsupported_expression, at, "this build resolves no auxiliary document format — use eval-python");
        return yaml_outcome{ std::nullopt, yaml_failure::unavailable };
    }
};

}

#endif
