#include "yaml_resource.h"
#include "yaml_sweep.h"
#include "yaml_package_resource.h"

#include "meios/io/containment.h"
#include "meios/io/source_stack.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/directory_source.h"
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
                 std::size_t maximum, const include_options &includes, const std::filesystem::path &top_level)
            : m_log(log)
            , m_maximum(maximum)
            , m_sources(sources)
            , m_unnamed(includes.unnamed_document_directory)
            , m_probe(probe)
            , m_top_level(top_level)
            , m_configured()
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
    source_stack &m_sources;
    std::filesystem::path m_unnamed;
    yaml_text_delivery_probe &m_probe;
    std::filesystem::path m_top_level;
    std::optional<root_set> m_configured;
    const text_reader_operations &m_operations;
    const std::vector<std::filesystem::path> &m_roots;

    // Built at the first fetch rather than at construction, so a layer pushed onto the stack after the loader was made
    // is admitted; a package root's manifest directories are listed once per loader.
    const root_set &configured()
    {
        if(!m_configured)
        {
            m_configured.emplace();
            admit_document(*m_configured, m_top_level);
            admit_package_roots(*m_configured, m_roots, true);
            admit_layers(*m_configured, m_sources);
        }
        return *m_configured;
    }

    root_set admitted(const std::filesystem::path &document)
    {
        root_set reading;
        if(document.empty())
            admit(reading, m_unnamed, true);
        else
            admit_document(reading, document);
        return joined(std::move(reading), configured());
    }

    // A relative spelling is joined to the directory of the document that reads it, and read nowhere without one.
    std::filesystem::path anchored(std::string_view spec, const std::filesystem::path &document) const
    {
        const std::filesystem::path spelled(spec);
        if(spelled.is_absolute())
            return spelled;
        const std::filesystem::path base = absolute_base(document.empty() ? m_unnamed : document);
        if(base.empty())
            return {};
        return (document.empty() ? base : base.parent_path()) / spelled;
    }

    text_resource_result from_containment(std::string_view spec, const std::filesystem::path &document)
    {
        yaml_sweep::sweep seen{false, false, m_maximum, m_operations, std::nullopt};
        const std::filesystem::path candidate = anchored(spec, document);
        if(!candidate.empty())
            if(std::optional<text_resource_result> read = yaml_sweep::read_contained(contain(candidate, admitted(document)), seen))
                return std::move(*read);
        return yaml_sweep::conclude_sweep(spec, seen, m_log);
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
                                           yaml_text_delivery_probe &probe, std::size_t maximum, const include_options &includes, const std::filesystem::path &top_level)
{
    return text_resource_loader{std::make_unique<yaml_fetcher>(sources, roots, log, operations, probe, maximum, includes, top_level)};
}

text_resource_loader make_yaml_text_loader(source_stack &sources, const std::vector<std::filesystem::path> &roots, log_sink &log, std::size_t maximum, const include_options &includes,
                                           const std::filesystem::path &top_level)
{
    static null_delivery_probe probe;
    return make_yaml_text_loader(sources, roots, log, default_text_reader_operations(), probe, maximum, includes, top_level);
}

}
