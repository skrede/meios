#ifndef HPP_GUARD_MEIOS_URDF_URDF_DETAIL_H
#define HPP_GUARD_MEIOS_URDF_URDF_DETAIL_H

#include "meios/urdf/parse_context.h"

#include "meios/records/link.h"
#include "meios/records/joint.h"
#include "meios/records/geometry.h"
#include "meios/records/material.h"

#include "meios/math/vector3.h"
#include "meios/math/transform.h"

#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include "meios/detail/writing_file.h"
#include "meios/detail/text_location.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>
#include <unordered_map>

namespace meios::detail
{

class scope_cursor;

using material_table = std::unordered_map<std::string, material<double>>;

bool read_finite(std::string_view text, double &out, parse_context &ctx,
                 const source_location &loc, std::string_view field);

// An absent attribute keeps the caller's default and is no violation; a present non-finite one is refused.
bool read_optional(pugi::xml_node node, const char *field, double &out, parse_context &ctx,
                   const source_location &loc);

// Absence and unreadable text are both refused; the caller drops the element rather than invent a value.
bool read_required(pugi::xml_node node, const char *field, double &out, parse_context &ctx,
                   const source_location &loc);

// Writes out only when the text holds exactly count tokens; an all-whitespace text keeps the defaults, no violation.
bool read_scalars(std::string_view text, double *out, std::size_t count, parse_context &ctx,
                  const source_location &loc, std::string_view field);

// Empty once only space is left.
std::string_view next_token(std::string_view &rest);

std::size_t count_tokens(std::string_view text);

// Leaves out at the caller's seed; false only when a present attribute is unreadable, the cue to drop the element.
bool read_vec3(std::string_view text, vector3<double> &out, parse_context &ctx,
               const source_location &loc, std::string_view field);

// An absent origin leaves out at the identity the wiki states; false only when a present attribute is unreadable.
bool read_transform(pugi::xml_node origin, transform<double> &out, parse_context &ctx,
                    const source_location &loc);

// Empty for a refused color: the <material> is dropped rather than carried with a color the document never wrote.
std::optional<material<double>> extract_material(pugi::xml_node node, std::string_view text,
                                                 const std::filesystem::path &file,
                                                 parse_context &ctx);

// The nodes behind the visuals and collisions a link was given, in the record's order, and behind its inertial, empty
// when it has none.
struct kept_elements
{
    std::vector<pugi::xml_node> visuals;
    std::vector<pugi::xml_node> collisions;
    pugi::xml_node inertial;
};

link<double> extract_link(pugi::xml_node node, std::string_view text,
                          const std::filesystem::path &file, parse_context &ctx,
                          const material_table &materials, kept_elements &kept);

// Empty for an unresolvable kind or a bounded kind with no usable limit: a joint is structural, so a malformed one is
// refused rather than completed.
std::optional<joint<double>> extract_joint(pugi::xml_node node, std::string_view text,
                                           const std::filesystem::path &file, parse_context &ctx);

std::optional<inertial<double>> read_inertial(pugi::xml_node node, parse_context &ctx,
                                              const source_location &loc);

struct inertia_violation
{
    diagnostic_code code;
    std::string_view what;
};

// States the fault alone: what becomes of the inertial is the calling reader's to say.
std::optional<inertia_violation> inertia_fault(const inertial<double> &body);

// Runs only on an inertial the reader accepted whole, since its arithmetic means nothing unless every value is finite.
bool check_inertia(const inertial<double> &body, parse_context &ctx, const source_location &loc);

// An absent geometry is reported against owner, the element that required it.
std::optional<geometry<double>> read_geometry(pugi::xml_node node, std::string_view owner,
                                              parse_context &ctx, const source_location &loc);

std::optional<mimic> read_mimic(pugi::xml_node node, parse_context &ctx,
                                const source_location &loc);

std::optional<dynamics<double>> read_dynamics(pugi::xml_node node, parse_context &ctx,
                                              const source_location &loc);

std::optional<safety_controller<double>> read_safety(pugi::xml_node node, parse_context &ctx,
                                                     const source_location &loc);

std::optional<calibration<double>> read_calibration(pugi::xml_node node, parse_context &ctx,
                                                    const source_location &loc);

writing_file writer_of(const parse_context &ctx, pugi::xml_node node);

void resolve_mesh(mesh<double> &shape, const writing_file &writer, parse_context &ctx, const source_location &loc);

void report(parse_context &ctx, const source_location &loc, diagnostic_code code,
            const std::string &message, bool &ok);

// The policy grades how loudly the violation is said, never whether the element survives, so no ok flag is needed.
void report_drop(parse_context &ctx, const source_location &loc, diagnostic_code code,
                 const std::string &message);

// Refuses at error level and clears ok whatever the document-validity policy says, unlike report.
void report_structural(parse_context &ctx, const source_location &loc, diagnostic_code code,
                       const std::string &message, bool &ok);

void check_multiple_roots(pugi::xml_node document, const line_index &lines,
                          const std::filesystem::path &file, parse_context &ctx, bool &ok);

void check_trailing_garbage(std::string_view text, const line_index &lines,
                            const std::filesystem::path &file, parse_context &ctx, bool &ok);

bool run_strictness(pugi::xml_node document, std::string_view text,
                    const std::filesystem::path &file, parse_context &ctx);

// Extension blocks, foreign and unrecognized elements hold content this library does not describe, so the descent skips
// them.
bool vocabulary_governs(std::string_view parent, std::string_view element);

bool vocabulary_names(std::string_view element, std::string_view attribute);

// The returned flag is cleared only by a structural refusal, never by a disclosure: dropping unrecognized content is
// legal at every document-validity setting.
bool check_vocabulary(pugi::xml_node element, std::string_view text,
                      const std::filesystem::path &file, parse_context &ctx, scope_cursor &scopes);

// False when an element anywhere carries two attributes with one namespace and local name under different prefixes,
// which https://www.w3.org/TR/xml-names/#uniqAttrs forbids and no document-validity setting admits.
bool check_expanded_names(pugi::xml_node document, std::string_view text,
                          const std::filesystem::path &file, parse_context &ctx);

// Also refuses joints naming a link or mimic target the document never declared. Every rule is structural, so the flag
// is false at every document-validity setting; it reads the pugi node because a record carries no file and line.
bool check_identity(pugi::xml_node robot, std::string_view text,
                    const std::filesystem::path &file, parse_context &ctx);

}

#endif
