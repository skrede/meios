#ifndef HPP_GUARD_MEIOS_UNIT_SDF_REFUSED_H
#define HPP_GUARD_MEIOS_UNIT_SDF_REFUSED_H

#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace
{

// The fault has to stand on line 2.
inline void check_refused(const std::string &text, meios::diagnostic_code code, const std::string &naming)
{
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        CAPTURE(text);
        sdf_setup setup;
        setup.strict          = strict;
        const sdf_reading out = read_sdf(text, setup);
        CHECK(out.sink.calls.empty());
        CHECK(out.errors == 1);
        CHECK(coded(out, code, naming) == 1);
        REQUIRE(out.records.size() == 1);
        CHECK(out.records.front().loc.line == 2);
    }
}

}

#endif
