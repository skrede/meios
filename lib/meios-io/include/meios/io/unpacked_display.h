#ifndef HPP_GUARD_MEIOS_IO_UNPACKED_DISPLAY_H
#define HPP_GUARD_MEIOS_IO_UNPACKED_DISPLAY_H

#include "meios/io/source_stack.h"
#include "meios/io/unpacked_tree.h"
#include "meios/io/package_source.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <functional>

namespace meios::detail
{

// Names a file a layer unpacked by its entry in the archive, since the unpacked copy is gone when its layer is. Only the
// layer's index is asked, so showing a name unpacks nothing.
class shown_names
{
public:
    explicit shown_names(const source_stack &sources);

    // True where no layer unpacks or has failed to; every other function then answers what it was given.
    bool empty() const;

    std::filesystem::path path(const std::filesystem::path &file) const;

    source_location location(const source_location &at) const;

    // Each unpacked path the text holds, with `/`, `\` and an escaped `\\` taken for one separator on every system.
    std::string text(std::string message) const;

    // Also names what failed, where the cause is the stack's latest failure and the message does not name it already. Only
    // for a message as it is made: a later failure would be named in place of its own.
    std::string text(std::string message, const std::optional<operation_failure> &cause) const;

private:
    std::optional<blamed_failure> m_latest;
    std::vector<std::reference_wrapper<unpacked_tree>> m_trees;
};

// Forwards each record on the overload it arrived on. The stack is asked at every record, so a layer pushed onto it later
// is shown too.
class showing_log_sink final : public log_sink
{
public:
    showing_log_sink(const source_stack &sources, log_sink &inner);

    void log(level lvl, const std::string &message) override;

    void log(level lvl, const source_location &location, const std::string &message) override;

    void log(level lvl, diagnostic_code code, const source_location &location, const std::string &message) override;

    void log(level lvl, diagnostic_code code, const source_location &location, const operation_failure &cause, const std::string &message) override;

private:
    log_sink &m_inner;
    const source_stack &m_sources;
};

}

#endif
