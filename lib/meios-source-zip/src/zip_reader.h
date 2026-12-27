#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_READER_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_READER_H

#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <istream>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

// As the central directory states it; no field is checked.
struct zip_entry
{
    std::string name;
    std::uint64_t bytes;
    std::uint32_t number;
    std::uint32_t attributes;
    bool encrypted;
    bool supported;
};

class zip_reader
{
    struct archive;

public:
    // Answers whether to go on.
    using chunk_cb = std::function<bool(std::string_view)>;

    explicit zip_reader(std::unique_ptr<std::istream> in);

    zip_reader(const zip_reader &)            = delete;
    zip_reader &operator=(const zip_reader &) = delete;

    ~zip_reader();

    // As the end of the archive states it, and empty where the stream holds no readable archive.
    std::optional<std::uint64_t> count() const;

    // Empty where one of them cannot be read, or none can.
    std::optional<std::vector<zip_entry>> entries();

    // A success is not proof of data: for some malformed records miniz reports one and delivers nothing.
    bool extract(const zip_entry &entry, chunk_cb take_cb);

private:
    std::unique_ptr<archive> m_archive;
};

}

#endif
