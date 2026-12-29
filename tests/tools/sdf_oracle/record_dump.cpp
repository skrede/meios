#include <meios/sdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iterator>
#include <string_view>

namespace
{

// Leaves printable ASCII alone, so that a name can end neither a field nor a line on any system.
std::string escaped(std::string_view name)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string out;
    for(const char one : name)
    {
        const auto byte = static_cast<std::uint8_t>(one);
        if(byte >= 0x20 && byte < 0x7F && byte != '%')
            out += one;
        else
            out.append({'%', digits[byte >> 4], digits[byte & 0x0F]});
    }
    return out;
}

std::string_view spelled(meios::joint_kind kind)
{
    constexpr std::array<std::string_view, 7> names{"fixed", "revolute", "continuous", "prismatic", "floating", "planar", "ball"};
    return names.at(static_cast<std::size_t>(kind));
}

std::string_view spelled(meios::frame_kind kind)
{
    constexpr std::array<std::string_view, 4> names{"model", "link", "joint", "explicit_frame"};
    return names.at(static_cast<std::size_t>(kind));
}

class record_printer
{
public:
    record_printer()
            : complete(false)
            , m_out()
    {
        m_out.precision(17);
    }

    bool complete;

    void on_robot(const meios::robot_info &)
    {
    }

    void on_material(const meios::material<double> &)
    {
    }

    void on_link(const meios::link<double> &node)
    {
        line("link", escaped(node.name), node.body ? "body" : "-");
        for(std::size_t at = 0; at < node.visuals.size(); ++at)
            placed(node.visuals[at].origin, "visual", escaped(node.name), at);
        for(std::size_t at = 0; at < node.collisions.size(); ++at)
            placed(node.collisions[at].origin, "collision", escaped(node.name), at);
        if(node.body)
            placed(node.body->origin, "inertial", escaped(node.name), 0);
    }

    void on_joint(const meios::joint<double> &edge)
    {
        m_out << "joint\t" << escaped(edge.name) << '\t' << spelled(edge.kind) << '\t' << escaped(edge.parent) << '\t' << escaped(edge.child);
        numbers(edge.origin);
        numbers(edge.axis);
        edge.limits ? fields(edge.limits->lower, edge.limits->upper, edge.limits->effort, edge.limits->velocity) : fields('-', '-', '-', '-');
        edge.dyn ? fields(edge.dyn->damping, edge.dyn->friction, edge.dyn->spring_stiffness, edge.dyn->spring_reference) : fields('-', '-', '-', '-');
        edge.couple ? fields(escaped(edge.couple->joint), edge.couple->multiplier, edge.couple->offset) : fields('-', '-', '-');
        m_out << '\n';
    }

    void on_frame(const meios::frame<double> &item)
    {
        placed(item.offset, "frame", escaped(item.name), spelled(item.kind), escaped(item.body));
    }

    void finish()
    {
        complete = true;
    }

    std::string text() const
    {
        return m_out.str();
    }

private:
    std::ostringstream m_out;

    template<typename... Fields>
    void fields(const Fields &...each)
    {
        ((m_out << '\t' << each), ...);
    }

    void numbers(const meios::vector3<double> &v)
    {
        fields(v.x, v.y, v.z);
    }

    void numbers(const meios::transform<double> &one)
    {
        numbers(one.translation);
        fields(one.rotation.roll, one.rotation.pitch, one.rotation.yaw);
    }

    template<typename... Fields>
    void line(std::string_view kind, const Fields &...each)
    {
        m_out << kind;
        fields(each...);
        m_out << '\n';
    }

    template<typename... Fields>
    void placed(const meios::transform<double> &origin, std::string_view kind, const Fields &...each)
    {
        m_out << kind;
        fields(each...);
        numbers(origin);
        m_out << '\n';
    }
};

int print(const record_printer &sink, const meios::capturing_log_sink &log)
{
    const auto fault = log.first();
    if(!sink.complete && !fault)
    {
        std::cerr << "sdf_record_dump: the document was refused without an error\n";
        return 3;
    }
    if(sink.complete)
        std::cout << "accepted\n" << sink.text();
    else
        std::cout << "refused\t" << meios::to_string(fault->code) << '\n';
    return std::cout.flush() ? 0 : 3;
}

int dump(const std::string &path, const std::string &text)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::sdf_context context{
            .sources       = sources,
            .log           = log,
            .on_missing    = meios::missing_asset::skip,
            .plugins       = meios::plugin_policy::drop,
            .strict        = meios::strictness::fail,
            .document      = path,
            .withheld      = meios::completeness::none,
            .package_roots = {},
    };
    record_printer sink;
    meios::basic_parser<meios::sdf_reader>{context}.parse(text, sink);
    return print(sink, log);
}

}

int main(int argc, char **argv)
{
    if(argc != 2)
    {
        std::cerr << "usage: sdf_record_dump FILE\n";
        return 2;
    }
    std::ifstream file{argv[1], std::ios::binary};
    const std::string text{std::istreambuf_iterator<char>{file}, {}};
    if(!file.is_open() || file.bad())
    {
        std::cerr << "sdf_record_dump: the file could not be read\n";
        return 2;
    }
    return dump(argv[1], text);
}
