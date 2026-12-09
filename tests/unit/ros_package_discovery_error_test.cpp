#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <cerrno>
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
    #include <sys/stat.h>
    #include <sys/resource.h>

namespace
{

// The chain's full path exceeds the host's path limit, so it is created and removed one name at a time relative to its
// parent's descriptor: macOS applies its 1024-byte limit to a path after expanding its links.
class long_chain
{
public:
    explicit long_chain(const std::filesystem::path &start)
            : m_error()
            , m_descriptors()
    {
        descend(::open(start.c_str(), O_RDONLY | O_DIRECTORY));
        for(std::int32_t level = 0; level < 24 && !m_error; ++level)
        {
            if(::mkdirat(m_descriptors.back(), name().c_str(), 0700) != 0)
                m_error = std::error_code(errno, std::generic_category());
            else
                descend(::openat(m_descriptors.back(), name().c_str(), O_RDONLY | O_DIRECTORY));
        }
    }

    ~long_chain()
    {
        for(std::size_t level = m_descriptors.size(); level-- > 0;)
        {
            ::close(m_descriptors[level]);
            if(level > 0)
                ::unlinkat(m_descriptors[level - 1], name().c_str(), AT_REMOVEDIR);
        }
    }

    long_chain(const long_chain &)            = delete;
    long_chain &operator=(const long_chain &) = delete;

    const std::error_code &error() const
    {
        return m_error;
    }

private:
    std::error_code m_error;
    std::vector<int> m_descriptors;

    static std::string name()
    {
        return std::string(200, 'd');
    }

    void descend(int descriptor)
    {
        if(descriptor < 0)
            m_error = std::error_code(errno, std::generic_category());
        else
            m_descriptors.push_back(descriptor);
    }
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
        // fcntl fails on a free descriptor, so the limit lands just past the spare-th free one, and descriptors the process
        // already holds take none of them.
        rlim_t limit = 0;
        for(rlim_t counted = 0; counted < spare; ++limit)
        {
            if(limit >= m_saved.rlim_max)
                return;
            if(::fcntl(static_cast<int>(limit), F_GETFD) == -1)
                ++counted;
        }
        rlimit lowered   = m_saved;
        lowered.rlim_cur = limit;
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
        chains.push_back(std::make_unique<long_chain>(ws / group));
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
