#include "verbs/verbs.h"
#include "verbs/verb_frontend.h"

#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <utility>
#include <iostream>
#include <filesystem>
#include <system_error>

namespace
{

class stream_capture
{
public:
    explicit stream_capture(std::ostream &stream)
            : m_buffer()
            , m_stream(stream)
            , m_saved(stream.rdbuf(m_buffer.rdbuf()))
    {
    }

    ~stream_capture()
    {
        m_stream.rdbuf(m_saved);
    }

    stream_capture(const stream_capture &)            = delete;
    stream_capture &operator=(const stream_capture &) = delete;

    std::string str() const
    {
        return m_buffer.str();
    }

private:
    std::ostringstream m_buffer;
    std::ostream &m_stream;
    std::streambuf *m_saved;
};

struct outcome
{
    std::int32_t code;
    std::string out;
    std::string err;
};

outcome flatten(const std::filesystem::path &document, const std::vector<std::string> &roots, const std::string &ros_package_path)
{
    meios::cli::verb_context ctx;
    ctx.id            = "flatten";
    ctx.positionals   = {document.string()};
    ctx.package_paths = roots;
    ros_test::portable_setenv("ROS_PACKAGE_PATH", ros_package_path.c_str());
    ros_test::portable_setenv("AMENT_PREFIX_PATH", "");
    stream_capture out(std::cout);
    stream_capture err(std::cerr);
    const outcome ran{meios::cli::run_verb(ctx), out.str(), err.str()};
    ros_test::portable_setenv("ROS_PACKAGE_PATH", "");
    return ran;
}

bool names_mesh(const std::string &out, const std::filesystem::path &expected)
{
    const std::string attribute = "filename=\"";
    const std::size_t from      = out.find(attribute);
    if(from == std::string::npos)
        return false;
    const std::size_t begin = from + attribute.size();
    const std::filesystem::path named{out.substr(begin, out.find('"', begin) - begin)};
    UNSCOPED_INFO("mesh named " << named);
    std::error_code error;
    return std::filesystem::equivalent(named, expected, error);
}

}

TEST_CASE("cli_package_path: a find-led mesh under a package path spelled as the working directory resolves, as the find's include reads")
{
    const include_tree::tree held;
    held.write("p/package.xml", "<package><name>p</name></package>");
    held.write("p/urdf/c.xacro", include_tree::robot("<link name=\"from_c\"/>"));
    held.write("p/urdf/include.xacro", include_tree::robot("<xacro:include filename=\"$(find p)/urdf/c.xacro\"/>"));
    held.write("p/urdf/robot.xacro", include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"$(find p)/meshes/a.stl\"/></geometry></visual></link>"));
    const std::filesystem::path mesh = held.write("p/meshes/a.stl", "solid a\nendsolid a\n");
    const include_tree::working_directory here(held.root());

    const outcome meshed = flatten("p/urdf/robot.xacro", {"."}, "");
    INFO(meshed.err);
    CHECK(meshed.code == 0);
    CHECK(names_mesh(meshed.out, mesh));
    const outcome included = flatten("p/urdf/include.xacro", {"."}, "");
    CHECK(included.code == 0);
    CHECK(included.out.find("name=\"from_c\"") != std::string::npos);
}

TEST_CASE("cli_package_path: a find-led mesh under a relative ROS package path entry resolves, as the find's include reads")
{
    const include_tree::tree held;
    held.write("ws/src/grp/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/src/grp/p/urdf/c.xacro", include_tree::robot("<link name=\"from_c\"/>"));
    const std::filesystem::path mesh = held.write("ws/src/grp/p/meshes/a.stl", "solid a\nendsolid a\n");
    const std::filesystem::path meshed =
            held.write("doc/robot.xacro", include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"$(find p)/meshes/a.stl\"/></geometry></visual></link>"));
    const std::filesystem::path included = held.write("doc/include.xacro", include_tree::robot("<xacro:include filename=\"$(find p)/urdf/c.xacro\"/>"));
    for(const auto &[here, entry] : {std::pair{held.root(), std::string("ws/src")}, std::pair{held.root() / "ws" / "src", std::string(".")}})
    {
        const include_tree::working_directory at(here);
        const outcome flat = flatten(meshed, {}, entry);
        INFO("entry " << entry << ": " << flat.err);
        CHECK(flat.code == 0);
        CHECK(names_mesh(flat.out, mesh));
        const outcome read = flatten(included, {}, entry);
        CHECK(read.code == 0);
        CHECK(read.out.find("name=\"from_c\"") != std::string::npos);
    }
}

TEST_CASE("cli_package_path: a mesh text written with a leading dot that names no package directory is not read under a package path spelled as the working directory")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "solid m\nendsolid m\n");
    const std::filesystem::path meshed =
            held.write("doc/robot.xacro", include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"./meshes/a.stl\"/></geometry></visual></link>"));
    const include_tree::working_directory here(held.root());

    const outcome flat = flatten(meshed, {"."}, "");
    INFO(flat.err);
    CHECK(flat.code != 0);
    CHECK(flat.err.find("unresolved_asset") != std::string::npos);
}
