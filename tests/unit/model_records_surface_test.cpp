#include <meios/records/surface.h>

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

static_assert(std::is_aggregate_v<meios::ode_friction<double>>);
static_assert(std::is_aggregate_v<meios::bullet_friction<double>>);

TEST_CASE("a surface keeps only the friction fields that were set", "[model][records]")
{
    meios::surface<double> surf{};
    surf.ode.emplace();
    surf.ode->mu = 0.5;

    REQUIRE(surf.ode.has_value());
    REQUIRE(surf.ode->mu == 0.5);
    REQUIRE_FALSE(surf.ode->mu2.has_value());
    REQUIRE_FALSE(surf.ode->fdir1.has_value());
    REQUIRE_FALSE(surf.ode->slip1.has_value());
    REQUIRE_FALSE(surf.ode->slip2.has_value());
    REQUIRE_FALSE(surf.bullet.has_value());
}

TEST_CASE("a bullet friction block keeps its rolling friction", "[model][records]")
{
    meios::bullet_friction<double> bullet{};
    bullet.rolling_friction = 0.02;

    REQUIRE(bullet.rolling_friction == 0.02);
    REQUIRE_FALSE(bullet.friction.has_value());
    REQUIRE_FALSE(bullet.friction2.has_value());
    REQUIRE_FALSE(bullet.fdir1.has_value());
}
