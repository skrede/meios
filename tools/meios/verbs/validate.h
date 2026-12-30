#ifndef HPP_GUARD_MEIOS_CLI_VALIDATE_H
#define HPP_GUARD_MEIOS_CLI_VALIDATE_H

#include "meios/model/model.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>

namespace meios::cli
{

// `klass` is a stable machine-readable name; the codes keep a locked severity order, a lower code more severe.
struct validation_finding
{
    int code;
    std::string klass;
    std::vector<std::string> messages;
};

struct validation_report
{
    std::vector<validation_finding> findings;
};

// The lowest failing code, or 0 for a clean report, so the exit code and the reported status agree.
int exit_code(const validation_report &report);

// Keeps the findings in the order of their codes.
void add_finding(validation_report &report, int code, std::string klass, std::vector<std::string> messages);

// Attributes a whole class to the library pass that raised it, never to message text.
class recording_sink final : public log_sink
{
public:
    using log_sink::log;

    recording_sink() : m_messages() {}

    void log(level lvl, const std::string &message) override;

    void log(level lvl, const source_location &location, const std::string &message) override;

    bool had_error() const { return !m_messages.empty(); }

    const std::vector<std::string> &messages() const { return m_messages; }

private:
    std::vector<std::string> m_messages;
};

// Buckets each failure of a URDF or xacro document by the pass that raised it: well-formedness and document validity 1,
// xacro expansion 4, topology 2. Code 3 is retired and never reused.
validation_report classify(const std::filesystem::path &path,
                           const std::vector<std::filesystem::path> &roots);

std::string format_text(const validation_report &report);

std::string format_json(const validation_report &report);

}

#endif
