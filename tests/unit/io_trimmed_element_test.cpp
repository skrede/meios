#include "xacro_include_tree.h"

#include "meios/io/trimmed_element.h"

#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <filesystem>
#include <system_error>

namespace
{

bool refused_as_missing(const std::optional<meios::operation_failure> &refused)
{
    return refused && refused->operation == meios::operation_kind::status && refused->native == std::errc::no_such_file_or_directory;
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
        CHECK(refused_as_missing(meios::detail::refuse_trimmed(spelled, true)));
        CHECK_FALSE(meios::detail::refuse_trimmed(spelled, false));
    }
    CHECK_FALSE(meios::detail::refuse_trimmed(top / "p" / "urdf" / "c.xacro", true));
    CHECK_FALSE(meios::detail::refuse_trimmed(top / "p" / "urdf" / "c.xacro", false));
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

TEST_CASE("the host trims an element only where the path separator is a backslash", "[io][host]")
{
    const bool backslash = std::filesystem::path::preferred_separator == '\\';
    CHECK(meios::detail::element_trimmed_by_host() == backslash);
}
