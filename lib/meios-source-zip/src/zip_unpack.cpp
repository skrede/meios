#include "zip_unpack.h"

#include "meios/source_zip/zip_errc.h"

#include "meios/io/entry_name.h"
#include "meios/io/scratch_dir.h"

#include <cerrno>
#include <cstdio>
#include <memory>
#include <string>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

struct file_closer
{
    void operator()(std::FILE *file) const noexcept
    {
        std::fclose(file);
    }
};

std::error_code last_error()
{
    return errno != 0 ? std::error_code(errno, std::generic_category()) : make_error_code(std::errc::io_error);
}

// C11's exclusive mode, which the streams have only from C++23 on: a target that exists is refused, never overwritten.
std::FILE *create_exclusive(const std::filesystem::path &path)
{
    errno = 0;
#ifdef _WIN32
    return _wfopen(path.c_str(), L"wbx");
#else
    return std::fopen(path.c_str(), "wbx");
#endif
}

class fresh_file
{
public:
    explicit fresh_file(const std::filesystem::path &path)
            : m_written(0)
            , m_file(create_exclusive(path))
            , m_error(m_file ? std::error_code{} : last_error())
    {
    }

    const std::error_code &error() const
    {
        return m_error;
    }

    std::uint64_t written() const
    {
        return m_written;
    }

    bool write(std::string_view bytes)
    {
        errno = 0;
        if(std::fwrite(bytes.data(), 1, bytes.size(), m_file.get()) != bytes.size())
            m_error = last_error();
        m_written += bytes.size();
        return !m_error;
    }

    // A buffered write reaches the disk here, so a full one can surface nowhere earlier.
    void close()
    {
        errno = 0;
        if(m_file && std::fclose(m_file.release()) != 0 && !m_error)
            m_error = last_error();
    }

private:
    std::uint64_t m_written;
    std::unique_ptr<std::FILE, file_closer> m_file;
    std::error_code m_error;
};

using unpack_result = expected<void, unpack_fault>;

unpack_result unwritten(const std::string &entry, const std::error_code &native)
{
    return unexpected<unpack_fault>({diagnostic_code::asset_write_failed, entry, native.message(), native});
}

// Validation passed the two as different names, so the disk folds more letters than ASCII ones or normalizes names.
unpack_result collided(const std::string &entry)
{
    return unexpected<unpack_fault>(
            {diagnostic_code::archive_entry_refused, entry, "on this disk it is one file with another entry of the archive", make_error_code(zip_errc::colliding_entry)});
}

unpack_result oversized(const zip_entry &entry)
{
    return unexpected<unpack_fault>({diagnostic_code::archive_limit_exceeded, entry.name, "it holds more data than the " + std::to_string(entry.bytes) + " bytes it declares",
                                     make_error_code(zip_errc::oversized_entry)});
}

unpack_result create_folder(const std::string &entry, const std::filesystem::path &folder)
{
    std::error_code error;
    if(std::filesystem::create_directory(folder, error))
        return {};
    return !error || error == std::errc::file_exists ? collided(entry) : unwritten(entry, error);
}

// The keys are sorted, so all below one folder stand together: a folder is new where the key before lies outside it.
unpack_result create_folders(const std::string &entry, std::string_view rest, std::string_view before, const std::filesystem::path &staged)
{
    for(std::size_t slash = rest.find('/'); slash != std::string_view::npos; slash = rest.find('/', slash + 1))
        if(!before.starts_with(rest.substr(0, slash + 1)))
            if(unpack_result made = create_folder(entry, staged / entry_path(rest.substr(0, slash))); !made)
                return made;
    return {};
}

unpack_result write_file(zip_reader &archive, const zip_entry &entry, const std::filesystem::path &target)
{
    fresh_file file(target);
    if(file.error())
        return file.error() == std::errc::file_exists ? collided(entry.name) : unwritten(entry.name, file.error());
    bool within     = true;
    const auto take = [&](std::string_view bytes)
    {
        within = bytes.size() <= entry.bytes - file.written();
        return within && file.write(bytes);
    };
    const bool extracted = archive.extract(entry, take);
    file.close();
    if(!within)
        return oversized(entry);
    if(file.error())
        return unwritten(entry.name, file.error());
    if(!extracted || file.written() != entry.bytes)
        return unexpected<unpack_fault>({diagnostic_code::unreadable_archive, entry.name, "its data is damaged", make_error_code(zip_errc::damaged_package)});
    return {};
}

unpack_result stage(zip_reader &archive, const std::string &name, const zip_package &package, const std::filesystem::path &staged)
{
    std::error_code error;
    std::filesystem::create_directories(staged, error);
    if(error)
        return unwritten(name, error);
    std::string_view before;
    for(const auto &[rest, entry] : package.entries)
    {
        if(unpack_result made = create_folders(entry.name, rest, before, staged); !made)
            return made;
        if(package.holds_file(rest))
            if(unpack_result wrote = write_file(archive, entry, staged / entry_path(rest)); !wrote)
                return wrote;
        before = rest;
    }
    return {};
}

}

unpack_result unpack_package(zip_reader &archive, const std::string &name, const zip_package &package, const std::filesystem::path &scratch_root)
{
    const scratch_dir staging(scratch_root / scratch_staging_dir);
    const std::filesystem::path staged = staging.path() / entry_path(name);
    if(unpack_result filled = stage(archive, name, package, staged); !filled)
        return filled;
    std::error_code error;
    std::filesystem::rename(staged, scratch_root / zip_tree_dir / entry_path(name), error);
    return error ? unwritten(name, error) : unpack_result{};
}

}
