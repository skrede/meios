#ifndef HPP_GUARD_MEIOS_LOAD_ACQUIRE_TEXT_H
#define HPP_GUARD_MEIOS_LOAD_ACQUIRE_TEXT_H

#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include "meios/expected.h"

#include <string>
#include <filesystem>

namespace meios::detail
{

class text_reader_operations;

expected<std::string, load_error> acquire_load_text(const std::filesystem::path &path, capture_window &window);

expected<std::string, load_error> acquire_load_text(const std::filesystem::path &path, capture_window &window, const text_reader_operations &operations);

}

#endif
