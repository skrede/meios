#include <meios/io/entry_name.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <string_view>

using meios::detail::entry_path;
using meios::detail::folded_name;
using meios::detail::escaping_fault;
using meios::detail::entry_name_fault;
using meios::detail::unportable_fault;

using namespace std::string_view_literals;

namespace
{

struct judged
{
    std::string_view name;
    std::optional<entry_name_fault> fault;
};

using rule = std::optional<entry_name_fault> (*)(std::string_view);

std::string_view phrase(const std::optional<entry_name_fault> &fault)
{
    return fault ? to_string(*fault) : "is accepted"sv;
}

void check_each(rule judge, const std::vector<judged> &rows)
{
    for(const judged &row : rows)
    {
        INFO("name: " << Catch::Detail::stringify(std::string(row.name)));
        CHECK(phrase(judge(row.name)) == phrase(row.fault));
    }
}

}

TEST_CASE("a name that would leave its root is refused by its bytes", "[io][entry_name]")
{
    check_each(escaping_fault, {
        {"", entry_name_fault::empty},
        {"a\\b", entry_name_fault::backslash},
        {"\\x", entry_name_fault::backslash},
        {"C:/x", entry_name_fault::drive},
        {"c:x", entry_name_fault::drive},
        {"/etc/x", entry_name_fault::rooted},
        {"//h/s", entry_name_fault::rooted},
        {"..", entry_name_fault::climbing},
        {"../x", entry_name_fault::climbing},
        {"a/../../x", entry_name_fault::climbing},
        {"a/..", entry_name_fault::climbing},
        {"a/../", entry_name_fault::climbing},
    });
}

TEST_CASE("a name that stays below its root is no escape, whatever Windows makes of it", "[io][entry_name]")
{
    check_each(escaping_fault, {
        {"a", std::nullopt},
        {"a/b.c", std::nullopt},
        {"a/", std::nullopt},
        {"..a/b", std::nullopt},
        {"a..b", std::nullopt},
        {"a/b..", std::nullopt},
        {"meshes/a:b.stl", std::nullopt},
        {"CON", std::nullopt},
    });
}

TEST_CASE("a device name Windows reserves is refused in any case, element and extension", "[io][entry_name]")
{
    for(const std::string_view name : {"CON"sv, "prn"sv, "con.txt"sv, "a/NUL/b"sv, "Aux/"sv, "aux.tar.gz"sv, "aux .txt"sv, "CONIN$"sv, "conout$.log"sv,
                                       "com0.bin"sv, "COM1.xml"sv, "lpt9"sv, "COM\xC2\xB9"sv, "COM\xC2\xB2"sv, "lpt\xC2\xB3.txt"sv})
        check_each(unportable_fault, {{name, entry_name_fault::reserved}});
}

TEST_CASE("a name Windows cannot store is refused", "[io][entry_name]")
{
    check_each(unportable_fault, {
        {"a\0b"sv, entry_name_fault::control},
        {"a\x1F", entry_name_fault::control},
        {"a\x7F", entry_name_fault::control},
        {"a.", entry_name_fault::trimmed},
        {"a /b", entry_name_fault::trimmed},
        {"a./", entry_name_fault::trimmed},
        {"a/...", entry_name_fault::trimmed},
    });
    for(const std::string_view name : {"a:b"sv, "a<b"sv, "a>b"sv, "a\"b"sv, "a|b"sv, "a?b"sv, "a*b"sv})
        check_each(unportable_fault, {{name, entry_name_fault::character}});
}

TEST_CASE("a name that is not valid UTF-8 is refused", "[io][entry_name]")
{
    check_each(unportable_fault, {
        {"a\xC0\xAF", entry_name_fault::malformed},
        {"a\xE2\x82", entry_name_fault::malformed},
        {"a\xE2\x82/b", entry_name_fault::malformed},
        {"\x80", entry_name_fault::malformed},
        {"\xED\xA0\x80", entry_name_fault::malformed},
    });
}

TEST_CASE("a second spelling of another name is refused", "[io][entry_name]")
{
    check_each(unportable_fault, {
        {"a/./b", entry_name_fault::dot},
        {"./a", entry_name_fault::dot},
        {".", entry_name_fault::dot},
        {"a//b", entry_name_fault::empty_element},
        {"a//", entry_name_fault::empty_element},
        {"/a", entry_name_fault::empty_element},
        {"/", entry_name_fault::empty_element},
        {"", entry_name_fault::empty_element},
    });
}

TEST_CASE("a name that only resembles a refused one is accepted", "[io][entry_name]")
{
    const std::string longest(600, 'a');
    for(const std::string_view name : {"console"sv, "COM10"sv, "com"sv, "com/x"sv, "COM\xC2\xBA"sv, "xCON"sv, "a.con"sv, "a.b.c"sv, ".hidden"sv, " a"sv, "a b"sv,
                                       "a/"sv, "\xC3\xA4\xC3\xB6\xC3\xBC/\xC3\x84.stl"sv, "\xF0\x9F\xA4\x96/\xF0\x9F\xA6\xBE.dae"sv, std::string_view(longest)})
        check_each(unportable_fault, {{name, std::nullopt}});
}

TEST_CASE("a name with several faults is refused for the first in a fixed order", "[io][entry_name]")
{
    check_each(unportable_fault, {
        {"a//./CON/b./c?\x01\xFF", entry_name_fault::malformed},
        {"a//./CON/b./c?\x01", entry_name_fault::control},
        {"a//./CON/b./c?", entry_name_fault::character},
        {"a//./CON/b.", entry_name_fault::trimmed},
        {"a//./CON", entry_name_fault::reserved},
        {"a//./b", entry_name_fault::dot},
    });
    check_each(escaping_fault, {
        {"C:/..\\x", entry_name_fault::backslash},
        {"C:/../x", entry_name_fault::drive},
        {"/../x", entry_name_fault::rooted},
    });
}

TEST_CASE("folding a name lowers its ASCII letters and nothing else", "[io][entry_name]")
{
    CHECK(folded_name("Ab/\xC3\x84") == "ab/\xC3\x84");
    CHECK(folded_name("@AZ[`az{") == "@az[`az{");
    CHECK(folded_name("").empty());
}

TEST_CASE("a name becomes a path of the same UTF-8 bytes", "[io][entry_name]")
{
    CHECK(entry_path("\xC3\xA4/\xE6\x97\xA5.stl").generic_u8string() == u8"\u00E4/\u65E5.stl");
}
