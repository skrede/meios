#include "meios/sdf/sdf_table.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>
#include <initializer_list>

using namespace meios::detail;

namespace
{

using path = std::initializer_list<std::string_view>;

const sdf_child &child_at(path names)
{
    const sdf_element *parent = &sdf_root();
    const sdf_child *found    = nullptr;
    for(const std::string_view name : names)
    {
        INFO("looking for " << name);
        found = find_sdf_child(*parent, name);
        REQUIRE(found != nullptr);
        parent = &sdf_element_of(*found);
    }
    REQUIRE(found != nullptr);
    return *found;
}

const sdf_element &element_at(path names)
{
    return sdf_element_of(child_at(names));
}

std::vector<std::string_view> names_below(const sdf_element &element)
{
    std::vector<std::string_view> names;
    for(const sdf_child &child : sdf_children_of(element))
        names.push_back(child.name);
    return names;
}

bool writes(const sdf_element &element, sdf_kind kind, std::string_view fallback)
{
    return element.kind == kind && element.fallback == fallback;
}

const sdf_attribute &attribute_at(const sdf_element &element, std::string_view name)
{
    const sdf_attribute *found = find_sdf_attribute(element, name);
    REQUIRE(found != nullptr);
    return *found;
}

}

TEST_CASE("the root holds worlds and at most one model, actor and light")
{
    CHECK(names_below(sdf_root()) == std::vector<std::string_view>{"world", "model", "actor", "light"});
    CHECK(child_at({"world"}).occurs == sdf_occurs::any);
    CHECK(child_at({"model"}).occurs == sdf_occurs::optional);
    CHECK(child_at({"actor"}).occurs == sdf_occurs::optional);
    CHECK(child_at({"light"}).occurs == sdf_occurs::optional);
    CHECK(attribute_at(sdf_root(), "version").required);
}

TEST_CASE("one name under two parents is two elements")
{
    const sdf_element &friction = element_at({"model", "link", "collision", "surface", "friction", "ode"});
    const sdf_element &contact  = element_at({"model", "link", "collision", "surface", "contact", "ode"});
    CHECK(&friction != &contact);
    CHECK(names_below(friction) == std::vector<std::string_view>{"mu", "mu2", "fdir1", "slip1", "slip2"});
    CHECK(names_below(contact) == std::vector<std::string_view>{"soft_cfm", "soft_erp", "kp", "kd", "max_vel", "min_depth"});
    CHECK(find_sdf_child(element_at({"model", "link", "collision"}), "ode") == nullptr);
}

TEST_CASE("an element whose content is never read is known and has no children")
{
    CHECK_FALSE(sdf_children_of(element_at({"model"})).empty());
    CHECK(sdf_children_of(element_at({"model", "model"})).empty());
    CHECK(sdf_children_of(element_at({"world"})).empty());
    CHECK(sdf_children_of(element_at({"actor"})).empty());
    CHECK(sdf_children_of(element_at({"model", "gripper"})).empty());
    for(const sdf_child &child : sdf_children())
        if(child.name == "model_state")
            CHECK(sdf_children_of(sdf_element_of(child)).empty());
}

TEST_CASE("how often a child may stand is the word of the place that holds it")
{
    CHECK(child_at({"model", "link"}).occurs == sdf_occurs::any);
    CHECK(child_at({"model", "link", "sensor"}).occurs == sdf_occurs::any);
    CHECK(child_at({"model", "link", "visual"}).occurs == sdf_occurs::any);
    CHECK(child_at({"model", "link", "collision"}).occurs == sdf_occurs::any);
    CHECK(child_at({"model", "link", "inertial"}).occurs == sdf_occurs::optional);
    CHECK(child_at({"model", "link", "pose"}).occurs == sdf_occurs::optional);
    CHECK(child_at({"model", "link", "visual", "geometry"}).occurs == sdf_occurs::required);
    CHECK(child_at({"model", "link", "visual", "geometry", "box", "size"}).occurs == sdf_occurs::required);
    CHECK(child_at({"model", "link", "sensor", "camera", "optical_frame_id"}).occurs == sdf_occurs::retired);
}

TEST_CASE("a child carries the name of its element and not of the file that defines it")
{
    const sdf_element &sensor = element_at({"model", "link", "sensor"});
    CHECK(find_sdf_child(sensor, "rfidtag") != nullptr);
    CHECK(find_sdf_child(sensor, "rfid") != nullptr);
    CHECK(find_sdf_child(sensor, "force_torque") != nullptr);
    CHECK(find_sdf_child(sensor, "forcetorque") == nullptr);
    CHECK(find_sdf_child(element_at({"model", "link", "visual", "geometry"}), "box_shape") == nullptr);
}

TEST_CASE("an element answers its kind and default")
{
    CHECK(writes(element_at({"model", "static"}), sdf_kind::truth, "false"));
    CHECK(writes(element_at({"model", "link", "gravity"}), sdf_kind::truth, "true"));
    CHECK(writes(element_at({"model", "link", "visual", "material", "diffuse"}), sdf_kind::numbers, "0 0 0 1"));
    CHECK(writes(element_at({"model", "link", "visual", "geometry", "mesh", "uri"}), sdf_kind::text, "__default__"));
    CHECK(writes(element_at({"model", "link", "velocity_decay"}), sdf_kind::none, ""));
}

TEST_CASE("an attribute answers its kind, its default and whether it has to be written")
{
    const sdf_attribute &automatic = attribute_at(element_at({"model", "link", "inertial"}), "auto");
    CHECK(automatic.kind == sdf_kind::truth);
    CHECK(automatic.fallback == "false");
    CHECK_FALSE(automatic.required);
    CHECK(attribute_at(element_at({"model", "link", "sensor"}), "type").required);
    CHECK_FALSE(attribute_at(element_at({"model", "frame"}), "attached_to").required);
}

TEST_CASE("only a plugin holds what its author likes")
{
    CHECK(element_at({"model", "plugin"}).open);
    const sdf_element &parameters = element_at({"model", "link", "inertial", "auto_inertia_params"});
    CHECK_FALSE(parameters.open);
    CHECK(sdf_children_of(parameters).empty());
    CHECK(std::ranges::count(sdf_elements(), true, &sdf_element::open) == 1);
}

TEST_CASE("nothing is found where nothing stands")
{
    const sdf_element &mass = element_at({"model", "link", "inertial", "mass"});
    CHECK(sdf_children_of(mass).empty());
    CHECK(sdf_attributes_of(mass).empty());
    CHECK(find_sdf_child(mass, "mass") == nullptr);
    CHECK(find_sdf_attribute(mass, "name") == nullptr);
    for(const sdf_element &element : sdf_elements())
    {
        CHECK(find_sdf_child(element, "") == nullptr);
        CHECK(find_sdf_attribute(element, "") == nullptr);
    }
}

TEST_CASE("every range and index of the table lies inside it")
{
    CHECK(sdf_elements().size() == 507);
    CHECK(sdf_children().size() == 554);
    CHECK(sdf_attributes().size() == 48);
    for(const sdf_element &element : sdf_elements())
    {
        CHECK(std::size_t{element.first_child} + element.child_count <= sdf_children().size());
        CHECK(std::size_t{element.first_attribute} + element.attribute_count <= sdf_attributes().size());
    }
    std::set<std::uint16_t> reached;
    for(const sdf_child &child : sdf_children())
    {
        CHECK(child.element < sdf_elements().size());
        reached.insert(child.element);
    }
    CHECK(reached.size() == sdf_elements().size() - 1);
    CHECK_FALSE(reached.contains(0));
}

TEST_CASE("following children from the root ends")
{
    std::set<std::uint16_t> level{0};
    std::size_t depth = 0;
    for(; !level.empty() && depth <= 32; ++depth)
    {
        std::set<std::uint16_t> below;
        for(const std::uint16_t index : level)
            for(const sdf_child &child : sdf_children_of(sdf_elements()[index]))
                below.insert(child.element);
        level = below;
    }
    CHECK(depth <= 32);
}
