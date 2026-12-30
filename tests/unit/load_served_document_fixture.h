#ifndef HPP_GUARD_MEIOS_UNIT_LOAD_SERVED_DOCUMENT_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_LOAD_SERVED_DOCUMENT_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/source_handle.h>
#include <meios/io/directory_source.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <string>
#include <vector>
#include <utility>
#include <variant>
#include <optional>
#include <filesystem>
#include <string_view>

namespace served_document_fixture
{

struct entry
{
    std::string package;
    std::string relative;
    std::string bytes;
};

inline std::filesystem::path written(const include_tree::tree &held, const std::string &root, const std::vector<entry> &entries)
{
    for(const entry &one : entries)
        held.write(root + '/' + one.package + '/' + one.relative, one.bytes);
    return held.root() / root;
}

// One stack kept past every load it serves, since a layer serving bytes owns the files a model names.
class layered
{
public:
    layered()
            : m_records()
            , m_inner(asset_places_fixture::recorder{m_records})
            , m_log(m_inner)
            , m_sources()
    {
    }

    layered(const layered &)            = delete;
    layered &operator=(const layered &) = delete;

    template<typename Source>
    layered &source(Source layer)
    {
        m_sources.push_back(meios::source_handle(std::move(layer)));
        return *this;
    }

    layered &memory(const std::vector<entry> &entries)
    {
        meios::memory_source held{m_log};
        for(const entry &one : entries)
            held.add(one.package, one.relative, one.bytes);
        return source(std::move(held));
    }

    layered &directory(const std::filesystem::path &root)
    {
        return source(meios::directory_source{root, m_log});
    }

    template<typename Document>
    asset_places_fixture::attempt load(const Document &document, const meios::urdf_load_options &opts = {})
    {
        m_records.clear();
        asset_origin_fixture::load_outcome loaded = meios::load_urdf(document, opts, m_sources, m_log);
        return {std::move(loaded), m_records};
    }

    meios::source_stack &sources()
    {
        return m_sources;
    }

    meios::capturing_log_sink &log()
    {
        return m_log;
    }

private:
    std::vector<asset_places_fixture::noted> m_records;
    meios::log_sink_f<asset_places_fixture::recorder> m_inner;
    meios::capturing_log_sink m_log;
    meios::source_stack m_sources;
};

inline std::string bytes_at(const std::optional<std::string> &resolved)
{
    return resolved ? include_tree::read_file(*resolved) : "unresolved";
}

// What the file the named link's first mesh resolved to holds, or why there is none.
inline std::string mesh_bytes(const asset_places_fixture::attempt &made, std::string_view link)
{
    if(!made.loaded)
        return "refused: " + made.loaded.error().message;
    for(const meios::link<> &one : made.loaded->robot.links)
        if(one.name == link && !one.visuals.empty())
            if(const auto *found = std::get_if<meios::mesh<>>(&one.visuals.front().geom.shape))
                return bytes_at(found->resolved_path);
    return "no mesh";
}

inline std::string writing(std::string_view filename)
{
    return asset_places_fixture::part_writing(filename);
}

}

#endif
