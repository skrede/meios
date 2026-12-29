#ifndef HPP_GUARD_MEIOS_UNIT_SDF_INSTRUCTION_DOCUMENTS_H
#define HPP_GUARD_MEIOS_UNIT_SDF_INSTRUCTION_DOCUMENTS_H

#include "sdf_fixture.h"

#include <string>
#include <vector>

namespace
{

const std::string inertia     = "<inertia><ixx>1</ixx><ixy>0.1</ixy><ixz>0.2</ixz><iyy>1.5</iyy><iyz>0.3</iyz><izz>2</izz></inertia>";
const std::string mesh_visual = "<visual name=\"shell\"><pose>0 0 0 0 0 0</pose><geometry><mesh><uri>a.stl</uri><scale>1 2 3</scale></mesh></geometry>"
                                "<material><ambient>1 0 0 1</ambient><diffuse>0.1 0.2 0.3 0.4</diffuse></material></visual>";
const std::string friction    = "<ode><mu>0.9</mu><mu2>0.8</mu2><fdir1>1 0 0</fdir1><slip1>0.1</slip1><slip2>0.2</slip2></ode>"
                                "<bullet><friction>0.4</friction><friction2>0.3</friction2><fdir1>0 1 0</fdir1><rolling_friction>0.05</rolling_friction></bullet>";

// Every element the reader looks up by its name, beside a shape without a record and trees that are delivered.
const std::string everything =
        in_sdf("<light name=\"lamp\" type=\"point\"/><model name=\"arm\"><static>false</static><self_collide>true</self_collide><pose/>\n<link name=\"base\"><kinematic>0</kinematic>"
               "<gravity>true</gravity><pose/><inertial><pose/><mass>2</mass>" +
               inertia + "</inertial>\n" + mesh_visual + "<visual name=\"lid\"><geometry><sphere><radius>3</radius></sphere></geometry></visual>" +
               "<visual name=\"cap\"><geometry><capsule><radius>1</radius></capsule></geometry></visual>\n<collision name=\"hull\"><pose/>" + whole_geometry + "<surface><friction>" +
               friction + "</friction></surface></collision><collision name=\"knob\"><geometry><cylinder><radius>1</radius><length>2</length></cylinder></geometry></collision>\n" +
               "<sensor name=\"eye\" type=\"multicamera\"><camera name=\"left\"><image><width>4</width></image></camera><camera name=\"right\"/></sensor><plugin name=\"p\"/>" +
               "<sim:tag a=\"1\"><mass>1</mass></sim:tag><gravty/></link></model>");

const std::string placed_off = "<pose>1 2 3 0 0 0</pose>";
const std::string frame_off  = "<pose relative_to=\"tip\">0 0 0 0 0 0</pose>";

// Measured in another link, a link and a visual.
const std::string chained = in_model("<link name=\"base\">" + frame_off + "<visual name=\"v\"><pose relative_to=\"tip\">1 2 3 0 0 0</pose>" + whole_geometry +
                                     "</visual></link><link name=\"tip\">" + placed_off + "</link>");

// A visual measured in a frame, which is attached to one link and measured in the other.
const std::string framed = in_model("<link name=\"base\"><visual name=\"v\"><pose relative_to=\"tool\"/>" + whole_geometry +
                                    "</visual></link><frame name=\"tool\" attached_to=\"tip\"><pose relative_to=\"base\">1 2 3 0 0 0</pose></frame><link name=\"tip\"/>");

// A joint whose child is a frame, measured in the other link, with a sensor and an axis it has no use for.
const std::string jointed = in_model("<link name=\"base\"/><link name=\"tip\">" + placed_off + "</link><frame name=\"tool\" attached_to=\"tip\"/><joint name=\"elbow\" type=\"ball\">" +
                                     "<pose relative_to=\"base\">1 0 0 0 0 0</pose><parent>base</parent><child>tool</child>" +
                                     "<sensor name=\"ft\" type=\"force_torque\"/><axis><xyz>1 0 0</xyz></axis></joint>");

// A joint that moves, with every value of an axis, measured in the other link.
const std::string moving =
        in_model("<link name=\"base\"/><link name=\"tip\">" + placed_off + "</link><joint name=\"elbow\" type=\"revolute\"><parent>base</parent><child>tip</child>" +
                 "<axis><xyz expressed_in=\"base\">0 3 4</xyz><limit><lower>-1</lower><upper>inf</upper><effort>-1</effort><velocity>2</velocity></limit>" +
                 "<dynamics><damping>1</damping><friction>2</friction><spring_stiffness>3</spring_stiffness><spring_reference>4</spring_reference></dynamics></axis>" +
                 "<axis2><xyz>1 0 0</xyz></axis2></joint>");

// A joint that follows the one after it, with every value of a mimic.
const std::string coupled =
        in_model("<link name=\"base\"/><link name=\"left\"/><link name=\"right\"/><joint name=\"tail\" type=\"prismatic\"><parent>base</parent><child>left</child>"
                 "<axis><xyz>0 1 0</xyz><mimic joint=\"lead\" axis=\"axis\"><multiplier>2</multiplier><offset>3</offset><reference>4</reference></mimic></axis></joint>"
                 "<joint name=\"lead\" type=\"prismatic\"><parent>base</parent><child>right</child><axis><xyz>0 1 0</xyz></axis></joint>");

inline std::vector<std::string> documents()
{
    std::vector<std::string> all = {everything,
                                    chained,
                                    framed,
                                    jointed,
                                    moving,
                                    coupled,
                                    in_model("<link name=\"base\"/><joint name=\"elbow\" type=\"fixed\"/>"),
                                    in_model(""),
                                    in_link("<inertial>" + inertia + "</inertial>"),
                                    in_link("<visual name=\"v\"><geometry/></visual>"),
                                    in_link("<visual name=\"v\"/>")};
    for(const std::string &pose : {placed_off, frame_off})
        for(const std::string &text : {in_model(pose + "<link name=\"base\"/>"), in_link(pose), in_link("<inertial>" + pose + "<mass>2</mass>" + inertia + "</inertial>"),
                                       in_link("<visual name=\"v\">" + pose + whole_geometry + "</visual>"), in_link("<collision name=\"c\">" + pose + whole_geometry + "</collision>")})
            all.push_back(text);
    return all;
}

}

#endif
