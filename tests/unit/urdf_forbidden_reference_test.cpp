#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/xacro.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

struct read_result
{
    std::size_t links;
    std::optional<meios::captured_diagnostic> error;
};

std::string urdf_with(std::string_view name)
{
    return "<?xml version=\"1.0\"?>\n<!-- a plain URDF -->\n<robot name=\"probe\">\n  <link name=\"" + std::string(name) + "\"/>\n</robot>\n";
}

read_result read(const std::string &text, meios::strictness strict)
{
    meios::log_sink silent;
    meios::capturing_log_sink capture{silent};
    meios::source_stack sources{};
    meios::core_evaluator eval;
    meios::parse_context ctx{sources, eval, capture, meios::missing_asset::warn, meios::topology_policy::fail, meios::material_policy::warn, strict, "probe.urdf"};
    meios::pod_recorder<meios::tree<double>> rec(capture, meios::topology_policy::fail);
    meios::basic_parser<meios::urdf_reader> parser(ctx);
    parser.parse(text, rec);
    return read_result{rec.result().links.size(), capture.first()};
}

}

TEST_CASE("a forbidden character reference refuses a plain URDF at its line", "[urdf][forbidden_reference]")
{
    for(meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        const read_result out = read(urdf_with("l&#xFFFE;"), strict);
        REQUIRE(out.error);
        CHECK(out.error->code == meios::diagnostic_code::xml_parse_error);
        CHECK(out.error->loc.file == std::filesystem::path("probe.urdf"));
        CHECK(out.error->loc.line == 4);
        CHECK(out.error->message.find("&#xFFFE;") != std::string::npos);
        CHECK(out.links == 0);
    }
}

TEST_CASE("a tab reference loads in a plain URDF", "[urdf][forbidden_reference]")
{
    const read_result out = read(urdf_with("l&#9;"), meios::strictness::fail);
    CHECK_FALSE(out.error);
    CHECK(out.links == 1);
}
