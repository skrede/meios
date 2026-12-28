#include "sdf_detail.h"

#include "meios/records/surface.h"

#include "meios/math/vector3.h"

#include <pugixml.hpp>

#include <span>
#include <optional>

namespace meios::detail
{

namespace
{

template<typename Engine>
struct coefficient
{
    const char *name;
    std::optional<double> Engine::*member;
};

constexpr coefficient<ode_friction<double>> ode_coefficients[] = {
        {"mu", &ode_friction<double>::mu},
        {"mu2", &ode_friction<double>::mu2},
        {"slip1", &ode_friction<double>::slip1},
        {"slip2", &ode_friction<double>::slip2},
};

constexpr coefficient<bullet_friction<double>> bullet_coefficients[] = {
        {"friction", &bullet_friction<double>::friction},
        {"friction2", &bullet_friction<double>::friction2},
        {"rolling_friction", &bullet_friction<double>::rolling_friction},
};

bool read_coefficient(pugi::xml_node engine, const char *name, std::optional<double> &out, const sdf_input &in)
{
    double value              = 0.0;
    const sdf_outcome outcome = read_sdf_value(engine, name, std::span(&value, 1), in);
    if(outcome == sdf_outcome::read)
        out = value;
    return outcome != sdf_outcome::refused;
}

bool read_direction(pugi::xml_node engine, std::optional<vector3<double>> &out, const sdf_input &in)
{
    double value[3]           = {0.0, 0.0, 0.0};
    const sdf_outcome outcome = read_sdf_value(engine, "fdir1", value, in);
    if(outcome == sdf_outcome::read)
        out = vector3<double>{value[0], value[1], value[2]};
    return outcome != sdf_outcome::refused;
}

template<typename Engine>
bool read_engine(pugi::xml_node node, std::span<const coefficient<Engine>> coefficients, std::optional<Engine> &out, const sdf_input &in)
{
    if(!node)
        return true;
    Engine built{};
    bool ok = read_direction(node, built.fdir1, in);
    for(const coefficient<Engine> &one : coefficients)
        ok = read_coefficient(node, one.name, built.*one.member, in) && ok;
    out = built;
    return ok;
}

}

bool read_sdf_surface(pugi::xml_node collision, std::optional<surface<double>> &out, const sdf_input &in)
{
    const pugi::xml_node friction = collision.child("surface").child("friction");
    surface<double> built{};
    bool ok = read_engine<ode_friction<double>>(friction.child("ode"), ode_coefficients, built.ode, in);
    ok      = read_engine<bullet_friction<double>>(friction.child("bullet"), bullet_coefficients, built.bullet, in) && ok;
    if(built.ode || built.bullet)
        out = built;
    return ok;
}

}
