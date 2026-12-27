#include "zip_reader.h"

#include <miniz.h>

#include <ios>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

std::size_t read_at(void *opaque, mz_uint64 offset, void *out, std::size_t count)
{
    std::istream &in = *static_cast<std::istream *>(opaque);
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset));
    in.read(static_cast<char *>(out), static_cast<std::streamsize>(count));
    return static_cast<std::size_t>(in.gcount());
}

std::size_t hand_on(void *opaque, mz_uint64, const void *data, std::size_t count)
{
    const zip_reader::chunk_cb &take_cb = *static_cast<zip_reader::chunk_cb *>(opaque);
    return take_cb({static_cast<const char *>(data), count}) ? count : 0;
}

mz_uint64 size_of(std::istream &in)
{
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    return size < 0 ? 0 : static_cast<mz_uint64>(size);
}

// The name field of miniz's own record cuts a name at 511 bytes.
std::string full_name(mz_zip_archive &zip, mz_uint number)
{
    const mz_uint size = mz_zip_reader_get_filename(&zip, number, nullptr, 0);
    std::string name(size, '\0');
    mz_zip_reader_get_filename(&zip, number, name.data(), size);
    name.resize(size == 0 ? 0 : size - 1);
    return name;
}

}

std::string oversized_reason(const zip_entry &entry)
{
    return "it holds more data than the " + std::to_string(entry.bytes) + " bytes it declares";
}

struct zip_reader::archive
{
    explicit archive(std::unique_ptr<std::istream> from)
            : opened(false)
            , in(std::move(from))
            , zip()
    {
        mz_zip_zero_struct(&zip);
        zip.m_pRead      = read_at;
        zip.m_pIO_opaque = in.get();
        opened           = mz_zip_reader_init(&zip, size_of(*in), MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY) != MZ_FALSE;
    }

    archive(const archive &)            = delete;
    archive &operator=(const archive &) = delete;

    ~archive()
    {
        if(opened)
            mz_zip_reader_end(&zip);
    }

    bool opened;
    std::unique_ptr<std::istream> in;
    mz_zip_archive zip;
};

zip_reader::zip_reader(std::unique_ptr<std::istream> in)
        : m_archive(std::make_unique<archive>(std::move(in)))
{
}

zip_reader::~zip_reader() = default;

std::optional<std::uint64_t> zip_reader::count() const
{
    return m_archive->opened ? std::optional<std::uint64_t>{mz_zip_reader_get_num_files(&m_archive->zip)} : std::nullopt;
}

std::optional<std::vector<zip_entry>> zip_reader::entries()
{
    if(!m_archive->opened)
        return std::nullopt;
    std::vector<zip_entry> listed;
    const mz_uint count = mz_zip_reader_get_num_files(&m_archive->zip);
    listed.reserve(count);
    for(mz_uint number = 0; number < count; ++number)
    {
        mz_zip_archive_file_stat stat;
        if(!mz_zip_reader_file_stat(&m_archive->zip, number, &stat))
            return std::nullopt;
        listed.push_back({full_name(m_archive->zip, number), stat.m_uncomp_size, number, stat.m_external_attr, stat.m_is_encrypted != MZ_FALSE, stat.m_is_supported != MZ_FALSE});
    }
    return listed;
}

read_outcome zip_reader::read(const zip_entry &entry, const chunk_cb &take_cb)
{
    bool within          = true;
    std::uint64_t taken  = 0;
    chunk_cb counting_cb = [&](std::string_view bytes)
    {
        within = bytes.size() <= entry.bytes - taken;
        if(within)
            taken += bytes.size();
        return within && take_cb(bytes);
    };
    const bool extracted = mz_zip_reader_extract_to_callback(&m_archive->zip, entry.number, hand_on, &counting_cb, 0) != MZ_FALSE;
    if(!within)
        return read_outcome::oversized;
    // A success is not proof of data: for some malformed records miniz reports one and delivers nothing.
    return extracted && taken == entry.bytes ? read_outcome::whole : read_outcome::damaged;
}

}
