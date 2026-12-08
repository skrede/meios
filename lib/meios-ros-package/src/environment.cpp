#include "meios/ros/ros_package_source.h"

#include "meios/diagnostic/level.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdlib>
#include <utility>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace
{

constexpr char path_list_separator()
{
#ifdef _WIN32
    return ';';
#else
    return ':';
#endif
}

std::vector<std::filesystem::path> split_search_path(std::string_view value)
{
    std::vector<std::filesystem::path> parts;
    const char separator = path_list_separator();
    std::size_t start = 0;
    while(start <= value.size())
    {
        std::size_t end = value.find(separator, start);
        if(end == std::string_view::npos)
            end = value.size();
        if(end > start)
            parts.emplace_back(value.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

std::vector<std::filesystem::path> env_search_path(const char *name, log_sink &log)
{
    log.log(level::info, std::string("read of environment variable \"") + name + '"');
    const char *value = std::getenv(name);
    if(!value)
        return {};
    return split_search_path(value);
}

}

ros_package_source ros_package_source::from_environment(log_sink &log)
{
    std::vector<std::filesystem::path> ros1_roots = env_search_path("ROS_PACKAGE_PATH", log);
    std::vector<std::filesystem::path> ament_prefixes = env_search_path("AMENT_PREFIX_PATH", log);
    return ros_package_source(std::move(ros1_roots), std::move(ament_prefixes), log);
}

}
