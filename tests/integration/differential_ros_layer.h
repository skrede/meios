#ifndef HPP_GUARD_MEIOS_TESTS_DIFFERENTIAL_ROS_LAYER_H
#define HPP_GUARD_MEIOS_TESTS_DIFFERENTIAL_ROS_LAYER_H

#include "agreement_probes.h"

#include "../corpus_record.h"
#include "../native_expansion.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/xacro.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
    #include <meios/ros/ros_package_source.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include <vector>
#include <filesystem>
#include <string_view>

namespace differential
{

inline std::vector<std::filesystem::path> ros_package_entries(const agreement_probe &one)
{
    std::vector<std::filesystem::path> entries;
    for(const std::string_view entry : one.ros_package_path)
        entries.push_back(std::filesystem::path{MEIOS_XACRO_PROBE_DIR} / entry);
    return entries;
}

// A build without the ROS layer cannot compare such a probe, so the probe fails there rather than
// passing on a stack that admits something else.
inline meios::source_stack ros_layer_alone(const agreement_probe &one, meios::log_sink &log)
{
    meios::source_stack sources;
#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
    sources.push_back(meios::source_handle(meios::ros_package_source(ros_package_entries(one), {}, log)));
#else
    static_cast<void>(log);
    FAIL("probe " << one.id << " sets ROS_PACKAGE_PATH, and this build has no ROS layer to hand its entries to");
#endif
    return sources;
}

inline meios::expected<meios::load_result, meios::load_error> load_through_ros_layer(const std::filesystem::path &document, const meios::urdf_load_options &opts,
                                                                                     const agreement_probe &one)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources = ros_layer_alone(one, log);
    return meios::load_urdf(document, opts, sources, log);
}

inline meios::expected<meios::expansion, meios::expansion_error> expansion_through_ros_layer(const corpus::document &doc, const agreement_probe &one)
{
    meios::log_sink silent;
    meios::source_stack sources = ros_layer_alone(one, silent);
    return corpus::expansion_of(doc, sources, {}, one.includes);
}

}

#endif
