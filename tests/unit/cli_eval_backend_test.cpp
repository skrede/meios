#include "cli_verbs_fixture.h"

#include "verbs/verbs.h"
#include "verbs/verb_frontend.h"

#include "meios/completion/command_table.h"

#include <catch2/catch_test_macros.hpp>

#include <cctype>
#include <string>
#include <fstream>
#include <ostream>
#include <utility>
#include <string_view>
#include <filesystem>

using namespace meios;
using meios::cli::verb_context;

namespace
{

// A string method the core evaluator declines: fail aborts, lenient policies leave it verbatim, and
// the python backend renders it.
constexpr std::string_view python_span_doc = "<robot name=\"probe_${'a'.upper()}\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">"
                                             "<link name=\"base_link\"/></robot>";

// Reaches the process's own authority: the restricted evaluator refuses it, and an unguarded one would emit
// the working directory.
constexpr std::string_view reaching_span_doc = "<robot name=\"probe_${__import__('os').getcwd()}\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">"
                                               "<link name=\"base_link\"/></robot>";

std::filesystem::path write_doc(const std::string &stem, std::string_view body)
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / ("meios_cli_eval_" + stem + ".xacro");
    std::ofstream(path) << body;
    return path;
}

std::filesystem::path write_probe(const std::string &stem)
{
    return write_doc(stem, python_span_doc);
}

std::string lowered(std::string_view text)
{
    std::string out(text);
    for(char &c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

verb_context flatten_over(const std::filesystem::path &doc)
{
    verb_context ctx;
    ctx.id          = "flatten";
    ctx.positionals = {doc.string()};
    return ctx;
}

}

TEST_CASE("cli_eval_backend: --eval-policy skip makes a python-only span non-fatal while the default fails")
{
    const std::filesystem::path doc = write_probe("policy");

    verb_context strict = flatten_over(doc);
    {
        cout_capture out;
        REQUIRE(cli::run_verb(strict) != 0);
        REQUIRE(out.str().find("<robot") == std::string::npos);
    }

    verb_context lenient                 = flatten_over(doc);
    lenient.value_flags["--eval-policy"] = "skip";
    {
        cout_capture out;
        REQUIRE(cli::run_verb(lenient) == 0);
        REQUIRE(out.str().find("<robot") != std::string::npos);
    }
    std::filesystem::remove(doc);
}

TEST_CASE("cli_eval_backend: --eval python resolves a python-only span when the backend is linked")
{
    if(!cli::eval_python_linked())
    {
        SUCCEED("meios::eval-python not linked; the python backend is absent");
        return;
    }
    const std::filesystem::path doc = write_probe("linked");
    verb_context ctx                = flatten_over(doc);
    ctx.value_flags["--eval"]       = "python";

    cout_capture out;
    const int code = cli::run_verb(ctx);
    std::filesystem::remove(doc);

    REQUIRE(code == 0);
    REQUIRE(out.str().find("probe_A") != std::string::npos);
}

TEST_CASE("cli_eval_backend: --eval python binds the restricted evaluator and refuses a reaching span")
{
    if(!cli::eval_python_linked())
    {
        SUCCEED("meios::eval-python not linked; the python backend is absent");
        return;
    }
    const std::filesystem::path doc = write_doc("restricted", reaching_span_doc);
    verb_context ctx                = flatten_over(doc);
    ctx.value_flags["--eval"]       = "python";

    cout_capture out;
    const int code = cli::run_verb(ctx);
    std::filesystem::remove(doc);

    REQUIRE(code != 0);
    REQUIRE(out.str().find("<robot") == std::string::npos);
}

TEST_CASE("cli_eval_backend: no spelling of an unrestricted opt-out reaches an unguarded evaluator")
{
    const std::filesystem::path doc                         = write_doc("optout", reaching_span_doc);
    const std::string cwd                                   = std::filesystem::current_path().string();
    const std::pair<const char *, const char *> spellings[] = {
            {"--eval", "unrestricted"},      {"--eval", "python-unrestricted"}, {"--eval", "unrestricted-python"},
            {"--eval-unrestricted", "true"}, {"--unrestricted", "true"},        {"--eval-python-unrestricted", "python"},
    };
    for(const std::pair<const char *, const char *> &spelling : spellings)
    {
        INFO(spelling.first << '=' << spelling.second);
        verb_context ctx                = flatten_over(doc);
        ctx.value_flags["--eval"]       = "python";
        ctx.value_flags[spelling.first] = spelling.second;

        cout_capture out;
        const int code = cli::run_verb(ctx);

        REQUIRE(code != 0);
        REQUIRE(out.str().find("<robot") == std::string::npos);
        REQUIRE(out.str().find(cwd) == std::string::npos);
    }
    std::filesystem::remove(doc);
}

TEST_CASE("cli_eval_backend: the generated command surface names no unrestricted backend")
{
    for(const command_spec &command : cli_table())
    {
        INFO(command.name);
        REQUIRE(lowered(command.description).find("unrestricted") == std::string::npos);
        for(const flag_spec &flag : command.flags)
        {
            INFO(flag.token);
            REQUIRE(lowered(flag.token).find("unrestricted") == std::string::npos);
            REQUIRE(lowered(flag.description).find("unrestricted") == std::string::npos);
        }
    }
}

TEST_CASE("cli_eval_backend: --eval python fails loudly when the backend is not linked")
{
    if(cli::eval_python_linked())
    {
        SUCCEED("meios::eval-python linked; the absent-backend path is unreachable here");
        return;
    }
    const std::filesystem::path doc = write_probe("absent");
    verb_context ctx                = flatten_over(doc);
    ctx.value_flags["--eval"]       = "python";

    cout_capture out;
    const int code = cli::run_verb(ctx);
    std::filesystem::remove(doc);

    REQUIRE(code != 0);
    REQUIRE(out.str().find("<robot") == std::string::npos);
}
