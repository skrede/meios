#ifndef HPP_GUARD_MEIOS_UNIT_EVAL_PYTHON_HELPER_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_EVAL_PYTHON_HELPER_FIXTURE_H

#include <meios/eval/python_evaluator.h>

#include <meios/xacro.h>
#include <meios/xacro/evaluator_handle.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <functional>
#include <filesystem>
#include <string_view>

namespace helper_probe
{

using expansion_result = meios::expected<meios::expansion, meios::expansion_error>;

struct record
{
    meios::level lvl;
    meios::source_location where;
    std::string message;
};

struct recorder
{
    std::vector<record> records;

    void operator()(meios::level lvl, const std::string &message)
    {
        records.push_back({lvl, {}, message});
    }

    void operator()(meios::level lvl, const meios::source_location &where, const std::string &message)
    {
        records.push_back({lvl, where, message});
    }

    void operator()(meios::level lvl, meios::diagnostic_code, const meios::source_location &where, const std::string &message)
    {
        records.push_back({lvl, where, message});
    }
};

struct loaded
{
    expansion_result out;
    std::vector<record> records;
};

inline std::filesystem::path beside()
{
    return std::filesystem::temp_directory_path() / "meios_python_helper";
}

inline std::string wrapped(std::string_view body)
{
    return "<robot xmlns:xacro=\"http://www.ros.org/wiki/xacro\" name=\"probe\">\n\n" + std::string(body) + "\n</robot>";
}

inline expansion_result expanded(std::string_view body, meios::source_stack &sources, meios::log_sink &log)
{
    meios::eval_scope scope;
    const auto python = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    return meios::expand(wrapped(body), scope, sources, beside() / "d.xacro", meios::expansion_limits{}, meios::eval_policy::fail, python, log);
}

inline expansion_result expanded(std::string_view body, meios::log_sink &log)
{
    meios::source_stack sources{};
    return expanded(body, sources, log);
}

inline loaded load(std::string_view body)
{
    recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    expansion_result out = expanded(body, sink);
    std::erase_if(heard.records, [](const record &one) { return one.where.file.empty(); });
    return loaded{std::move(out), std::move(heard.records)};
}

inline std::string link_of(std::string_view expression)
{
    return "<link name=\"l${" + std::string(expression) + "}x\"/>";
}

inline std::string declared(std::string_view fallback)
{
    return "<xacro:arg name=\"p\" default=\"" + std::string(fallback) + "\"/>";
}

inline bool renders(const loaded &got, std::string_view name)
{
    return got.out.has_value() && got.out->document.find("<link name=\"l" + std::string(name) + "x\"") != std::string::npos;
}

inline bool renders(std::string_view expression, std::string_view name)
{
    return renders(load(link_of(expression)), name);
}

inline std::size_t errors(const loaded &got)
{
    return static_cast<std::size_t>(std::ranges::count(got.records, meios::level::error, &record::lvl));
}

inline bool refuses(std::string_view expression)
{
    const loaded got = load(link_of(expression));
    return !got.out.has_value() && errors(got) == 1;
}

}

#endif
