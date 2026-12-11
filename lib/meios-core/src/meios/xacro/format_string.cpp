#include "eval_format.h"
#include "eval_parser.h"
#include "format_spec.h"
#include "eval_session.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/utf8.h"
#include "meios/detail/article.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::int64_t last_code_point = 0x10FFFF;

// The byte length of the first `points` code points, the whole text when it holds fewer.
std::size_t leading_bytes(std::string_view text, std::size_t points)
{
    std::size_t at = 0;
    for(; at < text.size() && points > 0; --points)
        at += decode_utf8(text, at).length;
    return at;
}

std::size_t code_points(std::string_view text)
{
    std::size_t count = 0;
    for(std::size_t at = 0; at < text.size(); ++count)
        at += decode_utf8(text, at).length;
    return count;
}

std::optional<std::string> string_text(parser &p, char conversion, const value &operand)
{
    const std::string letter = std::string("'") + conversion + "'";
    if(conversion != 's' && operand.kind() == value_kind::string)
    {
        p.fail_unsupported("the " + letter + " conversion of a string writes it in quotes, which the built-in evaluator does not do — use eval-python");
        return std::nullopt;
    }
    std::optional<std::string> text = render_scalar(operand);
    if(!text)
        p.fail_unsupported("the " + letter + " conversion of " + with_article(kind_name(operand.kind())) + " is not formatted by the built-in evaluator — use eval-python");
    return text;
}

// UTF-8 has no encoding of a surrogate, so one refuses here as it fails to be written under xacro.
std::optional<std::string> code_point_text(parser &p, const value &operand)
{
    const std::optional<std::int64_t> point = is_int(operand) ? as_int(operand) : std::nullopt;
    if(!point || *point < 0 || *point > last_code_point)
        p.fail("the 'c' conversion takes a code point from 0 to " + std::to_string(last_code_point));
    else if(*point >= 0xD800 && *point <= 0xDFFF)
        p.fail("the 'c' conversion cannot write the surrogate code point " + std::to_string(*point));
    if(!p.ok)
        return std::nullopt;
    std::string out;
    append_utf8(out, static_cast<char32_t>(*point));
    return out;
}

std::optional<std::string> character_text(parser &p, const value &operand)
{
    if(std::optional<std::string> text = operand.text())
    {
        if(code_points(*text) == 1)
            return text;
        p.fail("the 'c' conversion takes a string of one character, not of " + std::to_string(code_points(*text)));
        return std::nullopt;
    }
    if(is_int(operand) || operand.kind() == value_kind::wide_integer)
        return code_point_text(p, operand);
    p.fail("the 'c' conversion takes an integer or a one-character string, not " + with_article(kind_name(operand.kind())));
    return std::nullopt;
}

}

std::optional<std::string> format_string(parser &p, const format_spec &spec, const value &operand)
{
    std::optional<std::string> text = spec.conversion == 'c' ? character_text(p, operand) : string_text(p, spec.conversion, operand);
    if(!text)
        return std::nullopt;
    if(spec.conversion != 'c' && spec.precision)
        text->resize(leading_bytes(*text, static_cast<std::size_t>(*spec.precision)));
    const std::size_t points = code_points(*text);
    const std::size_t fill = static_cast<std::size_t>(spec.width) > points ? static_cast<std::size_t>(spec.width) - points : 0;
    if(!p.session.admits_string_length(text->size() + fill, p.log, p.anchor))
    {
        p.refuse_exhausted();
        return std::nullopt;
    }
    return spec.flags.left ? *text + std::string(fill, ' ') : std::string(fill, ' ') + *text;
}

}
