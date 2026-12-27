#include "meios/source_zip/zip_input.h"

#include "zip_validate.h"

#include "meios/detail/narrow_text.h"

#include <ios>
#include <cerrno>
#include <memory>
#include <string>
#include <fstream>
#include <istream>
#include <sstream>
#include <utility>
#include <variant>
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace meios
{

zip_input::zip_input(std::variant<std::filesystem::path, held_bytes> from)
        : m_from(std::move(from))
{
}

zip_input zip_input::file(std::filesystem::path path)
{
    return zip_input(std::move(path));
}

zip_input zip_input::bytes(std::string data, std::string name)
{
    return zip_input(held_bytes{std::move(data), std::move(name)});
}

std::string zip_input::name() const
{
    if(const auto *held = std::get_if<held_bytes>(&m_from))
        return detail::shown_entry(held->name);
    std::string name = detail::utf8_text(std::get<std::filesystem::path>(m_from));
    if constexpr(std::filesystem::path::preferred_separator == '\\')
        std::ranges::replace(name, '\\', '/');
    return name;
}

std::unique_ptr<std::istream> zip_input::open()
{
    if(auto *held = std::get_if<held_bytes>(&m_from))
        return std::make_unique<std::istringstream>(std::move(held->data), std::ios::binary);
    return std::make_unique<std::ifstream>(std::get<std::filesystem::path>(m_from), std::ios::binary);
}

std::error_code zip_input::open_error() const
{
    const auto *path = std::get_if<std::filesystem::path>(&m_from);
    errno            = 0;
    if(path == nullptr || std::ifstream(*path, std::ios::binary).is_open())
        return {};
    return errno != 0 ? std::error_code(errno, std::generic_category()) : make_error_code(std::errc::io_error);
}

}
