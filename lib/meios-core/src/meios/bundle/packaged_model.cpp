#include "packaged_text.h"
#include "extension_detail.h"

#include "meios/bundle/packaged_model.h"

#include "meios/urdf/asset_uri.h"

#include "meios/records/link.h"
#include "meios/records/material.h"
#include "meios/records/geometry.h"
#include "meios/records/extension.h"

#include "meios/io/source_lookup.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <variant>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

class text_mapper
{
public:
    text_mapper(const unpacked_trees &trees, source_stack &sources, log_sink &log)
            : m_log(log)
            , m_sources(sources)
            , m_trees(trees)
    {
    }

    void map(extension &item)
    {
        const std::string holder = "a path in the extension " + describe_extension(item);
        map_node(item, holder);
        std::vector<std::reference_wrapper<extension_node>> open(item.children.begin(), item.children.end());
        while(!open.empty())
        {
            extension_node &node = open.back();
            open.pop_back();
            map_node(node, holder);
            open.insert(open.end(), node.children.begin(), node.children.end());
        }
    }

    void map(link<double> &node)
    {
        const source_location at = node.origin_loc.value_or(source_location{});
        for(visual<double> &shown : node.visuals)
        {
            map(shown.geom, at);
            if(shown.material_inline)
                map(*shown.material_inline, at);
        }
        for(collision<double> &hit : node.collisions)
            map(hit.geom, at);
    }

    void map(material<double> &mat, const source_location &at)
    {
        if(mat.texture)
            map_reference(*mat.texture, mat.resolved_texture, at);
    }

private:
    log_sink &m_log;
    source_stack &m_sources;
    const unpacked_trees &m_trees;

    void map(geometry<double> &geom, const source_location &at)
    {
        if(mesh<double> *shape = std::get_if<mesh<double>>(&geom.shape))
            map_reference(shape->filename, shape->resolved_path, at);
    }

    template<typename Node>
    void map_node(Node &node, const std::string &holder)
    {
        map_text(node.text, holder, node.loc);
        for(extension_attribute &attribute : node.attributes)
            map_text(attribute.value, holder, attribute.loc);
    }

    void map_text(std::string &text, const std::string &holder, const source_location &at)
    {
        packaged_content content = packaged_text(m_trees, text);
        for(const packaged_path &path : content.paths)
            warn_answered_elsewhere(path, holder, at);
        text = std::move(content.text);
    }

    void map_reference(std::string &text, const std::optional<std::string> &resolved, const source_location &at)
    {
        const asset_uri_form form                   = classify_asset_uri(text);
        const std::optional<std::string> by_package = resolved ? packaged_file(m_trees, *resolved) : std::nullopt;
        if(!by_package || (form != asset_uri_form::relative && form != asset_uri_form::absolute))
            return;
        warn_answered_elsewhere({*by_package, *tree_root_of(m_trees, *resolved)}, "the reference '" + text + "'", at);
        text = *by_package;
    }

    void warn_answered_elsewhere(const packaged_path &path, const std::string &holder, const source_location &at)
    {
        log_sink silent;
        const std::string_view rest      = after_scheme(path.text);
        const std::size_t slash          = std::min(rest.find('/'), rest.size());
        const source_lookup_result found = m_sources.try_locate(rest.substr(0, slash), rest.substr(std::min(slash + 1, rest.size())), silent);
        if(found && *found && tree_root_of(m_trees, (*found)->path()) != path.root)
            m_log.log(level::warn, diagnostic_code::ambiguous_asset_base, at, holder + " is written as '" + path.text + "', which another source answers with another file");
    }
};

}

packaged_model::packaged_model(const model<double> &robot, packaged_scope scope, source_stack &sources, log_sink &log)
        : m_mapped()
        , m_given(robot)
{
    const unpacked_trees trees = trees_of(sources);
    if(trees.empty())
        return;
    model<double> &mapped = m_mapped.emplace(robot);
    text_mapper texts(trees, sources, log);
    for(extension &item : mapped.extensions)
        texts.map(item);
    if(scope == packaged_scope::extensions)
        return;
    for(link<double> &node : mapped.links)
        texts.map(node);
    for(material<double> &mat : mapped.materials)
        texts.map(mat, source_location{});
}

const model<double> &packaged_model::robot() const
{
    return m_mapped ? *m_mapped : m_given.get();
}

}
