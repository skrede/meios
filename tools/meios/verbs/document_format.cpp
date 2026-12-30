#include "document_format.h"

#include "meios/load/root_element.h"

#include "meios/io/text_reader.h"

#include <filesystem>

namespace meios::cli
{

document_format format_of(const std::filesystem::path &path)
{
    const text_read_result text = read_text_file(path);
    return text && detail::root_element_of(*text) == "sdf" ? document_format::sdf : document_format::urdf;
}

}
