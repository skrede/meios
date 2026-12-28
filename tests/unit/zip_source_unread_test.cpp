#include "zip_reader.h"
#include "zip_unpack.h"
#include "zip_package.h"
#include "zip_manifests.h"

#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_options.h>

#include <meios/io/unpacked_tree.h>

#include <meios/expected.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <ios>
#include <memory>
#include <string>
#include <vector>
#include <istream>
#include <sstream>
#include <utility>
#include <optional>
#include <filesystem>
#include <functional>
#include <system_error>

using meios::zip_damage;

namespace
{

// How a file stops giving its bytes. Only some standard libraries tell a read that failed from the end of the file, so
// both are here, beside a medium that is gone and a file that really became shorter.
enum class trouble
{
    none,
    throws,
    falls_short,
    gone,
    shortened,
};

class troubled_buffer final : public std::stringbuf
{
public:
    troubled_buffer(const std::string &bytes, const trouble &now)
            : std::stringbuf(bytes, std::ios::in | std::ios::binary)
            , m_now(now)
    {
    }

protected:
    std::streamsize xsgetn(char *out, std::streamsize count) override
    {
        if(m_now == trouble::throws)
            throw std::ios_base::failure("the medium failed");
        return m_now == trouble::none ? std::stringbuf::xsgetn(out, count) : 0;
    }

    pos_type seekoff(off_type offset, std::ios_base::seekdir from, std::ios_base::openmode which) override
    {
        if(m_now == trouble::gone)
            return pos_type(off_type(-1));
        return m_now == trouble::shortened && from == std::ios::end ? pos_type(off_type(1)) : std::stringbuf::seekoff(offset, from, which);
    }

    pos_type seekpos(pos_type at, std::ios_base::openmode which) override
    {
        return m_now == trouble::gone ? pos_type(off_type(-1)) : std::stringbuf::seekpos(at, which);
    }

private:
    std::reference_wrapper<const trouble> m_now;
};

class troubled_stream final : public std::istream
{
public:
    troubled_stream(const std::string &bytes, const trouble &now)
            : std::istream(nullptr)
            , m_buffer(bytes, now)
    {
        rdbuf(&m_buffer);
    }

private:
    troubled_buffer m_buffer;
};

struct opened_reader
{
    explicit opened_reader(const std::vector<zip_source_fixture::entry> &entries)
            : now(trouble::none)
            , reader(std::make_unique<troubled_stream>(zip_source_fixture::archived(entries), now))
            , whole(meios::detail::whole_archive(reader.entries().value()))
    {
    }

    trouble now;
    meios::detail::zip_reader reader;
    meios::detail::zip_package whole;
};

meios::expected<std::vector<std::string>, meios::detail::unpack_fault> unpacked(trouble now, zip_damage damage)
{
    const include_tree::tree scratch;
    std::filesystem::create_directory(scratch.root() / meios::detail::unpacked_tree_dir);
    opened_reader arm({{"link.stl", "solid"}});
    arm.now   = now;
    auto done = unpack_package(arm.reader, "arm", arm.whole, scratch.root(), damage);
    CHECK(std::filesystem::exists(scratch.root() / meios::detail::unpacked_tree_dir / "arm") == done.has_value());
    return done;
}

constexpr trouble failures[]   = {trouble::throws, trouble::falls_short, trouble::gone};
constexpr zip_damage damages[] = {zip_damage::refuses_package, zip_damage::refuses_entry};

}

TEST_CASE("an archive that cannot be read refuses the package under both settings for damage", "[io][zip][source]")
{
    for(const trouble now : failures)
        for(const zip_damage damage : damages)
        {
            CAPTURE(static_cast<int>(now), static_cast<int>(damage));
            const auto failed = unpacked(now, damage);
            REQUIRE_FALSE(failed.has_value());
            CHECK(failed.error().code == meios::diagnostic_code::unreadable_archive);
            CHECK(failed.error().native == std::errc::io_error);
            CHECK(failed.error().reason == "the archive could not be read");
        }
}

TEST_CASE("an archive file that became shorter is damage", "[io][zip][source]")
{
    const auto refused = unpacked(trouble::shortened, zip_damage::refuses_package);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().native == meios::zip_errc::damaged_package);

    const auto served = unpacked(trouble::shortened, zip_damage::refuses_entry);
    REQUIRE(served.has_value());
    CHECK(*served == std::vector<std::string>{"link.stl"});
}

TEST_CASE("a manifest that cannot be read refuses the archive under both settings for damage", "[io][zip][source]")
{
    for(const trouble now : failures)
        for(const zip_damage damage : damages)
        {
            CAPTURE(static_cast<int>(now), static_cast<int>(damage));
            opened_reader arm({{"arm/package.xml", "<package><name>arm</name></package>"}});
            arm.now           = now;
            const auto failed = read_manifests(arm.reader, arm.whole, damage);
            REQUIRE_FALSE(failed.has_value());
            CHECK(failed.error().entry == "arm/package.xml");
            CHECK(failed.error().code == meios::diagnostic_code::unreadable_archive);
            CHECK(failed.error().reason == "the archive could not be read");
        }
}

TEST_CASE("a file that cannot be read when it is opened is told from one that is no archive", "[io][zip][source]")
{
    const std::string archive = zip_source_fixture::archived({{"arm/link.stl", "solid"}});
    for(const trouble now : failures)
    {
        CAPTURE(static_cast<int>(now));
        const meios::detail::zip_reader failed(std::make_unique<troubled_stream>(archive, now));
        CHECK_FALSE(failed.count().has_value());
        CHECK(failed.unread());
    }
    const trouble none = trouble::none;
    for(const std::string &bytes : {std::string(), std::string(64, 's'), archive.substr(0, archive.size() / 2)})
    {
        const meios::detail::zip_reader other(std::make_unique<troubled_stream>(bytes, none));
        CHECK_FALSE(other.count().has_value());
        CHECK_FALSE(other.unread());
    }
}
