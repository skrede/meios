#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_STATE_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_STATE_H

#include "zip_index.h"
#include "zip_reader.h"
#include "zip_unpack.h"

#include "meios/source_zip/zip_input.h"

#include "meios/io/scratch_dir.h"

#include "meios/expected.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/operation_failure.h"

#include <map>
#include <string>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios::detail
{

class zip_state
{
public:
    zip_state(zip_input input, log_sink &log);

    const zip_index &index() const;

    // Set for an archive that did not open; every lookup then fails with it.
    const std::optional<operation_failure> &refusal() const;

    // Holds one directory per unpacked package. Empty for an archive that did not open.
    const std::filesystem::path &tree_root() const;

    // Unpacks a package of the index on the first call and remembers the outcome, a failure too.
    expected<void, operation_failure> unpacked(std::string_view package);

private:
    zip_input m_input;
    std::string m_name;
    zip_index m_index;
    zip_reader m_reader;
    scratch_dir m_scratch;
    std::filesystem::path m_tree_root;
    std::reference_wrapper<log_sink> m_log;
    std::optional<operation_failure> m_refusal;
    std::map<std::string, std::optional<operation_failure>, std::less<>> m_outcomes;

    void read_index();
    void open_tree();
    std::string shown(std::string_view entry) const;
    void refuse(diagnostic_code code, const std::string &location, const std::error_code &native, const std::string &message);
    std::optional<operation_failure> unpack(const std::string &package);
};

}

#endif
