#include "cli_output_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <filesystem>

using namespace meios;

namespace
{

verb_run ran_writing(const std::string &verb, const std::string &document)
{
    cli::verb_context ctx;
    ctx.id                    = verb;
    ctx.positionals           = {document};
    ctx.value_flags["--name"] = "out";
    return ran(ctx);
}

void require_refused(const verb_run &run, const std::string &verb)
{
    CAPTURE(run.err);
    CHECK(run.code == 1);
    CHECK(run.out.empty());
    CHECK(occurrences(run.err, "[error]") == 1);
    CHECK(occurrences(run.err, ":0:0: [error] (unsupported_construct) " + verb + " writes URDF, and this is an SDF document; meios does not write an SDF model as URDF\n") == 1);
}

}

TEST_CASE("cli_sdf: flatten and bundle refuse every SDF document and leave nothing behind")
{
    const scratch_tree tree("meios_cli_sdf_refusal");
    for(const std::string verb : {"flatten", "bundle"})
        for(const std::string document : {"profile/joint_parent_world_two_trees.sdf", "cli/floating_roots.sdf", "profile/text_after_root.sdf"})
        {
            CAPTURE(verb, document);
            require_refused(ran_writing(verb, sdf_fixture(document)), verb);
            CHECK(std::filesystem::is_empty(tree.path("")));
        }
}

TEST_CASE("cli_sdf: bundle says that it takes no SDF document before it asks for a name")
{
    cli::verb_context ctx;
    ctx.id          = "bundle";
    ctx.positionals = {sdf_fixture("cli/floating_roots.sdf")};
    require_refused(ran(ctx), "bundle");
}

TEST_CASE("cli_sdf: flatten and bundle say of a torn URDF document that it is torn, and refuse a torn SDF one as SDF")
{
    const scratch_tree tree("meios_cli_sdf_refusal_torn");
    const std::string torn_urdf = "(xml_parse_error) urdf parse error: ";
    for(const std::string verb : {"flatten", "bundle"})
        for(const auto &[document, said] : {std::pair{fixture("malformed_xml.urdf"), torn_urdf}, std::pair{sdf_fixture("profile/xml_unclosed.sdf"), "(unsupported_construct) " + verb}})
        {
            CAPTURE(verb, document);
            const verb_run run = ran_writing(verb, document);
            CHECK(run.code == 1);
            CHECK(run.out.empty());
            CHECK(occurrences(run.err, said) == 1);
            CHECK(std::filesystem::is_empty(tree.path("")));
        }
}
