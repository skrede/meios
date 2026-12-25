#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_ROUTES_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_ROUTES_H

#include "expand_context.h"
#include "include_locate.h"

#include "meios/diagnostic/operation_failure.h"

#include <pugixml.hpp>

#include <string>
#include <filesystem>

namespace meios::detail
{

// A document served as bytes is read from a scratch copy, whose directory no text may name.
bool reads_served_bytes(const expand_ctx &ctx);

void note_served_bytes(expand_ctx &ctx, const std::filesystem::path &document);

bool enter_include(expand_ctx &ctx, pugi::xml_node in, located_include found, pugi::xml_node out);

std::filesystem::path beside_anchor(const expand_ctx &ctx, const std::string &package, const std::string &relative);

bool refuse_probe(expand_ctx &ctx, pugi::xml_node in, const std::string &spelling, const std::filesystem::path &looked, const operation_failure &cause);

bool refuse_uncontained(expand_ctx &ctx, pugi::xml_node in, const std::string &written);

beside_probe probe_anchor(const expand_ctx &ctx, const std::filesystem::path &anchor, const std::string &written);

// A pattern is globbed where neither the probe nor the serving layer finds its exact name, or where the platform refuses
// the name; a spelling read with `pattern` false, each match a glob found among them, is a missing include there instead.
bool include_probed(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &normalized, const std::string &written, const beside_probe &probe,
                    bool pattern, pugi::xml_node out);

bool include_from_sources(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &normalized, const std::string &written, pugi::xml_node out);

bool include_beside(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &normalized, const std::string &written, pugi::xml_node out);

}

#endif
