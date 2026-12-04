#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_FAILURE_KIND_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_FAILURE_KIND_H

namespace meios
{

// Only unsupported, a construct a fuller backend could evaluate, may be softened by a lenient eval_policy; error,
// refused and exhausted are terminal under every policy.
enum class eval_failure_kind
{
    none,
    unsupported,
    error,
    refused,
    exhausted,
};

}

#endif
