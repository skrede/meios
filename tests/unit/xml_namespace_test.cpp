#include "meios/detail/xml_namespace.h"
#include "meios/detail/text_location.h"

#include <catch2/catch_test_macros.hpp>

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <filesystem>
#include <string_view>

using meios::detail::name_fault;
using meios::detail::expanded_name;
using meios::detail::namespace_scope;
using meios::detail::declaration_fault;
using meios::detail::declaration_report;

namespace
{

pugi::xml_node named(const pugi::xml_document &doc, std::string_view name)
{
    return doc.find_node([name](pugi::xml_node node) { return std::string_view(node.name()) == name; });
}

std::vector<declaration_report> entered(namespace_scope &scope, pugi::xml_node element)
{
    std::vector<declaration_report> faults;
    scope.enter(element, true, faults);
    return faults;
}

}

namespace
{

meios::source_location counted(const std::string &text, std::ptrdiff_t offset, const std::filesystem::path &file)
{
    meios::source_location at{file, 1, 1};
    for(std::ptrdiff_t i = 0; i < offset && i < static_cast<std::ptrdiff_t>(text.size()); ++i)
    {
        const bool ends = text[static_cast<std::size_t>(i)] == '\n';
        at.line += ends ? 1 : 0;
        at.column = ends ? 1 : at.column + 1;
    }
    return at;
}

}

TEST_CASE("line_index locates every offset where counting the text up to it does")
{
    const std::filesystem::path file("lines.urdf");
    for(const std::string text : {"ab\n\ncd\n", "", "\n", "abc", "\nab", "a\n\n\n\nb", "ab\r\n\r\ncd\r\n", "\xC3\xA6\xE2\x82\xAC\nx\xC3\xB8", "ab\ncd"})
    {
        const meios::detail::line_index lines(text);
        CHECK(lines.text() == text);
        for(std::ptrdiff_t offset = -1; offset <= static_cast<std::ptrdiff_t>(text.size()) + 1; ++offset)
        {
            INFO("offset " << offset << " of " << text);
            const meios::source_location expected = counted(text, offset, file);
            const meios::source_location found    = lines.locate(offset, file);
            CHECK(found.file == expected.file);
            CHECK(found.line == expected.line);
            CHECK(found.column == expected.column);
        }
    }
}

TEST_CASE("a prefixed binding and the default resolve element names, and attributes ignore the default")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<foo:x xmlns:foo="urn:f" xmlns="urn:y"/>)"));
    namespace_scope scope;
    CHECK(entered(scope, doc.document_element()).empty());
    expanded_name name;
    CHECK(scope.element_name("foo:x", name) == name_fault::none);
    CHECK((name.ns == "urn:f" && name.local == "x"));
    CHECK(scope.element_name("c", name) == name_fault::none);
    CHECK((name.ns == "urn:y" && name.local == "c"));
    CHECK(scope.attribute_name("q", name) == name_fault::none);
    CHECK((name.ns.empty() && name.local == "q"));
    CHECK(scope.attribute_name("foo:b", name) == name_fault::none);
    CHECK(name.ns == "urn:f");
    CHECK(scope.element_name("p:y", name) == name_fault::unbound);
}

TEST_CASE("each illegal declaration is reported once and poisons what it declares")
{
    const std::vector<std::pair<std::string, declaration_fault>> cases{
            {R"(xmlns:p="")", declaration_fault::undeclared_prefix},
            {R"(xmlns:xml="urn:other")", declaration_fault::xml_rebound},
            {R"(xmlns:p="http://www.w3.org/XML/1998/namespace")", declaration_fault::xml_uri_taken},
            {R"(xmlns:xmlns="urn:x")", declaration_fault::xmlns_declared},
            {R"(xmlns:p="http://www.w3.org/2000/xmlns/")", declaration_fault::xmlns_uri_bound},
            {R"(xmlns="http://www.w3.org/2000/xmlns/")", declaration_fault::xmlns_uri_bound},
            {R"(xmlns="http://www.w3.org/XML/1998/namespace")", declaration_fault::xml_uri_taken},
            {R"(xmlns:a:b="urn:x")", declaration_fault::malformed},
    };
    for(const auto &[declaration, fault] : cases)
    {
        pugi::xml_document doc;
        REQUIRE(doc.load_string(("<root xmlns:p=\"urn:outer\"><foo:x xmlns:foo=\"urn:f\" " + declaration + "/></root>").c_str()));
        namespace_scope scope                        = meios::detail::scope_above(named(doc, "foo:x"), named(doc, "foo:x"));
        const std::vector<declaration_report> faults = entered(scope, named(doc, "foo:x"));
        REQUIRE(faults.size() == 1);
        CHECK(faults.front().fault == fault);
        CHECK(!meios::detail::declaration_rule(fault).empty());
        expanded_name name;
        const bool poisons_p = declaration.starts_with("xmlns:p=");
        CHECK(scope.element_name("p:y", name) == (poisons_p ? name_fault::unbound : name_fault::none));
        CHECK(scope.element_name("xml:y", name) == (fault == declaration_fault::xml_rebound ? name_fault::unbound : name_fault::none));
        CHECK(scope.element_name("y", name) == (declaration.starts_with("xmlns=") ? name_fault::unbound : name_fault::none));
    }
}

TEST_CASE("the xml prefix is bound without a declaration and may be declared to its own namespace")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<x xmlns:xml="http://www.w3.org/XML/1998/namespace"/>)"));
    namespace_scope scope;
    expanded_name name;
    CHECK(scope.attribute_name("xml:lang", name) == name_fault::none);
    CHECK((name.ns == meios::detail::xml_namespace_uri && name.local == "lang"));
    CHECK(entered(scope, doc.document_element()).empty());
    CHECK(scope.attribute_name("xml:lang", name) == name_fault::none);
    CHECK(name.ns == meios::detail::xml_namespace_uri);
}

TEST_CASE("a name with more than one colon, an empty part or the prefix xmlns is malformed")
{
    const namespace_scope scope{};
    expanded_name name;
    for(std::string_view qname : {"a:b:c", ":x", "x:", "xmlns:y", "1x", ""})
    {
        CHECK(scope.element_name(qname, name) == name_fault::malformed);
        CHECK(scope.attribute_name(qname, name) == name_fault::malformed);
    }
}

TEST_CASE("namespace URIs compare as exact bytes")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<x xmlns:a="urn:A" xmlns:b="urn:a"/>)"));
    namespace_scope scope;
    entered(scope, doc.document_element());
    expanded_name first;
    expanded_name second;
    CHECK(scope.element_name("a:y", first) == name_fault::none);
    CHECK(scope.element_name("b:y", second) == name_fault::none);
    CHECK((first.ns == "urn:A" && second.ns == "urn:a"));
}

TEST_CASE("an undeclared default and a left scope restore the enclosing bindings")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<x xmlns="urn:y" xmlns:p="urn:p"><c xmlns="" xmlns:p="urn:q"/></x>)"));
    namespace_scope scope;
    entered(scope, doc.document_element());
    std::vector<declaration_report> faults;
    const std::size_t mark = scope.enter(named(doc, "c"), true, faults);
    CHECK(faults.empty());
    expanded_name name;
    CHECK(scope.element_name("c", name) == name_fault::none);
    CHECK(name.ns.empty());
    CHECK((scope.element_name("p:c", name) == name_fault::none && name.ns == "urn:q"));
    scope.leave(mark);
    CHECK((scope.element_name("c", name) == name_fault::none && name.ns == "urn:y"));
    CHECK((scope.element_name("p:c", name) == name_fault::none && name.ns == "urn:p"));
}

TEST_CASE("scope_above takes prefixed bindings from every ancestor and a default only from the captured tree")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<robot xmlns="urn:r" xmlns:foo="urn:f"><foo:x xmlns="urn:y"><c/></foo:x></robot>)"));
    expanded_name name;
    const namespace_scope at_root = meios::detail::scope_above(named(doc, "foo:x"), named(doc, "foo:x"));
    CHECK((at_root.element_name("c", name) == name_fault::none && name.ns.empty()));
    CHECK((at_root.element_name("foo:c", name) == name_fault::none && name.ns == "urn:f"));
    const namespace_scope inside = meios::detail::scope_above(named(doc, "c"), named(doc, "foo:x"));
    CHECK((inside.element_name("c", name) == name_fault::none && name.ns == "urn:y"));
}
