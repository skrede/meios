#ifndef HPP_GUARD_MEIOS_XACRO_LINK_POLICY_H
#define HPP_GUARD_MEIOS_XACRO_LINK_POLICY_H

namespace meios
{

// How far a link out of the admitting directories is followed: contained follows none; follow follows each such link, keeps a parent step
// taken after one inside that link's target, and refuses a spelling that passes a link whose target is the directory it is spelled in or an
// ancestor of it, wherever it is passed; any takes such a step at the target's parent, so a description can name any file the process can open.
enum class link_policy
{
    contained,
    follow,
    any,
};

}

#endif
