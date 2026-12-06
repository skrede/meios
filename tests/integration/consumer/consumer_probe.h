#ifndef HPP_GUARD_CONSUMER_CONSUMER_PROBE_H
#define HPP_GUARD_CONSUMER_CONSUMER_PROBE_H

#include <meios/model.h>

#include <string>
#include <vector>
#include <optional>
#include <string_view>

namespace consumer
{

// Deliberately none of the sinks the reader explicitly instantiates, so it links only if the parse boundary
// is type-erased in the installed package.
struct record_counter
{
    int robots = 0;
    int materials = 0;
    int links = 0;
    int joints = 0;
    bool finished = false;

    void on_robot(const meios::robot_info &) { ++robots; }
    void on_material(const meios::material<double> &) { ++materials; }
    void on_link(const meios::link<double> &) { ++links; }
    void on_joint(const meios::joint<double> &) { ++joints; }
    void finish() { finished = true; }
};

inline constexpr std::string_view probe_urdf = R"(<?xml version="1.0"?>
<robot name="counter_probe">
  <material name="grey">
    <color rgba="0.5 0.5 0.5 1.0"/>
  </material>
  <link name="base_link"/>
  <link name="tool"/>
  <joint name="base_to_tool" type="fixed">
    <parent link="base_link"/>
    <child link="tool"/>
    <origin xyz="0 0 0.1" rpy="0 0 0"/>
  </joint>
</robot>
)";

struct diagnostic_record
{
    meios::level lvl;
    meios::diagnostic_code code;
    std::string message;

    std::optional<meios::operation_failure> cause;
};

// The four-argument overload carries the typed diagnostic_code across the install boundary and the five-argument
// one the operation_failure; without it a structured cause would be indistinguishable from none.
class diagnostic_lift
{
public:
    explicit diagnostic_lift(std::vector<diagnostic_record> &out) : m_out(out) {}

    void operator()(meios::level lvl, const std::string &message)
    {
        m_out.push_back({ lvl, meios::diagnostic_code::unspecified, message, std::nullopt });
    }

    void operator()(meios::level lvl, const meios::source_location &, const std::string &message)
    {
        m_out.push_back({ lvl, meios::diagnostic_code::unspecified, message, std::nullopt });
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &,
                    const std::string &message)
    {
        m_out.push_back({ lvl, code, message, std::nullopt });
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &,
                    const meios::operation_failure &cause, const std::string &message)
    {
        m_out.push_back({ lvl, code, message, cause });
    }

private:
    std::vector<diagnostic_record> &m_out;
};

int run_facade();
int run_memory_source();
int run_asset_reads();
int run_expansions();

}

#endif
