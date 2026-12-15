#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_COLLECTION_TEXT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_COLLECTION_TEXT_H

#include "eval_parser.h"
#include "eval_session.h"

#include "meios/xacro/value.h"
#include "meios/xacro/core_evaluator.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

// Without a text, `failure` says why: for unsupported, `refusal` completes a message naming the container, which the
// caller reports under a code of its own; exhausted has been reported by the session.
struct container_text
{
    std::optional<std::string> text;
    std::string refusal;
    eval_failure_kind failure;
};

// The text Python's str() gives a value. A container is charged by what it reads and writes; a scalar is not charged.
container_text python_text(eval_session &session, const value &subject, log_sink &log, const source_location &at);

// A refusal is reported on the parser, its message opening with `before`.
std::optional<std::string> python_text(parser &p, const value &subject, std::string_view before = {});

}

#endif
