#include <meios/io/entry_name.h>

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>

namespace
{

const std::vector<std::string> atoms = {
    "/", "/", "//", "\\", ".", "..", "../", "/..", "./", "C:", "c:/", ":", " ", "a", "B", "mesh.stl", "con", "\xC3\x84", "\xE6\x97\xA5",
};

std::string generated_name()
{
    const auto piece = rc::gen::weightedOneOf<std::string>({
        {9, rc::gen::elementOf(atoms)},
        {1, rc::gen::container<std::string>(rc::gen::arbitrary<char>())},
    });
    const std::size_t count = *rc::gen::inRange<std::size_t>(0, 7);
    std::string name;
    for(const std::string &part : *rc::gen::container<std::vector<std::string>>(count, piece))
        name += part;
    return name;
}

bool accepted(const std::string &name)
{
    return !meios::detail::escaping_fault(name) && !meios::detail::unportable_fault(name);
}

bool strictly_below(const std::filesystem::path &root, const std::filesystem::path &joined)
{
    const auto [rest, inside] = std::ranges::mismatch(root, joined);
    return rest == root.end() && inside != joined.end() && !inside->empty();
}

}

TEST_CASE("an accepted name joined to a root stays strictly below it", "[io][property]")
{
    const std::filesystem::path root = std::filesystem::path("/srv/root").lexically_normal();
    std::size_t judged = 0;
    REQUIRE(rc::check("an accepted name never leaves its root", [&] {
        for(std::size_t drawn = 0; drawn < 50; ++drawn)
        {
            const std::string name = generated_name();
            if(!accepted(name))
                continue;
            ++judged;
            RC_ASSERT(strictly_below(root, (root / meios::detail::entry_path(name)).lexically_normal()));
        }
    }));
    REQUIRE(judged > 100);
}

TEST_CASE("folding a name keeps its length and is idempotent", "[io][property]")
{
    REQUIRE(rc::check("a folded name folds to itself", [] {
        const std::string name   = generated_name();
        const std::string folded = meios::detail::folded_name(name);
        RC_ASSERT(folded.size() == name.size());
        RC_ASSERT(meios::detail::folded_name(folded) == folded);
    }));
}
