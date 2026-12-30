#include "meios/detail/text_location.h"
#include "meios/detail/document_index.h"

#include <pugixml.hpp>

#include <catch2/catch_test_macros.hpp>

#include <tuple>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <string_view>

namespace
{

struct fixture
{
    std::string text;
    pugi::xml_document doc;

    explicit fixture(std::string source) : text(std::move(source))
    {
        REQUIRE(doc.load_buffer(text.data(), text.size()));
    }

    pugi::xml_node element() const { return doc.first_child(); }

    meios::source_location anchor() const
    {
        return meios::detail::node_location(element(), meios::detail::line_index(text), "doc.xml");
    }

    int column_of(char needle) const
    {
        const std::size_t at = text.find(needle);
        REQUIRE(at != std::string::npos);
        return meios::detail::offset_location(text, static_cast<std::ptrdiff_t>(at), "doc.xml").column;
    }

    int column_at(std::size_t offset) const
    {
        return meios::detail::offset_location(text, static_cast<std::ptrdiff_t>(offset), "doc.xml").column;
    }
};

meios::source_location refine(const fixture &f, std::size_t attr_index, std::size_t decoded_offset)
{
    return meios::detail::document_index(f.text).token(f.element(), attr_index, decoded_offset, f.anchor());
}

}

TEST_CASE("forward scan confirms the token column in a double-quoted value")
{
    fixture f("<a radius=\"${bad}\"/>");
    const meios::source_location dollar = refine(f, 0, 0);
    const meios::source_location inner = refine(f, 0, 2);

    REQUIRE(dollar.column == f.column_of('$'));
    REQUIRE(dollar.column > f.anchor().column);
    REQUIRE(inner.column == dollar.column + 2);
}

TEST_CASE("forward scan confirms the token column in a single-quoted value")
{
    fixture f("<a v='${x}'/>");
    const meios::source_location loc = refine(f, 0, 0);

    REQUIRE(loc.column == f.column_of('$'));
    REQUIRE(loc.line == 1);
}

TEST_CASE("forward scan skips element name and matches the target attribute by index")
{
    fixture f("<a first=\"1\" second=\"${y}\"/>");
    const meios::source_location loc = refine(f, 1, 0);

    REQUIRE(loc.column == f.column_of('$'));
}

TEST_CASE("forward scan handles a multi-line start tag")
{
    fixture f("<a\n  b=\"1\"\n  c=\"${z}\"/>");
    const meios::source_location loc = refine(f, 1, 0);

    REQUIRE(loc.column == f.column_of('$'));
    REQUIRE(loc.column > 0);
}

TEST_CASE("forward scan accounts for an entity before the token")
{
    fixture f("<a v=\"&amp;${w}\"/>");
    // Decoded value is "&${w}": index 0 is the decoded '&', index 1 the '$'.
    const meios::source_location loc = refine(f, 0, 1);

    REQUIRE(loc.column == f.column_of('$'));
}

TEST_CASE("forward scan places the token after a numeric reference wider than 32 bits")
{
    fixture f("<a v=\"&#x100000041;${nope}\"/>");
    // pugixml accumulates a numeric reference in 32 bits, so this one decodes to U+0041 and '$' is decoded index 1.
    const meios::source_location loc = refine(f, 0, 1);

    REQUIRE(std::string_view(f.element().attribute("v").value()) == "A${nope}");
    REQUIRE(loc.column == 20);
    REQUIRE(loc.column == f.column_of('$'));
}

TEST_CASE("forward scan is bounded only by the matching quote")
{
    fixture f("<a v=\"x>'y${q}\"/>");
    // '>' and the opposite quote appear inside the value; decoded index of '$' is 4.
    const meios::source_location loc = refine(f, 0, 4);

    REQUIRE(loc.column == f.column_of('$'));
}

TEST_CASE("forward scan matches duplicate attribute names positionally")
{
    fixture f("<a p=\"11\" p=\"${dup}\"/>");
    REQUIRE(f.element().attribute("p"));
    const meios::source_location loc = refine(f, 1, 0);

    REQUIRE(loc.column == f.column_of('$'));
}

TEST_CASE("forward scan handles a CRLF inside the value under wconv")
{
    fixture f("<a v=\"x\r\ny${r}\"/>");
    // wconv collapses CRLF to a single space: decoded "x y${r}", '$' at decoded index 3.
    const meios::source_location loc = refine(f, 0, 3);
    const std::size_t raw_dollar = f.text.find('$');

    REQUIRE(loc.column == f.column_at(raw_dollar));
    REQUIRE(loc.line == 2);
}

TEST_CASE("forward scan degrades to value-start when the decode diverges")
{
    // The raw text differs from the parsed value bytes at the same length and tag structure, so the self-check fails
    // and the column degrades to the value start.
    fixture f("<a v=\"hello\"/>");
    const std::size_t value_start = f.text.find("hello");
    const meios::source_location loc = meios::detail::document_index("<a v=\"hELLo\"/>").token(f.element(), 0, 2, f.anchor());

    REQUIRE(loc.column == f.column_at(value_start));
    REQUIRE(loc.column != f.column_at(value_start + 2));
    REQUIRE(loc.line > 0);
    REQUIRE(loc.column > 0);
}

TEST_CASE("forward scan degrades to value-start when the token offset is out of range")
{
    fixture f("<a v=\"${q}\"/>");
    const std::size_t value_start = f.text.find("${q}");
    const meios::source_location loc = refine(f, 0, 999);

    REQUIRE(loc.column == f.column_at(value_start));
    REQUIRE(loc.column > 0);
}

TEST_CASE("forward scan degrades to the node anchor when the attribute is absent")
{
    fixture f("<a v=\"${q}\"/>");
    const meios::source_location loc = refine(f, 5, 0);

    REQUIRE(loc.column == f.anchor().column);
    REQUIRE(loc.line == f.anchor().line);
}

TEST_CASE("forward scan degrades to the node anchor for a synthesized node")
{
    pugi::xml_document doc;
    pugi::xml_node node = doc.append_child("x");
    node.append_attribute("v").set_value("${q}");
    const meios::source_location fallback{ "doc.xml", 7, 3 };
    const meios::source_location loc = meios::detail::document_index("<x v=\"${q}\"/>").token(node, 0, 0, fallback);

    REQUIRE(loc.line == fallback.line);
    REQUIRE(loc.column == fallback.column);
}

TEST_CASE("one index answers the tokens of several tags in any order as a fresh index does")
{
    const fixture f("<a p=\"${x}\" q=\"&amp;${y}\">\n  <b r='12 ${z}' s=\"\"/>\n</a>");
    const pugi::xml_node outer = f.element(), inner = outer.child("b");
    const std::vector<std::tuple<pugi::xml_node, std::size_t, std::size_t>> asked{{outer, 0, 0}, {inner, 0, 3}, {outer, 1, 1}, {outer, 0, 2}, {inner, 1, 0}, {inner, 0, 4},
                                                                                  {outer, 1, 9}, {outer, 2, 0}, {inner, 0, 0}, {outer, 1, 0}};
    meios::detail::document_index shared(f.text);
    for(const auto &[host, attr_index, offset] : asked)
    {
        INFO(host.name() << ", attribute " << attr_index << ", offset " << offset);
        const meios::source_location fresh = meios::detail::document_index(f.text).token(host, attr_index, offset, f.anchor());
        const meios::source_location found = shared.token(host, attr_index, offset, f.anchor());
        CHECK(std::pair(found.line, found.column) == std::pair(fresh.line, fresh.column));
    }
}
