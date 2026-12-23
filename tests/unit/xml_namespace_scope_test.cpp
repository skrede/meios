#include "xml_namespace_probe.h"

#include "meios/detail/xml_namespace.h"
#include "meios/detail/foreign_capture.h"

#include <catch2/catch_test_macros.hpp>

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <filesystem>

using meios::detail::name_fault;
using meios::detail::expanded_name;
using meios::detail::namespace_scope;
using meios::detail::declaration_report;

namespace
{

struct answer
{
    name_fault fault;
    std::string ns;

    bool operator==(const answer &) const = default;
};

answer resolved(const namespace_scope &scope, const std::string &qname)
{
    expanded_name name;
    const name_fault fault = scope.element_name(qname, name);
    return {fault, name.ns};
}

answer resolved_attribute(const namespace_scope &scope, const std::string &qname)
{
    expanded_name name;
    const name_fault fault = scope.attribute_name(qname, name);
    return {fault, name.ns};
}

answer searched(pugi::xml_node element, const std::string &prefix)
{
    const std::string declaration = prefix.empty() ? "xmlns" : "xmlns:" + prefix;
    for(pugi::xml_node at = element; at.type() == pugi::node_element; at = at.parent())
        if(const pugi::xml_attribute found = at.attribute(declaration.c_str()))
            return {prefix.empty() || *found.value() != '\0' ? name_fault::none : name_fault::unbound, found.value()};
    return {prefix.empty() ? name_fault::none : name_fault::unbound, {}};
}

bool agrees(const namespace_scope &scope, pugi::xml_node element)
{
    for(const std::string prefix : {"p", "q", "r", "s"})
        if(resolved(scope, prefix + ":n") != searched(element, prefix) || resolved_attribute(scope, prefix + ":n") != searched(element, prefix))
            return false;
    return resolved(scope, "n") == searched(element, {}) && resolved_attribute(scope, "n") == answer{name_fault::none, {}};
}

void compare(namespace_scope &scope, pugi::xml_node element)
{
    std::vector<declaration_report> faults;
    const std::size_t mark = scope.enter(element, true, faults);
    CHECK(agrees(scope, element));
    for(pugi::xml_node child : element.children())
    {
        compare(scope, child);
        CHECK(agrees(scope, element));
    }
    scope.leave(mark);
}

// The linear congruential generator of Numerical Recipes, whose high bits vary best.
std::uint32_t draw(std::uint32_t &state, std::uint32_t below)
{
    state = state * 1664525u + 1013904223u;
    return (state >> 16) % below;
}

std::string declared(std::uint32_t &state, std::size_t serial)
{
    std::string out;
    for(const char *name : {"xmlns", "xmlns:p", "xmlns:q", "xmlns:r", "xmlns:s"})
        if(const std::uint32_t choice = draw(state, 5); choice < 2)
            out += ' ' + std::string(name) + "=\"" + (choice == 0 ? "" : "urn:" + std::to_string(serial)) + '"';
    return out;
}

std::string nesting(std::size_t elements)
{
    std::uint32_t state = 1;
    std::size_t open    = 1;
    std::string text    = "<n>";
    for(std::size_t serial = 0; serial < elements; ++serial)
    {
        for(; open > 1 && draw(state, 5) < 2; --open)
            text += "</n>";
        text += "<n" + declared(state, serial) + '>';
        ++open;
    }
    for(; open > 0; --open)
        text += "</n>";
    return text;
}

}

TEST_CASE("every name resolves as a search of the element's ancestors does, on entering an element and after each child")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(nesting(400).c_str()));
    namespace_scope scope;
    compare(scope, doc.document_element());
    CHECK(agrees(scope, {}));
}

TEST_CASE("a copied scope resolves on its own after the original has left the element")
{
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<n xmlns:p="urn:outer"><n xmlns:p="urn:inner" xmlns:q="urn:q"/></n>)"));
    const pugi::xml_node inner = doc.document_element().first_child();
    namespace_scope scope;
    std::vector<declaration_report> faults;
    scope.enter(doc.document_element(), true, faults);
    const std::size_t mark = scope.enter(inner, true, faults);
    namespace_scope copy   = scope;
    scope.leave(mark);
    CHECK(agrees(copy, inner));
    CHECK(agrees(scope, doc.document_element()));
    copy.leave(mark);
    CHECK(agrees(copy, doc.document_element()));
}

TEST_CASE("a captured, a refused and a too deep tree each leave the scope as they found it")
{
    const std::string declares = R"( xmlns:p="urn:inner" xmlns:s="urn:only")";
    std::string deep;
    for(std::size_t level = 0; level <= meios::detail::max_capture_depth; ++level)
        deep.insert(0, "<p:x" + declares + '>').append("</p:x>");
    const std::vector<std::string> trees{"<p:x" + declares + "><u:y" + declares + "/><p:y" + declares + "/></p:x>", "<u:x" + declares + "/>", deep};
    for(const std::string &tree : trees)
    {
        CAPTURE(tree.substr(0, 60));
        const std::string text = R"(<n xmlns:p="urn:outer" xmlns:q="urn:q">)" + tree + "</n>";
        pugi::xml_document doc;
        REQUIRE(doc.load_string(text.c_str()));
        const pugi::xml_node root = doc.document_element().first_child();
        const meios::detail::line_index lines(text);
        const std::filesystem::path file("scope.urdf");
        probe::recording_log log;
        namespace_scope scope = meios::detail::scope_above(root, root);
        CHECK(meios::detail::capture_tree(root, scope, {text, lines, file, log}).has_value() == (&tree == &trees.front()));
        CHECK(agrees(scope, doc.document_element()));
    }
}
