#include "xml_namespace_probe.h"

#include "meios/detail/xml_namespace.h"
#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using probe::coded;
using probe::nested;
using probe::capture;
using probe::captured;
using meios::diagnostic_code;

TEST_CASE("a foreign element captures its names, attributes, children, text and line")
{
    const captured result = capture("<robot xmlns:foo=\"urn:f\">\n<link name=\"l\">\n<foo:x a=\"1\" foo:b=\"2\">t<foo:y>u</foo:y></foo:x></link></robot>", "foo:x");
    REQUIRE(result.node);
    const meios::extension_node &node = *result.node;
    CHECK((node.ns == "urn:f" && node.local == "x" && node.text == "t" && node.loc.line == 3 && node.loc.file == "capture.urdf"));
    REQUIRE(node.attributes.size() == 2);
    CHECK((node.attributes[0].ns.empty() && node.attributes[0].local == "a" && node.attributes[0].value == "1"));
    CHECK((node.attributes[1].ns == "urn:f" && node.attributes[1].local == "b" && node.attributes[1].value == "2"));
    REQUIRE(node.children.size() == 1);
    CHECK((node.children[0].ns == "urn:f" && node.children[0].local == "y" && node.children[0].text == "u"));
    CHECK(result.notes.empty());
}

TEST_CASE("an attribute is located on the line its value starts on")
{
    const captured result = capture("<foo:x xmlns:foo=\"urn:f\"\n       a=\"1\"\n       foo:b=\"2\"/>", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->attributes.size() == 2);
    CHECK((result.node->loc.line == 1 && result.node->attributes[0].loc.line == 2 && result.node->attributes[1].loc.line == 3));
}

TEST_CASE("a default declared in the captured tree applies to unprefixed child elements and never to attributes")
{
    const captured result = capture(R"(<r xmlns:foo="urn:f"><foo:x xmlns="urn:y"><c q="1"/><c xmlns=""/></foo:x></r>)", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->children.size() == 2);
    const meios::extension_node &first = result.node->children[0];
    CHECK((first.ns == "urn:y" && first.local == "c" && first.attributes.size() == 1 && first.attributes[0].ns.empty()));
    CHECK(result.node->children[1].ns.empty());
    CHECK(result.notes.empty());
}

TEST_CASE("a default declared above the captured root does not apply inside it")
{
    const captured result = capture(R"(<robot xmlns="urn:r" xmlns:foo="urn:f"><foo:x><c/></foo:x></robot>)", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->children.size() == 1);
    CHECK(result.node->children[0].ns.empty());
}

TEST_CASE("an unbound prefix drops the element or the attribute with a located warning")
{
    const captured result = capture("<foo:x xmlns:foo=\"urn:f\">\n<p:y/>\n<foo:z p:a=\"1\" b=\"2\"/>\n</foo:x>", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->children.size() == 1);
    const meios::extension_node &kept = result.node->children[0];
    CHECK((kept.local == "z" && kept.attributes.size() == 1 && kept.attributes[0].local == "b"));
    REQUIRE(result.notes.size() == 2);
    CHECK((coded(result, diagnostic_code::unbound_prefix, "<p:y>") == 1 && result.notes[0].loc.line == 2));
    CHECK((coded(result, diagnostic_code::unbound_prefix, "'p:a'") == 1 && result.notes[1].loc.line == 3));
}

TEST_CASE("an illegal declaration is warned once and its prefix never falls back to an outer binding")
{
    for(const char *declaration : {R"(xmlns:p="")", R"(xmlns:xml="urn:other")", R"(xmlns:q="http://www.w3.org/XML/1998/namespace")", R"(xmlns:xmlns="urn:x")",
                                   R"(xmlns:r="http://www.w3.org/2000/xmlns/")", R"(xmlns="http://www.w3.org/2000/xmlns/")"})
    {
        const captured result = capture(std::string(R"(<robot xmlns:foo="urn:f"><foo:x )") + declaration + "/></robot>", "foo:x");
        CHECK(result.node);
        CHECK((result.notes.size() == 1 && coded(result, diagnostic_code::unbound_prefix, "<foo:x>") == 1));
    }
    const captured poisoned = capture(R"(<robot xmlns:p="urn:outer" xmlns:foo="urn:f"><foo:x xmlns:p=""><p:y/></foo:x></robot>)", "foo:x");
    REQUIRE(poisoned.node);
    CHECK(poisoned.node->children.empty());
    CHECK((poisoned.notes.size() == 2 && coded(poisoned, diagnostic_code::unbound_prefix, "<p:y>") == 1));
}

TEST_CASE("the xml prefix is kept in the XML namespace, and declaring it to that namespace is legal")
{
    const captured result = capture(R"(<foo:x xmlns:foo="urn:f" xmlns:xml="http://www.w3.org/XML/1998/namespace" xml:lang="en"/>)", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->attributes.size() == 1);
    CHECK((result.node->attributes[0].ns == meios::detail::xml_namespace_uri && result.node->attributes[0].local == "lang"));
    CHECK(result.notes.empty());
}

TEST_CASE("a malformed qualified name is dropped with a warning")
{
    const captured result = capture(R"(<foo:x xmlns:foo="urn:f" a:b:c="1"><a:b:c/><x:/><xmlns:y/><foo:k/></foo:x>)", "foo:x");
    REQUIRE(result.node);
    CHECK((result.node->attributes.empty() && result.node->children.size() == 1));
    CHECK(coded(result, diagnostic_code::unbound_prefix) == 4);
}

TEST_CASE("namespaces differing only in case are two namespaces")
{
    const captured result = capture(R"(<foo:x xmlns:foo="urn:f" xmlns:a="urn:A" xmlns:b="urn:a"><a:y/><b:y/></foo:x>)", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->children.size() == 2);
    CHECK((result.node->children[0].ns == "urn:A" && result.node->children[1].ns == "urn:a"));
}

TEST_CASE("an empty element is empty, and text is trimmed of XML white space at both ends only")
{
    const captured empty = capture(R"(<foo:x xmlns:foo="urn:f"/>)", "foo:x");
    REQUIRE(empty.node);
    CHECK((empty.node->attributes.empty() && empty.node->children.empty() && empty.node->text.empty()));
    const captured blank = capture("<foo:x xmlns:foo=\"urn:f\">  \n\t </foo:x>", "foo:x");
    REQUIRE(blank.node);
    CHECK(blank.node->text.empty());
    const captured spaced = capture("<foo:x xmlns:foo=\"urn:f\"> \n a <!-- c --> b\t\r\n</foo:x>", "foo:x");
    REQUIRE(spaced.node);
    CHECK(spaced.node->text == "a  b");
}

TEST_CASE("no namespace declaration is captured as an attribute")
{
    const captured result = capture(R"(<foo:x xmlns:foo="urn:f" xmlns="urn:y" xmlns:z="urn:z" a="1"><c xmlns:w="urn:w"/></foo:x>)", "foo:x");
    REQUIRE(result.node);
    REQUIRE(result.node->attributes.size() == 1);
    CHECK(result.node->attributes[0].local == "a");
    REQUIRE(result.node->children.size() == 1);
    CHECK(result.node->children[0].attributes.empty());
}

TEST_CASE("a tree of the maximum depth is delivered whole and one level more is dropped at the root")
{
    CHECK(capture(nested(meios::detail::max_capture_depth), "foo:x").node);
    const captured deeper = capture(nested(meios::detail::max_capture_depth + 1), "foo:x");
    CHECK(!deeper.node);
    CHECK((deeper.notes.size() == 1 && coded(deeper, diagnostic_code::foreign_element_dropped) == 1 && deeper.notes[0].loc.line == 1));
}

TEST_CASE("a document nesting a hundred thousand foreign elements returns with one warning")
{
    const captured result = capture(nested(100000), "foo:x");
    CHECK(!result.node);
    CHECK(coded(result, diagnostic_code::foreign_element_dropped) == 1);
}

TEST_CASE("the literal xacro prefix is dropped whatever it is bound to")
{
    for(const char *uri : {"http://www.ros.org/wiki/xacro", "urn:not-xacro"})
    {
        const captured result = capture(std::string(R"(<foo:x xmlns:foo="urn:f" xmlns:xacro=")") + uri + R"(" xacro:bar="1"><xacro:foo/></foo:x>)", "foo:x");
        REQUIRE(result.node);
        CHECK((result.node->attributes.empty() && result.node->children.empty()));
        CHECK((coded(result, diagnostic_code::unknown_element, "xacro") == 1 && coded(result, diagnostic_code::unknown_attribute, "xacro") == 1));
    }
}

TEST_CASE("a prefix bound to a xacro namespace is xacro, and a near miss is an ordinary namespace")
{
    const captured xacro = capture(R"(<foo:x xmlns:foo="urn:f" xmlns:x="http://wiki.ros.org/xacro" x:a="1"><x:if/></foo:x>)", "foo:x");
    REQUIRE(xacro.node);
    CHECK((xacro.node->attributes.empty() && xacro.node->children.empty() && xacro.notes.size() == 2));
    const captured near = capture(R"(<foo:x xmlns:foo="urn:f" xmlns:x="http://ros.org/wiki/xacro/" xmlns:XACRO="urn:u" x:a="1"><x:if/><XACRO:y/></foo:x>)", "foo:x");
    REQUIRE(near.node);
    REQUIRE((near.node->attributes.size() == 1 && near.node->children.size() == 2));
    CHECK((near.node->children[0].ns == "http://ros.org/wiki/xacro/" && near.node->children[1].ns == "urn:u" && near.notes.empty()));
}
