#include "eval_parser.h"
#include "eval_session.h"
#include "python_space.h"
#include "python_number.h"
#include "eval_unit_operand.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/yaml_parser_handle.h"

#include "meios/detail/article.h"

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

// The operand's frames stand on the calling expression's, so the two share the load's depth ceiling.
class operand_level
{
public:
    explicit operand_level(parser &caller)
            : m_entered(caller.session.enter_span(caller.nesting, caller.log, caller.anchor))
            , m_caller(caller)
            , m_cost(caller.nesting)
    {
        if(m_entered)
            ++m_caller.session.operand_depth;
    }

    operand_level(const operand_level &)            = delete;
    operand_level &operator=(const operand_level &) = delete;

    ~operand_level()
    {
        if(!m_entered)
            return;
        --m_caller.session.operand_depth;
        m_caller.session.leave_span(m_cost);
    }

    bool admitted() const
    {
        return m_entered;
    }

private:
    bool m_entered;
    parser &m_caller;
    std::size_t m_cost;
};

unit_operand refused()
{
    return unit_operand{0.0, unit_operand_answer::refused};
}

// As Python's float() converts: a text by its spelling, a number or a boolean by its value, nothing else.
std::optional<double> real_of(const value &result)
{
    if(const std::optional<std::string> text = result.text())
        return python_real(*text);
    return as_double(result);
}

std::string not_a_number(const value &result)
{
    if(const std::optional<std::string> text = result.text())
        return "a unit-tagged value evaluates to the text \"" + *text + "\", which does not read as a number";
    if(result.kind() == value_kind::wide_integer)
        return "a unit-tagged value evaluates to an integer too large for a real";
    return "a unit-tagged value evaluates to " + with_article(kind_name(result.kind())) + ", which is not a number";
}

unit_operand converted(parser &caller, const value &result)
{
    if(const std::optional<double> magnitude = real_of(result))
        return unit_operand{*magnitude, unit_operand_answer::evaluated};
    caller.fail(not_a_number(result));
    return refused();
}

}

unit_operand_reader::unit_operand_reader(parser &caller)
        : m_caller(caller)
        , m_operands()
{
    m_operands.arguments() = caller.scope.arguments();
}

// A refusal is recorded on the calling expression under the operand's own kind, so an exhausted ceiling stays exhausted.
unit_operand unit_operand_reader::evaluate(std::string_view text) const
{
    if(python_stripped(text).empty())
    {
        m_caller.fail("a unit-tagged value holds no expression to evaluate");
        return refused();
    }
    const operand_level level(m_caller);
    if(!level.admitted())
    {
        m_caller.refuse_exhausted();
        return refused();
    }
    core_evaluator evaluator;
    const value result = evaluator.eval(text, m_operands, m_caller.log, m_caller.anchor, m_caller.session);
    if(evaluator.failed())
    {
        m_caller.fail_reported(evaluator.failure_kind());
        return refused();
    }
    return converted(m_caller, result);
}

}
