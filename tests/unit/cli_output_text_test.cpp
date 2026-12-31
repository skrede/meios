#include "wide_text.h"
#include "cli_output_fixture.h"

#include "verbs/json_escape.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <fstream>
#include <filesystem>
#include <system_error>

using meios::cli::json_escape;

namespace
{

class scratch_file
{
public:
    scratch_file(const std::string &name, const std::string &text)
            : m_path(std::filesystem::temp_directory_path() / name)
    {
        std::ofstream(m_path, std::ios::binary) << text;
    }

    ~scratch_file()
    {
        std::error_code ignored;
        std::filesystem::remove(m_path, ignored);
    }

    scratch_file(const scratch_file &)            = delete;
    scratch_file &operator=(const scratch_file &) = delete;

    std::string path() const { return m_path.string(); }

private:
    std::filesystem::path m_path;
};

// Each link is joined to the next by two joints.
std::string doubled_chain(std::size_t links)
{
    std::string out = "<robot name=\"r\"><link name=\"l0\"/>";
    for(std::size_t at = 1; at < links; ++at)
    {
        out += "<link name=\"l" + std::to_string(at) + "\"/>";
        for(const std::string side : {"a", "b"})
            out += "<joint name=\"" + side + std::to_string(at) + "\" type=\"fixed\"><parent link=\"l" + std::to_string(at - 1) + "\"/><child link=\"l" + std::to_string(at) + "\"/></joint>";
    }
    return out + "</robot>";
}

verb_run ran_validate(const std::string &document, const std::string &format)
{
    meios::cli::verb_context ctx;
    ctx.id                      = "validate";
    ctx.positionals             = {document};
    ctx.value_flags["--format"] = format;
    return ran(ctx);
}

}

TEST_CASE("cli_output: a JSON string holds no control character and no byte that is not UTF-8")
{
    CHECK(json_escape("a\"b\\c\n\x1B") == "a\\\"b\\\\c\\u000a\\u001b");
    CHECK(json_escape("\x7F \xC2\x9B \xE2\x80\xA8 \xE2\x80\xA9") == "\\u007f \\u009b \\u2028 \\u2029");
    CHECK(json_escape("a\xFF\xC3") == "a\\ufffd\\ufffd");
    CHECK(json_escape("\xC3\xA6 \xE2\x82\xAC \xF0\x9F\xA4\x96") == "\xC3\xA6 \xE2\x82\xAC \xF0\x9F\xA4\x96");
}

TEST_CASE("cli_output: tree draws a link once, below the first joint that leads to it")
{
    const scratch_file file("meios_cli_output_doubled.urdf", doubled_chain(40));
    const verb_run run = ran_tree(file.path());
    CHECK(run.code == 0);
    CHECK(run.out.find("[a39: fixed] l39") != std::string::npos);
    CHECK(run.out.find("[b") == std::string::npos);
    CHECK(run.err.find("more than one parent joint") != std::string::npos);
}

TEST_CASE("cli_output: validate refuses a format it does not know")
{
    const std::string sound = fixture("branched_all_joints.urdf");
    const verb_run refused  = ran_validate(sound, "yaml");
    CHECK(refused.code == 64);
    CHECK(refused.out.empty());
    CHECK(refused.err.find("unknown --format value: yaml") != std::string::npos);
    for(const std::string format : {"", "text", "json"})
    {
        CHECK(ran_validate(sound, format).code == 0);
        CHECK(ran_info(sound, format).code == 0);
    }
}

TEST_CASE("cli_output: validate gives a xacro document its class in every encoding")
{
    const std::string document = "<robot name=\"r\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n<link name=\"${absent}\"/></robot>";
    const scratch_file narrow("meios_cli_output_narrow.xacro", document);
    std::u32string text;
    for(const char one : document)
        text += static_cast<char32_t>(one);
    CHECK(ran_validate(narrow.path(), "").code == 4);
    for(const wide_text::encoding &as : {wide_text::utf16le, wide_text::utf32be})
    {
        const scratch_file wide("meios_cli_output_wide.xacro", wide_text::encoded(text, as));
        CHECK(ran_validate(wide.path(), "").code == 4);
    }
}

TEST_CASE("cli_output: a zip archive is told as one, as a document and as a package path")
{
    const scratch_file file("meios_cli_output_models.zip", "PK\3\4 and more\n");
    const verb_run info = ran_info(file.path());
    CHECK(info.code == 1);
    CHECK(info.err.find("the document is a zip archive") != std::string::npos);

    meios::cli::verb_context ctx;
    ctx.id             = "info";
    ctx.positionals    = {fixture("branched_all_joints.urdf")};
    ctx.package_paths  = {file.path()};
    const verb_run run = ran(ctx);
    CHECK(run.code == 0);
    CHECK(run.err.find("' is not a directory, so no package is found in it") != std::string::npos);
}
