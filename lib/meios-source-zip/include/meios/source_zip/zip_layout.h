#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_LAYOUT_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_LAYOUT_H

namespace meios
{

// How an archive's folders map to packages. The caller always says: no layout is a default, and none is inferred from
// the archive.
class zip_layout
{
public:
    // Each folder at the top of the archive is a package; a file at the top belongs to none.
    static zip_layout by_folder()
    {
        return zip_layout();
    }

private:
    zip_layout() = default;
};

}

#endif
