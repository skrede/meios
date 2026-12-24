#include "asset_origins.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

// pugixml walks by parent and sibling links, so nesting costs no stack.
class filename_walker final : public pugi::xml_tree_walker
{
public:
    explicit filename_walker(std::vector<pugi::xml_node> &found)
            : m_found(found)
    {
    }

    bool for_each(pugi::xml_node &node) override
    {
        if(node.attribute("filename"))
            m_found.get().push_back(node);
        return true;
    }

private:
    std::reference_wrapper<std::vector<pugi::xml_node>> m_found;
};

}

std::vector<pugi::xml_node> filename_elements(pugi::xml_node document)
{
    std::vector<pugi::xml_node> found;
    filename_walker walker(found);
    document.traverse(walker);
    return found;
}

asset_origins::asset_origins(writing_file top_level)
        : m_files()
        , m_aligned()
        , m_records()
{
    m_files.push_back(std::move(top_level));
}

asset_origins::asset_origins(std::vector<writing_file> files, std::vector<filename_record> records)
        : m_files(std::move(files))
        , m_aligned()
        , m_records(std::move(records))
{
}

bool asset_origins::align(pugi::xml_node document)
{
    m_aligned.clear();
    if(!m_records)
        return true;
    const std::vector<pugi::xml_node> listed = filename_elements(document);
    if(listed.size() != m_records->size())
        return false;
    for(std::size_t i = 0; i < listed.size(); ++i)
    {
        const filename_record &one = (*m_records)[i];
        if(std::string_view(listed[i].name()) != one.element)
            return false;
        m_aligned.emplace(listed[i], one.file);
    }
    return true;
}

// An element the table does not list carries no `filename`, so it names no asset to look for.
const writing_file &asset_origins::writer_of(pugi::xml_node element) const
{
    const auto found = m_aligned.find(element);
    return found == m_aligned.end() ? m_files.front() : m_files[found->second];
}

const writing_file &asset_origins::top_level() const
{
    return m_files.front();
}

origin_recorder::origin_recorder()
        : m_files()
        , m_written()
{
}

std::uint32_t origin_recorder::enter(writing_file file)
{
    m_files.push_back(std::move(file));
    return static_cast<std::uint32_t>(m_files.size() - 1);
}

void origin_recorder::record(pugi::xml_node element, std::uint32_t file)
{
    m_written.insert_or_assign(element, file);
}

std::optional<std::uint32_t> origin_recorder::file_of(pugi::xml_node element) const
{
    const auto found = m_written.find(element);
    return found == m_written.end() ? std::nullopt : std::optional(found->second);
}

std::optional<asset_origins> origin_recorder::origins_of(pugi::xml_node document) const
{
    std::vector<filename_record> records;
    for(const pugi::xml_node element : filename_elements(document))
    {
        const std::optional<std::uint32_t> file = file_of(element);
        if(!file)
            return std::nullopt;
        records.push_back(filename_record{element.name(), *file});
    }
    return asset_origins(m_files, std::move(records));
}

}
