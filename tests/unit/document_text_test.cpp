#include "wide_text.h"

#include "meios/detail/document_text.h"

#include <catch2/catch_test_macros.hpp>

#include <pugixml.hpp>

#include <string>
#include <sstream>
#include <string_view>

using meios::detail::converted_document;

namespace
{

constexpr wide_text::encoding wide_encodings[] = {wide_text::utf16le, wide_text::utf16be, wide_text::utf32le, wide_text::utf32be,
                                                  wide_text::utf16le_unmarked, wide_text::utf16be_unmarked, wide_text::utf32le_unmarked, wide_text::utf32be_unmarked};

std::string as_read(std::string_view bytes)
{
    pugi::xml_document doc;
    REQUIRE(doc.load_buffer(bytes.data(), bytes.size(), pugi::parse_full));
    std::ostringstream out;
    doc.save(out, "", pugi::format_raw);
    return out.str();
}

}

TEST_CASE("a document in a wide encoding is converted to the UTF-8 that the parser reads in it")
{
    const std::u32string text  = U"<a b=\"\u00E6\u20AC\U0001F916\">\n\u00F8</a>\n";
    const std::string expected = "\xEF\xBB\xBF<a b=\"\xC3\xA6\xE2\x82\xAC\xF0\x9F\xA4\x96\">\n\xC3\xB8</a>\n";
    for(const wide_text::encoding &as : wide_encodings)
    {
        INFO("width " << as.width << ", little " << as.little << ", marked " << as.marked);
        const std::string bytes = wide_text::encoded(text, as);
        CHECK(converted_document(bytes) == expected);
        CHECK(as_read(bytes) == as_read(expected));
    }
}

TEST_CASE("a document that declares Latin-1 is converted once")
{
    for(const std::string declaration : {"<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>", "<?xml version='1.0' encoding = 'latin1' ?>", "<?xml\tversion=\"1.0\" encoding=\"Iso-8859-1\"?>"})
    {
        INFO(declaration);
        const std::string bytes = declaration + "<a b=\"\xE6\"/>";
        const auto converted    = converted_document(bytes);
        REQUIRE(converted == "\xEF\xBB\xBF" + declaration + "<a b=\"\xC3\xA6\"/>");
        CHECK(as_read(*converted) == as_read(bytes));
        CHECK_FALSE(converted_document(*converted).has_value());
    }
}

TEST_CASE("a document in UTF-8 is left as it is")
{
    for(const std::string_view text : {"", "<a", "<a/>", "\xEF\xBB\xBF<a/>", "<?xml version=\"1.0\" encoding=\"UTF-8\"?><a/>", "<?xml version=\"1.0\"?><a encoding=\"latin1\"/>",
                                       "<?xmlx encoding=\"latin1\"?><a/>", "<?xml version=\"1.0\" encoding=\"latin1", "<?xml version=\"1.0\" encoding", "<a>\xE6</a>"})
    {
        INFO(text);
        CHECK_FALSE(converted_document(text).has_value());
    }
}

TEST_CASE("an ill-formed unit becomes the replacement character, and a last unit cut short is left out")
{
    using namespace std::string_view_literals;
    CHECK(converted_document("\xFF\xFE<\0\x00\xD8>\0"sv) == "\xEF\xBB\xBF<\xEF\xBF\xBD>");
    CHECK(converted_document("\xFF\xFE<\0>\0\n"sv) == "\xEF\xBB\xBF<>");
}
