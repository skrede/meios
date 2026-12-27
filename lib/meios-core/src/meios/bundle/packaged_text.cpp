#include "packaged_text.h"

#include "meios/io/entry_name.h"
#include "meios/io/unpacked_tree.h"

#include "meios/xacro/include_target.h"

#include "meios/detail/narrow_text.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

struct root_hit
{
    std::size_t begin;
    std::size_t below;
};

std::string printed_name(const std::string &package)
{
    return narrow_text(entry_path(package));
}

bool leads(std::string_view text, std::string_view root)
{
    const auto same = [](char written, char expected) { return written == expected || (is_separator(written) && is_separator(expected)); };
    return text.size() > root.size() && is_separator(text[root.size()]) && std::equal(root.begin(), root.end(), text.begin(), same);
}

std::optional<root_hit> find_root(std::string_view text, std::size_t from, std::string_view root)
{
    for(std::size_t at = from; at < text.size(); ++at)
        if(leads(text.substr(at), root))
            return root_hit{at, at + root.size()};
    return std::nullopt;
}

bool ends_path(char byte)
{
    return static_cast<unsigned char>(byte) <= 0x20 || std::string_view("'\",;:<>|?*").find(byte) != std::string_view::npos;
}

// A package's own name may hold a blank, so the end is looked for behind it.
std::size_t path_end(const unpacked_tree &tree, std::string_view text, std::size_t below)
{
    std::size_t from = below;
    while(from < text.size() && is_separator(text[from]))
        ++from;
    std::size_t longest = 0;
    for(const unpacked_name &package : tree.listed(""))
        if(const std::string printed = printed_name(package.name); text.substr(from).starts_with(printed))
            longest = std::max(longest, printed.size());
    from += longest;
    while(from < text.size() && !ends_path(text[from]))
        ++from;
    return from;
}

// Only the steps back to the tree's root are folded: below a package, a `..` out of a folder the package does not hold
// has to stay a miss.
std::vector<std::string_view> package_elements(std::string_view below)
{
    std::vector<std::string_view> kept;
    std::ptrdiff_t depth = 0;
    for(std::size_t begin = 0, end = 0; begin < below.size(); begin = end + 1)
    {
        for(end = begin; end < below.size() && !is_separator(below[end]);)
            ++end;
        const std::string_view element = below.substr(begin, end - begin);
        if(element.empty() || element == ".")
            continue;
        depth += element == ".." ? -1 : 1;
        if(depth < 0)
            return {};
        kept.push_back(element);
        if(depth == 0)
            kept.clear();
    }
    return kept;
}

// The index holds a package's name as UTF-8, and a path prints it in the code page.
std::string indexed_name(const unpacked_tree &tree, std::string_view printed)
{
    for(const unpacked_name &package : tree.listed(""))
        if(printed_name(package.name) == printed)
            return package.name;
    return std::string(printed);
}

std::optional<std::string> packaged(const unpacked_tree &tree, std::string_view below)
{
    const std::vector<std::string_view> elements = package_elements(below);
    if(elements.empty())
        return std::nullopt;
    std::string text = "package://" + indexed_name(tree, elements.front());
    for(std::size_t at = 1; at < elements.size(); ++at)
        text.append("/").append(elements[at]);
    return is_separator(below.back()) ? text + '/' : text;
}

// RFC 8089 spells the local host as an empty authority or by name, and puts a slash in front of a drive.
std::string_view without_scheme(std::string_view before)
{
    const std::string folded = folded_name(before);
    for(const std::string_view scheme : {"file://localhost/", "file://localhost", "file:///", "file://"})
        if(folded.ends_with(scheme))
            return before.substr(0, before.size() - scheme.size());
    return before;
}

packaged_content packaged_in(const unpacked_tree &tree, packaged_content content)
{
    const std::string root      = narrow_text(tree.root());
    const std::string held      = std::exchange(content.text, {});
    const std::string_view text = held;
    std::size_t done            = 0;
    for(std::optional<root_hit> hit = find_root(text, 0, root); hit;)
    {
        const std::optional<root_hit> next = find_root(text, hit->below, root);
        const std::size_t stop             = std::min(path_end(tree, text, hit->below), next ? next->begin : text.size());
        if(const std::optional<std::string> path = packaged(tree, text.substr(hit->below, stop - hit->below)))
        {
            content.text.append(without_scheme(text.substr(done, hit->begin - done))).append(*path);
            content.paths.push_back({*path, tree.root()});
            done = stop;
        }
        hit = next;
    }
    content.text.append(text.substr(done));
    return content;
}

}

std::optional<std::string> packaged_file(const unpacked_trees &trees, const std::filesystem::path &file)
{
    for(const unpacked_tree &tree : trees)
        if(const std::optional<std::filesystem::path> rest = folded_rest(tree.root(), file); rest && *rest != ".")
            return "package://" + generic_utf8(*rest);
    return std::nullopt;
}

// A package:// reference needs a path behind its package, so a package's own directory is named by `.`.
std::optional<std::string> packaged_reference(const unpacked_trees &trees, std::string_view path)
{
    for(const unpacked_tree &tree : trees)
    {
        const std::string root                = narrow_text(tree.root());
        const std::optional<std::string> text = leads(path, root) ? packaged(tree, path.substr(root.size())) : std::nullopt;
        if(!text)
            continue;
        const std::size_t slash = text->find('/', std::string_view("package://").size());
        return slash == std::string::npos ? *text + "/." : slash + 1 == text->size() ? *text + '.' : *text;
    }
    return std::nullopt;
}

packaged_content packaged_text(const unpacked_trees &trees, const std::string &text)
{
    packaged_content content{text, {}};
    for(const unpacked_tree &tree : trees)
        content = packaged_in(tree, std::move(content));
    return content;
}

}
