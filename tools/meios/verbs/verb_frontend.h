#ifndef HPP_GUARD_MEIOS_CLI_VERB_FRONTEND_H
#define HPP_GUARD_MEIOS_CLI_VERB_FRONTEND_H

#include "verbs.h"
#include "verb_io.h"

#include "meios/diagnostic/log_sink.h"

#include <cstddef>
#include <ostream>
#include <sstream>

namespace meios::cli
{

// Any error-level record a verb logs fails it: finish raises a 0 to 1, keeps every other code the verb chose, and
// writes the verb's buffered result only when no error was counted.
class verb_frontend
{
public:
    verb_frontend(log_sink &console, std::ostream &result);

    verb_frontend(const verb_frontend &)            = delete;
    verb_frontend &operator=(const verb_frontend &) = delete;

    verb_io &io();

    int finish(int code);

private:
    std::size_t m_errors;
    counting_sink m_log;
    std::ostream &m_result;
    std::ostringstream m_buffer;
    verb_io m_io;
};

int dispatch(const verb_context &ctx, verb_io &io);

int run_verb(const verb_context &ctx);

}

#endif
