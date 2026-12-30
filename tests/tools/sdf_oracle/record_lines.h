#ifndef HPP_GUARD_MEIOS_TOOLS_SDF_ORACLE_RECORD_LINES_H
#define HPP_GUARD_MEIOS_TOOLS_SDF_ORACLE_RECORD_LINES_H

#include <meios/model.h>

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string_view>

namespace
{

// Leaves printable ASCII alone, so that a name can end neither a field nor a line on any system.
inline std::string escaped(std::string_view name)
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

inline std::string_view spelled(meios::joint_kind kind)
{
    constexpr std::array<std::string_view, 7> names{"fixed", "revolute", "continuous", "prismatic", "floating", "planar", "ball"};
    return names.at(static_cast<std::size_t>(kind));
}

inline std::string_view spelled(meios::frame_kind kind)
{
    constexpr std::array<std::string_view, 4> names{"model", "link", "joint", "explicit_frame"};
    return names.at(static_cast<std::size_t>(kind));
}

inline std::string_view spelled(meios::loop_kind kind)
{
    constexpr std::array<std::string_view, 4> names{"fixed", "hinge", "slider", "ball"};
    return names.at(static_cast<std::size_t>(kind));
}

class record_lines
{
public:
    record_lines()
            : m_out()
    {
        m_out.precision(17);
    }

    template<typename... Fields>
    void begin(std::string_view kind, const Fields &...each)
    {
        m_out << kind;
        fields(each...);
    }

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

    void end()
    {
        m_out << '\n';
    }

    template<typename... Fields>
    void line(std::string_view kind, const Fields &...each)
    {
        begin(kind, each...);
        end();
    }

    template<typename... Fields>
    void placed(const meios::transform<double> &origin, std::string_view kind, const Fields &...each)
    {
        begin(kind, each...);
        numbers(origin);
        end();
    }

    std::string text() const
    {
        return m_out.str();
    }

private:
    std::ostringstream m_out;
};

}

#endif
