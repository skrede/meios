#include "zip_collisions.h"

#include "meios/io/entry_name.h"

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

std::string in_quotes(std::string_view name)
{
    return '\'' + shown_entry(name) + '\'';
}

// A tree of name elements. A set of whole paths would hold every folder's path in full, which for one long name of short
// elements grows with the square of its length.
class name_tree
{
    struct node
    {
        std::string spelling;
        std::size_t number;
        bool folder;
        bool listed;
    };

public:
    name_tree()
            : m_nodes()
    {
    }

    // Why the name cannot stand beside those added before it.
    std::optional<std::string> add(std::string_view name)
    {
        std::size_t above = 0;
        for(std::size_t from = 0; from < name.size();)
        {
            const std::size_t end          = std::min(name.find('/', from), name.size());
            const std::string_view element = name.substr(from, end - from);
            const bool folder              = end < name.size();
            node &at                       = held(above, element, folder);
            if(at.spelling != element)
                return in_quotes(name.substr(0, end)) + " and " + in_quotes(std::string(name.substr(0, from)) + at.spelling) + " differ only in letter case";
            if(at.folder != folder)
                return in_quotes(name.substr(0, end)) + " is both a file and a folder";
            if(end + 1 >= name.size() && std::exchange(at.listed, true))
                return "the archive holds an entry of that name already";
            above = at.number;
            from  = end + 1;
        }
        return std::nullopt;
    }

private:
    std::map<std::pair<std::size_t, std::string>, node> m_nodes;

    node &held(std::size_t above, std::string_view element, bool folder)
    {
        return m_nodes.try_emplace({above, folded_name(element)}, node{std::string(element), m_nodes.size() + 1, folder, false}).first->second;
    }
};

}

std::optional<entry_refusal> find_collision(const std::vector<zip_entry> &entries)
{
    name_tree names;
    for(const zip_entry &entry : entries)
        if(std::optional<std::string> reason = names.add(plain_name(entry.name)))
            return entry_refusal{diagnostic_code::archive_entry_refused, entry.name, std::move(*reason)};
    return std::nullopt;
}

// Sorted, the names below one folder stand together, after the folder's own where it is listed. So a folder is new where
// it reaches past what the name shares with the one before, and implied where the name goes on behind it.
std::optional<entry_refusal> find_implied_past(const std::vector<zip_entry> &entries, std::uint64_t ceiling)
{
    std::vector<std::reference_wrapper<const zip_entry>> ordered(entries.begin(), entries.end());
    std::ranges::sort(ordered, {}, [](const zip_entry &entry) { return plain_name(entry.name); });
    std::uint64_t implied = 0;
    std::string_view before;
    for(const zip_entry &entry : ordered)
    {
        const std::string_view name = plain_name(entry.name);
        const auto shared           = static_cast<std::size_t>(std::ranges::mismatch(name, before).in1 - name.begin());
        for(std::size_t slash = name.find('/', shared); slash != std::string_view::npos && slash + 1 < name.size(); slash = name.find('/', slash + 1))
            if(++implied > ceiling)
                return entry_refusal{diagnostic_code::archive_limit_exceeded, entry.name,
                                     "with it the archive's names imply more than the ceiling of " + std::to_string(ceiling) + " folders that it does not list"};
        before = name;
    }
    return std::nullopt;
}

}
