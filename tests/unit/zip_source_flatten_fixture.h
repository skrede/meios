#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_FLATTEN_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_FLATTEN_FIXTURE_H

#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#ifdef MEIOS_TEST_ARCHIVE_ZIP
    #include <meios/archive/zip_writer.h>
#endif

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>
#include <filesystem>

// What each way of writing a model out gives: the document, the status and everything logged on the way.
namespace zip_flatten_fixture
{

struct written
{
    std::string text;
    meios::emit_status status;
    std::vector<asset_places_fixture::noted> records;
};

// One stack over the archive, or over the directory it was made of.
struct packages
{
    packages(const std::vector<zip_source_fixture::entry> &entries, bool zipped)
            : held()
            , stack()
    {
        for(const zip_source_fixture::entry &one : entries)
            held.write("ws/" + one.name, one.bytes);
        if(zipped)
            stack.source(zip_source_fixture::opened(held, entries, stack.log()));
        else
            stack.directory(held.root() / "ws");
    }

    meios::load_result load(const meios::urdf_load_options &opts = {})
    {
        asset_places_fixture::attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.xacro"}, opts);
        if(!made.loaded)
            FAIL(made.loaded.error().message);
        return std::move(*made.loaded);
    }

    include_tree::tree held;
    served_document_fixture::layered stack;
};

template<typename Write>
written heard(Write write)
{
    written out{{}, meios::emit_status::ok, {}};
    meios::log_sink_f log{asset_places_fixture::recorder{out.records}};
    write(out, log);
    zip_source_sweep::clean("heard", out.records);
    return out;
}

inline written flattened_alone(const meios::model<> &robot)
{
    return heard(
            [&](written &out, meios::log_sink &log)
            {
                std::ostringstream text;
                out.status = meios::flatten(robot, text, log).status;
                out.text   = text.str();
            });
}

inline written flattened(const meios::model<> &robot, meios::source_stack &sources)
{
    return heard(
            [&](written &out, meios::log_sink &log)
            {
                std::ostringstream text;
                out.status = meios::flatten(robot, sources, text, log).status;
                out.text   = text.str();
            });
}

inline written bundled_to_folder(const meios::model<> &robot, packages &from)
{
    return heard(
            [&](written &out, meios::log_sink &log)
            {
                meios::scanner_registry registry;
                meios::emit_result result{};
                meios::bundle_to_folder(robot, from.stack.sources(), registry, {from.held.root() / "out", "bot", {false}, false}, result, log);
                out.status = result.status;
                if(result.status == meios::emit_status::ok)
                    out.text = include_tree::read_file(from.held.root() / "out/bot.urdf");
            });
}

#ifdef MEIOS_TEST_ARCHIVE_ZIP
inline written bundled_to_zip(const meios::model<> &robot, packages &from)
{
    return heard(
            [&](written &out, meios::log_sink &log)
            {
                meios::scanner_registry registry;
                meios::emit_result result{};
                const std::filesystem::path archive = from.held.root() / "out.zip";
                meios::bundle_to_zip(robot, from.stack.sources(), registry, {archive, "bot", {false}, 6, false}, result, log);
                out.status = result.status;
                if(result.status == meios::emit_status::ok)
                    out.text =
                            include_tree::read_file(meios::zip_source{meios::zip_input::file(archive), meios::zip_layout::one_package("out"), log}.path_of("out", "bot.urdf").value());
            });
}
#endif

inline std::vector<written> bundled(const meios::model<> &robot, packages &from)
{
    std::vector<written> out{bundled_to_folder(robot, from)};
#ifdef MEIOS_TEST_ARCHIVE_ZIP
    out.push_back(bundled_to_zip(robot, from));
#endif
    return out;
}

// One error saying what is at fault and how the model is written instead, and not a byte of the document.
inline void refused(const written &out, const std::string &names)
{
    CHECK(out.status == meios::emit_status::unwritable);
    CHECK(out.text.empty());
    REQUIRE(out.records.size() == 1);
    CHECK(out.records.front().level == meios::level::error);
    CHECK(out.records.front().code == meios::diagnostic_code::unwritable_model);
    INFO(out.records.front().message);
    CHECK(out.records.front().message.find(names) != std::string::npos);
    CHECK(out.records.front().message.find("pass the sources") != std::string::npos);
}

inline bool holds(const std::string &text, const std::string &part)
{
    INFO(text);
    return text.find(part) != std::string::npos;
}

}

#endif
