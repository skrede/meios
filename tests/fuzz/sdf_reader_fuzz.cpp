#include <meios/io.h>
#include <meios/sdf.h>
#include <meios/model.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace
{

void read_with(std::string_view source, meios::plugin_policy plugins, meios::strictness strict)
{
    meios::log_sink silent;
    meios::source_stack sources;
    meios::sdf_context context{sources, silent, meios::missing_asset::warn, plugins, strict, "fuzz.sdf", meios::completeness::none, {}};
    meios::pod_recorder<meios::closed_chain<double>> recorder(silent, meios::topology_policy::warn);
    meios::basic_parser<meios::sdf_reader> parser(context);
    parser.parse(source, recorder);
    (void)recorder.result();
}

}

// The lenient reading goes first because a refusal ends a document before most of the reader has seen it.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    const std::string_view source(reinterpret_cast<const char *>(data), size);
    read_with(source, meios::plugin_policy::drop, meios::strictness::skip);
    read_with(source, meios::plugin_policy::refuse, meios::strictness::fail);
    return 0;
}
