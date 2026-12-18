#include "eval_parser.h"
#include "eval_session.h"
#include "eval_equality.h"
#include "eval_collection_text.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/xacro/detail/value_key.h"

#include "meios/detail/article.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

// A container shared between levels lets a short expression read one long text again and again, so what a visit reads is
// charged and not the visit alone.
constexpr std::size_t bytes_per_step = 1'000;

constexpr std::string_view unspelled =
    "holding a string with a non-ASCII character, which the built-in evaluator does not write as text — use eval-python";

constexpr std::string_view view_itself = "that keys() gives, which has no text in the built-in evaluator — write list(...) around it";

constexpr std::string_view view_within = "holding the result of keys(), which has no text in the built-in evaluator — write list(...) around it";

bool ascii(std::string_view text)
{
    return std::ranges::all_of(text, [](char one) { return static_cast<unsigned char>(one) < 0x80; });
}

std::string hex_escape(char one)
{
    constexpr std::string_view digits = "0123456789abcdef";
    return std::string("\\x") + digits[static_cast<std::size_t>(one) / 16] + digits[static_cast<std::size_t>(one) % 16];
}

std::string escaped(char one, char quote)
{
    if(one == quote || one == '\\')
        return std::string("\\") + one;
    if(one == '\n')
        return "\\n";
    if(one == '\r')
        return "\\r";
    if(one == '\t')
        return "\\t";
    return one < 0x20 || one == 0x7F ? hex_escape(one) : std::string(1, one);
}

// As CPython's repr, single quotes unless the text holds one and no double quote.
std::string in_quotes(std::string_view text)
{
    const bool doubled = text.find('\'') != std::string_view::npos && text.find('"') == std::string_view::npos;
    const char quote   = doubled ? '"' : '\'';
    std::string out(1, quote);
    for(const char one : text)
        out += escaped(one, quote);
    return out + quote;
}

class text_writer
{
public:
    text_writer(eval_session &session, log_sink &log, const source_location &at)
            : m_log(log)
            , m_text()
            , m_refusal()
            , m_session(session)
            , m_at(at)
            , m_failure(eval_failure_kind::none)
    {
    }

    container_text written(const value &subject)
    {
        if(write(subject))
            return container_text{std::move(m_text), {}, m_failure};
        return container_text{std::nullopt, std::string(m_refusal), m_failure};
    }

private:
    log_sink &m_log;
    std::string m_text;
    std::string_view m_refusal;
    eval_session &m_session;
    const source_location &m_at;
    eval_failure_kind m_failure;

    bool admit(bool charged)
    {
        if(!charged)
            m_failure = eval_failure_kind::exhausted;
        return charged;
    }

    bool refuse(std::string_view refusal)
    {
        m_refusal = refusal;
        m_failure = eval_failure_kind::unsupported;
        return false;
    }

    bool visit(std::size_t read)
    {
        return admit(m_session.charge_steps(1 + read / bytes_per_step, m_log, m_at));
    }

    // Charged piece by piece, so a text a later element refuses still costs what was written of it.
    bool append(std::string_view piece)
    {
        if(!admit(m_session.admits_string_length(m_text.size() + piece.size(), m_log, m_at) && m_session.charge_bytes(piece.size(), m_log, m_at)))
            return false;
        m_text += piece;
        return true;
    }

    bool write_string(const std::string &text)
    {
        if(!visit(text.size()))
            return false;
        return ascii(text) ? append(in_quotes(text)) : refuse(unspelled);
    }

    template <typename Scalar>
    bool write_scalar(const Scalar &one)
    {
        if(one.kind() == value_kind::string)
            return write_string(*one.text());
        return visit(0) && append(*std::optional<std::string>(render_scalar(one)));
    }

    bool write_key(const value &mapping, std::size_t index)
    {
        return write_scalar(*mapping.key_at(index)) && append(": ");
    }

    bool write_items(const value &container)
    {
        const bool mapping = container.kind() == value_kind::mapping;
        bool going         = visit(0) && append(mapping ? "{" : "[");
        for(std::size_t index = 0; going && index < container.size(); ++index)
            going = (index == 0 || append(", ")) && (!mapping || write_key(container, index)) && write(*container.at(index));
        return going && append(mapping ? "}" : "]");
    }

    bool write(const value &one)
    {
        if(one.is_keys_view())
            return refuse(view_within);
        if(const std::optional<timestamp> stamp = one.timestamp_value())
            return visit(0) && append(repr_text(*stamp));
        return holds_container(one) ? write_items(one) : write_scalar(one);
    }
};

}

container_text python_text(eval_session &session, const value &subject, log_sink &log, const source_location &at)
{
    if(!holds_container(subject))
        return container_text{render_scalar(subject), {}, eval_failure_kind::none};
    if(subject.is_keys_view())
        return container_text{std::nullopt, std::string(view_itself), eval_failure_kind::unsupported};
    return text_writer(session, log, at).written(subject);
}

std::optional<std::string> python_text(parser &p, const value &subject, std::string_view before)
{
    container_text written = python_text(p.session, subject, p.log, p.anchor);
    if(written.failure == eval_failure_kind::unsupported)
        p.fail_unsupported(std::string(before) + with_article(kind_name(subject.kind())) + ' ' + written.refusal);
    if(written.failure == eval_failure_kind::exhausted)
        p.refuse_exhausted();
    return std::move(written.text);
}

}
