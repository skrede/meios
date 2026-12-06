#include "xacro_subst_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdlib>
#include <utility>
#include <filesystem>
#include <string_view>

namespace
{

using log_records = std::vector<std::pair<meios::level, std::string>>;

void set_probe_environment()
{
#ifdef _WIN32
    _putenv_s("MEIOS_PROBE_ENV", "probe_value");
    _putenv_s("MEIOS_PROBE_UNSET", "");
#else
    setenv("MEIOS_PROBE_ENV", "probe_value", 1);
    unsetenv("MEIOS_PROBE_UNSET");
#endif
}

substitution_result substituted(std::string_view raw, meios::eval_policy policy, log_records &records)
{
    set_probe_environment();
    meios::source_stack sources;
    meios::eval_scope scope;
    meios::log_sink_f log{captured_log{records}};
    return meios::substitute(raw, scope, sources, std::filesystem::path{"robot.xacro"}, policy, nullptr, log);
}

substitution_result substituted(std::string_view raw, log_records &records)
{
    return substituted(raw, meios::eval_policy::fail, records);
}

std::string rendered(std::string_view raw)
{
    INFO("command " << raw);
    log_records records;
    const substitution_result out = substituted(raw, records);
    REQUIRE(out.has_value());
    return out->text;
}

void require_unknown_command(std::string_view raw)
{
    INFO("command " << raw);
    log_records records;
    const substitution_result out = substituted(raw, records);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::unknown_substitution);
    CHECK(locates_a_file(out));
}

}

TEST_CASE("the fallback of an optenv naming an unset variable is its words joined by one space", "[xacro][substitution][command]")
{
    CHECK(rendered("$(optenv MEIOS_PROBE_UNSET a  b)") == "a b");
    CHECK(rendered("$(optenv MEIOS_PROBE_UNSET  a)") == "a");
    CHECK(rendered("$(optenv MEIOS_PROBE_UNSET a b  )") == "a b");
}

TEST_CASE("an optenv naming a set variable renders the variable's value untouched", "[xacro][substitution][command]")
{
    CHECK(rendered("$(optenv MEIOS_PROBE_ENV a  b)") == "probe_value");
}

TEST_CASE("an optenv naming an unset variable with no fallback words renders the empty text", "[xacro][substitution][command]")
{
    CHECK(rendered("$(optenv MEIOS_PROBE_UNSET)").empty());
}

TEST_CASE("an env given a second word is refused under unresolved_env, naming that word, before any read", "[xacro][substitution][command]")
{
    log_records records;
    const substitution_result out = substituted("$(env MEIOS_PROBE_ENV x)", records);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::unresolved_env);
    CHECK(locates_a_file(out));
    CHECK(any_contains(records, "\"x\""));
    CHECK(records_at(records, meios::level::info) == 0);
}

TEST_CASE("an env given one word renders the variable", "[xacro][substitution][command]")
{
    CHECK(rendered("$(env MEIOS_PROBE_ENV)") == "probe_value");
}

TEST_CASE("an empty substitution renders as written", "[xacro][substitution][command]")
{
    CHECK(rendered("$()") == "$()");
    CHECK(rendered("l$()r") == "l$()r");
}

TEST_CASE("a substitution holding only a space is refused as an unknown command", "[xacro][substitution][command]")
{
    require_unknown_command("$( )");
}

TEST_CASE("a cwd renders the working directory with forward separators and logs the read", "[xacro][substitution][command]")
{
    log_records records;
    const substitution_result out = substituted("$(cwd)", records);
    REQUIRE(out.has_value());
    CHECK(out->text == std::filesystem::current_path().generic_string());
    CHECK(out->text.find('\\') == std::string::npos);
    CHECK(records_at(records, meios::level::info) == 1);
    CHECK(any_contains(records, "working directory"));
}

TEST_CASE("a cwd padded with a space or given a word is refused as an unknown command", "[xacro][substitution][command]")
{
    for(const std::string_view raw : {"$( cwd)", "$(cwd )", "$(cwd x)"})
        require_unknown_command(raw);
}

TEST_CASE("an evaluation padded with a leading space is refused as an unknown command under every policy", "[xacro][substitution][command]")
{
    for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        log_records records;
        const substitution_result out = substituted("l$( eval 1)", policy, records);
        REQUIRE_FALSE(out.has_value());
        CHECK(out.error().code == meios::diagnostic_code::unknown_substitution);
        CHECK(locates_a_file(out));
    }
}

TEST_CASE("an evaluation word with nothing after it is refused as an unknown command", "[xacro][substitution][command]")
{
    require_unknown_command("$(eval)");
}

TEST_CASE("an evaluation whose expression opens with a further space renders the expression", "[xacro][substitution][command]")
{
    CHECK(rendered("$(eval  1)") == "1");
}

TEST_CASE("a padded evaluation holding a nested command is refused as a command holding an opener", "[xacro][substitution][command]")
{
    log_records records;
    const substitution_result out = substituted("$( eval $(x))", records);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::unterminated_substitution);
    CHECK(locates_a_file(out));
    CHECK(any_contains(records, "a command cannot hold"));
}

TEST_CASE("an evaluation with no expression after its space is refused as an expression error", "[xacro][substitution][command]")
{
    for(const std::string_view raw : {"$(eval )", "$(eval  )", "$(eval \t)"})
    {
        INFO("command " << raw);
        log_records records;
        const substitution_result out = substituted(raw, meios::eval_policy::warn, records);
        REQUIRE_FALSE(out.has_value());
        CHECK(out.error().code == meios::diagnostic_code::expression_error);
        CHECK(locates_a_file(out));
    }
}
