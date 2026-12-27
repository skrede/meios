#ifndef HPP_GUARD_MEIOS_UNIT_LOAD_REFUSED_LAYER_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_LOAD_REFUSED_LAYER_FIXTURE_H

#include <meios/expected.h>

#include <meios/io/source_lookup.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <string>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>
#include <system_error>

namespace refused_layer_fixture
{

class torn_category final : public std::error_category
{
public:
    const char *name() const noexcept override
    {
        return "torn";
    }

    std::string message(int) const override
    {
        return "the crate is torn";
    }
};

inline const torn_category category;

// A caller's own layer whose package pkg fails every lookup; `held` is what it says when asked whether it holds it.
struct failing_layer
{
    meios::operation_kind operation;
    bool held;
    std::reference_wrapper<meios::log_sink> log;

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view) const
    {
        const meios::operation_failure cause{operation, {1, category}};
        if(package == "pkg" && operation == meios::operation_kind::unpack)
            log.get().log(meios::level::error, meios::diagnostic_code::unreadable_archive, meios::source_location{"crate", 0, 0}, cause,
                          "cannot open 'crate': " + cause.native.message());
        return std::nullopt;
    }

    meios::source_lookup_result try_locate(std::string_view package, std::string_view) const
    {
        if(package != "pkg")
            return std::optional<meios::resolved_asset>{};
        return meios::unexpected<meios::operation_failure>({operation, {1, category}});
    }

    bool answers(std::string_view package, std::string_view) const
    {
        return held && package == "pkg";
    }

    static std::optional<std::filesystem::path> path_of(std::string_view, std::string_view)
    {
        return std::nullopt;
    }
};

}

#endif
