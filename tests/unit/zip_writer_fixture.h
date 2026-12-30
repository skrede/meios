#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_WRITER_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_WRITER_FIXTURE_H

#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/archive/zip_writer.h>

#include <miniz.h>

#include <map>
#include <string>
#include <cstddef>
#include <fstream>
#include <utility>
#include <optional>
#include <filesystem>

namespace zip_fixture
{

inline std::filesystem::path scratch_root(const std::string &suffix)
{
    const std::filesystem::path root = std::filesystem::temp_directory_path() / ("meios_zip_" + suffix);
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    return root;
}

inline std::filesystem::path write_file(const std::filesystem::path &path, const std::string &text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    return path;
}

inline std::map<std::string, std::string> read_archive(const std::filesystem::path &path)
{
    std::map<std::string, std::string> out;
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    if(!mz_zip_reader_init_file(&zip, path.string().c_str(), 0))
        return out;
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for(mz_uint i = 0; i < count; ++i)
    {
        mz_zip_archive_file_stat stat;
        if(!mz_zip_reader_file_stat(&zip, i, &stat))
            continue;
        std::size_t size = 0;
        void *raw = mz_zip_reader_extract_to_heap(&zip, i, &size, 0);
        out.emplace(stat.m_filename, std::string(static_cast<const char *>(raw), size));
        mz_free(raw);
    }
    mz_zip_reader_end(&zip);
    return out;
}

inline meios::tree<double> mesh_robot(std::string filename, std::optional<std::string> resolved)
{
    meios::mesh<double> shape{ std::move(filename), { 1.0, 1.0, 1.0 }, std::move(resolved) };
    meios::visual<double> vis{ {}, meios::geometry<double>{ std::move(shape) }, std::nullopt };
    meios::link<double> body{ "base", std::nullopt, { std::move(vis) }, {}, {}, std::nullopt };
    meios::tree<double> robot;
    robot.name = "rob";
    robot.links.push_back(std::move(body));
    return robot;
}

inline meios::model<double> mesh_model(const std::string &filename, const std::string &resolved)
{
    meios::mesh<double> shape{ filename, { 1.0, 1.0, 1.0 }, resolved };
    meios::visual<double> vis{ {}, meios::geometry<double>{ std::move(shape) }, std::nullopt };
    meios::link<double> body{ "base", std::nullopt, { std::move(vis) }, {}, {}, std::nullopt };
    meios::model<double> robot{};
    robot.name = "rob";
    robot.links.push_back(std::move(body));
    return robot;
}

template<typename Robot>
meios::emit_status bundled(const Robot &robot, const std::filesystem::path &archive, meios::log_sink &log)
{
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{ meios::emit_status::ok, 0, 0 };
    meios::bundle_to_zip(robot, sources, registry, { archive, "rob", meios::collision_options{ false }, meios::default_zip_compression, false }, out, log);
    return out.status;
}

}

#endif
