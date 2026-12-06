#include "yaml_resource.h"
#include "yaml_sweep.h"
#include "yaml_package_resource.h"

#include "meios/io/link_follow.h"
#include "meios/io/text_reader.h"
#include "meios/io/source_stack.h"
#include "meios/io/layer_package.h"
#include "meios/io/directory_source.h"
#include "meios/io/beside_containment.h"
#include "meios/io/text_reader_operations.h"

#include "meios/diagnostic/log_sink.h"

#include <memory>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{
namespace
{

class yaml_fetcher final : public text_resource_loader::fetcher
{
public:
    yaml_fetcher(source_stack &sources, const std::vector<std::filesystem::path> &roots, log_sink &log, const text_reader_operations &operations, yaml_text_delivery_probe &probe,
                 std::size_t maximum, const include_options &includes)
            : m_log(log)
            , m_maximum(maximum)
            , m_includes(includes)
            , m_probe(probe)
            , m_sources(sources)
            , m_operations(operations)
            , m_roots(roots)
    {
    }

    text_resource_result fetch(std::string_view spec, const std::filesystem::path &document) override
    {
        text_resource_result text = yaml_package::matches(spec) ? yaml_package::fetch(spec, m_sources, m_log, m_operations, m_maximum) : from_containment(spec, document);
        if(text)
            m_probe.delivered();
        return text;
    }

private:
    log_sink &m_log;
    std::size_t m_maximum;
    include_options m_includes;
    yaml_text_delivery_probe &m_probe;
    source_stack &m_sources;
    const text_reader_operations &m_operations;
    const std::vector<std::filesystem::path> &m_roots;

    // A link beside the document leading out of every admitting directory refuses unless the caller follows it. A
    // followed link's answer, dangling included, is final, as is a spelling's own refusal: no root's copy stands in.
    std::optional<text_resource_result> from_beside(std::string_view spec, const std::filesystem::path &directory, const contained_read_result &contained, yaml_sweep::sweep &seen)
    {
        const std::filesystem::path spelled(spec);
        const bool escapes                              = contained && !*contained && beside_link(directory, spelled);
        const std::optional<std::filesystem::path> link = escapes ? followed_beside(directory, spelled, m_includes.outside_links) : std::nullopt;
        if(escapes && !link)
            return yaml_sweep::refuse_uncontained(spec, m_log);
        std::optional<text_resource_result> read = link ? std::nullopt : yaml_sweep::read_contained(contained, seen);
        if(link && yaml_sweep::present(*link, seen))
            read = yaml_sweep::settle(read_text_file(*link, m_operations, m_maximum), seen);
        const bool refused = !contained && refused_by_spelling(contained.error());
        const bool walked  = !read && !link && followed_beside(directory, spelled, m_includes.outside_links) && yaml_sweep::passes_link(directory, spec, seen);
        if(!refused && (read || !(link || walked)))
            return read;
        return yaml_sweep::conclude_sweep(spec, seen, m_log);
    }

    std::optional<text_resource_result> from_anchor(std::string_view spec, const std::filesystem::path &document, yaml_sweep::sweep &seen)
    {
        const std::filesystem::path base = absolute_base(document.empty() ? m_includes.unnamed_document_directory : document);
        if(base.empty())
            return std::nullopt;
        if(document.empty())
            return from_beside(spec, base, contain_in_directory(base, std::filesystem::path(spec), m_roots), seen);
        return from_beside(spec, base.parent_path(), contain_beside(base, std::filesystem::path(spec), m_roots), seen);
    }

    // A spelling nothing admits is followed through a link where its include would be, inside the document's
    // directories, a package root or a layer's directories; the read's answer, dangling included, is final.
    std::optional<text_resource_result> from_followed_link(std::string_view spec, const std::filesystem::path &document, yaml_sweep::sweep &seen)
    {
        const std::filesystem::path spelled(spec);
        const link_policy links = m_includes.outside_links;
        if(links == link_policy::contained || !seen.uncontained || seen.absent || seen.first_failure)
            return std::nullopt;
        if(!spelled_in_layer(m_sources, spelled, links) && !spelled_in_admitting(m_roots, absolute_base(document), spelled, links))
            return std::nullopt;
        if(!yaml_sweep::present(spelled, seen))
            return std::nullopt;
        return yaml_sweep::settle(read_text_file(spelled, m_operations, m_maximum), seen);
    }

    // A relative auxiliary document is read beside the document that reads it and nowhere else.
    text_resource_result from_containment(std::string_view spec, const std::filesystem::path &document)
    {
        yaml_sweep::sweep seen{false, false, m_maximum, m_operations, std::nullopt};
        std::optional<text_resource_result> settled = from_anchor(spec, document, seen);
        const bool absolute                         = std::filesystem::path(spec).is_absolute();
        for(std::size_t index = 0; absolute && !settled && index < m_roots.size(); ++index)
            settled = yaml_sweep::from_root(spec, m_roots[index], seen);
        if(!settled && absolute)
            settled = yaml_sweep::read_contained(admit_layer_package(m_sources, std::filesystem::path(spec)), seen);
        if(!settled && absolute)
            settled = from_followed_link(spec, document, seen);
        return settled ? std::move(*settled) : yaml_sweep::conclude_sweep(spec, seen, m_log);
    }
};

class null_delivery_probe final : public yaml_text_delivery_probe
{
public:
    void delivered() override
    {
    }
};

}

text_resource_loader make_yaml_text_loader(source_stack &sources, const std::vector<std::filesystem::path> &roots, log_sink &log, const text_reader_operations &operations,
                                           yaml_text_delivery_probe &probe, std::size_t maximum, const include_options &includes)
{
    return text_resource_loader{std::make_unique<yaml_fetcher>(sources, roots, log, operations, probe, maximum, includes)};
}

text_resource_loader make_yaml_text_loader(source_stack &sources, const std::vector<std::filesystem::path> &roots, log_sink &log, std::size_t maximum, const include_options &includes)
{
    static null_delivery_probe probe;
    return make_yaml_text_loader(sources, roots, log, default_text_reader_operations(), probe, maximum, includes);
}

}
