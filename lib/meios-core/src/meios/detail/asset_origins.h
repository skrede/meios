#ifndef HPP_GUARD_MEIOS_DETAIL_ASSET_ORIGINS_H
#define HPP_GUARD_MEIOS_DETAIL_ASSET_ORIGINS_H

#include "writing_file.h"

#include <pugixml.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstdint>
#include <optional>

namespace meios::detail
{

// Every element carrying an attribute named exactly `filename`, in document order. The expander lists its result with
// it and the reader the text parsed again, so an element holds the same rank in both.
std::vector<pugi::xml_node> filename_elements(pugi::xml_node document);

struct filename_record
{
    std::string element;
    std::uint32_t file;
};

// Which file wrote each `filename` attribute of a document. It travels beside the expanded text rather than in it, and
// answers for a document's elements only once aligned with that document.
class asset_origins
{
public:
    // For a document that was not expanded: the top-level document wrote every element.
    explicit asset_origins(writing_file top_level);

    asset_origins(std::vector<writing_file> files, std::vector<filename_record> records);

    // False where the document's elements are not those recorded, one for one.
    bool align(pugi::xml_node document);

    const writing_file &writer_of(pugi::xml_node element) const;

    const writing_file &top_level() const;

private:
    std::vector<writing_file> m_files;
    std::map<pugi::xml_node, std::uint32_t> m_aligned;
    std::optional<std::vector<filename_record>> m_records;
};

// Kept by the expander as it writes elements; the first file entered is the top-level document.
class origin_recorder
{
public:
    origin_recorder();

    std::uint32_t enter(writing_file file);

    // A later record of the same element replaces the earlier one.
    void record(pugi::xml_node element, std::uint32_t file);

    std::optional<std::uint32_t> file_of(pugi::xml_node element) const;

    // Absent where an element of the document carries a `filename` nobody recorded.
    std::optional<asset_origins> origins_of(pugi::xml_node document) const;

private:
    std::vector<writing_file> m_files;
    std::map<pugi::xml_node, std::uint32_t> m_written;
};

}

#endif
