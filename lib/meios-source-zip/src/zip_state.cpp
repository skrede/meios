#include "zip_state.h"

#include "meios/source_zip/zip_errc.h"

#include "meios/io/entry_name.h"

#include "meios/detail/narrow_text.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/source_location.h"

#include <chrono>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

zip_state::zip_state(zip_input input, const zip_layout &layout, const zip_options &options, log_sink &log)
        : m_input(std::move(input))
        , m_name(m_input.name())
        , m_index()
        , m_reader(m_input.open())
        , m_scratch()
        , m_tree_root()
        , m_log(log)
        , m_latest()
        , m_refusal()
        , m_outcomes()
{
    read_index(layout, options);
    if(!m_refusal)
        open_tree();
}

const zip_index &zip_state::index() const
{
    return m_index;
}

bool zip_state::opened() const
{
    return !m_refusal;
}

expected<void, operation_failure> zip_state::unpacked(std::string_view package)
{
    if(m_refusal)
        return answer(*m_refusal);
    auto known = m_outcomes.find(package);
    if(known == m_outcomes.end())
    {
        const std::string name(package);
        known = m_outcomes.emplace(name, unpack(name)).first;
    }
    if(known->second)
        return answer(*known->second);
    return {};
}

const std::optional<blamed_failure> &zip_state::blamed() const
{
    return m_latest;
}

void zip_state::log_remembered(std::string_view package) const
{
    if(m_refusal)
        return log(*m_refusal);
    const auto known = m_outcomes.find(package);
    if(known != m_outcomes.end() && known->second)
        log(*known->second);
}

void zip_state::read_index(const zip_layout &layout, const zip_options &options)
{
    const std::optional<std::uint64_t> count = m_reader.count();
    if(!count)
        return refuse_unreadable();
    if(const expected<void, entry_refusal> valid = validate_count(*count, options); !valid)
        return refuse(valid.error());

    std::optional<std::vector<zip_entry>> entries = m_reader.entries();
    if(!entries)
        return refuse_unreadable();
    if(const expected<void, entry_refusal> valid = validate_entries(*entries, options); !valid)
        return refuse(valid.error());
    expected<zip_index, entry_refusal> index = zip_index::read(m_reader, std::move(*entries), layout);
    if(!index)
        return refuse(index.error());
    m_index = std::move(*index);
    for(const unlisted_manifest &manifest : m_index.unlisted())
        warn_unlisted(manifest);
}

void zip_state::open_tree()
{
    const expected<std::filesystem::path, operation_failure> root = open_scratch_root();
    std::error_code native                                        = root ? std::error_code{} : root.error().native;
    if(root)
    {
        m_scratch   = scratch_dir(*root);
        m_tree_root = *root / unpacked_tree_dir;
        std::filesystem::create_directory(m_tree_root, native);
    }
    if(native)
        refuse(diagnostic_code::asset_write_failed, m_name, native, "could not create a scratch directory for archive '" + m_name + "': " + native.message());
}

unexpected<operation_failure> zip_state::answer(const zip_failure &failure)
{
    m_latest = blamed_failure{failure.cause, utf8_text(failure.where.file), std::chrono::steady_clock::now()};
    return unexpected<operation_failure>(failure.cause);
}

std::string zip_state::display(std::string_view entry) const
{
    return m_name + "!/" + shown_entry(entry);
}

void zip_state::log(const zip_failure &failure) const
{
    m_log.get().log(level::error, failure.code, failure.where, failure.cause, failure.message);
}

void zip_state::warn_unlisted(const unlisted_manifest &manifest) const
{
    const bool unparsed     = manifest.fault == manifest_fault::unparsed;
    const std::string entry = display(manifest.entry);
    const std::string what  = unparsed ? "could not parse the package manifest '" + entry + '\'' : "the package manifest '" + entry + "' holds no <name>";
    m_log.get().log(level::warn, {entry_path(entry), 0, 0}, what + "; its folder is not listed");
}

void zip_state::refuse_unreadable()
{
    const std::error_code native = m_input.open_error();
    const std::string reason     = native ? native.message() : "it is not a readable zip archive";
    refuse(diagnostic_code::unreadable_archive, m_name, make_error_code(zip_errc::refused_archive), "cannot open archive '" + m_name + "': " + reason);
}

void zip_state::refuse(const entry_refusal &why)
{
    const std::string location = why.entry ? display(*why.entry) : m_name;
    const std::string at_fault = why.entry ? " for its entry '" + location + '\'' : "";
    refuse(why.code, location, make_error_code(zip_errc::refused_archive), "refused archive '" + m_name + '\'' + at_fault + ": " + why.reason);
}

void zip_state::refuse(diagnostic_code code, const std::string &location, const std::error_code &native, const std::string &message)
{
    m_refusal = zip_failure{{operation_kind::unpack, native}, code, {entry_path(location), 0, 0}, message};
    log(*m_refusal);
}

std::optional<zip_failure> zip_state::unpack(const std::string &package)
{
    const expected<void, unpack_fault> done = unpack_package(m_reader, package, *m_index.package(package), m_scratch.path());
    if(done)
        return std::nullopt;
    const unpack_fault &fault = done.error();
    const std::string entry   = display(fault.entry);
    zip_failure failure{{operation_kind::unpack, fault.native},
                        fault.code,
                        {entry_path(entry), 0, 0},
                        "could not unpack '" + entry + "': " + fault.reason + "; nothing of package '" + shown_entry(package) + "' is served"};
    log(failure);
    return failure;
}

}
