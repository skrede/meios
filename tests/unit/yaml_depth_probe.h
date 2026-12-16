#ifndef HPP_GUARD_MEIOS_UNIT_YAML_DEPTH_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_YAML_DEPTH_PROBE_H

#include "native_yaml_probe.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <functional>
#include <string_view>

namespace yaml_depth
{

inline std::string repeated(std::string_view one, std::size_t times)
{
    std::string text;
    for(std::size_t at = 0; at < times; ++at)
        text += one;
    return text;
}

// Anchor i puts levels[i] levels around an alias to the anchor before it, so the last one nests as deep as the sum
// of them all and the document one level deeper.
inline std::string chain(const std::vector<std::size_t> &levels, std::string_view open = "[", std::string_view close = "]")
{
    std::string text;
    for(std::size_t at = 0; at < levels.size(); ++at)
    {
        const std::string name  = "a" + std::to_string(at);
        const std::string inner = at == 0 ? "1" : "*a" + std::to_string(at - 1);
        text += name + ": &" + name + " " + repeated(open, levels[at]) + inner + repeated(close, levels[at]) + "\n";
    }
    return text;
}

inline std::string chain(std::size_t anchors, std::string_view open = "[", std::string_view close = "]")
{
    return chain(std::vector<std::size_t>(anchors, 1), open, close);
}

#ifdef MEIOS_TEST_HAS_YAML

struct outcome
{
    meios::expected<meios::expansion, meios::expansion_error> out;
    std::vector<std::string> messages;
};

// The body starts on line 2, and any document it loads is the auxiliary one.
inline outcome expanded(std::string_view auxiliary, std::string_view body, meios::eval_policy policy)
{
    const std::string document = "<robot xmlns:xacro=\"http://www.ros.org/wiki/xacro\" name=\"probe\">\n" + std::string(body) + "</robot>\n";
    native_yaml_test::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::eval_scope scope;
    scope.install_text_loader(meios::text_resource_loader{std::make_unique<native_yaml_test::fixed_loader>(std::string(auxiliary))});
    scope.install_yaml_parser(meios::make_yaml_parser());
    meios::source_stack sources;
    const meios::expected<meios::expansion, meios::expansion_error> out = meios::expand(document, scope, sources, "robot.xacro", meios::expansion_limits{}, policy, nullptr, sink);
    return outcome{out, heard.messages};
}

#endif

}

#endif
