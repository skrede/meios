#ifndef HPP_GUARD_MEIOS_XACRO_LEXER_STRING_H
#define HPP_GUARD_MEIOS_XACRO_LEXER_STRING_H

#include "lexer.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

bool line_break(char c);

bool raw_literal(std::string_view text);

bool triple_quoted(std::string_view text);

std::optional<std::size_t> closed_literal_end(std::string_view src, std::size_t i);

std::size_t push_unread_literal(std::string_view src, std::size_t i, std::size_t open, std::vector<token> &out);

std::size_t push_string(std::string_view src, std::size_t i, std::vector<token> &out);

std::size_t push_bytes(std::string_view src, std::size_t i, std::size_t quote, std::vector<token> &out);

std::size_t skip_comment(std::string_view src, std::size_t i);

}

#endif
