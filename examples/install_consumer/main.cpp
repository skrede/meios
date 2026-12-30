#include <meios/urdf.h>

#include <cstddef>
#include <iostream>
#include <filesystem>

namespace
{

// Deriving the root from argv[0], not a configure-time path, lets one binary run from the build tree and from
// the install tree, which INSTALL_RUNTIME_RELATIVE keeps alike. The fallback keeps a bare-name invocation from
// resolving against the filesystem root.
std::filesystem::path runtime_dir(const char *argv0)
{
    const std::filesystem::path self(argv0);
    return self.has_parent_path() ? self.parent_path() : std::filesystem::current_path();
}

}

int main(int, char **argv)
{
    const std::filesystem::path package_root = runtime_dir(argv[0]) / "urdf";

    meios::urdf_load_options options;
    options.package_roots.push_back(package_root);

    const auto loaded = meios::load_urdf(package_root / "example_arm" / "urdf" / "arm.urdf", options);
    if (!loaded)
    {
        std::cout << "load failed at " << meios::to_string(loaded.error().loc) << ": "
                  << loaded.error().message << '\n';
        return 1;
    }

    std::cout << "resolved \"" << loaded->robot.name << "\" from " << package_root.string() << '\n';
    std::cout << "links: " << loaded->robot.links.size() << '\n';

    return 0;
}
