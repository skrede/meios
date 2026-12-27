#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_LAYOUT_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_LAYOUT_H

#include <string>
#include <variant>

namespace meios
{

namespace detail
{

class zip_index;

}

// How an archive's folders map to packages. The caller always says: no layout is a default, and none is inferred from
// the archive. An inner folder is written with `/` between its elements and found by its exact bytes; an archive that
// does not hold it is refused. An empty one is the archive's root. A file outside every package is never served.
class zip_layout
{
    struct folders
    {
        std::string inner;
    };

    struct single
    {
        std::string name;
        std::string inner;
    };

    struct manifests
    {
    };

public:
    // Each folder at the top of the archive, or directly inside the inner folder, is a package of that folder's name.
    static zip_layout by_folder();
    static zip_layout by_folder(std::string inner);

    // The whole archive, or the inner folder, is one package of the name given.
    static zip_layout one_package(std::string name);
    static zip_layout one_package(std::string name, std::string inner);

    // Each folder holding a package.xml is a package of the name that file gives, wherever it lies. As in a ROS
    // workspace, no package is looked for below another, except below one at the archive's root, and a CATKIN_IGNORE file
    // hides its folder. Two packages of one name refuse the archive.
    static zip_layout by_manifest();

private:
    std::variant<folders, single, manifests> m_mode;

    explicit zip_layout(std::variant<folders, single, manifests> mode);

    friend class detail::zip_index;
};

}

#endif
