#include "stack_meter.h"
#include "headroom_probe.h"
#include "yaml_depth_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <functional>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

using yaml_depth::chain;
using headroom::skip_unless_metered;

namespace
{

bool compared_and_written(const std::string &auxiliary)
{
    const std::string_view body   = "<xacro:property name=\"d\" value=\"${xacro.load_yaml('deep.yaml')}\"/>\n"
                                    "<link name=\"l_${len(str(d)) if d == xacro.load_yaml('deep.yaml') else 'unequal'}\"/>\n";
    const yaml_depth::outcome run = yaml_depth::expanded(auxiliary, body, meios::eval_policy::fail);
    return run.out && run.messages.empty() && run.out->document.find("name=\"l_") != std::string::npos && run.out->document.find("l_unequal") == std::string::npos;
}

bool refused(const std::string &auxiliary)
{
    const yaml_depth::outcome run = yaml_depth::expanded(auxiliary, "<link name=\"${len(xacro.load_yaml('deep.yaml'))}\"/>\n", meios::eval_policy::fail);
    return !run.out && run.out.error().code == meios::diagnostic_code::expansion_budget_exceeded && run.messages.size() == 1;
}

void check_fits(const std::string &shape, const std::function<bool()> &run)
{
    bool held                             = false;
    const std::optional<std::size_t> used = stack_meter::stack_used(headroom::thread_stack, [&] { held = run(); });
    REQUIRE(used);
    UNSCOPED_INFO("stack used by " << shape << " " << *used << " bytes");
    CHECK(held);
    CHECK(*used < headroom::thread_stack);
}

}

TEST_CASE("a loaded value at the depth bound is compared, written and destroyed on a 512 KiB thread", "[native][yaml][depth][headroom]")
{
    const std::string lists    = chain(127);
    const std::string mappings = chain(127, "{k: ", "}");

    CHECK(compared_and_written(lists));
    CHECK(compared_and_written(mappings));
    skip_unless_metered();
    check_fits("a list chain at 128 levels", [&] { return compared_and_written(lists); });
    check_fits("a mapping chain at 128 levels", [&] { return compared_and_written(mappings); });
}

TEST_CASE("an alias chain past the depth bound refuses on a 512 KiB thread", "[native][yaml][depth][headroom]")
{
    const std::string single = chain(400);
    const std::string many   = chain(std::vector<std::size_t>(110, 60));

    CHECK(refused(single));
    CHECK(refused(many));
    skip_unless_metered();
    check_fits("the refusal of 400 anchors of one level", [&] { return refused(single); });
    check_fits("the refusal of 110 anchors of 60 levels", [&] { return refused(many); });
}

#endif
