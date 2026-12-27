#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INPUT_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INPUT_H

#include <iosfwd>
#include <memory>
#include <string>
#include <variant>
#include <filesystem>
#include <system_error>

namespace meios
{

namespace detail
{

class zip_state;

}

// An archive in a file, or one held in memory. Both are read alike.
class zip_input
{
    struct held_bytes
    {
        std::string data;
        std::string name;
    };

public:
    static zip_input file(std::filesystem::path path);

    // Takes the bytes, so nothing of the caller's has to outlive the call. The name stands in every diagnostic where a
    // file's path would, with control characters and stray bytes in it escaped.
    static zip_input bytes(std::string data, std::string name);

private:
    std::variant<std::filesystem::path, held_bytes> m_from;

    explicit zip_input(std::variant<std::filesystem::path, held_bytes> from);

    std::string name() const;

    // Gives away the bytes, so it is asked once; the name stays.
    std::unique_ptr<std::istream> open();

    // Why the file does not open, asked only after a refusal; no error where it does, or for bytes.
    std::error_code open_error() const;

    friend class detail::zip_state;
};

}

#endif
