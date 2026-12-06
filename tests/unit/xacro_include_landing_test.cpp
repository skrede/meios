#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <initializer_list>

namespace
{

using include_tree::expansion_result;

struct landing_options
{
    std::vector<std::filesystem::path> roots;
    meios::link_policy links;
};

expansion_result expand_landing(const std::filesystem::path &document, const landing_options &options, bool named = true)
{
    meios::log_sink_f log{ [](auto &&...) {} };
    meios::source_stack sources;
    for(const std::filesystem::path &root : options.roots)
        sources.push_back(meios::source_handle(meios::directory_source{ root, log }));
    meios::include_options includes;
    includes.outside_links = options.links;
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, named ? document : std::filesystem::path{}, meios::expansion_limits{},
                         meios::eval_policy::fail, {}, log, includes, options.roots);
}

std::filesystem::path including(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::reads_leaf(filename));
}

void require_refused(const expansion_result &out, meios::diagnostic_code code)
{
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == code);
}

}

TEST_CASE("an absolute include filename inside its document's directory is read where it lands", "[xacro][include][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("doc/inc.xacro", include_tree::binds("beside"));

    const expansion_result out = expand_landing(including(held, leaf.generic_string()), landing_options{ {}, meios::link_policy::contained });
    CHECK(include_tree::renders_link(out, "beside"));
}

TEST_CASE("an absolute include filename under a configured package root is read with the document elsewhere", "[xacro][include][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("root/p/inc.xacro", include_tree::binds("rooted"));

    const expansion_result out = expand_landing(including(held, leaf.generic_string()), landing_options{ { held.root() / "root" }, meios::link_policy::contained });
    CHECK(include_tree::renders_link(out, "rooted"));
}

TEST_CASE("an absolute include filename under a configured package root is read in a document expanded under no name", "[xacro][include][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("root/p/inc.xacro", include_tree::binds("rooted"));

    const expansion_result out = expand_landing(including(held, leaf.generic_string()), landing_options{ { held.root() / "root" }, meios::link_policy::contained }, false);
    CHECK(include_tree::renders_link(out, "rooted"));
}

TEST_CASE("an absolute include filename outside every admitting directory refuses as uncontained", "[xacro][include][landing]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("outside/inc.xacro", include_tree::binds("outside"));
    held.write("root/inc.xacro", include_tree::binds("from_root"));

    const expansion_result out = expand_landing(including(held, leaf.generic_string()), landing_options{ { held.root() / "root" }, meios::link_policy::contained });
    require_refused(out, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("an absolute include filename that names nothing refuses naming the path", "[xacro][include][landing]")
{
    const include_tree::tree held;
    const std::string missing = (held.root() / "doc" / "missing.xacro").generic_string();

    const expansion_result out = expand_landing(including(held, missing), landing_options{ {}, meios::link_policy::contained });
    require_refused(out, meios::diagnostic_code::unresolved_include);
    CHECK(out.error().message.find("missing.xacro") != std::string::npos);
}

TEST_CASE("an absolute include filename through a missing element a parent step follows refuses on POSIX and is read beside the document on Windows", "[xacro][include][landing]")
{
    const include_tree::tree held;
    held.write("doc/inc.xacro", include_tree::binds("beside"));
    const std::string through = (held.root() / "doc").generic_string() + "/nonexist/../inc.xacro";

    const expansion_result out = expand_landing(including(held, through), landing_options{ {}, meios::link_policy::contained });
    if constexpr(include_tree::reduces_parent_lexically)
        CHECK(include_tree::renders_link(out, "beside"));
    else
        require_refused(out, meios::diagnostic_code::unresolved_include);
}

TEST_CASE("a find held in a property, an argument or a directory property is read where its filename lands", "[xacro][include][landing][find]")
{
    for(const std::string &body : { "<xacro:property name=\"d\" value=\"$(find p)\"/>" + include_tree::include("${d}/urdf/c.xacro"),
                                   "<xacro:arg name=\"d\" default=\"$(find p)\"/>" + include_tree::include("$(arg d)/urdf/c.xacro"),
                                   "<xacro:property name=\"d\" value=\"$(find p)/urdf\"/>" + include_tree::include("${d}/c.xacro") })
    {
        const include_tree::tree held;
        held.write("root/p/urdf/c.xacro", include_tree::binds("held"));
        const std::filesystem::path top = held.write("doc/top.xacro", include_tree::robot(body + "<link name=\"${leaf}\"/>"));

        const expansion_result out = expand_landing(top, landing_options{ { held.root() / "root" }, meios::link_policy::contained });
        CHECK(include_tree::renders_link(out, "held"));
    }
}

TEST_CASE("a find composed onto text reads the neighbor its merged element names", "[xacro][include][landing][find]")
{
    const include_tree::tree held;
    held.write("root/p/urdf/c.xacro", include_tree::binds("inside"));
    held.write("root/purdf/c.xacro", include_tree::binds("neighbor"));
    const std::filesystem::path top = held.write("doc/top.xacro", include_tree::reads_leaf("$(find p)urdf/c.xacro"));

    const expansion_result out = expand_landing(top, landing_options{ { held.root() / "root" }, meios::link_policy::contained });
    CHECK(include_tree::renders_link(out, "neighbor"));
}

TEST_CASE("a rooted include filename that is not absolute refuses as unresolved", "[xacro][include][landing]")
{
    const include_tree::tree held;
#ifdef _WIN32
    const std::string rooted = "\\inc.xacro";
    held.write("inc.xacro", include_tree::binds("rooted"));
#else
    const std::string rooted = "/meios-absent-landing/inc.xacro";
    CHECK(std::filesystem::path("/").is_absolute());
#endif

    const expansion_result out = expand_landing(including(held, rooted), landing_options{ {}, meios::link_policy::contained });
    require_refused(out, meios::diagnostic_code::unresolved_include);
}

TEST_CASE("an absolute include filename a link carries out of every admitting directory is read only when outside links are followed", "[xacro][include][landing][link]")
{
    const include_tree::tree held;
    held.write("outside/inc.xacro", include_tree::binds("linked"));
    std::filesystem::create_directories(held.root() / "doc");
    if(!include_tree::linked(held.root() / "outside" / "inc.xacro", held.root() / "doc" / "inc.xacro"))
        SKIP("the host cannot make a symbolic link");
    const std::filesystem::path top = including(held, (held.root() / "doc" / "inc.xacro").generic_string());

    require_refused(expand_landing(top, landing_options{ {}, meios::link_policy::contained }), meios::diagnostic_code::uncontained_asset);
    CHECK(include_tree::renders_link(expand_landing(top, landing_options{ {}, meios::link_policy::any }), "linked"));
}

TEST_CASE("an absolute include filename spelled outside every admitting directory refuses even when outside links are followed", "[xacro][include][landing][link]")
{
    const include_tree::tree held;
    const std::filesystem::path leaf = held.write("outside/inc.xacro", include_tree::binds("outside"));

    const expansion_result out = expand_landing(including(held, leaf.generic_string()), landing_options{ {}, meios::link_policy::any });
    require_refused(out, meios::diagnostic_code::uncontained_asset);
}
