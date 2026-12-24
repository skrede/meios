#ifndef HPP_GUARD_MEIOS_XACRO_STRUCTURAL_DETAIL_H
#define HPP_GUARD_MEIOS_XACRO_STRUCTURAL_DETAIL_H

#include "dispatch_view.h"
#include "expand_context.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// Refuses, as a parse error located in file, the first character reference in text that XML 1.0 forbids.
bool references_allowed(expand_ctx &ctx, std::string_view text, const std::filesystem::path &file, std::string_view prefix);

std::optional<std::size_t> attr_dom_index(pugi::xml_node in, std::string_view name);

std::string substitute_attr(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                            const std::filesystem::path &document, bool &ok,
                            std::optional<std::size_t> attr_index = std::nullopt);

value substitute_attr_value(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                            const std::filesystem::path &document, bool &ok,
                            std::optional<std::size_t> attr_index = std::nullopt);

value substitute_arg_value(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                           const std::filesystem::path &document, bool &ok,
                           std::optional<std::size_t> attr_index = std::nullopt);

// Read under the fail policy whatever the document's: a condition decides which subtree exists, so it is never left
// half-expanded.
value substitute_condition_value(expand_ctx &ctx, pugi::xml_node in, std::string_view raw,
                                 const std::filesystem::path &document, bool &ok,
                                 std::optional<std::size_t> attr_index = std::nullopt);

std::string strip_container_marker(std::string text);

// Refuses, located at in, the first character of text XML 1.0 forbids, naming it by code point.
bool xml_text_ok(expand_ctx &ctx, pugi::xml_node in, std::string_view what, std::string_view text);
std::string written_text(expand_ctx &ctx, pugi::xml_node in, std::string_view what, std::string text, bool &ok);

bool process_children(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node out,
                      const std::filesystem::path &document);
bool process_node(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node out,
                  const std::filesystem::path &document);
bool dispatch_element(expand_ctx &ctx, const dispatch_view &view, pugi::xml_node out,
                      const std::filesystem::path &document);
bool emit_element(expand_ctx &ctx, pugi::xml_node in, const std::string &name, pugi::xml_node out,
                  const std::filesystem::path &document);
// The file an attribute read off in was written in. A call's argument is walked again under the file its block stands in,
// so the record its first walk left, by a macro of another file among them, wins over the file being walked.
std::uint32_t writer_index(const expand_ctx &ctx, pugi::xml_node in);
bool insert_block(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node out,
                  const std::filesystem::path &document);

bool expand_include(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node out,
                    const std::filesystem::path &document);

struct include_scope
{
    std::size_t symbols;
    std::size_t macros;
};

include_scope include_table(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &document, bool &ok);

class include_tables
{
public:
    include_tables(expand_ctx &ctx, include_scope tables);
    include_tables(const include_tables &) = delete;
    include_tables &operator=(const include_tables &) = delete;
    ~include_tables();

private:
    expand_ctx &m_ctx;
    include_scope m_including;
};

bool define_property(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &document);
std::optional<std::string> property_name(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &document);
// Absent for a document-level "parent", which refuses only once the value is evaluated.
std::optional<std::size_t> property_target(const expand_ctx &ctx, std::string_view scope_attr);
bool property_defined(const expand_ctx &ctx, std::string_view name);
// False where the name is not defined, which leaves the property to be defined as written.
bool remove_property(expand_ctx &ctx, pugi::xml_node in, std::string_view name);
void warn_global_symbol(expand_ctx &ctx, pugi::xml_node in, std::string_view name);
bool declare_arg(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &document);

bool parse_params(std::string_view spec, macro_def &def);

bool define_macro(expand_ctx &ctx, pugi::xml_node in);
bool instantiate_macro(expand_ctx &ctx, const resolved_macro &found, const dispatch_view &call,
                       pugi::xml_node out, const std::filesystem::path &document);
// A name in xacro's namespace that no construct takes calls the macro it names.
bool call_macro(expand_ctx &ctx, const dispatch_view &view, pugi::xml_node out, const std::filesystem::path &document);
bool rename_element(expand_ctx &ctx, const dispatch_view &view, pugi::xml_node out, const std::filesystem::path &document);
// Empty for an attribute a rename consumed.
std::string evaluated_text(expand_ctx &ctx, const dispatch_view &view, std::string_view attr, const std::filesystem::path &document, bool &ok);
std::string evaluated_name(expand_ctx &ctx, const dispatch_view &view, std::string_view attr, const std::filesystem::path &document, bool &ok);

class emitting_scope
{
public:
    emitting_scope(expand_ctx &ctx, emission current);
    emitting_scope(const emitting_scope &)            = delete;
    emitting_scope &operator=(const emitting_scope &) = delete;
    ~emitting_scope();

private:
    expand_ctx &m_ctx;
};

bool set_attribute(expand_ctx &ctx, const dispatch_view &view, pugi::xml_node out, const std::filesystem::path &document);
// An insertion of a parked block's content alone sets the attributes placed on the block on out.
void carry_placed(expand_ctx &ctx, pugi::xml_node parked, pugi::xml_node out);
// An insertion of a parked block whole notes the attributes placed on it away from their parent.
void note_placed(expand_ctx &ctx, pugi::xml_node parked);

}

#endif
