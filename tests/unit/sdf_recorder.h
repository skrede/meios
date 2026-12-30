#ifndef HPP_GUARD_MEIOS_UNIT_SDF_RECORDER_H
#define HPP_GUARD_MEIOS_UNIT_SDF_RECORDER_H

#include <meios/model.h>

#include <string>
#include <vector>

namespace
{

// Keeps what it is given without judging it: the library's recorders judge topology, and links no joint connects fail that.
struct sdf_recorder
{
    std::vector<std::string> calls;
    std::vector<meios::link<double>> links;
    std::vector<meios::joint<double>> joints;
    std::vector<meios::frame<double>> frames;
    std::vector<meios::robot_info> robots;
    std::vector<meios::extension> extensions;
    std::vector<meios::floating_root<double>> floating_roots;
    std::vector<meios::loop_constraint<double>> loops;

    void on_robot(const meios::robot_info &robot)
    {
        calls.push_back("robot " + robot.name);
        robots.push_back(robot);
    }

    void on_material(const meios::material<double> &mat)
    {
        calls.push_back("material " + mat.name);
    }

    void on_link(const meios::link<double> &node)
    {
        calls.push_back("link " + node.name);
        links.push_back(node);
    }

    void on_joint(const meios::joint<double> &edge)
    {
        calls.push_back("joint " + edge.name);
        joints.push_back(edge);
    }

    // Is not noted as a call, nor is a floating root: each link has a frame, and every list of calls would name it twice.
    void on_frame(const meios::frame<double> &item)
    {
        frames.push_back(item);
    }

    void on_extension(const meios::extension &item)
    {
        calls.push_back("extension " + item.local);
        extensions.push_back(item);
    }

    void on_floating_root(const meios::floating_root<double> &item)
    {
        floating_roots.push_back(item);
    }

    void on_loop(const meios::loop_constraint<double> &item)
    {
        calls.push_back("loop " + item.joint);
        loops.push_back(item);
    }

    void finish()
    {
        calls.push_back("finish");
    }
};

}

#endif
