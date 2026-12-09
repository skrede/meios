#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

#ifndef _WIN32
    #include <fcntl.h>
    #include <unistd.h>
    #include <sys/resource.h>

namespace
{

// A chain of directories whose full path exceeds the host's path limit, created through short links so that every creating
// call stays under it, and removed the same way.
class long_chain
{
public:
    long_chain(const std::filesystem::path &scratch, const std::filesystem::path &start)
            : m_hops()
            , m_scratch(scratch)
            , m_error()
            , m_linked(true)
    {
        std::filesystem::path at = start;
        for(std::int32_t level = 0; level < 24 && m_linked && !m_error; ++level)
        {
            std::filesystem::create_directory(at / name(), m_error);
            at /= name();
            if(level % 4 == 3 && !m_error)
                at = hop(at, start.filename().string());
        }
    }

    ~long_chain()
    {
        std::error_code ignored;
        for(auto link = m_hops.rbegin(); link != m_hops.rend(); ++link)
            std::filesystem::remove_all(*link / name(), ignored);
    }

    long_chain(const long_chain &)            = delete;
    long_chain &operator=(const long_chain &) = delete;

    bool linked() const
    {
        return m_linked;
    }

    const std::error_code &error() const
    {
        return m_error;
    }

private:
    static std::string name()
    {
        return std::string(200, 'd');
    }

    std::filesystem::path hop(const std::filesystem::path &at, const std::string &group)
    {
        m_hops.push_back(m_scratch / ("hop-" + group + "-" + std::to_string(m_hops.size())));
        m_linked = include_tree::linked(at, m_hops.back());
        return m_hops.back();
    }

    std::vector<std::filesystem::path> m_hops;
    std::filesystem::path m_scratch;
    std::error_code m_error;
    bool m_linked;
};

class descriptor_limit
{
public:
    explicit descriptor_limit(rlim_t spare)
            : m_saved()
            , m_lowered(false)
    {
        if(::getrlimit(RLIMIT_NOFILE, &m_saved) != 0)
            return;
        // open returns the lowest free descriptor, so the limit leaves exactly this many spare.
        const int lowest_free = ::open("/dev/null", O_RDONLY);
        if(lowest_free < 0)
            return;
        ::close(lowest_free);
        rlimit lowered   = m_saved;
        lowered.rlim_cur = static_cast<rlim_t>(lowest_free) + spare;
        m_lowered        = ::setrlimit(RLIMIT_NOFILE, &lowered) == 0;
    }

    ~descriptor_limit()
    {
        if(m_lowered)
            ::setrlimit(RLIMIT_NOFILE, &m_saved);
    }

    descriptor_limit(const descriptor_limit &)            = delete;
    descriptor_limit &operator=(const descriptor_limit &) = delete;

    bool lowered() const
    {
        return m_lowered;
    }

private:
    rlimit m_saved;
    bool m_lowered;
};

}

TEST_CASE("a directory under a ROS_PACKAGE_PATH entry that cannot be read is passed over with a warning naming it, and the walk lists every package beside it", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    ros_test::ros1_package(ws / "a", "a");
    std::vector<std::unique_ptr<long_chain>> chains;
    for(const std::string_view group : {"g1", "g2"})
    {
        ros_test::ros1_package(ws / group / "s" / "p", "p_" + std::string(group));
        chains.push_back(std::make_unique<long_chain>(held.root(), ws / group));
        if(!chains.back()->linked())
            SKIP("this host cannot create a symlink");
        INFO("creating the chain under " << group << ": " << chains.back()->error().message());
        REQUIRE(chains.back()->error() == std::error_code{});
    }
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};

    CHECK(meios::ros_package_source({ws}, {}, log).packages() == std::vector<std::string>{"a", "p_g1", "p_g2"});
    const std::vector<meios::captured_diagnostic> records = log.records();
    CHECK(records.size() == 2);
    for(const std::string_view group : {"g1", "g2"})
    {
        const std::string named = "could not read the directory \"" + (ws / group).string() + "/";
        CHECK(std::ranges::count_if(records, [&named](const meios::captured_diagnostic &record) { return record.message.find(named) != std::string::npos; }) == 1);
    }
}

TEST_CASE("a ROS_PACKAGE_PATH walk holds one directory open at a time, so a deep tree does not run it out of descriptors", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    for(const std::string_view group : {"g1", "g2"})
    {
        ros_test::ros1_package(ws / group / "s" / "p", "p_" + std::string(group));
        std::filesystem::path deep = ws / group;
        for(std::int32_t level = 0; level < 40; ++level)
            deep /= "d";
        std::filesystem::create_directories(deep);
    }
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    std::vector<std::string> listed;
    {
        const descriptor_limit limit(4);
        REQUIRE(limit.lowered());
        listed = meios::ros_package_source({ws}, {}, log).packages();
    }

    CHECK(listed == std::vector<std::string>{"p_g1", "p_g2"});
    CHECK(log.records().empty());
}

#endif
