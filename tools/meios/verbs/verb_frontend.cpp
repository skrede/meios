#include "verb_frontend.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>
#include <iostream>
#include <filesystem>
#include <system_error>

namespace meios::cli
{

verb_frontend::verb_frontend(log_sink &console, std::ostream &result)
        : m_errors(0)
        , m_log(console, m_errors)
        , m_result(result)
        , m_buffer()
        , m_io{m_log, m_errors, m_buffer}
{
}

verb_io &verb_frontend::io()
{
    return m_io;
}

int verb_frontend::finish(int code)
{
    if(m_errors > 0)
        return code == 0 ? 1 : code;
    m_result << m_buffer.str();
    m_result.flush();
    if(!m_result)
    {
        m_log.log(level::error, "could not write the result to standard output");
        return code == 0 ? 1 : code;
    }
    return code;
}

namespace
{

// A source finds nothing below a file and says so of no reference, so a zip archive named here would be passed over in silence.
void warn_of_files(const std::vector<std::string> &package_paths, log_sink &log)
{
    for(const std::string &path : package_paths)
    {
        std::error_code fault;
        const std::filesystem::file_status found = std::filesystem::status(path, fault);
        if(std::filesystem::exists(found) && !std::filesystem::is_directory(found))
            log.log(level::warn, "--package-path '" + path + "' is not a directory, so no package is found in it; the command line opens no zip archive");
    }
}

}

int dispatch(const verb_context &ctx, verb_io &io)
{
    if(ctx.id == "flatten")    return run_flatten(ctx, io);
    if(ctx.id == "bundle")     return run_bundle(ctx, io);
    if(ctx.id == "deps")       return run_deps(ctx, io);
    if(ctx.id == "info")       return run_info(ctx, io);
    if(ctx.id == "resolve")    return run_resolve(ctx, io);
    if(ctx.id == "validate")   return run_validate(ctx, io);
    if(ctx.id == "tree")       return run_tree(ctx, io);
    if(ctx.id == "args")       return run_args(ctx, io);
    if(ctx.id == "completion") return run_completion(ctx, io);
    io.log.log(level::error, "verb not yet implemented: " + ctx.id);
    return 2;
}

int run_verb(const verb_context &ctx)
{
    log_sink_s console(std::cerr);
    verb_frontend front(console, std::cout);
    warn_of_files(ctx.package_paths, front.io().log);
    return front.finish(dispatch(ctx, front.io()));
}

}
