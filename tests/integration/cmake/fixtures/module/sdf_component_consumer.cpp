#include <meios/sdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>

#include <string>
#include <iostream>
#include <string_view>

namespace
{

constexpr std::string_view text = R"(<sdf version="1.12">
  <model name="demo">
    <link name="base">
      <inertial>
        <mass>2.5</mass>
        <inertia><ixx>1</ixx><ixy>0</ixy><ixz>0</ixz><iyy>1</iyy><iyz>0</iyz><izz>1</izz></inertia>
      </inertial>
    </link>
  </model>
</sdf>)";

struct link_sink
{
    std::string read;

    void on_robot(const meios::robot_info &robot)
    {
        std::cout << "sdf-consumer: model=" << robot.name << std::endl;
    }

    void on_material(const meios::material<double> &)
    {
    }

    void on_link(const meios::link<double> &node)
    {
        const double mass = node.body ? node.body->mass : 0.0;
        std::cout << "sdf-consumer: link=" << node.name << " mass=" << mass << std::endl;
        if(node.name == "base" && mass == 2.5)
            read = node.name;
    }

    void on_joint(const meios::joint<double> &)
    {
    }

    void finish()
    {
        std::cout << "sdf-consumer: finished=" << (read.empty() ? "FALSE" : "TRUE") << std::endl;
    }
};

bool refuses_absent_file()
{
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_sdf("absent.sdf");
    if(loaded)
        return false;
    std::cout << "sdf-consumer: refused=" << meios::to_string(loaded.error().code) << std::endl;
    return loaded.error().code == meios::diagnostic_code::cannot_open;
}

}

int main()
{
    meios::log_sink_s log(std::cerr);
    meios::source_stack sources;
    meios::sdf_context context{sources, log, meios::missing_asset::fail, meios::plugin_policy::refuse, meios::strictness::fail, "demo.sdf", meios::completeness::none, {}};
    meios::basic_parser<meios::sdf_reader> parser(context);
    link_sink sink;
    parser.parse(text, sink);
    return !sink.read.empty() && refuses_absent_file() ? 0 : 1;
}
