#include "verbs.h"
#include "validate.h"

#include "meios/diagnostic/level.h"

#include <map>
#include <string>
#include <cstddef>
#include <ostream>

namespace meios::cli
{

namespace
{

// The lower codes are the classes of a report.
constexpr int usage_fault = 64;

}

int run_validate(const verb_context &ctx, verb_io &io)
{
    const auto format  = ctx.value_flags.find("--format");
    const bool as_json = format != ctx.value_flags.end() && format->second == "json";
    if(format != ctx.value_flags.end() && !as_json && !format->second.empty() && format->second != "text")
    {
        io.log.log(level::error, "unknown --format value: " + format->second);
        return usage_fault;
    }
    const std::vector<std::filesystem::path> roots = to_paths(ctx.package_paths);
    const validation_report report = classify(positional(ctx, 0), roots);

    io.out << (as_json ? format_json(report) : format_text(report));
    return exit_code(report);
}

}
