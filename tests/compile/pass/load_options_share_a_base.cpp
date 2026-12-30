#include <meios/urdf.h>

#include <meios/load/common_load_options.h>

#include <vector>
#include <filesystem>
#include <type_traits>

namespace
{

template<typename Options>
concept has_topology = requires(const Options &opts) { opts.topology; };

template<typename Options>
concept has_materials = requires(const Options &opts) { opts.materials; };

template<typename Options>
concept has_eval = requires(const Options &opts) { opts.eval; };

template<typename Options>
concept has_includes = requires(const Options &opts) { opts.includes; };

template<typename Options>
concept has_backend = requires(const Options &opts) { opts.backend; };

template<typename Options>
concept has_yaml = requires(const Options &opts) { opts.yaml; };

template<typename Options>
concept has_args = requires(const Options &opts) { opts.args; };

using shared = meios::common_load_options;
using urdf   = meios::urdf_load_options;

static_assert(std::is_base_of_v<shared, urdf>);
static_assert(!has_topology<shared> && has_topology<urdf>);
static_assert(!has_materials<shared> && has_materials<urdf>);
static_assert(!has_eval<shared> && has_eval<urdf>);
static_assert(!has_includes<shared> && has_includes<urdf>);
static_assert(!has_backend<shared> && has_backend<urdf>);
static_assert(!has_yaml<shared> && has_yaml<urdf>);
static_assert(!has_args<shared> && has_args<urdf>);

const std::vector<std::filesystem::path> &roots_of(const meios::common_load_options &opts)
{
    return opts.package_roots;
}

}

const std::vector<std::filesystem::path> &roots_of_urdf(const meios::urdf_load_options &opts)
{
    return roots_of(opts);
}
