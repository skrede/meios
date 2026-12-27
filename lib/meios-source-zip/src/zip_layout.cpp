#include "meios/source_zip/zip_layout.h"

#include <string>
#include <utility>
#include <variant>

namespace meios
{

zip_layout::zip_layout(std::variant<folders, single, manifests> mode)
        : m_mode(std::move(mode))
{
}

zip_layout zip_layout::by_folder()
{
    return by_folder(std::string());
}

zip_layout zip_layout::by_folder(std::string inner)
{
    return zip_layout(folders{std::move(inner)});
}

zip_layout zip_layout::one_package(std::string name)
{
    return one_package(std::move(name), std::string());
}

zip_layout zip_layout::one_package(std::string name, std::string inner)
{
    return zip_layout(single{std::move(name), std::move(inner)});
}

zip_layout zip_layout::by_manifest()
{
    return zip_layout(manifests{});
}

}
