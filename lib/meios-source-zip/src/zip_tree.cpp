#include "zip_index.h"
#include "zip_state.h"

#include "meios/io/unpacked_tree.h"

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

const std::filesystem::path &zip_state::root() const
{
    return m_tree_root;
}

expected<unpacked_kind, operation_failure> zip_state::at(std::string_view rest)
{
    expected<void, operation_failure> ready;
    const auto kind_on_disk = [this, &ready](std::string_view path)
    {
        const std::string_view package = cut_rest(path).package;
        if(m_index.package(package) != nullptr)
            ready = unpacked(package);
        return ready ? m_index.kind_of(path) : unpacked_kind::missing;
    };
    const std::optional<std::string> end = walked(rest, [&kind_on_disk](std::string_view folder) { return kind_on_disk(folder) == unpacked_kind::directory; });
    const unpacked_kind kind             = end ? kind_on_disk(*end) : unpacked_kind::missing;
    if(ready && kind == unpacked_kind::file)
        ready = sound(cut_rest(*end).package, cut_rest(*end).path);
    if(!ready)
        return unexpected<operation_failure>(ready.error());
    return kind;
}

unpacked_kind zip_state::kind_of(std::string_view rest) const
{
    const std::optional<std::string> end = walked(rest, [this](std::string_view folder) { return m_index.kind_of(folder) == unpacked_kind::directory; });
    return end ? m_index.kind_of(*end) : unpacked_kind::missing;
}

std::vector<unpacked_name> zip_state::listed(std::string_view rest) const
{
    const auto holds_folder              = [this](std::string_view folder) { return m_index.kind_of(folder) == unpacked_kind::directory; };
    const std::optional<std::string> end = walked(rest, holds_folder);
    if(!end || !holds_folder(*end))
        return {};
    if(!end->empty())
        return m_index.package(cut_rest(*end).package)->names_in(cut_rest(*end).path);
    std::vector<unpacked_name> names;
    for(std::string &package : m_index.packages())
        names.push_back({std::move(package), true});
    return names;
}

std::string zip_state::shown(std::string_view rest) const
{
    const std::string stored = rest.empty() ? std::string() : m_index.stored_name(rest);
    return stored.empty() ? m_name : display(stored);
}

}
