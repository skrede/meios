#ifndef HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_CAPTURING_LOG_SINK_H
#define HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_CAPTURING_LOG_SINK_H

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include "meios/detail/shortened.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>

namespace meios
{

// A query answers only for records after its mark, so one sink can serve several loads, in sequence: appends are
// unsynchronized. Sources a caller builds must report through the same sink handed to the load, the only channel by which a
// source's failure refuses the load. A long message is kept and passed on without the middle of what it quotes.
class capturing_log_sink final : public log_sink
{
public:
    explicit capturing_log_sink(log_sink &inner)
            : m_inner(inner)
            , m_errors()
            , m_records()
    {
    }

    void log(level lvl, const std::string &message) override
    {
        m_inner.log(lvl, capture(lvl, {diagnostic_code::unspecified, source_location{}, detail::shortened(message), std::nullopt}).message);
    }

    void log(level lvl, const source_location &location, const std::string &message) override
    {
        m_inner.log(lvl, location, capture(lvl, {diagnostic_code::unspecified, location, detail::shortened(message), std::nullopt}).message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const std::string &message) override
    {
        m_inner.log(lvl, code, location, capture(lvl, {code, location, detail::shortened(message), std::nullopt}).message);
    }

    void log(level lvl, diagnostic_code code, const source_location &location, const operation_failure &cause, const std::string &message) override
    {
        m_inner.log(lvl, code, location, cause, capture(lvl, {code, location, detail::shortened(message), cause}).message);
    }

    std::size_t size() const
    {
        return m_records.size();
    }

    std::size_t errors(std::size_t mark = 0) const
    {
        std::size_t total = 0;
        for(std::size_t at : m_errors)
            if(at >= mark)
                ++total;
        return total;
    }

    std::optional<captured_diagnostic> first(std::size_t mark = 0) const
    {
        for(std::size_t at : m_errors)
            if(at >= mark)
                return m_records[at];
        return std::nullopt;
    }

    // A mark carries no tie to the sink it was taken from, so a foreign mark arrives as a plausible number.
    std::vector<captured_diagnostic> records(std::size_t mark = 0) const
    {
        // Parenthesized so a consumer that included <windows.h> first does not expand the min
        // macro here; this header is installed, so that translation unit is not ours to control.
        const std::ptrdiff_t from =
            static_cast<std::ptrdiff_t>((std::min)(mark, m_records.size()));
        return {m_records.begin() + from, m_records.end()};
    }

private:
    log_sink &m_inner;
    std::vector<std::size_t> m_errors;
    std::vector<captured_diagnostic> m_records;

    captured_diagnostic capture(level lvl, captured_diagnostic record)
    {
        m_records.push_back(record);
        if(lvl == level::error)
            m_errors.push_back(m_records.size() - 1);
        return record;
    }
};

// A load measures its outcome through a window, since its sink may have served an earlier load.
class capture_window
{
public:
    explicit capture_window(capturing_log_sink &sink)
            : m_mark(sink.size())
            , m_sink(sink)
    {
    }

    log_sink &log() const noexcept
    {
        return m_sink;
    }

    std::size_t errors() const
    {
        return m_sink.errors(m_mark);
    }

    std::optional<captured_diagnostic> first() const
    {
        return m_sink.first(m_mark);
    }

    std::vector<captured_diagnostic> records() const
    {
        return m_sink.records(m_mark);
    }

private:
    std::size_t m_mark;
    capturing_log_sink &m_sink;
};

}

#endif
