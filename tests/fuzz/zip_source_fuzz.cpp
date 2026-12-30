#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <set>
#include <cstdio>
#include <string>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

const meios::served_reference document{"arm", "urdf/arm.urdf"};

void hold(bool kept, const char *promise)
{
    if(kept)
        return;
    std::fprintf(stderr, "broken promise: %s\n", promise);
    std::abort();
}

const std::filesystem::path &temporary()
{
    static const std::filesystem::path directory = std::filesystem::canonical(std::filesystem::temp_directory_path());
    return directory;
}

std::set<std::filesystem::path> names_in(const std::filesystem::path &directory)
{
    std::set<std::filesystem::path> names;
    for(const std::filesystem::directory_entry &each : std::filesystem::directory_iterator(directory))
        names.insert(each.path().filename());
    return names;
}

meios::zip_options bounded(meios::zip_damage damage)
{
    meios::zip_options options;
    options.damage      = damage;
    options.file_bytes  = 65'536;
    options.total_bytes = 262'144;
    options.entries     = 64;
    return options;
}

// A canonical path is its own spelling, so one that is equal to it climbs nowhere and passes through no link.
void judge_place(const std::filesystem::path &path, const std::filesystem::path &tree)
{
    std::error_code error;
    hold(std::filesystem::canonical(path, error) == path, "a served path is there, and spelled as the disk has it");
    hold(path.native().starts_with((tree / "").native()), "a served path lies below the source's directory");
    hold(std::filesystem::is_regular_file(path) || std::filesystem::is_directory(path), "a served path is a file or a folder");
}

void judge_package(const std::filesystem::path &package, const meios::zip_options &options)
{
    std::uint64_t total = 0;
    std::uint64_t count = 0;
    for(const std::filesystem::directory_entry &each : std::filesystem::recursive_directory_iterator(package))
    {
        const std::filesystem::file_type type = each.symlink_status().type();
        hold(type == std::filesystem::file_type::regular || type == std::filesystem::file_type::directory, "a package holds files and folders alone");
        const std::uint64_t bytes = type == std::filesystem::file_type::regular ? each.file_size() : 0;
        hold(bytes <= options.file_bytes, "no file is larger than its ceiling");
        total += bytes;
        ++count;
    }
    hold(total <= options.total_bytes, "no package is larger than the archive's ceiling");
    // As many again, for the folders that names imply.
    hold(count <= 2 * options.entries, "no package holds more files and folders than the archive's ceiling allows");
}

void judge_lookups(meios::zip_source &zip, const std::filesystem::path &tree, const meios::zip_options &options)
{
    for(const std::string &package : zip.packages())
        if(const meios::source_lookup_result found = zip.try_locate(package, ""); found && *found)
        {
            judge_place((*found)->path(), tree);
            judge_package((*found)->path(), options);
        }
    if(const meios::source_lookup_result found = zip.try_locate("arm", "meshes/x.stl"); found && *found)
        judge_place((*found)->path(), tree);
    const meios::source_lookup_result climbing = zip.try_locate("arm", "../arm/urdf/arm.urdf");
    hold(!climbing || !*climbing, "a name that climbs out of its package finds nothing");
}

void judge_surroundings(const std::filesystem::path &tree)
{
    hold(names_in(temporary()) == std::set{tree.parent_path().filename()}, "a source writes into its own scratch directory alone");
    hold(names_in(tree.parent_path()) == std::set{tree.filename()}, "a package leaves nothing beside the served ones");
}

void judge_opened(meios::zip_source zip, const meios::zip_options &options, meios::log_sink &log)
{
    const std::filesystem::path tree = meios::detail::layer_traits<meios::zip_source>::statement(zip).directories.at(0);
    judge_lookups(zip, tree, options);
    const bool described = zip.answers(document.package, document.relative);
    meios::source_stack sources(std::move(zip));
    if(described)
    {
        meios::capturing_log_sink kept(log);
        (void)meios::load_urdf(document, {}, sources, kept);
    }
    judge_surroundings(tree);
}

void judge(std::string_view bytes, const meios::zip_layout &layout, meios::zip_damage damage)
{
    meios::log_sink silent;
    const meios::zip_options options = bounded(damage);
    meios::zip_source zip{meios::zip_input::bytes(std::string(bytes), "fuzz.zip"), layout, options, silent};
    if(zip.opened())
        judge_opened(std::move(zip), options, silent);
    else
        hold(zip.packages().empty() && !zip.try_locate("arm", "meshes/x.stl"), "a refused archive fails every lookup");
    hold(names_in(temporary()).empty(), "a source leaves nothing behind");
}

}

// What a source leaves behind is told by listing the temporary directory, which therefore has to be this run's own.
extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    if(names_in(temporary()).empty())
        return 0;
    std::fputs("TMPDIR has to name an empty directory\n", stderr);
    std::exit(2);
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    const std::string_view bytes(reinterpret_cast<const char *>(data), size);
    for(const meios::zip_layout &layout : {meios::zip_layout::by_folder(), meios::zip_layout::one_package("arm"), meios::zip_layout::by_manifest()})
        for(const meios::zip_damage damage : {meios::zip_damage::refuses_package, meios::zip_damage::refuses_entry})
            judge(bytes, layout, damage);
    return 0;
}
