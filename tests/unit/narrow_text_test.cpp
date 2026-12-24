#include "xacro_include_tree.h"

#include "meios/urdf/asset_place.h"
#include "meios/urdf/asset_report.h"

#include "meios/detail/narrow_text.h"

#include <meios/io/source_stack.h>

#include <meios/urdf/parse_context.h>

#include <meios/xacro/core_evaluator.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <optional>
#include <filesystem>

using meios::detail::asset_place;
using meios::detail::narrow_text;
using meios::detail::place_answer;

namespace
{

// Greek, Hebrew, Thai and Japanese: letters no single-script code page holds together.
const std::filesystem::path unspelled(u8"\u03B1\u05D0\u0E01\u65E5");
const std::string in_utf8 = "\xCE\xB1\xD7\x90\xE0\xB8\x81\xE6\x97\xA5";

asset_place place_under(const std::filesystem::path &directory)
{
    return {{directory / "part.xacro", std::nullopt}, directory, false};
}

struct reported
{
    reported()
            : silent()
            , log(silent)
            , sources()
            , eval()
            , ctx{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::fail, meios::material_policy::warn, meios::strictness::fail, {}}
    {
    }

    meios::log_sink silent;
    meios::capturing_log_sink log;
    meios::source_stack sources;
    meios::core_evaluator eval;
    meios::parse_context ctx;
};

}

TEST_CASE("a path the code page can spell is written as the standard library writes it", "[detail][path]")
{
    for(const std::filesystem::path &path : {std::filesystem::path{}, std::filesystem::path("a b/c%20.stl"), std::filesystem::path("/opt/p/../m.stl"), std::filesystem::path("a\\b")})
        CHECK(narrow_text(path) == path.string());
}

TEST_CASE("a path no code page can spell is written in UTF-8 instead of throwing", "[detail][path][encoding]")
{
    CHECK(narrow_text(unspelled) == in_utf8);
#ifdef _WIN32
    CHECK(narrow_text(std::filesystem::path(std::wstring{L'a', wchar_t{0xD800}, L'b'})) == "a?b");
#endif
}

TEST_CASE("a message about a relative asset names a directory no code page can spell", "[urdf][mesh][encoding]")
{
    reported out;
    const asset_place writing = place_under(unspelled);
    const asset_place top     = place_under("top");
    const place_answer used{"top/a.stl", "top/a.stl", std::nullopt, false};

    meios::detail::report_missing_beside(out.ctx, {}, "a.stl", writing, top, unspelled / "a.stl");
    meios::detail::warn_found_elsewhere(out.ctx, {}, "a.stl", writing, used);
    meios::detail::warn_two_copies(out.ctx, {}, "a.stl", writing, used, used);
    meios::detail::warn_unfaithful(out.ctx, {}, "a.stl", writing, "a.stl");
    meios::detail::report_unreachable_beside(out.ctx, {}, "a.stl", writing);

    REQUIRE(out.log.size() == 5);
    for(const meios::captured_diagnostic &record : out.log.records())
        CHECK(record.message.find(in_utf8) != std::string::npos);
}

TEST_CASE("a probe that finds a file no code page can spell shows its name", "[urdf][mesh][encoding]")
{
    const include_tree::tree held;
    const std::filesystem::path file = held.root() / unspelled;
    std::ofstream(file) << "mesh";
    const reported out;

    const place_answer found = meios::detail::probe_candidate(file, held.root() / "top.urdf", out.ctx);
    REQUIRE(found.file.has_value());
    CHECK(found.shown.ends_with(in_utf8));
}
