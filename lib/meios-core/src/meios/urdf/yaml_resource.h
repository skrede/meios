#ifndef HPP_GUARD_MEIOS_URDF_YAML_RESOURCE_H
#define HPP_GUARD_MEIOS_URDF_YAML_RESOURCE_H

#include "meios/xacro/include_options.h"
#include "meios/xacro/evaluator_limits.h"
#include "meios/xacro/text_resource_loader.h"

#include "meios/diagnostic/log_sink.h"

#include <vector>
#include <cstddef>
#include <filesystem>

namespace meios
{
class source_stack;
}

namespace meios::detail
{

class text_reader_operations;

class yaml_text_delivery_probe
{
public:
    yaml_text_delivery_probe()          = default;
    virtual ~yaml_text_delivery_probe() = default;

    virtual void delivered() = 0;

protected:
    yaml_text_delivery_probe(const yaml_text_delivery_probe &)            = default;
    yaml_text_delivery_probe &operator=(const yaml_text_delivery_probe &) = default;
    yaml_text_delivery_probe(yaml_text_delivery_probe &&)                 = default;
    yaml_text_delivery_probe &operator=(yaml_text_delivery_probe &&)      = default;
};

// The loader captures all three references, which outlive the evaluation scope it is installed on. The document a
// relative spec is read beside changes as expansion descends into an include; top_level is the document the expansion
// began at, whose directories stay admitted throughout. maximum bounds one read, where an auxiliary document is allocated.
text_resource_loader make_yaml_text_loader(source_stack &sources, const std::vector<std::filesystem::path> &roots, log_sink &log, std::size_t maximum = default_byte_ceiling,
                                           const include_options &includes = include_options(), const std::filesystem::path &top_level = {});

text_resource_loader make_yaml_text_loader(source_stack &sources, const std::vector<std::filesystem::path> &roots, log_sink &log, const text_reader_operations &operations,
                                           yaml_text_delivery_probe &probe, std::size_t maximum = default_byte_ceiling, const include_options &includes = include_options(),
                                           const std::filesystem::path &top_level = {});

}

#endif
