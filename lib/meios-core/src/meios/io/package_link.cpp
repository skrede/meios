#include "package_link.h"

#include "meios/io/text_reader.h"

#include <pugixml.hpp>

#include <cctype>
#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

constexpr std::size_t manifest_ceiling = std::size_t{1} << 20;

bool lies_under(std::filesystem::path directory, const std::filesystem::path &normal)
{
    directory = directory.lexically_normal();
    if(!directory.has_filename())
        directory = directory.parent_path();
    const std::filesystem::path relative = normal.lexically_relative(directory);
    return !directory.empty() && !relative.empty() && relative != std::filesystem::path(".") && *relative.begin() != std::filesystem::path("..");
}

std::string_view trimmed(std::string_view text)
{
    const auto space = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
    while(!text.empty() && space(text.front()))
        text.remove_prefix(1);
    while(!text.empty() && space(text.back()))
        text.remove_suffix(1);
    return text;
}

bool names_package(const std::filesystem::path &manifest, std::string_view package)
{
    const text_read_result text = read_text_file(manifest, manifest_ceiling);
    pugi::xml_document document;
    if(!text || !document.load_buffer(text->data(), text->size()))
        return false;
    return trimmed(document.document_element().child("name").text().as_string()) == package;
}

// ament and catkin packages do not nest, so the nearest manifest above a file owns it.
expected<std::optional<std::filesystem::path>, operation_failure> owning_directory(std::filesystem::path directory)
{
    for(;;)
    {
        std::error_code error;
        const std::filesystem::file_status status = std::filesystem::status(directory / "package.xml", error);
        if(std::filesystem::is_regular_file(status))
            return std::optional{directory};
        if(error && error != std::errc::no_such_file_or_directory && error != std::errc::not_a_directory)
            return unexpected<operation_failure>({operation_kind::status, error});
        if(directory == directory.parent_path())
            return std::optional<std::filesystem::path>{};
        directory = directory.parent_path();
    }
}

contained_read_result admit_owned(const std::filesystem::path &real, std::string_view package)
{
    const expected<std::optional<std::filesystem::path>, operation_failure> owner = owning_directory(real.parent_path());
    if(!owner)
        return unexpected<operation_failure>(owner.error());
    if(!*owner || !names_package(**owner / "package.xml", package))
        return std::optional<contained_read>{};
    return std::optional{contained_read{real, **owner, false}};
}

}

// Both readings of the spelling must name one file, so the package judged is the one opened even
// where a `..` follows a link.
contained_read_result admit_package_link(const std::filesystem::path &package_directory, std::string_view package, const std::filesystem::path &candidate)
{
    const std::filesystem::path lexical = candidate.lexically_normal();
    if(package.empty() || !candidate.is_absolute() || !lies_under(package_directory, lexical))
        return std::optional<contained_read>{};
    std::error_code error;
    const std::filesystem::path real = std::filesystem::weakly_canonical(candidate, error);
    const std::filesystem::path read = error ? std::filesystem::path{} : std::filesystem::weakly_canonical(lexical, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    if(read != real)
        return std::optional<contained_read>{};
    return admit_owned(real, package);
}

}
