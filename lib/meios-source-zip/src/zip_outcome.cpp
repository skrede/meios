#include "zip_state.h"
#include "zip_unpack.h"

#include "meios/source_zip/zip_errc.h"

#include "meios/io/entry_name.h"

#include "meios/expected.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <string_view>

namespace meios::detail
{

expected<void, operation_failure> zip_state::unpacked(std::string_view package)
{
    if(m_refusal)
        return answer(*m_refusal);
    auto known = m_outcomes.find(package);
    if(known == m_outcomes.end())
    {
        const std::string name(package);
        known = m_outcomes.emplace(name, unpack(name)).first;
    }
    if(known->second.failure)
        return answer(*known->second.failure);
    return {};
}

expected<void, operation_failure> zip_state::sound(std::string_view package, std::string_view path)
{
    if(const zip_failure *damage = damage_of(package, path))
        return answer(*damage);
    return {};
}

const zip_failure *zip_state::damage_of(std::string_view package, std::string_view path) const
{
    const auto known = m_outcomes.find(package);
    if(known == m_outcomes.end())
        return nullptr;
    const auto damage = known->second.damaged.find(path);
    return damage == known->second.damaged.end() ? nullptr : &damage->second;
}

void zip_state::log_remembered(std::string_view package) const
{
    if(m_refusal)
        return log(*m_refusal);
    const auto known = m_outcomes.find(package);
    if(known != m_outcomes.end() && known->second.failure)
        log(*known->second.failure);
}

zip_outcome zip_state::unpack(const std::string &package)
{
    const expected<std::vector<std::string>, unpack_fault> done = unpack_package(m_reader, package, *m_index.package(package), m_scratch.path(), m_damage);
    zip_outcome outcome;
    if(!done)
    {
        outcome.failure = refused_package(package, done.error());
        log(*outcome.failure);
        return outcome;
    }
    for(const std::string &path : *done)
    {
        const zip_failure &damage = outcome.damaged.emplace(path, damaged_entry(package, path)).first->second;
        m_log.get().log(level::warn, damage.code, damage.where, damage.cause, damage.message + "; package '" + shown_entry(package) + "' is served without it");
    }
    return outcome;
}

zip_failure zip_state::refused_package(const std::string &package, const unpack_fault &fault) const
{
    const std::string entry = fault.entry ? display(*fault.entry) : shown(package);
    return {{operation_kind::unpack, fault.native},
            fault.code,
            {entry_path(entry), 0, 0},
            "could not unpack '" + entry + "': " + fault.reason + "; nothing of package '" + shown_entry(package) + "' is served"};
}

zip_failure zip_state::damaged_entry(const std::string &package, const std::string &path) const
{
    const std::string entry = display(m_index.package(package)->entries.at(path).name);
    return {{operation_kind::unpack, make_error_code(zip_errc::damaged_entry)},
            diagnostic_code::unreadable_archive,
            {entry_path(entry), 0, 0},
            "could not unpack '" + entry + "': its data is damaged"};
}

}
