#ifndef HPP_GUARD_MEIOS_CLI_VERBS_H
#define HPP_GUARD_MEIOS_CLI_VERBS_H

#include "verb_io.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/directory_source.h"

#ifdef MEIOS_CLI_HAS_ROS
#include "meios/ros/ros_package_source.h"
#endif

#include "meios/xacro/eval_policy.h"

#include "meios/diagnostic/log_sink.h"

#include <map>
#include <string>
#include <vector>
#include <filesystem>

namespace meios
{
struct urdf_load_options;
}

namespace meios::cli
{

// The meios_cli translation units alone carry the MEIOS_CLI_HAS_ROS guard, so a test binary linking the archive
// reads this to skip the ros-dependent path when the enrichment was not built.
bool ros_linked();

// Likewise for MEIOS_CLI_HAS_EVAL_PYTHON, which decides whether --eval python has a backend to bind.
bool eval_python_linked();

// Free of CLI11 types, so the tests drive a verb body directly without the parser.
struct verb_context
{
    std::string id;
    std::vector<std::string> positionals;
    std::vector<std::string> package_paths;
    std::vector<std::string> arg_overrides;
    std::map<std::string, std::string> value_flags;
    std::map<std::string, bool> bool_flags;
};

inline std::vector<std::filesystem::path> to_paths(const std::vector<std::string> &roots)
{
    return std::vector<std::filesystem::path>(roots.begin(), roots.end());
}

inline source_stack build_sources(const std::vector<std::filesystem::path> &roots, log_sink &log)
{
    source_stack sources;
    for(const std::filesystem::path &root : roots)
        sources.push_back(source_handle(directory_source(root, log)));
#ifdef MEIOS_CLI_HAS_ROS
    // The literal --package-path directories keep precedence; the ros layers then resolve by package name
    // across a crawl of the same roots, then from the environment's ament index and ROS_PACKAGE_PATH.
    sources.push_back(source_handle(ros_package_source(roots, {}, log)));
    sources.push_back(source_handle(ros_package_source::from_environment(log)));
#endif
    return sources;
}

inline const std::string &positional(const verb_context &ctx, std::size_t index)
{
    static const std::string empty;
    return index < ctx.positionals.size() ? ctx.positionals[index] : empty;
}

eval_policy eval_policy_of(const verb_context &ctx);

bool select_backend(const verb_context &ctx, urdf_load_options &opts, log_sink &log);

int run_flatten(const verb_context &ctx, verb_io &io);

int run_bundle(const verb_context &ctx, verb_io &io);

int run_deps(const verb_context &ctx, verb_io &io);

int run_info(const verb_context &ctx, verb_io &io);

int run_resolve(const verb_context &ctx, verb_io &io);

int run_validate(const verb_context &ctx, verb_io &io);

int run_tree(const verb_context &ctx, verb_io &io);

int run_args(const verb_context &ctx, verb_io &io);

int run_completion(const verb_context &ctx, verb_io &io);

}

#endif
