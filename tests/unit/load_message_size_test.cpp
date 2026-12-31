#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <fstream>
#include <filesystem>

TEST_CASE("the messages of a load do not grow with the names in it", "[load]")
{
    const std::string name(20000, 'a');
    std::string text = "<robot name=\"r\"><link name=\"" + name + "\"/><link name=\"b\"/>";
    for(std::size_t at = 0; at < 500; ++at)
        text += "<joint name=\"j" + std::to_string(at) + "\" type=\"fixed\"><parent link=\"" + (at == 0 ? name : "b") + "\"/><child link=\"" + (at == 0 ? "b" : name) + "\"/></joint>";
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "meios_load_scale_long_name.urdf";
    std::ofstream(path, std::ios::binary) << text << "</robot>";
    meios::log_sink silent;
    meios::source_stack sources;
    meios::capturing_log_sink log(silent);
    const auto loaded = meios::load_urdf(path, meios::urdf_load_options{}, sources, log);
    std::filesystem::remove(path);
    CHECK_FALSE(loaded.has_value());
    CHECK(log.size() >= 499);
    std::size_t bytes = 0;
    for(const meios::captured_diagnostic &one : log.records())
        bytes += one.message.size();
    CHECK(bytes < 1000 * log.size());
}
