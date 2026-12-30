#include "verbs.h"

#include "meios/urdf/load.h"

#include "meios/xacro/eval_policy.h"
#include "meios/xacro/evaluator_handle.h"

#ifdef MEIOS_CLI_HAS_EVAL_PYTHON
    #include "meios/eval/python_evaluator.h"
#endif

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"

#include <memory>

namespace meios::cli
{

bool ros_linked()
{
#ifdef MEIOS_CLI_HAS_ROS
    return true;
#else
    return false;
#endif
}

bool eval_python_linked()
{
#ifdef MEIOS_CLI_HAS_EVAL_PYTHON
    return true;
#else
    return false;
#endif
}

eval_policy eval_policy_of(const verb_context &ctx)
{
    const auto policy = ctx.value_flags.find("--eval-policy");
    if(policy == ctx.value_flags.end())
        return eval_policy::fail;
    if(policy->second == "warn")
        return eval_policy::warn;
    if(policy->second == "skip")
        return eval_policy::skip;
    return eval_policy::fail;
}

// A --eval python request with the backend unlinked fails loudly rather than downgrading to the core evaluator.
bool select_backend(const verb_context &ctx, urdf_load_options &opts, log_sink &log)
{
    const auto eval = ctx.value_flags.find("--eval");
    if(eval == ctx.value_flags.end() || eval->second != "python")
        return true;
    if(!eval_python_linked())
    {
        log.log(level::error,
                "the python evaluator backend is not built into this binary; "
                "rebuild with the eval-python enrichment to use --eval python");
        return false;
    }
    (void)opts;
#ifdef MEIOS_CLI_HAS_EVAL_PYTHON
    opts.backend = std::make_shared<evaluator_handle>(python_evaluator{});
#endif
    return true;
}

}
