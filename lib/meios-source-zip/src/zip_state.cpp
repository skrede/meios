#include "zip_state.h"

#include "meios/io/entry_name.h"

#include "meios/detail/narrow_text.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/source_location.h"

#include <ios>
#include <cerrno>
#include <memory>
#include <string>
#include <vector>
#include <fstream>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

std::string display_name(const std::filesystem::path &path)
{
    std::string name = utf8_text(path);
    if constexpr(std::filesystem::path::preferred_separator == '\\')
        std::ranges::replace(name, '\\', '/');
    return name;
}

// Asked only after a refusal, to tell a file that does not open from one that is no archive.
std::error_code open_error(const std::filesystem::path &path)
{
    errno = 0;
    if(std::ifstream(path, std::ios::binary).is_open())
        return {};
    return errno != 0 ? std::error_code(errno, std::generic_category()) : make_error_code(std::errc::io_error);
}

}

zip_state::zip_state(zip_input input, log_sink &log)
        : m_input(std::move(input))
        , m_name(display_name(m_input.path()))
        , m_index()
        , m_reader(std::make_unique<std::ifstream>(m_input.path(), std::ios::binary))
        , m_scratch()
        , m_tree_root()
        , m_log(log)
        , m_refusal()
        , m_outcomes()
{
    read_index();
    if(!m_refusal)
        open_tree();
}

const zip_index &zip_state::index() const
{
    return m_index;
}

const std::optional<operation_failure> &zip_state::refusal() const
{
    return m_refusal;
}

const std::filesystem::path &zip_state::tree_root() const
{
    return m_tree_root;
}

expected<void, operation_failure> zip_state::unpacked(std::string_view package)
{
    auto known = m_outcomes.find(package);
    if(known == m_outcomes.end())
    {
        const std::string name(package);
        known = m_outcomes.emplace(name, unpack(name)).first;
    }
    if(known->second)
        return unexpected<operation_failure>(*known->second);
    return {};
}

void zip_state::read_index()
{
    std::optional<std::vector<zip_entry>> entries = m_reader.entries();
    if(!entries)
    {
        const std::error_code native = open_error(m_input.path());
        const std::string reason     = native ? native.message() : "it is not a readable zip archive";
        return refuse(diagnostic_code::unreadable_archive, m_name, native ? native : make_error_code(std::errc::io_error), "cannot open archive '" + m_name + "': " + reason);
    }
    expected<zip_index, misnamed_entry> built = zip_index::by_folder(std::move(*entries));
    if(built)
        m_index = std::move(*built);
    else
        refuse(diagnostic_code::archive_entry_refused, shown(built.error().name), make_error_code(std::errc::io_error),
               "refused archive '" + m_name + "': the name of its entry '" + shown(built.error().name) + "' " + std::string(to_string(built.error().fault)));
}

void zip_state::open_tree()
{
    const expected<std::filesystem::path, operation_failure> root = open_scratch_root();
    std::error_code native                                        = root ? std::error_code{} : root.error().native;
    if(root)
    {
        m_scratch   = scratch_dir(*root);
        m_tree_root = *root / zip_tree_dir;
        std::filesystem::create_directory(m_tree_root, native);
    }
    if(native)
        refuse(diagnostic_code::asset_write_failed, m_name, native, "could not create a scratch directory for archive '" + m_name + "': " + native.message());
}

std::string zip_state::shown(std::string_view entry) const
{
    return m_name + "!/" + std::string(entry);
}

void zip_state::refuse(diagnostic_code code, const std::string &location, const std::error_code &native, const std::string &message)
{
    m_refusal = operation_failure{operation_kind::unpack, native};
    m_log.get().log(level::error, code, source_location{entry_path(location), 0, 0}, *m_refusal, message);
}

std::optional<operation_failure> zip_state::unpack(const std::string &package)
{
    const expected<void, unpack_fault> done = unpack_package(m_reader, package, *m_index.package(package), m_scratch.path());
    if(done)
        return std::nullopt;
    const unpack_fault &fault = done.error();
    const operation_failure cause{operation_kind::unpack, fault.native};
    const std::string entry = shown(fault.entry);
    m_log.get().log(level::error, fault.code, source_location{entry_path(entry), 0, 0}, cause,
                    "could not unpack '" + entry + "': " + fault.reason + "; nothing of package '" + package + "' is served");
    return cause;
}

}
