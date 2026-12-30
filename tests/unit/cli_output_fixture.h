#ifndef HPP_GUARD_MEIOS_UNIT_CLI_OUTPUT_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_CLI_OUTPUT_FIXTURE_H

#include "cli_verbs_fixture.h"

#include "verbs/verbs.h"
#include "verbs/verb_frontend.h"

#include <string>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace
{

inline std::string sdf_fixture(const std::string &name)
{
    return (std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / name).string();
}

struct verb_run
{
    int code;
    std::string out;
    std::string err;
};

inline verb_run ran(const meios::cli::verb_context &ctx)
{
    cout_capture out;
    cerr_capture err;
    const int code = meios::cli::run_verb(ctx);
    return {code, out.str(), err.str()};
}

inline verb_run ran_info(const std::string &document, const std::string &format = "")
{
    meios::cli::verb_context ctx;
    ctx.id                      = "info";
    ctx.positionals             = {document};
    ctx.value_flags["--format"] = format;
    return ran(ctx);
}

inline verb_run ran_tree(const std::string &document, bool dot = false, const std::string &root = "")
{
    meios::cli::verb_context ctx;
    ctx.id                    = "tree";
    ctx.positionals           = {document};
    ctx.bool_flags["--dot"]   = dot;
    ctx.value_flags["--root"] = root;
    return ran(ctx);
}

inline std::string golden(const std::string &relative)
{
    std::ifstream in(std::filesystem::path(MEIOS_GOLDEN_DIR) / relative, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}

#endif
