#include "source_lookup_fixture.h"
#include "meios/urdf/asset_uri.h"

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/urdf/parse_context.h>

#include <meios/xacro/core_evaluator.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <system_error>

namespace
{
using acquisition_test::answer;
using acquisition_test::real_path;
using acquisition_test::loop_root;
using acquisition_test::make_tree;
using acquisition_test::record;
using acquisition_test::recorder;
using acquisition_test::seed;
using acquisition_test::typed_source;

// A root spelled through a looping link; false when this host reduces its parent step before consulting the link, as Windows does.
bool unresolvable(const std::filesystem::path &root)
{
    std::error_code error;
    static_cast<void>(std::filesystem::weakly_canonical(root, error));
    return static_cast<bool>(error);
}

class resolution
{
public:
    resolution(std::vector<std::filesystem::path> roots, std::filesystem::path document)
            : m_records()
            , m_log{recorder{m_records}}
            , m_sources()
            , m_eval()
            , m_ctx{m_sources,
                    m_eval,
                    m_log,
                    meios::missing_asset::skip,
                    meios::topology_policy::fail,
                    meios::material_policy::warn,
                    meios::strictness::fail,
                    std::move(document),
                    meios::completeness::none,
                    std::move(roots)}
    {
    }

    meios::source_stack &sources()
    {
        return m_sources;
    }

    const std::vector<record> &records() const
    {
        return m_records;
    }

    std::optional<std::string> resolve(const std::string &uri)
    {
        return meios::detail::resolve_asset_uri(uri, m_ctx, {});
    }

private:
    std::vector<record> m_records;
    meios::log_sink_f<recorder> m_log;
    meios::source_stack m_sources;
    meios::core_evaluator m_eval;
    meios::parse_context m_ctx;
};

}

TEST_CASE("the asset terminal emits one structured record after native exhaustion", "[io][lookup]")
{
    resolution env{{}, "robot.urdf"};
    env.sources().push_back(meios::source_handle{typed_source{answer::failed, "", 23}});
    REQUIRE_FALSE(env.resolve("package://pkg/mesh.stl").has_value());
    REQUIRE(env.records().size() == 1);
    REQUIRE(env.records().front().code == meios::diagnostic_code::unresolved_asset);
    REQUIRE(env.records().front().cause->operation == meios::operation_kind::canonicalize);
    REQUIRE(env.records().front().cause->native == std::error_code{23, acquisition_test::lookup_error_category});
}

TEST_CASE("direct asset roots pass over an absent root or file quietly and recover past a root that fails", "[io][lookup]")
{
    const meios::scratch_dir tree    = make_tree();
    const std::filesystem::path loop = loop_root(tree.path());
    seed(tree.path() / "meshes" / "x.stl");
    const std::filesystem::path mesh = real_path(tree.path() / "meshes" / "x.stl");
    resolution missed{{tree.path() / "no-such-root", tree.path()}, {}};
    resolution recovered{{loop, tree.path()}, {}};
    resolution vanished{{tree.path()}, {}};

    REQUIRE(missed.resolve(mesh.string()) == std::optional{mesh.string()});
    REQUIRE(recovered.resolve(mesh.string()) == std::optional{mesh.string()});
    REQUIRE((missed.records().empty() && recovered.records().empty()));
    REQUIRE_FALSE(vanished.resolve((tree.path() / "meshes" / "gone.stl").string()).has_value());
    REQUIRE(vanished.records().empty());
}

TEST_CASE("a mesh outside every direct asset root escapes with no cause even when a root fails", "[io][lookup]")
{
    const meios::scratch_dir tree    = make_tree();
    const std::filesystem::path loop = loop_root(tree.path());
    seed(tree.path() / "meshes" / "x.stl");
    const std::filesystem::path mesh = real_path(tree.path() / "meshes" / "x.stl");
    resolution escaped{{}, {}};
    resolution terminal{{loop}, {}};

    REQUIRE_FALSE(escaped.resolve(mesh.string()).has_value());
    REQUIRE(escaped.records().size() == 1);
    REQUIRE(escaped.records().front().code == meios::diagnostic_code::uncontained_asset);
    REQUIRE_FALSE(escaped.records().front().cause.has_value());
    REQUIRE(meios::detail::try_contained_under({}, {}).has_value());
    REQUIRE_FALSE(terminal.resolve(mesh.string()).has_value());
    REQUIRE((terminal.records().size() == 1 && terminal.records().front().code == meios::diagnostic_code::uncontained_asset && !terminal.records().front().cause));
}

TEST_CASE("a direct asset root that cannot be resolved is the reported cause for a mesh beneath its spelling", "[io][lookup]")
{
    const meios::scratch_dir tree    = make_tree();
    const std::filesystem::path loop = loop_root(tree.path());
    const std::filesystem::path root = real_path(tree.path()) / "loop" / "..";
    if(!unresolvable(root))
        SKIP("this host resolves the parent step before the link, so the root is the directory itself");
    seed(tree.path() / "meshes" / "x.stl");
    const std::filesystem::path mesh                  = real_path(tree.path() / "meshes" / "x.stl");
    const meios::detail::contained_path_result direct = meios::detail::try_contained_under(loop, mesh);
    REQUIRE_FALSE(direct.has_value());
    resolution beneath{{root}, {}};

    REQUIRE_FALSE(beneath.resolve(mesh.string()).has_value());
    REQUIRE((beneath.records().size() == 1 && beneath.records().front().code == meios::diagnostic_code::unresolved_asset));
    REQUIRE((beneath.records().front().cause->operation == direct.error().operation && beneath.records().front().cause->native == direct.error().native));
}
