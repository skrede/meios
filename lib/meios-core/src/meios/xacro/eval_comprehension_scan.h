#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_COMPREHENSION_SCAN_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_COMPREHENSION_SCAN_H

#include "lexer.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

// Walks a token stream from its start and answers, at a `for`, the refusal of the comprehension it opens when only Python
// reads that form. Past a bracket closing a group it did not open the stream is malformed, and no form is named there.
class comprehension_forms
{
public:
    comprehension_forms();

    std::optional<std::string_view> read(const std::vector<token> &tokens, std::size_t at);

private:
    struct group
    {
        token_kind opener;
        bool looped;
    };

    bool m_paired;
    std::vector<group> m_groups;

    std::optional<std::string_view> opened(const std::vector<token> &tokens, std::size_t target);
};

// The lexer reads nothing past an opening brace, so the form a brace token opens is told from the source after it.
std::optional<std::string_view> unread_brace(const token &one, std::string_view source);

// The token no list comprehension admits, in a stream whose operands and operators already alternate. A loop may visit no
// item and so evaluate neither its element nor its conditions, which is why their grammar is asked for here.
std::optional<std::size_t> malformed_comprehension(const std::vector<token> &tokens);

}

#endif
