#include "meios/source_zip/zip_errc.h"

#include <string>
#include <system_error>

namespace meios
{

namespace
{

class zip_error_category final : public std::error_category
{
public:
    const char *name() const noexcept override
    {
        return "meios.zip";
    }

    std::string message(int value) const override
    {
        switch(static_cast<zip_errc>(value))
        {
            case zip_errc::refused_archive:
                return "the zip archive cannot be read or was refused";
            case zip_errc::damaged_package:
                return "the zip archive's data for the package is damaged";
            case zip_errc::damaged_entry:
                return "the zip archive's data for the file is damaged";
            case zip_errc::oversized_entry:
                return "a file in the zip archive holds more data than the archive declares";
            case zip_errc::colliding_entry:
                return "two files in the zip archive are one file on this disk";
        }
        return "unknown zip archive error";
    }
};

}

const std::error_category &zip_category() noexcept
{
    static const zip_error_category category;
    return category;
}

std::error_code make_error_code(zip_errc error) noexcept
{
    return {static_cast<int>(error), zip_category()};
}

}
