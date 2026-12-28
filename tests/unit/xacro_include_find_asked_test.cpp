#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/expected.h>

#include <meios/io/source_stack.h>
#include <meios/io/source_handle.h>
#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>
#include <system_error>

namespace
{

using asked = std::vector<std::string>;

// Says it holds the package pp and then locates nothing, as a source whose disk changed in between does.
struct contradicting_layer
{
    std::reference_wrapper<asked> calls;

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view) const
    {
        if(package == "pp")
            calls.get().push_back("locate");
        return std::nullopt;
    }

    bool answers(std::string_view package, std::string_view) const
    {
        if(package == "pp")
            calls.get().push_back("answers");
        return package == "pp";
    }

    static std::optional<std::filesystem::path> path_of(std::string_view, std::string_view)
    {
        return std::nullopt;
    }
};

struct uncontained_layer : contradicting_layer
{
    meios::source_lookup_result try_locate(std::string_view, std::string_view) const
    {
        return meios::unexpected<meios::operation_failure>({meios::operation_kind::contain, std::make_error_code(std::errc::permission_denied)});
    }
};

template<typename Layer>
include_tree::expansion_result expanded_over(const include_tree::tree &held, Layer upper, const std::string &body, meios::log_sink &log)
{
    held.write("low/pp/x.xacro", include_tree::binds("lower"));
    meios::source_stack sources;
    sources.push_back(meios::source_handle(upper));
    sources.push_back(meios::source_handle(meios::directory_source{held.root() / "low", log}));
    return include_tree::expand_file(held.write("doc/top.xacro", include_tree::robot(body + "<link name=\"${leaf}\"/>")), sources, log);
}

}

TEST_CASE("a find leading an include asks a layer that says it holds the package once for it", "[xacro][include][find]")
{
    const include_tree::tree held;
    meios::log_sink silent;
    asked calls;
    CHECK(include_tree::renders_link(expanded_over(held, contradicting_layer{calls}, include_tree::include("$(find pp)/x.xacro"), silent), "lower"));
    CHECK(calls == asked{"answers", "locate"});
}

TEST_CASE("a find leading an include goes on past a layer that says it holds the package and then declines it by containment", "[xacro][include][find]")
{
    const include_tree::tree held;
    meios::log_sink silent;
    asked calls;
    CHECK(include_tree::renders_link(expanded_over(held, uncontained_layer{{calls}}, include_tree::include("$(find pp)/x.xacro"), silent), "lower"));
}

TEST_CASE("a find outside an include asks a layer that holds nothing for the package directory once", "[xacro][find]")
{
    const include_tree::tree held;
    meios::log_sink silent;
    asked calls;
    const std::string body = include_tree::include("$(dirname)/../low/pp/x.xacro") + "<material name=\"$(find pp)\"/>";
    CHECK(include_tree::renders_link(expanded_over(held, contradicting_layer{calls}, body, silent), "lower"));
    CHECK(calls == asked{"locate"});
}
