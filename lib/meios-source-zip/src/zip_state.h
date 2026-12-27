#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_STATE_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_STATE_H

#include "zip_index.h"
#include "zip_reader.h"
#include "zip_unpack.h"
#include "zip_validate.h"
#include "zip_manifests.h"

#include "meios/source_zip/zip_input.h"
#include "meios/source_zip/zip_layout.h"
#include "meios/source_zip/zip_options.h"

#include "meios/io/scratch_dir.h"
#include "meios/io/unpacked_tree.h"
#include "meios/io/package_source.h"

#include "meios/expected.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios::detail
{

// A failure as it was logged, kept so that a later load meeting it can report it again.
struct zip_failure
{
    operation_failure cause;
    diagnostic_code code;
    source_location where;
    std::string message;
};

// What unpacking a package left: the failure of the whole, or those of the entries it is served without, by their paths in
// it.
struct zip_outcome
{
    std::optional<zip_failure> failure;
    std::map<std::string, zip_failure, std::less<>> damaged;
};

class zip_state final : public unpacked_tree
{
public:
    zip_state(zip_input input, const zip_layout &layout, const zip_options &options, log_sink &log);

    const zip_index &index() const;

    // False for an archive that was refused; every lookup then fails.
    bool opened() const;

    // Holds one directory per unpacked package. Empty for an archive that did not open.
    const std::filesystem::path &root() const override;

    expected<unpacked_kind, operation_failure> at(std::string_view rest) override;

    unpacked_kind kind_of(std::string_view rest) const override;

    std::vector<unpacked_name> listed(std::string_view rest) const override;

    std::string shown(std::string_view rest) const override;

    // Unpacks a package of the index on the first call and remembers the outcome; a failure, and a warning for each entry
    // the package is served without, is logged by that call alone.
    expected<void, operation_failure> unpacked(std::string_view package);

    // Fails for a file, by its path in an unpacked package, that the package is served without.
    expected<void, operation_failure> sound(std::string_view package, std::string_view path);

    // Null for a file that is there, and for any in a package not unpacked yet.
    const zip_failure *damage_of(std::string_view package, std::string_view path) const;

    const std::optional<blamed_failure> &blamed() const;

    // Logs again the failure, if any, that unpacked would answer from memory.
    void log_remembered(std::string_view package) const;

    void log(const zip_failure &failure) const;

private:
    zip_input m_input;
    std::string m_name;
    zip_damage m_damage;
    zip_index m_index;
    zip_reader m_reader;
    scratch_dir m_scratch;
    std::filesystem::path m_tree_root;
    std::reference_wrapper<log_sink> m_log;
    std::optional<blamed_failure> m_latest;
    std::optional<zip_failure> m_refusal;
    std::map<std::string, zip_outcome, std::less<>> m_outcomes;

    void read_index(const zip_layout &layout, const zip_options &options);
    void open_tree();
    unexpected<operation_failure> answer(const zip_failure &failure);
    std::string display(std::string_view entry) const;
    void warn_unlisted(const unlisted_manifest &manifest) const;
    void refuse_unreadable();
    void refuse(const entry_refusal &why);
    void refuse(diagnostic_code code, const std::string &location, const std::error_code &native, const std::string &message);
    zip_outcome unpack(const std::string &package);
    zip_failure refused_package(const std::string &package, const unpack_fault &fault) const;
    zip_failure damaged_entry(const std::string &package, const std::string &path) const;
};

}

#endif
