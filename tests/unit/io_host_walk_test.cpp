#include "xacro_include_tree.h"

#include "meios/io/host_walk.h"
#include "meios/io/link_follow.h"
#include "meios/io/beside_containment.h"

#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <system_error>

namespace
{

bool refused_as_missing(const std::optional<meios::operation_failure> &refused)
{
    return refused && refused->operation == meios::operation_kind::status && refused->native == std::errc::no_such_file_or_directory;
}

bool directory_link(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directories(target, error);
    std::filesystem::create_directories(link.parent_path(), error);
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

bool leads_back_passing(const std::filesystem::path &landing, std::optional<std::vector<meios::detail::walked_link>> descended)
{
    return meios::detail::leads_back({.links = {}, .descended = std::move(descended), .landing = landing});
}

}

TEST_CASE("an element ending in a dot or a space is named trimmed, and dots alone are not", "[io][host]")
{
    for(const char *element : {"p.", "p ", "p..", "...", "a b."})
    {
        INFO("element: '" << element << "'");
        CHECK(meios::detail::trimmed_element(element));
    }
    for(const char *element : {".", "..", ".hidden", "a.b", "p", ""})
    {
        INFO("element: '" << element << "'");
        CHECK_FALSE(meios::detail::trimmed_element(element));
    }
}

TEST_CASE("a spelling through a trimmed element refuses as a missing file where the host trims, before any filesystem question", "[io][host]")
{
    const include_tree::tree held;
    const std::filesystem::path top = held.root();
    held.write("p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    for(const std::filesystem::path &spelled : {top / "p." / "urdf" / "c.xacro", top / "p " / "urdf" / "c.xacro", top / "p" / "urdf." / "c.xacro"})
    {
        INFO("spelled: " << spelled.string());
        CHECK(refused_as_missing(meios::detail::refuse_by_spelling(spelled, true)));
        CHECK_FALSE(meios::detail::refuse_by_spelling(spelled, false));
    }
    CHECK_FALSE(meios::detail::refuse_by_spelling(top / "p" / "urdf" / "c.xacro", true));
    CHECK_FALSE(meios::detail::refuse_by_spelling(top / "p" / "urdf" / "c.xacro", false));
}

TEST_CASE("a filesystem question through a trimmed element answers as absent where the host trims, as where the name is kept", "[io][host]")
{
    const include_tree::tree held;
    const std::filesystem::path top = held.root();
    held.write("p./urdf/c.xacro", include_tree::binds("p_urdf_c"));
    std::filesystem::create_directories(top / "sub");
    const std::filesystem::path spelled = top / "sub" / ".." / "p." / "urdf" / "c.xacro";
    std::error_code error;
    CHECK(meios::detail::status_as_kept(spelled, true, error).type() == std::filesystem::file_type::not_found);
    CHECK(error == std::errc::no_such_file_or_directory);
    CHECK(std::filesystem::is_regular_file(meios::detail::status_as_kept(spelled, false, error)));
    const std::filesystem::path kept = meios::detail::weakly_canonical_as_kept(spelled, true, error);
    CHECK_FALSE(error);
    CHECK(kept == std::filesystem::weakly_canonical(top) / "p." / "urdf" / "c.xacro");
}

TEST_CASE("a landing with no root path is not walked where the platform walks a parent step", "[io][host]")
{
    const meios::detail::walked_landing walked = meios::detail::walk_landing("a/l/../x");
    CHECK(walked.links.empty());
    if(meios::detail::parent_step_reduced_lexically())
        CHECK(walked.landing == std::filesystem::path("a/x"));
    else
        CHECK_FALSE(walked.landing.has_value());
}

TEST_CASE("the host trims an element only where the path separator is a backslash", "[io][host]")
{
    const bool backslash = std::filesystem::path::preferred_separator == '\\';
    CHECK(meios::detail::element_trimmed_by_host() == backslash);
}

TEST_CASE("a symbolic link status is a link, and a directory, a file, a missing file and no status are not", "[io][host][link]")
{
    using std::filesystem::file_type;
    CHECK(meios::detail::is_link(std::filesystem::file_status(file_type::symlink)));
    for(const file_type type : {file_type::directory, file_type::regular, file_type::not_found, file_type::none})
        CHECK_FALSE(meios::detail::is_link(std::filesystem::file_status(type)));
#if defined(_MSVC_STL_VERSION)
    CHECK(meios::detail::is_link(std::filesystem::file_status(file_type::junction)));
#endif
}

TEST_CASE("a walk records each link it descends into in the order it passes them, and each link it climbs out of", "[io][host][link]")
{
    const include_tree::tree held;
    const std::filesystem::path top = std::filesystem::canonical(held.root());
    held.write("a/q/sub/x", "x");
    if(!directory_link(top / "a", top / "a" / "doc" / "up") || !directory_link(top / "a" / "q" / "sub", top / "a" / "m"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path spelled        = top / "a" / "doc" / "up" / "m" / ".." / "sub" / "x";
    const meios::detail::walked_landing walked = meios::detail::walk_landing(spelled);
    REQUIRE(walked.descended.has_value());
    if(meios::detail::parent_step_reduced_lexically())
    {
        CHECK(walked.landing == spelled.lexically_normal());
        CHECK(walked.descended->empty());
        return;
    }
    REQUIRE(walked.descended->size() == 2);
    CHECK(walked.descended->front().spelling == top / "a" / "doc" / "up");
    CHECK(walked.descended->front().target == std::filesystem::canonical(top / "a"));
    CHECK(walked.descended->back().spelling == top / "a" / "doc" / "up" / "m");
    CHECK(walked.descended->back().target == std::filesystem::canonical(top / "a" / "q" / "sub"));
    REQUIRE(walked.links.size() == 1);
    CHECK(walked.links.front().spelling == top / "a" / "doc" / "up" / "m");
    CHECK(walked.landing == std::filesystem::canonical(top / "a" / "q" / "sub") / "x");
}

TEST_CASE("a walk that passes a link whose target cannot be read keeps its landing and leaves its descended links unset", "[io][host][link]")
{
    const include_tree::tree held;
    const std::filesystem::path top = std::filesystem::canonical(held.root());
    std::error_code error;
    std::filesystem::create_directory_symlink(top / "none", top / "dang", error);
    if(error)
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const meios::detail::walked_landing walked = meios::detail::walk_landing(top / "dang" / "x");
    CHECK(walked.links.empty());
    if(meios::detail::parent_step_reduced_lexically())
    {
        CHECK(walked.landing == (top / "dang" / "x").lexically_normal());
        REQUIRE(walked.descended.has_value());
        CHECK(walked.descended->empty());
    }
    else
    {
        CHECK(walked.landing == top / "dang" / "x");
        CHECK_FALSE(walked.descended.has_value());
    }
}

TEST_CASE("a walk that passes no link records none", "[io][host][link]")
{
    const include_tree::tree held;
    const std::filesystem::path top = std::filesystem::canonical(held.root());
    held.write("plain/x", "x");
    const meios::detail::walked_landing walked = meios::detail::walk_landing(top / "plain" / "x");
    REQUIRE(walked.descended.has_value());
    CHECK(walked.descended->empty());
    CHECK(walked.links.empty());
}

TEST_CASE("a walk leads back when a link it passed leads back, whether that link was passed first or last", "[io][host][link]")
{
    const include_tree::tree held;
    const std::filesystem::path top = std::filesystem::canonical(held.root());
    held.write("a/doc/x", "x");
    std::filesystem::create_directories(top / "home" / "robot");
    const std::filesystem::path landing = top / "a" / "doc" / "x";
    const meios::detail::walked_link back{.target = std::filesystem::canonical(top / "a"), .spelling = top / "a" / "doc" / "up"};
    const meios::detail::walked_link out{.target = std::filesystem::canonical(top / "home" / "robot"), .spelling = top / "a" / "doc" / "out"};
    CHECK(leads_back_passing(landing, std::vector{back, out}));
    CHECK(leads_back_passing(landing, std::vector{out, back}));
    CHECK_FALSE(leads_back_passing(landing, std::vector{out}));
    CHECK(leads_back_passing(landing, std::nullopt));
}
