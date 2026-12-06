#include <meios/detail/xml_engine.h>

#include <pugixml.hpp>

namespace meios::detail
{

// Anchors a real pugixml link edge in the core archive, so the hidden PRIVATE dependency and its exported $<LINK_ONLY:>
// reference are exercised by a genuine symbol.
bool xml_engine_ready() noexcept
{
    pugi::xml_document document;
    return document.first_child().empty();
}

}
