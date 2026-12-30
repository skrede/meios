#ifndef HPP_GUARD_MEIOS_UNIT_PACE_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_PACE_PROBE_H

#include <catch2/catch_message.hpp>

#include <ctime>
#include <string>
#include <cstdint>
#include <algorithm>
#include <functional>

namespace pace_test
{

inline double seconds(const std::function<void()> &work)
{
    const std::clock_t began = std::clock();
    work();
    return static_cast<double>(std::clock() - began) / CLOCKS_PER_SEC;
}

// Both sides run in this process, so the machine, the build type and a sanitizer weigh on both alike.
inline bool keeps_pace(const std::function<void()> &work, const std::function<void()> &reference)
{
    std::string measured;
    for(std::int32_t attempt = 0; attempt < 3; ++attempt)
    {
        const double expected = std::max(seconds(reference), 0.01);
        const double took     = seconds(work);
        if(took <= 10 * expected)
            return true;
        measured += std::to_string(took) + " s against " + std::to_string(expected) + " s, a ratio of " + std::to_string(took / expected) + '\n';
    }
    UNSCOPED_INFO(measured);
    return false;
}

}

#endif
