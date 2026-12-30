#include <meios/urdf.h>

#include <meios/source_zip/zip_source.h>

#include <meios/io/source_stack.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <fstream>
#include <variant>
#include <iostream>

namespace
{

// The path is a file only while the stack lives, so a program that needs the mesh for longer reads it now or copies it.
bool shown(const meios::visual<> &visual)
{
    const auto *shape = std::get_if<meios::mesh<>>(&visual.geom.shape);
    if(shape == nullptr || !shape->resolved_path || !std::ifstream(*shape->resolved_path).good())
        return false;
    std::cout << "  " << shape->filename << " is the file " << *shape->resolved_path << '\n';
    return true;
}

int show(const meios::model<> &robot)
{
    int meshes = 0;
    for(const meios::link<> &link : robot.links)
    {
        std::cout << link.name << ", written at " << meios::to_string(link.origin_loc.value()) << '\n';
        for(const meios::visual<> &visual : link.visuals)
            meshes += shown(visual) ? 1 : 0;
    }
    return meshes;
}

}

int main(int argc, char **argv)
{
    if(argc != 2)
    {
        std::cout << "usage: zip_source <archive.zip>\n";
        return 1;
    }
    meios::log_sink_s out(std::cout);
    meios::capturing_log_sink log(out);
    meios::source_stack sources{meios::zip_source{meios::zip_input::file(argv[1]), meios::zip_layout::by_folder(), log}};

    // The log has already said what is wrong with an archive or a description that does not load.
    const auto loaded = meios::load_urdf(meios::served_reference{"example_arm", "urdf/arm.urdf"}, meios::urdf_load_options{}, sources, log);
    if(!loaded)
        return 1;
    return loaded->robot.links.size() == 2 && show(loaded->robot) == 1 ? 0 : 1;
}
