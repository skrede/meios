#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"

#include "meios/bundle/packaged_text.h"

#include <meios/io/source_stack.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <string_view>

using unpacked_layer_fixture::shelf;

namespace
{

struct unpacked
{
    unpacked()
            : held()
            , sources(unpacked_layer_fixture::layer(held, {{"a/x.stl", "x", shelf::listed}, {"b/x.stl", "x", shelf::listed}, {"my arm/x.stl", "x", shelf::listed}}))
            , root(unpacked_layer_fixture::unpacked_root(held).generic_string())
    {
    }

    // The text with `@` standing for the tree's directory.
    std::string rooted(std::string text) const
    {
        for(std::size_t at = text.find('@'); at != std::string::npos; at = text.find('@', at + root.size()))
            text.replace(at, 1, root);
        return text;
    }

    std::string mapped(const std::string &text) const
    {
        return meios::detail::packaged_text(meios::detail::trees_of(sources), rooted(text)).text;
    }

    include_tree::tree held;
    meios::source_stack sources;
    std::string root;
};

struct row
{
    std::string text;
    std::string expected;
};

}

TEST_CASE("each path of an unpacked tree in a text is named by package and nothing else in it changes", "[bundle][unpacked]")
{
    const unpacked tree;
    const std::vector<row> rows{{"@/a/x.stl", "package://a/x.stl"},
                                {"@/a", "package://a"},
                                {"@/a/", "package://a/"},
                                {"@/a//x.stl", "package://a/x.stl"},
                                {"  @/a/x.stl  tail/../kept  ", "  package://a/x.stl  tail/../kept  "},
                                {"file://@/a/x.stl", "package://a/x.stl"},
                                {"FILE://localhost@/a/x.stl", "package://a/x.stl"},
                                {"file:///opt/a file://@/a/x.stl", "file:///opt/a package://a/x.stl"},
                                {"@/a:@/b:/opt//c", "package://a:package://b:/opt//c"},
                                {"@/a/c.yaml,@/b/c.yaml", "package://a/c.yaml,package://b/c.yaml"},
                                {"@/a/@/b/x", "package://a/package://b/x"},
                                {"@/my arm/x.stl y", "package://my arm/x.stl y"},
                                {"/opt/a/../x \\ y", "/opt/a/../x \\ y"},
                                {"@-other/a/x.stl", tree.root + "-other/a/x.stl"},
                                {"@", tree.root},
                                {"", ""}};
    for(const row &each : rows)
    {
        CAPTURE(each.text);
        CHECK(tree.mapped(each.text) == each.expected);
    }
}

TEST_CASE("steps out of a package are folded into the package they lead to, and a climb out of the tree is left", "[bundle][unpacked]")
{
    const unpacked tree;
    const std::vector<row> rows{{"@/a/../b/x.stl", "package://b/x.stl"},
                                {"@/a/deep/../../b/x.stl", "package://b/x.stl"},
                                {"@/my arm/../b/x.stl", "package://b/x.stl"},
                                {"@/a/gone/../x.stl", "package://a/gone/../x.stl"},
                                {"@/a/x.stl ../../../b", "package://a/x.stl ../../../b"},
                                {"@/a/../../x.stl", tree.rooted("@/a/../../x.stl")},
                                {"@/a/..", tree.rooted("@/a/..")},
                                {"@/..", tree.rooted("@/..")}};
    for(const row &each : rows)
    {
        CAPTURE(each.text);
        CHECK(tree.mapped(each.text) == each.expected);
    }
}
