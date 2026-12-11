#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_UNIT_OPERAND_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_UNIT_OPERAND_H

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/yaml_parser_handle.h"

#include <string_view>

namespace meios::detail
{

struct parser;

// A tagged text is evaluated as xacro evaluates one, over its global names alone: the operand scope holds the calling
// load's arguments and no property or loader, and the evaluation is charged to the calling load's session.
class unit_operand_reader final : public unit_operand_evaluator
{
public:
    explicit unit_operand_reader(parser &caller);

    unit_operand evaluate(std::string_view text) const override;

private:
    parser &m_caller;
    eval_scope m_operands;
};

}

#endif
