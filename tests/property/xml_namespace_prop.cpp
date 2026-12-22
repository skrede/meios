#include "xml_namespace_prop.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/xacro.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace
{

using namespace foreign_names;

using names = std::vector<std::string>;

struct reading
{
    meios::model<double> robot;
    std::vector<meios::captured_diagnostic> records;
    std::size_t errors;
};

reading read(const std::string &text)
{
    RC_LOG() << text << '\n';
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::core_evaluator eval;
    meios::parse_context context{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::fail, meios::material_policy::warn, meios::strictness::fail, "generated.urdf"};
    meios::world_recorder recorder(log, meios::topology_policy::fail);
    meios::basic_parser<meios::urdf_reader> parser(context);
    parser.parse(text, recorder);
    return {recorder.take_model(), log.records(), log.errors()};
}

std::size_t coded(const reading &of, meios::diagnostic_code code)
{
    return static_cast<std::size_t>(std::ranges::count(of.records, code, &meios::captured_diagnostic::code));
}

names delivered(const content &what, const spelling &how)
{
    const reading result = read(render(what, how));
    RC_ASSERT(coded(result, meios::diagnostic_code::extension_ignored) == result.records.size());
    RC_ASSERT(result.robot.links.size() == 1);
    return clark_notation(result.robot.extensions);
}

void check_renaming()
{
    const content what = *any_content();
    const names whole  = clark_notation(expected(what));
    RC_ASSERT(delivered(what, numbered_prefixes()) == whole);
    RC_ASSERT(delivered(what, *any_prefixes()) == whole);
}

void check_placement()
{
    const content what = *any_content();
    const names whole  = clark_notation(expected(what));
    RC_ASSERT(delivered(what, *any_spelling()) == whole);
    RC_ASSERT(delivered(what, *any_spelling()) == whole);
}

void check_repeated_attribute()
{
    const content what   = *any_repeating_content();
    const reading result = read(render(what, *any_spelling()));
    RC_ASSERT(result.errors == 1U);
    RC_ASSERT(coded(result, meios::diagnostic_code::duplicate_expanded_attribute) == 1);
    RC_ASSERT(coded(result, meios::diagnostic_code::extension_ignored) == result.records.size() - 1);
    RC_ASSERT(result.robot.links.empty());
    RC_ASSERT(result.robot.extensions.empty());
}

}

TEST_CASE("renaming every prefix leaves the delivered extensions the same", "[urdf][property][extension]")
{
    REQUIRE(rc::check("two sets of prefixes give the generated expanded names", check_renaming));
}

TEST_CASE("where a namespace is declared leaves the delivered extensions the same", "[urdf][property][extension]")
{
    REQUIRE(rc::check("two placements of the declarations give the generated expanded names", check_placement));
}

TEST_CASE("one expanded attribute name under two prefixes refuses the document", "[urdf][property][extension]")
{
    REQUIRE(rc::check("the document is refused with one error and nothing is delivered", check_repeated_attribute));
}
