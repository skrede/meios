#ifndef HPP_GUARD_MEIOS_IO_TEXT_READER_H
#define HPP_GUARD_MEIOS_IO_TEXT_READER_H

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <cstddef>
#include <filesystem>

namespace meios
{

enum class text_read_failure_kind
{
    status,
    non_regular,
    open,
    read,
    close,
    too_large,
    uncontained,
};

struct text_read_failure
{
    text_read_failure(text_read_failure_kind initial_kind, operation_failure initial_cause)
            : kind(initial_kind)
            , cause(initial_cause)
    {
    }

    text_read_failure_kind kind;
    operation_failure cause;
};

using text_read_result = expected<std::string, text_read_failure>;

namespace detail
{

// A refusal by kind carries no native code, so the message names the classification, not a cause that says success.
inline std::string read_failure_reason(const text_read_failure &failure)
{
    if(failure.kind == text_read_failure_kind::non_regular)
        return "not a regular file";
    if(failure.kind == text_read_failure_kind::too_large)
        return "larger than the maximum this read accepts";
    if(failure.kind == text_read_failure_kind::uncontained)
        return "the path leaves the directory it is read under, through a link or a step out of it";
    return std::string(to_string(failure.cause.operation)) + " failed: " + failure.cause.native.message();
}

}

text_read_result read_text_file(const std::filesystem::path &path);
// Peak allocation follows maximum, not the file's size; a file past it refuses without ever being held whole.
text_read_result read_text_file(const std::filesystem::path &path, std::size_t maximum);
text_read_result read_text_file_under(const std::filesystem::path &root, const std::filesystem::path &relative);

}

#endif
