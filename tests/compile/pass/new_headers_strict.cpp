#include <meios/sdf.h>

#include <meios/sdf/load.h>
#include <meios/sdf/load_into.h>
#include <meios/sdf/sdf_reader.h>
#include <meios/sdf/sdf_context.h>
#include <meios/sdf/plugin_policy.h>
#include <meios/sdf/sdf_load_options.h>

#include <meios/load/load_result.h>
#include <meios/load/common_load_options.h>

#include <meios/io/source_stack.h>

#include <meios/sink/erased_sink.h>
#include <meios/sink/replay_model.h>
#include <meios/sink/world_recorder.h>
#include <meios/sink/sink_capabilities.h>

#include <meios/sink/detail/undelivered.h>

#include <meios/records/frame.h>
#include <meios/records/surface.h>
#include <meios/records/extension.h>
#include <meios/records/authored_pose.h>
#include <meios/records/floating_root.h>
#include <meios/records/loop_constraint.h>

#include <meios/diagnostic/strictness.h>

meios::extension strict_extension()
{
    meios::extension_node child{};
    child.ns = "https://example.org/bb8";
    child.local = "motor";
    child.text = "42";

    meios::extension ext{};
    ext.kind = meios::extension_kind::element;
    ext.ns = child.ns;
    ext.local = "drive";
    ext.children.push_back(child);
    ext.anchor.owner = meios::extension_owner::link;
    ext.anchor.name = "wheel";
    return ext;
}

meios::loop_constraint<double> strict_hinge()
{
    meios::loop_constraint<double> hinge{};
    hinge.parent = "crank";
    hinge.child = "rocker";
    hinge.joint = "coupler_pin";
    hinge.kind = meios::loop_kind::hinge;
    hinge.axis.z = 1.0;
    hinge.child_offset.translation.x = 0.5;
    return hinge;
}

meios::authored_pose<double> strict_authored_pose()
{
    meios::quaternion<double> turn{};
    turn.w = 1.0;

    meios::authored_pose<double> pose{};
    pose.relative_to = "base";
    pose.translation.z = 0.25;
    pose.rotation = turn;
    pose.degrees = false;
    pose.loc.line = 7;
    return pose;
}

meios::surface<double> strict_surface()
{
    meios::ode_friction<double> ode{};
    ode.mu = 0.5;
    ode.fdir1 = meios::vector3<double>{};

    meios::bullet_friction<double> bullet{};
    bullet.rolling_friction = 0.02;

    meios::surface<double> surf{};
    surf.ode = ode;
    surf.bullet = bullet;
    return surf;
}

meios::frame<double> strict_frame()
{
    meios::frame<double> mount{};
    mount.name = "camera_mount";
    mount.kind = meios::frame_kind::explicit_frame;
    mount.body = "base";
    mount.offset.translation.x = 0.1;
    return mount;
}

meios::floating_root<double> strict_floating_root()
{
    meios::floating_root<double> root{};
    root.link = "chassis";
    root.initial.translation.z = 0.5;
    return root;
}

meios::detail::undelivered_count strict_undelivered_count()
{
    meios::detail::undelivered_count count{};
    count.loops = 3;
    return count;
}

meios::load_summary strict_load_summary()
{
    meios::load_result loaded{};
    loaded.claims = meios::completeness::none;

    meios::load_summary summary{};
    summary.claims = loaded.claims;
    return summary;
}

meios::common_load_options strict_common_load_options()
{
    meios::common_load_options opts;
    opts.on_missing = meios::missing_asset::warn;
    return opts;
}

void strict_replay()
{
    meios::log_sink quiet;
    meios::world_recorder recorder(quiet, meios::topology_policy::fail);
    meios::replay_model(meios::model<double>{}, recorder, quiet);
}

void strict_sdf_parse()
{
    meios::log_sink quiet;
    meios::source_stack sources;
    meios::sdf_context context{sources, quiet, meios::missing_asset::warn, meios::plugin_policy::drop, meios::strictness::fail, "arm.sdf", meios::completeness::none, {}};
    meios::world_recorder recorder(quiet, meios::topology_policy::warn);
    meios::basic_parser<meios::sdf_reader> parser(context);
    parser.parse("<sdf version=\"1.12\"/>", recorder);
}

meios::load_summary strict_sdf_load()
{
    meios::sdf_load_options opts;
    opts.plugins = meios::plugin_policy::drop;

    meios::log_sink quiet;
    meios::world_recorder recorder(quiet, meios::topology_policy::skip);
    static_cast<void>(meios::load_sdf("arm.sdf", opts, quiet));
    return meios::load_sdf_into("arm.sdf", opts, recorder, quiet);
}
