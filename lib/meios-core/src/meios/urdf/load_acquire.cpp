#include "load_acquire.h"

namespace meios::detail
{

expected<load_result, load_error> drive_load(const std::filesystem::path &path, const urdf_load_options &opts, source_stack &sources, capture_window &window,
                                             const text_reader_operations &operations, load_stage_probe &probe)
{
    return drive_load(path, opts, sources, window, window.log(), operations, probe);
}

}
