#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INPUT_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_INPUT_H

#include <utility>
#include <filesystem>

namespace meios
{

class zip_input
{
public:
    static zip_input file(std::filesystem::path path)
    {
        return zip_input(std::move(path));
    }

    const std::filesystem::path &path() const noexcept
    {
        return m_path;
    }

private:
    std::filesystem::path m_path;

    explicit zip_input(std::filesystem::path path)
            : m_path(std::move(path))
    {
    }
};

}

#endif
