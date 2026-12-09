#ifndef HPP_GUARD_MEIOS_UNIT_YAML_ESCAPE_TREE_H
#define HPP_GUARD_MEIOS_UNIT_YAML_ESCAPE_TREE_H

#include "xacro_read_probe.h"

#include <meios/io/scratch_dir.h>

#include <string>
#include <fstream>
#include <filesystem>
#include <string_view>

namespace yaml_escape
{

inline constexpr std::string_view escaped_name = "escaped-limits.yaml";
inline constexpr std::string_view absent_name  = "absent-limits.yaml";
inline constexpr std::string_view canary       = "leak-canary-5e0d17";

// The escaping file sits beside the admitted directory inside the scratch tree, so a refusal is measured on a file
// that exists and nothing is written outside the test's own tree.
class tree
{
public:
    tree()
            : m_scratch(xacro_probe::fresh_dir())
            , m_root(m_scratch.path() / "admitted")
    {
        std::filesystem::create_directory(m_root);
        std::ofstream(escaped_file(), std::ios::binary) << "leak_canary: " << canary << '\n';
    }

    const std::filesystem::path &root() const
    {
        return m_root;
    }

    std::filesystem::path escaped_file() const
    {
        return m_scratch.path() / escaped_name;
    }

    std::string escaping_spec() const
    {
        return (m_root / ".." / escaped_name).generic_string();
    }

    std::string missing_spec() const
    {
        return (m_root / ".." / absent_name).generic_string();
    }

private:
    meios::scratch_dir m_scratch;
    std::filesystem::path m_root;
};

}

#endif
