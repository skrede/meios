#ifndef HPP_GUARD_MEIOS_UNIT_SDF_MIMIC_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_MIMIC_FIXTURE_H

#include "sdf_axis_fixture.h"

#include <string>

namespace
{

inline std::string joint(const std::string &name, const std::string &in_its_axis, const std::string &type = "prismatic")
{
    return "<joint name=\"" + name + "\" type=\"" + type + "\"><parent>base</parent><child>on_" + name + "</child><axis><xyz>0 1 0</xyz>" + in_its_axis + "</axis></joint>";
}

inline std::string following(const std::string &leader, const std::string &body = {})
{
    return "<mimic joint=\"" + leader + "\">" + body + "</mimic>";
}

// A joint named lead, tail or tip has a link for its child here.
inline std::string hand(const std::string &joints)
{
    return in_model("<link name=\"base\"/><link name=\"on_lead\"/><link name=\"on_tail\"/><link name=\"on_tip\"/>" + joints);
}

inline std::string pair_with(const std::string &mimic)
{
    return hand(joint("lead", "") + joint("tail", mimic));
}

}

#endif
