#include <meios/model.h>

#include <meios/diagnostic/claims.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>

namespace
{

using lines = std::vector<std::string>;
using roots = std::vector<meios::floating_root<double>>;

constexpr meios::transform<double> at_rest{};
constexpr meios::transform<double> raised{{0.0, 0.0, 0.5}, {0.0, 0.0, 0.0}};

const std::string one_at_rest = "info undelivered_data: 1 floating root not delivered: the sink has no on_floating_root";
const std::string one_lost    = "warn undelivered_data: 1 floating root not delivered: the sink has no on_floating_root, so its place in the world is lost";
const std::string two_lost    = "warn undelivered_data: 2 floating roots not delivered: the sink has no on_floating_root, so their places in the world are lost";

class line_log final : public meios::log_sink
{
public:
    explicit line_log(lines &told)
            : m_told(told)
    {
    }

    using meios::log_sink::log;

    void log(meios::level lvl, const meios::source_location &at, const std::string &message) override
    {
        log(lvl, meios::diagnostic_code::unspecified, at, message);
    }

    void log(meios::level lvl, meios::diagnostic_code code, const meios::source_location &at, const std::string &message) override
    {
        const std::string line = at.line == 0 ? "" : " at line " + std::to_string(at.line);
        m_told.push_back(std::string(meios::to_string(lvl)) + ' ' + std::string(meios::to_string(code)) + line + ": " + message);
    }

private:
    lines &m_told;
};

struct plain_sink
{
    lines &told;

    void on_robot(const meios::robot_info &) { }
    void on_material(const meios::material<double> &) { }
    void on_link(const meios::link<double> &) { }
    void on_joint(const meios::joint<double> &) { }
    void finish() { told.emplace_back("finish"); }
};

struct rooted_sink : plain_sink
{
    void on_floating_root(const meios::floating_root<double> &item) { told.push_back("root " + item.link); }
};

struct outcome
{
    lines told;
    meios::completeness claims;
};

meios::floating_root<double> root_at(const meios::transform<double> &placed)
{
    meios::floating_root<double> item{};
    item.link    = "chassis";
    item.initial = placed;
    return item;
}

template<typename Sink>
outcome adapted(const roots &items)
{
    outcome result{};
    line_log shown(result.told);
    meios::capturing_log_sink log(shown);
    Sink sink{{result.told}};
    meios::sink_adapter<Sink> adapter(sink, log);
    for(const meios::floating_root<double> &item : items)
        adapter.on_floating_root(item);
    adapter.finish();
    result.claims = meios::claims_from(log.records());
    return result;
}

template<typename Sink>
outcome replayed(const meios::model<double> &robot)
{
    outcome result{};
    line_log shown(result.told);
    meios::capturing_log_sink log(shown);
    Sink sink{{result.told}};
    meios::replay_model(robot, sink, log);
    result.claims = meios::claims_from(log.records());
    return result;
}

template<typename Sink>
void check_told(const roots &items, const lines &expected)
{
    meios::model<double> robot{};
    robot.floating_roots = items;
    for(const outcome &result : {adapted<Sink>(items), replayed<Sink>(robot)})
    {
        CHECK(result.told == expected);
        CHECK(result.claims == meios::all_claims);
    }
}

}

TEST_CASE("one floating root at the identity is told as information", "[model][sink]")
{
    check_told<plain_sink>({root_at(at_rest)}, {one_at_rest, "finish"});
    check_told<plain_sink>({root_at({{-0.0, -0.0, -0.0}, {-0.0, -0.0, -0.0}})}, {one_at_rest, "finish"});
}

TEST_CASE("one floating root off the identity in any one number is a warning", "[model][sink]")
{
    const std::array<meios::transform<double>, 6> placed{{{{0.5, 0.0, 0.0}, {0.0, 0.0, 0.0}},
                                                          {{0.0, 0.5, 0.0}, {0.0, 0.0, 0.0}},
                                                          raised,
                                                          {{0.0, 0.0, 0.0}, {0.1, 0.0, 0.0}},
                                                          {{0.0, 0.0, 0.0}, {0.0, 0.1, 0.0}},
                                                          {{0.0, 0.0, 0.0}, {0.0, 0.0, 0.1}}}};
    for(const meios::transform<double> &pose : placed)
        check_told<plain_sink>({root_at(pose)}, {one_lost, "finish"});
}

TEST_CASE("several floating roots are one warning wherever they stand", "[model][sink]")
{
    check_told<plain_sink>({root_at(at_rest), root_at(at_rest)}, {two_lost, "finish"});
    check_told<plain_sink>({root_at(at_rest), root_at(raised)}, {two_lost, "finish"});
    check_told<plain_sink>({root_at(raised), root_at(at_rest)}, {two_lost, "finish"});
}

TEST_CASE("a sink that takes floating roots gets them and no record, wherever they stand", "[model][sink]")
{
    check_told<rooted_sink>({root_at(at_rest)}, {"root chassis", "finish"});
    check_told<rooted_sink>({root_at(raised), root_at(at_rest)}, {"root chassis", "root chassis", "finish"});
}

TEST_CASE("a lost place leaves the records of the other streams at information", "[model][sink]")
{
    meios::model<double> robot{};
    robot.frames.emplace_back();
    robot.extensions.emplace_back();
    robot.floating_roots.push_back(root_at(raised));
    robot.loops.emplace_back();
    CHECK(replayed<plain_sink>(robot).told == lines{"info undelivered_data: 1 frame not delivered: the sink has no on_frame",
                                                    "info undelivered_data: 1 extension not delivered: the sink has no on_extension",
                                                    one_lost,
                                                    "info undelivered_data: 1 loop constraint not delivered: the sink has no on_loop",
                                                    "finish"});
}
