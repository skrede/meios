#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_EQUIVALENCE_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_EQUIVALENCE_FIXTURE_H

#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_origin_fixture.h"

#include <string>
#include <vector>

// Two packages that use one another by an include, a find, a pattern, a YAML file, a relative path and a package://.
namespace zip_equivalence_fixture
{

using include_tree::robot;
using include_tree::include;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;

// What a source host makes of a repository: one folder, named after a commit, around everything.
inline const std::string top = "robots-1a2b/";

#ifdef MEIOS_HAS_YAML
inline const std::string limits = "<xacro:property name=\"limits\" value=\"${xacro.load_yaml('$(find arm)/config/limits.yaml')}\"/>";
inline const std::string upper  = "${limits['upper']}";
#else
inline const std::string limits;
inline const std::string upper = "1.5";
#endif

inline const std::string described = "<robot name=\"r\" version=\"1.0\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\" xmlns:sim=\"urn:sim\" sim:kind=\"arm\">\n" + limits +
        include("$(find arm)/urdf/base.xacro") + include("package://hand/urdf/palm.xacro") + include("fingers/*.xacro") +
        "\n<material name=\"wood\"><color rgba=\"0.1 0.2 0.3 1\"/><texture filename=\"package://arm/materials/wood.png\"/></material>\n"
        "<sim:world file=\"$(find arm)/worlds/table.world\"><sim:light tag=\"x\">$(find hand)/lights</sim:light></sim:world>\n"
        "<joint name=\"turn\" type=\"revolute\"><origin xyz=\"0.1 0 ${1/3}\" rpy=\"0 0.5 0\"/><parent link=\"base\"/><child link=\"palm\"/><axis xyz=\"0 0 1\"/><limit lower=\"-1\" "
        "upper=\"" +
        upper + "\" effort=\"5\" velocity=\"2\"/><dynamics damping=\"0.7\"/><sim:motor gear=\"3\"/></joint>" + joined_to("palm", "a") + joined_to("palm", "b") + "</robot>";

inline const std::string base =
        "<link name=\"base\"><inertial><origin xyz=\"0 0 0.1\"/><mass value=\"2.5\"/><inertia ixx=\"1\" ixy=\"0\" ixz=\"0\" iyy=\"2\" iyz=\"0\" izz=\"3\"/></inertial>"
        "<visual><origin xyz=\"1 2 3\" rpy=\"0.1 0.2 0.3\"/><geometry><mesh filename=\"../meshes/base.stl\" scale=\"0.5 0.5 0.5\"/></geometry><material name=\"wood\"/></visual>"
        "<collision><geometry><cylinder radius=\"0.1\" length=\"0.4\"/></geometry></collision></link>";

inline const std::vector<zip_source_fixture::entry> description{{top + "README.md", "read"},
                                                                {top + "arm/package.xml", "<package><name>arm</name></package>"},
                                                                {top + "arm/urdf/arm.xacro", described},
                                                                {top + "arm/urdf/base.xacro", robot(base)},
                                                                {top + "arm/urdf/fingers/b.xacro", robot(link_of("b", "<box size=\"1 2 3\"/>"))},
                                                                {top + "arm/urdf/fingers/a.xacro", robot(link_of("a", mesh("package://hand/meshes/none.stl")))},
                                                                {top + "arm/config/limits.yaml", "upper: 1.5\n"},
                                                                {top + "arm/materials/wood.png", "wood"},
                                                                {top + "arm/meshes/base.stl", "base mesh"},
                                                                {top + "hand/package.xml", "<package><name>hand</name></package>"},
                                                                {top + "hand/urdf/palm.xacro", robot(link_of("palm", mesh("$(find hand)/meshes/palm.stl")))},
                                                                {top + "hand/meshes/palm.stl", "palm mesh"}};

}

#endif
