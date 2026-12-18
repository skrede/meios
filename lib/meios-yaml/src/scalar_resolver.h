#ifndef HPP_GUARD_MEIOS_YAML_SCALAR_RESOLVER_H
#define HPP_GUARD_MEIOS_YAML_SCALAR_RESOLVER_H

#include "meios/xacro/value.h"
#include "meios/xacro/yaml_parser_handle.h"

#include <string>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

// YAML's !!str, which PyYAML constructs as text whatever the scalar's shape.
inline constexpr std::string_view str_tag = "tag:yaml.org,2002:str";

// A refusal carries no position or diagnostic: the reader owns those, which keeps the resolver a pure
// function of a scalar and its tag.
struct scalar_result
{
    std::optional<value> resolved;
    std::string refusal;
    yaml_failure failure;
};

inline scalar_result yields(value resolved)
{
    return scalar_result{ std::move(resolved), std::string(), yaml_failure::none };
}

inline scalar_result declines(std::string construct)
{
    return scalar_result{ std::nullopt, std::move(construct), yaml_failure::unsupported };
}

inline scalar_result rejects(std::string construct)
{
    return scalar_result{ std::nullopt, std::move(construct), yaml_failure::refused };
}

// An empty refusal marks one whose record the unit-operand evaluator already logged, so the reader logs none.
inline scalar_result reported()
{
    return scalar_result{ std::nullopt, std::string(), yaml_failure::refused };
}

scalar_result resolve_scalar(std::string_view text, std::string_view tag, const unit_operand_evaluator &operands);

scalar_result resolve_unit_tag(std::string_view text, std::string_view tag, const unit_operand_evaluator &operands);

}

#endif
