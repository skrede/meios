#include "zip_unpack.h"

#include "meios/source_zip/zip_errc.h"

#include "meios/io/entry_name.h"
#include "meios/io/scratch_dir.h"

#include <cerrno>
#include <cstdio>
#include <memory>
#include <string>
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

unpack_result create_folder(const std::string &entry, const std::filesystem::path &folder)
{
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    return error ? unwritten(entry, error) : unpack_result{};
}

unpack_result write_file(zip_reader &archive, const zip_entry &entry, const std::filesystem::path &target)
{
    fresh_file file(target);
    if(file.error())
        return unwritten(entry.name, file.error());
    const bool extracted = archive.extract(entry, [&file](std::string_view bytes) { return file.write(bytes); });
    file.close();
    if(file.error())
        return unwritten(entry.name, file.error());
    if(!extracted || file.written() != entry.bytes)
        return unexpected<unpack_fault>({diagnostic_code::unreadable_archive, entry.name, "its data is damaged", make_error_code(zip_errc::damaged_package)});
    return {};
}

unpack_result stage(zip_reader &archive, const std::string &name, const zip_package &package, const std::filesystem::path &staged)
{
    for(const std::string &folder : package.folders)
        if(unpack_result made = create_folder(name, staged / entry_path(folder)); !made)
            return made;
    for(const auto &[rest, entry] : package.files)
        if(unpack_result wrote = write_file(archive, entry, staged / entry_path(rest)); !wrote)
            return wrote;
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
