#include "fake_yaml_parser.h"

#include <meios/xacro.h>

#ifdef MEIOS_TEST_HAS_YAML
    #include <meios/yaml/parser.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>
#include <numbers>
#include <utility>
#include <optional>
#include <string_view>

namespace
{

struct record
{
    meios::diagnostic_code code;
    std::string message;
};

struct recording_sink final : meios::log_sink
{
    using meios::log_sink::log;

    std::vector<record> records;

    void log(meios::level, meios::diagnostic_code code, const meios::source_location &, const std::string &message) override
    {
        records.push_back(record{code, message});
    }
};

// A refusal is logged into the reader's sink before it is answered, as an evaluator that reports its own does.
class stub_operands final : public meios::unit_operand_evaluator
{
public:
    stub_operands(meios::unit_operand answer, meios::log_sink &log)
            : m_log(log)
            , m_answer(answer)
    {
    }

    meios::unit_operand evaluate(std::string_view) const override
    {
        if(m_answer.answer == meios::unit_operand_answer::refused)
            m_log.log(meios::level::error, meios::diagnostic_code::expression_error, {}, "the stub refused the operand");
        return m_answer;
    }

private:
    meios::log_sink &m_log;
    meios::unit_operand m_answer;
};

struct read_result
{
    meios::yaml_outcome out;
    std::vector<record> records;
};

read_result read(const meios::yaml_parser_handle &parser, std::string_view document, std::optional<meios::unit_operand> lent)
{
    const meios::evaluator_limits ceilings;
    meios::evaluator_counters counters;
    recording_sink sink;
    if(!lent)
        return read_result{parser(document, ceilings, counters, sink, {}), sink.records};
    const stub_operands operands(*lent, sink);
    meios::yaml_outcome out = parser(document, ceilings, counters, sink, {}, operands);
    return read_result{std::move(out), sink.records};
}

}

TEST_CASE("a parser that overrides parse alone reads alike through the call that lends an evaluator", "[native][yaml]")
{
    const std::shared_ptr<const meios::yaml_parser_handle> parser = fake::yaml_parser_handle();
    const std::string_view document                               = "a: 1\nb:\n  - x\n  - 2.5\n";

    const read_result plain = read(*parser, document, std::nullopt);
    const read_result lent  = read(*parser, document, meios::unit_operand{7.0, meios::unit_operand_answer::evaluated});

    REQUIRE(plain.out.parsed.has_value());
    REQUIRE(lent.out.parsed.has_value());
    CHECK(*lent.out.parsed == *plain.out.parsed);
    CHECK(lent.out.failure == plain.out.failure);
    CHECK(lent.records.empty());
}

#ifdef MEIOS_TEST_HAS_YAML

TEST_CASE("an operand the lent evaluator yields is converted by the tag's constant", "[native][yaml]")
{
    const std::shared_ptr<const meios::yaml_parser_handle> parser = meios::make_yaml_parser();

    const read_result lent = read(*parser, "a: !degrees q\n", meios::unit_operand{2.0, meios::unit_operand_answer::evaluated});

    REQUIRE(lent.out.parsed.has_value());
    CHECK(lent.out.parsed->at("a")->real() == 2.0 * (std::numbers::pi / 180.0));
    CHECK(lent.records.empty());
}

TEST_CASE("the call that lends no evaluator declines a non-literal operand as a declining evaluator does", "[native][yaml]")
{
    const std::shared_ptr<const meios::yaml_parser_handle> parser = meios::make_yaml_parser();

    const read_result plain    = read(*parser, "a: !degrees q\n", std::nullopt);
    const read_result declined = read(*parser, "a: !degrees q\n", meios::unit_operand{0.0, meios::unit_operand_answer::declined});

    CHECK_FALSE(plain.out.parsed.has_value());
    CHECK(plain.out.failure == meios::yaml_failure::unsupported);
    REQUIRE(plain.records.size() == 1);
    CHECK(plain.records.front().code == meios::diagnostic_code::unsupported_expression);
    CHECK(plain.records.front().message.find("a '!degrees' value that is not a finite numeric literal") != std::string::npos);
    CHECK(declined.out.failure == plain.out.failure);
    REQUIRE(declined.records.size() == 1);
    CHECK(declined.records.front().code == plain.records.front().code);
    CHECK(declined.records.front().message == plain.records.front().message);
}

TEST_CASE("a refusal the lent evaluator reported is logged once", "[native][yaml]")
{
    const std::shared_ptr<const meios::yaml_parser_handle> parser = meios::make_yaml_parser();

    const read_result refused = read(*parser, "a: !radians q\n", meios::unit_operand{0.0, meios::unit_operand_answer::refused});

    CHECK_FALSE(refused.out.parsed.has_value());
    CHECK(refused.out.failure == meios::yaml_failure::refused);
    REQUIRE(refused.records.size() == 1);
    CHECK(refused.records.front().message == "the stub refused the operand");
}

#endif
