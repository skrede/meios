#ifndef HPP_GUARD_MEIOS_TESTS_DIFFERENTIAL_AGREEMENT_H
#define HPP_GUARD_MEIOS_TESTS_DIFFERENTIAL_AGREEMENT_H

#include "agreement_probes.h"
#include "differential_xml.h"
#include "differential_ros_layer.h"
#include "number_agreement_probes.h"
#include "grammar_agreement_probes.h"
#include "differential_probe_harness.h"
#include "expression_agreement_probes.h"

#include "../corpus_record.h"
#include "../refusal_causes.h"
#include "../native_expansion.h"

#include <meios/urdf.h>
#include <meios/xacro.h>

#include <meios/bundle/flatten.h>

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <array>
#include <string>
#include <vector>
#include <sstream>
#include <optional>
#include <filesystem>
#include <functional>

#ifndef MEIOS_XACRO_PROBE_DIR
    #define MEIOS_XACRO_PROBE_DIR ""
#endif

namespace differential
{

// Both sides go through the project's normalizer and the expression arm's structural comparison: raw text would
// make attribute order and whitespace a difference, and the model alone leaves unnamed elements unasserted.
inline void require_same_document(const std::string &upstream_text, const std::string &rendered)
{
    const std::string meios_canon    = meios::canonical_xml(rendered);
    const std::string upstream_canon = meios::canonical_xml(upstream_text);
    std::string mismatch;
    if(!canonical_matches(upstream_canon, meios_canon, mismatch))
        FAIL("the rendered documents disagree: " << mismatch);
}

inline std::filesystem::path agreement_fixture(const agreement_probe &one)
{
    const std::filesystem::path probes{MEIOS_XACRO_PROBE_DIR};
    if(!one.tree_document.empty())
        return probes / (std::string(one.fixture) + ".d") / one.tree_document;
    return probes / (std::string(one.fixture) + ".xacro");
}

inline std::filesystem::path agreement_root(const agreement_probe &one)
{
    if(one.root.empty() || one.root_as_written)
        return std::filesystem::path{one.root};
    return std::filesystem::path{MEIOS_XACRO_PROBE_DIR} / one.root;
}

inline std::string loaded_document(const meios::load_result &loaded)
{
    std::ostringstream out;
    meios::log_sink silent;
    meios::flatten(loaded.robot, out, silent);
    return out.str();
}

inline std::map<std::string, std::string> staged_args(const agreement_probe &one)
{
    std::map<std::string, std::string> staged;
    for(const auto &[name, value] : one.args)
        staged.emplace(name, staged_value(value));
    return staged;
}

inline corpus::document agreement_document(const agreement_probe &one)
{
    return corpus::document{agreement_fixture(one), staged_args(one), agreement_root(one), corpus::evaluator::native, {}};
}

// Agreement is on the code upstream's recorded cause maps to through the cause table; two causes mapping to the
// same code agree, and wording never tells them apart.
inline void require_same_refusal(const agreement_probe &one, const std::string &upstream_text, meios::diagnostic_code code)
{
    REQUIRE(one.refuses.has_value());
    CHECK(code == *one.refuses);
    const upstream_refusal cause                      = parse_refusal(upstream_text);
    const std::optional<meios::diagnostic_code> mapped = mapped_cause(cause.outer, cause.inner, cause.line);
    INFO("upstream refused with " << cause.outer << ' ' << cause.inner << ": " << cause.line << ", mapped to "
                                  << (mapped ? meios::to_string(*mapped) : "no code") << ", expected " << meios::to_string(*one.refuses));
    CHECK(mapped == one.refuses);
}

// The consumer's load is compared, under the arguments it would get, so a probe cannot agree by seeding a table
// the load never writes. Returns whether the load got far enough for its expansion to be compared too.
inline bool require_same_load(const agreement_probe &one, const std::string &upstream_text)
{
    meios::urdf_load_options opts;
    opts.args     = staged_args(one);
    opts.includes = one.includes;
    if(!one.root.empty())
        opts.package_roots.push_back(agreement_root(one));
    for(const std::string_view further : one.further_roots)
        opts.package_roots.push_back(std::filesystem::path{MEIOS_XACRO_PROBE_DIR} / further);
    const meios::expected<meios::load_result, meios::load_error> loaded =
            one.ros_package_path.empty() ? meios::load_urdf(agreement_fixture(one), opts) : load_through_ros_layer(agreement_fixture(one), opts, one);
    REQUIRE(loaded.has_value() == !refused(upstream_text));
    if(!loaded)
    {
        require_same_refusal(one, upstream_text, loaded.error().code);
        return false;
    }
    REQUIRE_FALSE(one.refuses.has_value());
    require_same_document(upstream_text, loaded_document(*loaded));
    return true;
}

inline void require_same_expansion(const agreement_probe &one, const std::string &upstream_text)
{
    const corpus::document doc = agreement_document(one);
    const meios::expected<meios::expansion, meios::expansion_error> rendered =
            one.ros_package_path.empty() ? corpus::expansion_of(doc, one.includes) : expansion_through_ros_layer(doc, one);
    REQUIRE(rendered.has_value() == !refused(upstream_text));
    if(!rendered)
        return require_same_refusal(one, upstream_text, rendered.error().code);
    REQUIRE_FALSE(one.refuses.has_value());
    require_same_document(upstream_text, rendered->document);
}

inline void compare_agreement_probe(const agreement_probe &one, const std::string &renders_dir, std::vector<std::string> &seen)
{
    const std::string id(one.id);
    seen.push_back(id);
    INFO("agreement probe " << id);
    const std::filesystem::path scratch = render_path(renders_dir, id, ".xml");
    REQUIRE(std::filesystem::exists(scratch));
    REQUIRE(std::filesystem::exists(agreement_fixture(one)));
    const std::string upstream_text = slurp(scratch);
    std::optional<probe_working_directory> here;
    if(one.in_stage || one.root_as_written)
        here.emplace();
    if(one.expansion_only || require_same_load(one, upstream_text))
        require_same_expansion(one, upstream_text);
}

inline void compare_agreement_table(const std::vector<agreement_probe> &table, const std::string &renders_dir, std::vector<std::string> &seen)
{
    for(const agreement_probe &one : table)
        compare_agreement_probe(one, renders_dir, seen);
}

inline std::array<std::reference_wrapper<const std::vector<agreement_probe>>, 4> agreement_tables()
{
    return {std::cref(agreement_probes), std::cref(grammar_agreement_probes), std::cref(number_agreement_probes), std::cref(expression_agreement_probes)};
}

}

#endif
