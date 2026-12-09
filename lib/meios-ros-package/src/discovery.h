#ifndef HPP_GUARD_MEIOS_ROS_DISCOVERY_H
#define HPP_GUARD_MEIOS_ROS_DISCOVERY_H

#include "meios/ros/ros_package_source.h"

#include "meios/diagnostic/log_sink.h"

#include <map>
#include <string>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

std::optional<std::string> narrow(const std::filesystem::path &path);

std::string directory_name(const std::filesystem::path &directory, log_sink &log);

bool is_ignored(const std::filesystem::path &dir);

void warn_unreadable(const std::filesystem::path &dir, const std::error_code &ec, std::string_view under, log_sink &log);

bool listed_package(const std::filesystem::path &root, const std::filesystem::path &dir, std::map<std::string, package_base> &out, log_sink &log);

void crawl_ros1_root(const std::filesystem::path &root, std::map<std::string, package_base> &out, log_sink &log);

}

#endif
