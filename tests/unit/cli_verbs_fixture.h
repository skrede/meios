#ifndef HPP_GUARD_MEIOS_UNIT_CLI_VERBS_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_CLI_VERBS_FIXTURE_H

#include <string>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

inline std::string fixture(const std::string &name)
{
    return (std::filesystem::path(MEIOS_URDF_FIXTURE_DIR) / name).string();
}

class cout_capture
{
public:
    cout_capture()
            : m_buffer()
            , m_saved(std::cout.rdbuf(m_buffer.rdbuf()))
    {
    }

    ~cout_capture()
    {
        std::cout.rdbuf(m_saved);
    }

    cout_capture(const cout_capture &)            = delete;
    cout_capture &operator=(const cout_capture &) = delete;

    std::string str() const
    {
        return m_buffer.str();
    }

private:
    std::ostringstream m_buffer;
    std::streambuf *m_saved;
};

// Verbs relay typed diagnostics through a log_sink_s bound to std::cerr, so swapping its rdbuf captures what a
// failing verb writes.
class cerr_capture
{
public:
    cerr_capture()
            : m_buffer()
            , m_saved(std::cerr.rdbuf(m_buffer.rdbuf()))
    {
    }

    ~cerr_capture()
    {
        std::cerr.rdbuf(m_saved);
    }

    cerr_capture(const cerr_capture &)            = delete;
    cerr_capture &operator=(const cerr_capture &) = delete;

    std::string str() const
    {
        return m_buffer.str();
    }

private:
    std::ostringstream m_buffer;
    std::streambuf *m_saved;
};

inline std::size_t occurrences(const std::string &haystack, const std::string &needle)
{
    std::size_t count = 0;
    for(std::size_t pos = haystack.find(needle); pos != std::string::npos; pos = haystack.find(needle, pos + needle.size()))
        ++count;
    return count;
}

// Each case names its own tree, as ctest runs them in parallel; the tree is also the working directory a bundle writes
// into, restored and removed even when a REQUIRE aborts.
class scratch_tree
{
public:
    explicit scratch_tree(const std::string &name)
            : m_root(std::filesystem::temp_directory_path() / name)
            , m_saved(std::filesystem::current_path())
    {
        std::filesystem::remove_all(m_root);
        std::filesystem::create_directories(m_root);
        std::filesystem::current_path(m_root);
    }

    ~scratch_tree()
    {
        std::error_code ec;
        std::filesystem::current_path(m_saved, ec);
        std::filesystem::remove_all(m_root, ec);
    }

    scratch_tree(const scratch_tree &)            = delete;
    scratch_tree &operator=(const scratch_tree &) = delete;

    std::string write(const std::string &relative, std::string_view body) const
    {
        const std::filesystem::path path = m_root / relative;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << body;
        return path.string();
    }

    std::string path(const std::string &relative) const
    {
        return (m_root / relative).string();
    }

private:
    std::filesystem::path m_root;
    std::filesystem::path m_saved;
};

}

#endif
