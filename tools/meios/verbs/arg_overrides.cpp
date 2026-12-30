#include "arg_overrides.h"

#include "meios/xacro/python_space.h"

#include "meios/diagnostic/level.h"

#include <map>
#include <string>
#include <vector>
#include <string_view>

namespace meios::cli
{

namespace
{

std::string_view unbound_reason(std::string_view name, std::string_view value)
{
    if(name.empty())
        return "its name is empty";
    if(value.empty())
        return "its value is empty";
    if(name.size() > 1 && name[0] == '_' && name[1] != '_')
        return "a name with one leading underscore is read as a parameter, not an argument";
    return {};
}

bool well_formed(const std::string &token, log_sink &log)
{
    if(token.find(":=") != std::string::npos)
        return true;
    log.log(level::error, "malformed argument override '" + token + "'; expected key:=value");
    return false;
}

bool bind_override(const std::string &token, std::map<std::string, std::string> &args, log_sink &log)
{
    if(!well_formed(token, log))
        return false;
    const std::string::size_type split = token.find(":=");
    const std::string_view name        = detail::python_stripped(std::string_view(token).substr(0, split));
    const std::string_view value       = detail::python_stripped(std::string_view(token).substr(split + 2));
    const std::string_view reason      = unbound_reason(name, value);
    if(reason.empty())
        args[std::string(name)] = std::string(value);
    else
        log.log(level::warn, "argument override '" + token + "' binds nothing: " + std::string(reason));
    return true;
}

}

// Stripping belongs to reading a command line, so a program's urdf_load_options::args binds the text
// it was handed as written.
bool collect_arg_overrides(const std::vector<std::string> &tokens, std::map<std::string, std::string> &args, log_sink &log)
{
    bool ok = true;
    for(const std::string &token : tokens)
        ok = bind_override(token, args, log) && ok;
    return ok;
}

void warn_of_xacro_settings(const verb_context &ctx, log_sink &log)
{
    for(const std::string &token : ctx.arg_overrides)
        if(well_formed(token, log))
            log.log(level::warn, "argument override '" + token + "' binds nothing: an SDF document declares no arguments");
    for(const std::string flag : {"--eval", "--eval-policy"})
        if(const auto given = ctx.value_flags.find(flag); given != ctx.value_flags.end() && !given->second.empty())
            log.log(level::warn, flag + " has no effect: an SDF document holds no expressions");
}

}
