#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <functional>
#include <filesystem>
#include <string_view>

namespace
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

const std::filesystem::path document = std::filesystem::path("probe") / "d.xacro";

std::string wrapped(std::string_view body)
{
    return "<robot xmlns:xacro=\"http://www.ros.org/wiki/xacro\" name=\"probe\">\n\n" + std::string(body) + "\n</robot>";
}

expansion_result expanded(std::string_view body, meios::log_sink &log)
{
    meios::eval_scope scope;
    meios::source_stack sources{};
    return meios::expand(wrapped(body), scope, sources, document, meios::expansion_limits{}, log);
}

expansion_result expanded(std::string_view body)
{
    meios::log_sink silent;
    return expanded(body, silent);
}

std::vector<record> heard(std::string_view body)
{
    recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    REQUIRE(expanded(body, sink).has_value());
    std::erase_if(heard.records, [](const record &one) { return one.where.file.empty(); });
    return heard.records;
}

std::string link_of(std::string_view expression)
{
    return "<link name=\"l${" + std::string(expression) + "}x\"/>";
}

bool renders(std::string_view expression, std::string_view name)
{
    const expansion_result out = expanded(link_of(expression));
    return out.has_value() && out->document.find("<link name=\"" + std::string(name) + "\"") != std::string::npos;
}

bool refuses(std::string_view expression)
{
    return !expanded(link_of(expression)).has_value();
}

}

TEST_CASE("xacro.message yields nothing and logs its text at the expression's line", "[xacro][helper][message]")
{
    CHECK(renders("xacro.message('hi')", "lx"));
    const std::vector<record> records = heard(link_of("xacro.message('hi', 2, 3.5, None, True)"));
    REQUIRE(records.size() == 1);
    CHECK(records[0].lvl == meios::level::info);
    CHECK(records[0].message == "hi 2 3.5 None True");
    CHECK(records[0].where.file == document);
    CHECK(records[0].where.line == 3);
}

TEST_CASE("xacro.warning and xacro.error log a warning and let the document render", "[xacro][helper][message]")
{
    CHECK(renders("xacro.warning('w')", "lx"));
    CHECK(renders("xacro.error('e')", "lx"));
    const std::vector<record> records = heard(link_of("xacro.warning('w')") + link_of("xacro.error(msg='e')"));
    REQUIRE(records.size() == 2);
    CHECK((records[0].lvl == meios::level::warn && records[0].message == "w"));
    CHECK((records[1].lvl == meios::level::warn && records[1].message == "e"));
}

TEST_CASE("xacro.print_location logs a record naming the document", "[xacro][helper][message]")
{
    CHECK(renders("xacro.print_location()", "lx"));
    const std::vector<record> records = heard(link_of("xacro.print_location()"));
    REQUIRE(records.size() == 1);
    CHECK(records[0].lvl == meios::level::info);
    CHECK(records[0].where.line == 3);
    CHECK(records[0].message.find(document.generic_string()) != std::string::npos);
}

TEST_CASE("a message holding a line break stays one escaped record", "[xacro][helper][message]")
{
    std::ostringstream stream;
    meios::log_sink_s sink(stream);
    REQUIRE(expanded("<xacro:property name=\"t\" value=\"a&#10;b\"/>" + link_of("xacro.message(t)"), sink).has_value());
    const std::string written = stream.str();
    CHECK(std::ranges::count(written, '\n') == 1);
    CHECK(written.find("a\\nb") != std::string::npos);
}

TEST_CASE("xacro.message logs a list and a mapping as their text", "[xacro][helper][message]")
{
    const std::vector<record> records = heard(link_of("xacro.message([1, 'a'], dict(b=None))"));
    REQUIRE(records.size() == 1);
    CHECK(records[0].message == "[1, 'a'] {'b': None}");
}

TEST_CASE("the message helpers refuse a call xacro cannot make", "[xacro][helper][message]")
{
    CHECK(refuses("xacro.message()"));
    CHECK(refuses("xacro.message('a', msg='b')"));
    CHECK(refuses("xacro.message('a', color=dict(a=1))"));
    CHECK(refuses("xacro.message('a', x=1, x=2)"));
    CHECK(refuses("xacro.message(x=1, 'a')"));
    CHECK(refuses("xacro.print_location(1)"));
    CHECK(refuses("xacro.print_location(x=1)"));
    CHECK(renders("xacro.message('a', color='red', anything=1)", "lx"));
}

TEST_CASE("xacro.fatal refuses the document at its line with the author's text", "[xacro][helper][fatal]")
{
    const expansion_result out = expanded(link_of("xacro.fatal('stop', 2)"));
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::expression_error);
    CHECK(out.error().message.find("stop 2") != std::string::npos);
    CHECK(out.error().loc.line == 3);
    CHECK(refuses("xacro.fatal()"));
    CHECK(renders("'a' if True else xacro.fatal('never')", "lax"));
}

TEST_CASE("xacro.tokenize splits on commas, semicolons and spaces and drops empty fields", "[xacro][helper][tokenize]")
{
    CHECK(renders("xacro.tokenize('a, b;c')[2]", "lcx"));
    CHECK(renders("xacro.tokenize('a b')[1]", "lbx"));
    CHECK(renders("xacro.tokenize('a,,b')[1]", "lbx"));
    CHECK(renders("xacro.tokenize(',a,')[0]", "lax"));
    CHECK(refuses("xacro.tokenize('')[0]"));
}

TEST_CASE("xacro.tokenize takes a separator set and a keep-empty flag", "[xacro][helper][tokenize]")
{
    CHECK(renders("xacro.tokenize('a,,b', skip_empty=False)[1]", "lx"));
    CHECK(renders("xacro.tokenize('a,,b', ',', False)[2]", "lbx"));
    CHECK(renders("xacro.tokenize('a-b:c', ':-')[1]", "lbx"));
    CHECK(renders("xacro.tokenize(s='a-b', sep='-')[1]", "lbx"));
    CHECK(renders("xacro.tokenize('a1b', 1)[1]", "lbx"));
    CHECK(renders("xacro.tokenize('a\xc3\xa9" "b', '\xc3\xa9')[1]", "lbx"));
}

TEST_CASE("xacro.tokenize refuses a separator set it cannot read literally and a call it cannot bind", "[xacro][helper][tokenize]")
{
    CHECK(refuses("xacro.tokenize('a-b', '')[0]"));
    CHECK(refuses("xacro.tokenize('a-b', '^')[0]"));
    const expansion_result range = expanded(link_of("xacro.tokenize('a-b', 'a-c')[0]"));
    REQUIRE_FALSE(range.has_value());
    CHECK(range.error().code == meios::diagnostic_code::unsupported_expression);
    CHECK(refuses("xacro.tokenize('a]b', ']')[0]"));
    CHECK(refuses("xacro.tokenize(1)[0]"));
    CHECK(refuses("xacro.tokenize('a', ',', True, 1)[0]"));
    CHECK(refuses("xacro.tokenize('a', x=1)[0]"));
    CHECK(refuses("xacro.tokenize('a', ',', sep=';')[0]"));
    CHECK(refuses("xacro.tokenize()[0]"));
}
