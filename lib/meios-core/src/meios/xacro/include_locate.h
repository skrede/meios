#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_LOCATE_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_LOCATE_H

#include "meios/io/containment.h"
#include "meios/io/resolved_asset.h"

#include "meios/expected.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{
class source_stack;
class source_handle;
}

namespace meios::detail
{

struct beside_probe
{
    std::optional<resolved_asset> hit;
    std::optional<operation_failure> cause;
    bool uncontained;
    bool in_named_directory;
};

// The layer is a rank in the expansion's source stack, which no step of the expansion reorders.
struct served_document
{
    std::size_t layer;
    std::string package;
    std::string relative;
};

struct served_hit
{
    resolved_asset asset;
    std::size_t layer;
};

// The error arm is the containment refusal the stack ended at; every other failure moves the stack on.
using served_lookup = expected<std::optional<served_hit>, operation_failure>;

struct located_include
{
    resolved_asset asset;
    std::filesystem::path named;
    std::optional<served_document> served;
};

beside_probe probe_contained(const contained_read_result &contained);

// A layer that names no paths is not asked, since its typed lookup would call its locate again.
std::optional<operation_failure> package_directory_refusal(source_handle &layer, std::string_view package);

// The roots are the expansion's; the document's own directories are put in front of them, the one it was named in
// answered as named. A candidate outside every root is a miss when the operating system finds nothing there.
beside_probe probe_beside(const std::filesystem::path &document, const std::string &spelling, const root_set &roots);

beside_probe probe_in_directory(const std::filesystem::path &directory, const std::string &spelling, const root_set &roots);

// The stack asks its layers in rank order and keeps the first answer, so the first to answer served
// it; each is asked once, since a layer reports through its own sink and a repeat repeats its records.
served_lookup locate_served(source_stack &sources, std::string_view package, std::string_view relative, log_sink &log);

// Asked quietly after the stack missed: a layer that names paths declines a file its directory for the
// package holds only by its containment. Existence follows links, as the read would.
bool declined_by_containment(source_stack &sources, std::string_view package, std::string_view relative);

// Through a `..` the operating system may resolve a link first, so the lexical fold may name a file other than the one opened.
bool spelled_without_parent(const std::string &written);

// A spelling holding `..` is looked up as written, so the layer resolves each `..` where the platform does; without one its fold names the same file.
std::string package_lookup(const std::string &normalized, const std::string &written);

served_document sibling_of(const served_document &served, const std::string &normalized);

std::optional<resolved_asset> probe_served(source_stack &sources, const served_document &sibling);

// A layer whose type names no paths holds what it served only as the bytes it materialized.
bool serves_bytes(source_stack &sources, const served_document &served);

// Empty when the spelling, joined onto the served document's directory, leaves its package.
std::optional<served_document> climbed_sibling(const served_document &served, const std::string &written);

}

#endif
