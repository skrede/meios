#ifndef HPP_GUARD_MEIOS_LOAD_ACQUIRE_SERVED_H
#define HPP_GUARD_MEIOS_LOAD_ACQUIRE_SERVED_H

#include "meios/detail/writing_file.h"

#include "meios/io/served_reference.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include "meios/expected.h"

#include <string>

namespace meios
{

class source_stack;

namespace detail
{

struct served_text
{
    writing_file document;
    std::string text;
};

expected<served_text, load_error> acquire_served(const served_reference &document, source_stack &sources, const capture_window &window, log_sink &log);

}

}

#endif
