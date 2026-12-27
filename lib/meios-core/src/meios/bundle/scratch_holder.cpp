#include "writer_detail.h"

#include "meios/urdf/asset_uri.h"

#include "meios/io/unpacked_tree.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

// The rest of a text behind the name of a scratch directory, which is `meios-` and 32 hexadecimal digits.
std::optional<std::string_view> behind_scratch_name(std::string_view text)
{
    constexpr std::size_t digits = 32;
    if(text.size() < digits || text.substr(0, digits).find_first_not_of("0123456789abcdef") != std::string_view::npos)
        return std::nullopt;
    return text.substr(digits);
}

bool leads_into_a_tree(std::string_view rest)
{
    if(rest.empty() || (rest.front() != '/' && rest.front() != '\\') || !rest.substr(1).starts_with(unpacked_tree_dir))
        return false;
    rest.remove_prefix(1 + unpacked_tree_dir.size());
    return rest.empty() || rest.find_first_of("/\\ \t\r\n'\",;:<>") == 0;
}

// Asked of the text alone, since a writer is handed no sources that could state their trees.
bool names_an_unpacked_path(std::string_view text)
{
    constexpr std::string_view prefix = "meios-";
    for(std::size_t at = text.find(prefix); at != std::string_view::npos; at = text.find(prefix, at + 1))
        if(const std::optional<std::string_view> rest = behind_scratch_name(text.substr(at + prefix.size())); rest && leads_into_a_tree(*rest))
            return true;
    return false;
}

bool leads_from_an_archive(const reference_record &ref)
{
    return ref.resolved_path && classify_asset_uri(ref.original) == asset_uri_form::relative && names_an_unpacked_path(*ref.resolved_path);
}

}

std::optional<std::string> scratch_holder(pugi::xml_node root)
{
    const std::optional<text_holder> held = first_holder(root, names_an_unpacked_path);
    if(!held)
        return std::nullopt;
    const std::string element = "<" + std::string(held->element.name()) + ">";
    const std::string holder  = held->attribute ? "attribute '" + std::string(held->attribute.name()) + "' of " + element : "the text of " + element;
    return holder + " holds a path into an unpacked archive, which is gone once its source is";
}

std::optional<std::string> stranded_reference(const std::vector<reference_record> &refs)
{
    const auto stranded = std::ranges::find_if(refs, leads_from_an_archive);
    if(stranded == refs.end())
        return std::nullopt;
    return "the relative reference '" + stranded->original + "' finds its file in an unpacked archive alone";
}

}
