#ifndef HPP_GUARD_MEIOS_UNIT_LIST_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_LIST_PROBE_H

#include "ceiling_probe.h"

#include "meios/xacro/eval_session.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <string_view>

namespace lists
{

// As a loaded document would hold it: the list and each mapping in it carry the document's origin.
inline meios::value loaded_list()
{
    std::vector<meios::value> items;
    for(std::int64_t at = 1; at <= 2; ++at)
    {
        std::vector<meios::value::entry> entries;
        entries.emplace_back("b", meios::value{at});
        items.push_back(meios::value::make_mapping(std::move(entries)).with_yaml_origin());
    }
    return meios::value::make_sequence(std::move(items)).with_yaml_origin();
}

inline meios::value loaded_mapping()
{
    std::vector<meios::value::entry> entries;
    entries.emplace_back("b", meios::value{std::int64_t{1}});
    entries.emplace_back("keys", meios::value{std::int64_t{5}});
    entries.emplace_back(std::int64_t{3}, meios::value{std::string("x")});
    return meios::value::make_mapping(std::move(entries)).with_yaml_origin();
}

inline meios::eval_scope scope()
{
    meios::eval_scope names;
    std::vector<meios::value> numbers;
    for(std::int64_t at = 1; at <= 4; ++at)
        numbers.push_back(meios::value{at});
    names.set("xs", meios::value::make_sequence(std::move(numbers)));
    names.set("loaded", loaded_list());
    names.set("kit", loaded_mapping());
    names.set("s", meios::value{std::string(100, 'x')});
    return names;
}

inline ceiling::resolved resolve(std::string_view expression, meios::eval_policy policy = meios::eval_policy::fail, const meios::evaluator_limits &ceilings = {})
{
    meios::detail::eval_session session(ceilings);
    return ceiling::substitute("${" + std::string(expression) + "}", policy, session, scope());
}

inline meios::evaluator_limits at_most_elements(std::size_t count)
{
    return meios::evaluator_limits{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, count};
}

inline meios::evaluator_limits at_most_bytes(std::size_t count)
{
    return meios::evaluator_limits{0, 0, count};
}

struct expected_text
{
    std::string_view expression;
    std::string_view text;
};

inline void check_renders(const std::vector<expected_text> &cases)
{
    for(const expected_text &one : cases)
    {
        INFO("expression: " << one.expression);
        const ceiling::resolved out = resolve(one.expression);
        CHECK(out.survived);
        CHECK(out.text == one.text);
    }
}

// An error is terminal however lenient the policy; `text` is a part of its message.
inline void check_errors(const std::vector<expected_text> &cases)
{
    for(const expected_text &one : cases)
    {
        INFO("expression: " << one.expression);
        const ceiling::resolved out = resolve(one.expression, meios::eval_policy::skip);
        CHECK_FALSE(out.survived);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find(one.text) != std::string::npos);
    }
}

inline void check_unsupported(const std::vector<expected_text> &cases)
{
    for(const expected_text &one : cases)
    {
        INFO("expression: " << one.expression);
        const ceiling::resolved loud = resolve(one.expression);
        CHECK_FALSE(loud.survived);
        REQUIRE(loud.messages.size() == 1);
        CHECK(loud.messages.front().find(one.text) != std::string::npos);
        CHECK(loud.messages.front().find("eval-python") != std::string::npos);
        CHECK(resolve(one.expression, meios::eval_policy::skip).text == "${" + std::string(one.expression) + "}");
    }
}

inline void check_exhausts(std::string_view expression, const meios::evaluator_limits &ceilings, std::string_view axis)
{
    for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        INFO("expression: " << expression);
        const ceiling::resolved out = resolve(expression, policy, ceilings);
        CHECK_FALSE(out.survived);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find(axis) != std::string::npos);
    }
}

}

#endif
