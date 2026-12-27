#include "record_locations.h"
#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"

#include "meios/urdf/showing_record_sink.h"

#include <meios/io/source_stack.h>

#include <meios/sink/erased_sink.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/source_location.h>

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <cstddef>
#include <variant>

namespace
{

// Each location stands at a line of its own, so none can be mapped in another's place.
struct numbered
{
    std::string file;
    int line;

    meios::source_location next()
    {
        return {file, ++line, 0};
    }

    meios::authored_pose<> pose()
    {
        meios::authored_pose<> pose{};
        pose.loc = next();
        return pose;
    }

    meios::extension_attribute attribute()
    {
        return {"urn:sim", "a", file, next()};
    }

    meios::extension_node node()
    {
        return {"urn:sim", "n", {attribute()}, {}, file, next()};
    }
};

meios::link<> full_link(numbered &at)
{
    meios::link<> link{};
    link.name                               = "base";
    link.origin_loc                         = at.next();
    link.authored                           = at.pose();
    link.body                               = meios::inertial<>{};
    link.body->authored                     = at.pose();
    link.visuals.emplace_back().authored    = at.pose();
    link.visuals.back().geom.shape          = meios::mesh<>{at.file, {}, at.file};
    link.collisions.emplace_back().authored = at.pose();
    return link;
}

meios::extension full_extension(numbered &at)
{
    meios::extension item{};
    item.loc        = at.next();
    item.attributes = {at.attribute()};
    item.children   = {at.node(), at.node()};
    item.children.front().children.push_back(at.node());
    return item;
}

template<typename Record>
Record placed(numbered &at)
{
    Record record{};
    record.origin_loc = at.next();
    record.authored   = at.pose();
    return record;
}

// The members a location can stand in, each filled at least once by the records above.
const std::set<std::string> members{"link origin_loc",
                                    "link authored",
                                    "inertial authored",
                                    "visual authored",
                                    "collision authored",
                                    "joint origin_loc",
                                    "joint authored",
                                    "extension",
                                    "extension child",
                                    "extension attribute",
                                    "extension child child",
                                    "extension child attribute",
                                    "extension child child attribute",
                                    "frame origin_loc",
                                    "frame authored",
                                    "floating root origin_loc",
                                    "floating root authored"};

}

TEST_CASE("every location of a delivered record names the entry, and the path of a mesh stays a path", "[io][unpacked]")
{
    const include_tree::tree held;
    const meios::source_stack sources{unpacked_layer_fixture::layer(held, {})};
    const std::string file = (unpacked_layer_fixture::unpacked_root(held) / "arm" / "urdf" / "a.sdf").string();
    numbered at{file, 0};

    meios::log_sink silent;
    record_locations::complete_sink kept;
    meios::sink_adapter<record_locations::complete_sink> adapter{kept, silent};
    meios::detail::showing_record_sink showing(sources, adapter);
    showing.on_link(full_link(at));
    showing.on_joint(placed<meios::joint<>>(at));
    showing.on_extension(full_extension(at));
    showing.on_frame(placed<meios::frame<>>(at));
    showing.on_floating_root(placed<meios::floating_root<>>(at));

    std::set<std::string> found;
    std::set<int> lines;
    for(const record_locations::named_location &each : record_locations::located(kept.kept))
    {
        CAPTURE(each.member);
        CHECK(each.at.file.generic_string() == "crate!/arm/urdf/a.sdf");
        found.insert(each.member);
        lines.insert(each.at.line);
    }
    CHECK(found == members);
    CHECK(lines.size() == static_cast<std::size_t>(at.line));
    CHECK(std::get<meios::mesh<>>(kept.kept.links.front().visuals.front().geom.shape).resolved_path == file);
    CHECK(kept.kept.extensions.front().children.front().text == file);
}
