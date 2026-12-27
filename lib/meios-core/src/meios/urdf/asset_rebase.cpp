#include "asset_uri.h"
#include "asset_place.h"
#include "asset_rebase.h"
#include "asset_report.h"

#include "meios/bundle/packaged_text.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_lookup.h"
#include "meios/io/directory_source.h"

#include "meios/xacro/include_target.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>
#include <cstddef>
#include <iterator>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

// The narrow conversion throws on Windows for a name the active code page cannot spell.
std::optional<std::string> spelled(const std::filesystem::path &path)
{
    try
    {
        return path.empty() ? std::nullopt : std::optional{path.generic_string()};
    }
    catch(const std::system_error &)
    {
        return std::nullopt;
    }
}

std::optional<std::string> text_of_file(const std::filesystem::path &file, const parse_context &ctx)
{
    const std::optional<std::string> packaged = packaged_file(trees_of(ctx.sources), file);
    return packaged ? packaged : spelled(file);
}

// A relative path from one side of an unpacked tree's edge to the other climbs through the temporary directory.
bool crosses_a_tree(const std::filesystem::path &file, const asset_place &top, const parse_context &ctx)
{
    const unpacked_trees trees = trees_of(ctx.sources);
    return !trees.empty() && tree_root_of(trees, file) != tree_root_of(trees, located_key(top.directory));
}

// Empty where the two have no root in common, such as on two drives.
std::optional<std::string> path_from(const std::filesystem::path &directory, const std::filesystem::path &file)
{
    return spelled(file.lexically_normal().lexically_relative(directory.lexically_normal()));
}

std::optional<std::filesystem::path> packaged_file(const std::string &uri, const parse_context &ctx)
{
    log_sink silent;
    const std::string_view rest      = after_scheme(uri);
    const std::size_t slash          = rest.find('/');
    const source_lookup_result found = ctx.sources.try_locate(rest.substr(0, slash), rest.substr(slash + 1), silent);
    return found && *found ? std::optional{(*found)->path()} : std::nullopt;
}

std::optional<std::filesystem::path> file_reached(const std::string &text, const asset_place &top, const parse_context &ctx)
{
    switch(classify_asset_uri(text))
    {
        case asset_uri_form::package:
            return packaged_file(text, ctx);
        case asset_uri_form::relative:
            return probe_top_level(top, text, ctx).found.file;
        case asset_uri_form::absolute:
            return probe_candidate(text, ctx.document, ctx).file;
        case asset_uri_form::foreign_scheme:
            break;
    }
    return std::nullopt;
}

// A served file is named by its package's directory joined with its path in the package.
std::filesystem::path package_directory(const writing_file &document)
{
    const std::filesystem::path relative(document.served->relative);
    std::filesystem::path directory = absolute_base(document.named).lexically_normal();
    for(std::ptrdiff_t left = std::distance(relative.begin(), relative.end()); left > 0; --left)
        directory = directory.parent_path();
    return directory;
}

bool in_package_of(const asset_place &top, const asset_place &writing)
{
    const std::optional<served_document> &outer = top.document.served;
    const std::optional<served_document> &inner = writing.document.served;
    if(!inner || (outer && outer->layer == inner->layer && outer->package == inner->package))
        return true;
    if(top.layer_alone || writing.layer_alone)
        return false;
    const std::filesystem::path below = located_key(top.directory).lexically_relative(located_key(package_directory(writing.document)));
    return !below.empty() && *below.begin() != "..";
}

std::optional<std::string> package_text(const answered_reference &answered)
{
    const std::optional<served_document> &served = answered.writing.document.served;
    const std::optional<served_document> sibling = served ? sibling_spelled(*served, answered.uri) : std::nullopt;
    return sibling ? std::optional{"package://" + sibling->package + '/' + sibling->relative} : std::nullopt;
}

// The path as named comes first, since it keeps the names the author knows; through a linked directory it may lead
// elsewhere, and there the canonical one does not.
std::vector<std::optional<std::string>> relative_texts(const answered_reference &answered, const asset_place &top, const parse_context &ctx)
{
    if(!answered.scratch && crosses_a_tree(answered.file, top, ctx))
        return {};
    const std::optional<std::string> canonical = path_from(located_key(top.directory), answered.file);
    if(!answered.scratch && !top.layer_alone && answered.writing.layer_alone)
        return {canonical};
    if(!answered.scratch && !top.layer_alone)
        return {path_from(top.directory, answered.writing.directory / answered.uri), canonical};
    if(!answered.scratch || !top.layer_alone || !in_package_of(top, answered.writing))
        return {};
    const std::filesystem::path under = std::filesystem::path(top.document.served->relative).parent_path();
    return {path_from(under, sibling_spelled(*answered.writing.document.served, answered.uri)->relative)};
}

std::vector<std::optional<std::string>> candidate_texts(const answered_reference &answered, const asset_place &top, const parse_context &ctx)
{
    std::vector<std::optional<std::string>> texts = relative_texts(answered, top, ctx);
    texts.insert(in_package_of(top, answered.writing) ? texts.end() : texts.begin(), package_text(answered));
    if(!answered.scratch)
        texts.push_back(text_of_file(answered.file, ctx));
    return texts;
}

}

bool reaches(const std::string &text, const std::filesystem::path &file, const asset_place &top, const parse_context &ctx)
{
    const std::optional<std::filesystem::path> reached = file_reached(text, top, ctx);
    return reached && located_key(*reached) == located_key(file);
}

std::string rebased_text(const answered_reference &answered, const asset_place &top, parse_context &ctx, const source_location &loc)
{
    const std::vector<std::optional<std::string>> texts = candidate_texts(answered, top, ctx);
    const auto faithful = std::ranges::find_if(texts, [&](const std::optional<std::string> &text) { return text && reaches(*text, answered.file, top, ctx); });
    if(faithful != texts.end())
        return **faithful;
    const std::string text = (answered.scratch ? package_text(answered) : text_of_file(answered.file, ctx)).value_or(answered.uri);
    warn_unfaithful(ctx, loc, answered.uri, answered.writing, text);
    return text;
}

std::string text_from_top(const answered_reference &answered, const asset_place &top, parse_context &ctx, const source_location &loc)
{
    return reaches(answered.uri, answered.file, top, ctx) ? answered.uri : rebased_text(answered, top, ctx, loc);
}

}
