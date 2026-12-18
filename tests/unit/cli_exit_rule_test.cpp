#include "cli_verbs_fixture.h"

#include "app.h"
#include "verbs/verbs.h"
#include "verbs/verb_frontend.h"

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <system_error>

using namespace meios;
using meios::cli::verb_context;

namespace
{

int run_cli(std::vector<std::string> args)
{
    std::vector<char *> argv;
    for(std::string &arg : args)
        argv.push_back(arg.data());
    return cli::run(static_cast<int>(argv.size()), argv.data());
}

std::string read_golden(const std::string &relative)
{
    std::ifstream in(std::filesystem::path(MEIOS_GOLDEN_DIR) / relative, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

// The package sits one directory below the root, so only the ros layer's crawl answers package://p; the literal
// directory layer looks for root/p and finds nothing. Each case names its own tree, as ctest runs them in parallel.
class crawled_package_tree
{
public:
    explicit crawled_package_tree(const std::string &name)
            : m_root(std::filesystem::temp_directory_path() / name)
    {
        std::filesystem::remove_all(m_root);
        std::filesystem::create_directories(m_root / "grp" / "p" / "meshes");
        std::ofstream(m_root / "grp" / "p" / "package.xml") << "<package><name>p</name></package>";
        std::ofstream(m_root / "grp" / "p" / "meshes" / "m.stl", std::ios::binary) << "solid m\nendsolid m\n";
    }

    ~crawled_package_tree()
    {
        std::error_code ec;
        std::filesystem::remove_all(m_root, ec);
    }

    crawled_package_tree(const crawled_package_tree &)            = delete;
    crawled_package_tree &operator=(const crawled_package_tree &) = delete;

    verb_context context() const
    {
        verb_context ctx;
        ctx.id            = "resolve";
        ctx.positionals   = {(m_root / "doc.urdf").string(), "package://p/meshes/m.stl"};
        ctx.package_paths = {m_root.string()};
        return ctx;
    }

private:
    std::filesystem::path m_root;
};

}

TEST_CASE("cli_exit_rule: args over a document that does not exist exits 1 and prints nothing")
{
    cout_capture out;
    cerr_capture err;
    const int code = run_cli({"meios", "args", fixture("no_such_document.xacro")});
    REQUIRE(code == 1);
    REQUIRE(out.str().empty());
    REQUIRE(occurrences(err.str(), "[error]") == 1);
    REQUIRE(err.str().find("arg scan") != std::string::npos);
}

TEST_CASE("cli_exit_rule: args over a malformed document exits 1 and prints nothing")
{
    cout_capture out;
    cerr_capture err;
    const int code = run_cli({"meios", "args", fixture("malformed_xml.urdf")});
    REQUIRE(code == 1);
    REQUIRE(out.str().empty());
    REQUIRE(occurrences(err.str(), "[error]") == 1);
}

TEST_CASE("cli_exit_rule: args over a scannable document keeps its code and its output")
{
    cout_capture out;
    cerr_capture err;
    const int code = run_cli({"meios", "args", fixture("args_doc.xacro")});
    REQUIRE(code == 0);
    REQUIRE(out.str() == "mass = 1.0\nprefix = \n");
    REQUIRE(err.str().empty());
}

TEST_CASE("cli_exit_rule: completion for each shell keeps its code and its script")
{
    for(const std::string shell : {"bash", "zsh", "fish"})
    {
        INFO("shell " << shell);
        cout_capture out;
        REQUIRE(run_cli({"meios", "completion", shell}) == 0);
        REQUIRE(out.str() == read_golden("completion/meios." + shell));
    }
}

TEST_CASE("cli_exit_rule: completion for an unknown shell exits 1 and prints nothing")
{
    cout_capture out;
    cerr_capture err;
    REQUIRE(run_cli({"meios", "completion", "powershell"}) == 1);
    REQUIRE(out.str().empty());
    REQUIRE(occurrences(err.str(), "unknown shell") == 1);
}

TEST_CASE("cli_exit_rule: resolve with one argument exits 1 and prints nothing")
{
    cout_capture out;
    cerr_capture err;
    REQUIRE(run_cli({"meios", "resolve", "package://somepkg/meshes/x.stl"}) == 1);
    REQUIRE(out.str().empty());
    REQUIRE(occurrences(err.str(), "asset reference") == 1);
}

TEST_CASE("cli_exit_rule: resolve answers a package only the ros layer finds, with no record, through the frontend")
{
    if(!cli::ros_linked())
        SKIP("the ros layer is not linked into the command line");
    const crawled_package_tree tree("meios_cli_exit_rule_answers");
    log_sink quiet;
    std::ostringstream result;
    cli::verb_frontend front(quiet, result);
    REQUIRE(cli::run_resolve(tree.context(), front.io()) == 0);
    REQUIRE(front.finish(0) == 0);
    REQUIRE(result.str().find("m.stl") != std::string::npos);
}

TEST_CASE("cli_exit_rule: resolve fails on an error record even when the ros layer answers the reference")
{
    if(!cli::ros_linked())
        SKIP("the ros layer is not linked into the command line");
    const crawled_package_tree tree("meios_cli_exit_rule_refuses");
    log_sink quiet;
    std::ostringstream result;
    cli::verb_frontend front(quiet, result);
    front.io().log.log(level::error, "a layer refused the reference");
    REQUIRE(cli::run_resolve(tree.context(), front.io()) == 0);
    REQUIRE(front.finish(0) == 1);
    REQUIRE(result.str().empty());
}
