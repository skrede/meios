#ifndef HPP_GUARD_MEIOS_UNIT_UNIT_EXPRESSION_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_UNIT_EXPRESSION_PROBE_H

#include "meios/xacro/eval_session.h"

#include <meios/xacro.h>

#ifdef MEIOS_TEST_HAS_YAML
    #include <meios/yaml/parser.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <filesystem>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace unit_expression
{

struct record
{
    meios::diagnostic_code code;
    meios::source_location at;
    std::string message;
};

struct recording_sink final : meios::log_sink
{
    using meios::log_sink::log;

    std::vector<record> records;

    void log(meios::level lvl, meios::diagnostic_code code, const meios::source_location &at, const std::string &message) override
    {
        if(lvl == meios::level::error)
            records.push_back(record{code, at, message});
    }
};

class one_document final : public meios::text_resource_loader::fetcher
{
public:
    explicit one_document(std::string body)
            : m_body(std::move(body))
    {
    }

    meios::text_resource_result fetch(std::string_view, const std::filesystem::path &) override
    {
        return m_body;
    }

private:
    std::string m_body;
};

struct reading
{
    bool failed;
    meios::eval_failure_kind kind;
    std::string rendered;
    std::vector<record> records;
    std::size_t tokens;
};

inline const meios::source_location site{"robot.urdf.xacro", 4, 9};

// The including scope binds a property q and an argument x, so a tagged text that reads q shows the operand scope
// holds no property while one that reads x shows it holds the arguments.
inline reading load(const std::string &tagged)
{
    meios::eval_scope scope;
    scope.install_text_loader(meios::text_resource_loader{std::make_unique<one_document>("r: " + tagged + '\n')});
    scope.install_yaml_parser(meios::make_yaml_parser());
    scope.set("q", meios::value{std::int64_t{1}});
    scope.arguments().set("x", meios::value{std::string("0.5")});
    const meios::evaluator_limits ceilings;
    meios::detail::eval_session session(ceilings);
    recording_sink sink;
    meios::core_evaluator evaluator;
    const meios::value read = evaluator.eval("xacro.load_yaml('c.yaml')['r']", scope, sink, site, session);
    const std::string text  = evaluator.failed() ? std::string() : meios::render_scalar(read).value_or("-");
    return reading{evaluator.failed(), evaluator.failure_kind(), text, sink.records, session.counters.tokens};
}

inline std::string rendered(const std::string &tagged)
{
    const reading got = load(tagged);
    CHECK(got.records.empty());
    return got.rendered;
}

inline void refuses_once(const reading &got)
{
    CHECK(got.failed);
    REQUIRE(got.records.size() == 1);
    CHECK(got.records.front().at.file == site.file);
    CHECK(got.records.front().at.line == site.line);
}

}

#endif

#endif
