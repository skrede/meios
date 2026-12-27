#ifndef HPP_GUARD_MEIOS_UNIT_UNPACKED_TREE_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_UNPACKED_TREE_FIXTURE_H

#include "load_refused_layer_fixture.h"

#include <meios/expected.h>

#include <meios/io/unpacked_tree.h>

#include <meios/diagnostic/operation_failure.h>

#include <set>
#include <string>
#include <vector>
#include <fstream>
#include <utility>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace unpacked_layer_fixture
{

// A hidden entry is written with its package and left out of the index: what a disk folding case answers for.
enum class shelf
{
    listed,
    hidden,
};

struct entry
{
    std::string rest;
    std::string bytes;
    shelf at;
};

// Writes a package when it is first entered. Anything at or below a torn path fails.
class listed_tree final : public meios::detail::unpacked_tree
{
public:
    listed_tree(const std::filesystem::path &root, std::vector<entry> entries, std::vector<std::string> torn)
            : m_root()
            , m_torn(std::move(torn))
            , m_entries(std::move(entries))
            , m_unpacked()
    {
        std::filesystem::create_directories(root);
        m_root = std::filesystem::canonical(root);
    }

    const std::filesystem::path &root() const override
    {
        return m_root;
    }

    meios::expected<meios::detail::unpacked_kind, meios::operation_failure> at(std::string_view rest) override
    {
        const std::string path = folded(rest);
        unpack(path.substr(0, path.find('/')));
        if(std::ranges::any_of(m_torn, [&path](const std::string &torn) { return path == torn || path.starts_with(torn + '/'); }))
            return meios::unexpected<meios::operation_failure>({meios::operation_kind::unpack, {1, refused_layer_fixture::category}});
        return kind_of(path);
    }

    meios::detail::unpacked_kind kind_of(std::string_view rest) const override
    {
        const std::string path = folded(rest);
        const auto names       = [&path](const entry &one) { return one.at == shelf::listed && one.rest == path; };
        const auto within      = [&path](const entry &one) { return one.at == shelf::listed && one.rest.starts_with(path + '/'); };
        if(path.empty() || std::ranges::any_of(m_entries, within))
            return meios::detail::unpacked_kind::directory;
        return std::ranges::any_of(m_entries, names) ? meios::detail::unpacked_kind::file : meios::detail::unpacked_kind::missing;
    }

    std::vector<meios::detail::unpacked_name> listed(std::string_view rest) const override
    {
        const std::string folder = folded(rest).empty() ? "" : folded(rest) + '/';
        std::set<std::string> files;
        std::set<std::string> folders;
        for(const entry &one : m_entries)
            if(one.at == shelf::listed && one.rest.starts_with(folder))
            {
                const std::string below = one.rest.substr(folder.size());
                (below.find('/') == std::string::npos ? files : folders).insert(below.substr(0, below.find('/')));
            }
        std::vector<meios::detail::unpacked_name> names;
        for(const std::string &each : folders)
            names.push_back({each, true});
        for(const std::string &each : files)
            names.push_back({each, false});
        return names;
    }

    std::string shown(std::string_view rest) const override
    {
        return "crate!/" + std::string(rest);
    }

private:
    std::filesystem::path m_root;
    std::vector<std::string> m_torn;
    std::vector<entry> m_entries;
    std::set<std::string> m_unpacked;

    static std::string folded(std::string_view rest)
    {
        std::string path = std::filesystem::path(rest).lexically_normal().generic_string();
        while(path.ends_with('/') || path == ".")
            path.pop_back();
        return path;
    }

    void unpack(const std::string &package)
    {
        if(!m_unpacked.insert(package).second)
            return;
        for(const entry &one : m_entries)
            if(one.rest.starts_with(package + '/'))
            {
                std::filesystem::create_directories((m_root / one.rest).parent_path());
                std::ofstream(m_root / one.rest, std::ios::binary) << one.bytes;
            }
    }
};

}

#endif
