#include "meios/detail/asset_origins.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/xacro/core_evaluator.h>

#include <meios/sink/world_recorder.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

using meios::detail::writing_file;
using meios::detail::asset_origins;
using meios::detail::filename_record;
using meios::detail::origin_recorder;
using meios::detail::filename_elements;

namespace
{

const std::vector<writing_file> two_files{{"top.xacro", std::nullopt}, {"part.xacro", std::nullopt}};

asset_origins meshes_of(const std::vector<std::uint32_t> &files)
{
    std::vector<filename_record> records;
    for(const std::uint32_t file : files)
        records.push_back({"mesh", file});
    return {two_files, std::move(records)};
}

bool aligns(asset_origins origins, std::string_view text)
{
    pugi::xml_document document;
    document.load_buffer(text.data(), text.size());
    return origins.align(document);
}

std::vector<std::string> values_in(const pugi::xml_document &document)
{
    std::vector<std::string> values;
    for(const pugi::xml_node element : filename_elements(document))
        values.push_back(std::string(element.name()) + '=' + element.attribute("filename").value());
    return values;
}

}

TEST_CASE("an aligned table answers each element's own file", "[urdf][mesh][xacro]")
{
    pugi::xml_document document;
    document.load_string("<r><mesh filename='a'/><b><mesh filename='b'/></b><mesh/></r>");
    asset_origins origins = meshes_of({1, 0});

    REQUIRE(origins.align(document));
    CHECK(origins.writer_of(document.child("r").child("mesh")).named == "part.xacro");
    CHECK(origins.writer_of(document.child("r").child("b").child("mesh")).named == "top.xacro");
}

TEST_CASE("a table does not align with a document of other elements than those recorded", "[urdf][mesh][xacro]")
{
    CHECK(aligns(meshes_of({0, 1}), "<r><mesh filename='a'/><mesh filename='b'/></r>"));
    CHECK_FALSE(aligns(meshes_of({0, 1}), "<r><mesh filename='a'/></r>"));
    CHECK_FALSE(aligns(meshes_of({0, 1}), "<r><mesh filename='a'/><mesh filename='b'/><mesh filename='c'/></r>"));
    CHECK_FALSE(aligns(meshes_of({0, 1}), "<r><mesh filename='a'/><texture filename='b'/></r>"));
    CHECK_FALSE(aligns(meshes_of({}), "<r><mesh filename='a'/></r>"));
    CHECK(aligns(meshes_of({}), "<r><mesh/><mesh x:filename='a'/></r>"));
    CHECK(aligns(meshes_of({}), ""));
}

TEST_CASE("a document that was not expanded is the top-level document's throughout", "[urdf][mesh]")
{
    pugi::xml_document document;
    document.load_string("<r><mesh filename='a'/></r>");
    asset_origins origins(writing_file{"top.urdf", std::nullopt});

    REQUIRE(origins.align(document));
    CHECK(origins.writer_of(document.child("r").child("mesh")).named == "top.urdf");
}

TEST_CASE("an element nobody recorded leaves no table", "[xacro][mesh]")
{
    pugi::xml_document document;
    document.load_string("<r><mesh filename='a'/><mesh filename='b'/></r>");
    origin_recorder recorder;
    recorder.enter({"top.xacro", std::nullopt});
    recorder.record(document.child("r").first_child(), 0);
    CHECK_FALSE(recorder.origins_of(document).has_value());

    recorder.record(document.child("r").last_child(), recorder.enter({"part.xacro", std::nullopt}));
    std::optional<asset_origins> origins = recorder.origins_of(document);
    REQUIRE(origins.has_value());
    REQUIRE(origins->align(document));
    CHECK(origins->writer_of(document.child("r").last_child()).named == "part.xacro");
}

TEST_CASE("serializing a document and parsing it again keeps its elements with a filename", "[xacro][mesh]")
{
    pugi::xml_document written;
    pugi::xml_node root = written.append_child("r");
    root.append_child("mesh").append_attribute("filename").set_value("a&'\"<\n\tb");
    root.append_child(pugi::node_cdata).set_value("<mesh filename='no'/>]]><mesh filename='no'/>");
    root.append_child(pugi::node_pcdata).set_value("<mesh filename='no'/>");
    root.append_child("texture").append_attribute("filename").set_value("");
    std::ostringstream text;
    written.save(text, "", pugi::format_raw);

    pugi::xml_document read;
    REQUIRE(read.load_string(text.str().c_str(), pugi::parse_default | pugi::parse_comments | pugi::parse_ws_pcdata));
    CHECK(values_in(read).size() == 2);
    CHECK(values_in(read) == values_in(written));
}

TEST_CASE("a deeply nested document aligns without exhausting the stack", "[urdf][mesh][depth]")
{
    constexpr std::size_t levels = 20'000;
    std::string text;
    for(std::size_t i = 0; i < levels; ++i)
        text += "<v>";
    text += "<mesh filename='a'/>";
    for(std::size_t i = 0; i < levels; ++i)
        text += "</v>";

    CHECK(aligns(meshes_of({1}), text));
}

TEST_CASE("the reader refuses a document its table does not align with and reads nothing", "[urdf][mesh][diagnostic]")
{
    std::ostringstream written;
    meios::log_sink_s inner{written};
    meios::capturing_log_sink log{inner};
    meios::source_stack sources;
    meios::core_evaluator eval;
    asset_origins origins = meshes_of({1});
    meios::parse_context context{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::warn, meios::material_policy::warn, meios::strictness::warn, "top.xacro"};
    context.origins = std::ref(origins);
    meios::world_recorder recorder(log, meios::topology_policy::warn);
    meios::basic_parser<meios::urdf_reader>(context).parse("\n<robot name=\"r\"><link name=\"a\"/></robot>", recorder);

    CHECK(recorder.take_model().links.empty());
    REQUIRE(log.records().size() == 1);
    CHECK(log.records().front().code == meios::diagnostic_code::xacro_structural_error);
    CHECK(log.records().front().loc.line == 2);
}
