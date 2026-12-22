#include <meios/records/extension.h>
#include <meios/records/authored_pose.h>
#include <meios/records/loop_constraint.h>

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
