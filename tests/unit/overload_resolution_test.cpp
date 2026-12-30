#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/io.h>
#include <meios/config.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <utility>
#include <filesystem>
#include <type_traits>

namespace
{

struct link_counter
{
    void on_robot(const meios::robot_info &) {}
    void on_material(const meios::material<double> &) {}
    void on_link(const meios::link<double> &) { ++links; }
    void on_joint(const meios::joint<double> &) {}
    void finish() { ++finished; }
    bool operator==(const link_counter &) const = default;

    std::int32_t links;
    std::int32_t finished;
};

static_assert(std::is_same_v<meios::load_options, meios::urdf_load_options>);
static_assert(std::is_same_v<meios::urdf_reader::options, meios::urdf_load_options>);

template<typename Document, typename Stack>
concept load_into_takes = requires(const Document &document, link_counter &sink, meios::capturing_log_sink &log) {
    meios::load_into(document, meios::load_options{}, std::declval<Stack>(), sink, log);
};

template<typename Document, typename Stack>
concept load_urdf_into_takes = requires(const Document &document, link_counter &sink, meios::capturing_log_sink &log) {
    meios::load_urdf_into(document, meios::urdf_load_options{}, std::declval<Stack>(), sink, log);
};

static_assert(load_into_takes<std::filesystem::path, meios::source_stack &> && !load_into_takes<std::filesystem::path, meios::source_stack>);
static_assert(load_into_takes<meios::served_reference, meios::source_stack &> && !load_into_takes<meios::served_reference, meios::source_stack>);
static_assert(load_urdf_into_takes<std::filesystem::path, meios::source_stack &> && !load_urdf_into_takes<std::filesystem::path, meios::source_stack>);
static_assert(load_urdf_into_takes<meios::served_reference, meios::source_stack &> && !load_urdf_into_takes<meios::served_reference, meios::source_stack>);

}

TEST_CASE("load_urdf resolves through all four call forms unambiguously", "[urdf][overload]")
{
    const std::filesystem::path path{ "no_such_model.urdf" };
    meios::urdf_load_options opts;
    meios::log_sink log;
    meios::capturing_log_sink capture{ log };
    meios::source_stack sources;

    const meios::expected<meios::load_result, meios::load_error> a = meios::load_urdf(path);
    const meios::expected<meios::load_result, meios::load_error> b = meios::load_urdf(path, opts);
    const meios::expected<meios::load_result, meios::load_error> c = meios::load_urdf(path, opts, log);
    const meios::expected<meios::load_result, meios::load_error> d =
        meios::load_urdf(path, opts, sources, capture);

    REQUIRE_FALSE(a.has_value());
    REQUIRE_FALSE(b.has_value());
    REQUIRE_FALSE(c.has_value());
    REQUIRE_FALSE(d.has_value());
}

TEST_CASE("urdf_load_options made without arguments is strict and has the built YAML parser", "[urdf][options]")
{
    const meios::urdf_load_options opts;

    CHECK(opts.on_missing == meios::missing_asset::fail);
    CHECK(opts.strict == meios::strictness::fail);
    CHECK(opts.package_roots.empty());
    CHECK(opts.topology == meios::topology_policy::fail);
    CHECK(opts.materials == meios::material_policy::warn);
    CHECK(opts.eval == meios::eval_policy::fail);
    CHECK(opts.backend == nullptr);
    CHECK(opts.args.empty());
#ifdef MEIOS_HAS_YAML
    CHECK(opts.yaml != nullptr);
#else
    CHECK(opts.yaml == nullptr);
#endif
}

TEST_CASE("the unqualified names still load a URDF document in every call form", "[urdf][overload]")
{
    const std::filesystem::path path = std::filesystem::path(MEIOS_URDF_FIXTURE_DIR) / "branched_all_joints.urdf";
    const meios::load_options opts;
    meios::log_sink log;
    meios::capturing_log_sink capture{ log };
    meios::source_stack sources;
    const meios::served_reference unserved{ "p", "robot.urdf" };

    CHECK(meios::load(path).has_value());
    CHECK(meios::load(path, opts).has_value());
    CHECK(meios::load(path, opts, log).has_value());
    CHECK(meios::load(path, opts, sources, capture).has_value());
    CHECK_FALSE(meios::load(unserved, opts, sources, capture).has_value());
}

TEST_CASE("load_into delivers what load_urdf_into delivers in every call form", "[urdf][overload]")
{
    const std::filesystem::path path = std::filesystem::path(MEIOS_URDF_FIXTURE_DIR) / "branched_all_joints.urdf";
    const meios::load_options opts;
    meios::log_sink log;
    meios::capturing_log_sink capture{ log };
    meios::source_stack sources;
    link_counter expected{}, quiet{}, logged{}, stacked{}, unserved{};

    meios::load_urdf_into(path, opts, expected);
    meios::load_into(path, opts, quiet);
    meios::load_into(path, opts, logged, log);
    meios::load_into(path, opts, sources, stacked, capture);
    const meios::load_summary refused = meios::load_into(meios::served_reference{ "p", "robot.urdf" }, opts, sources, unserved, capture);

    CHECK(expected == link_counter{ 7, 1 });
    CHECK(quiet == expected);
    CHECK(logged == expected);
    CHECK(stacked == expected);
    CHECK(unserved == link_counter{});
    CHECK(refused.claims == meios::completeness::none);
}
