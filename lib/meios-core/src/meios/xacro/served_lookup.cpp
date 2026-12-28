#include "served_lookup.h"
#include "include_locate.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"

#include <cstddef>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

struct observed_layer
{
    std::reference_wrapper<source_handle> layer;
    std::reference_wrapper<std::optional<std::size_t>> served;
    std::reference_wrapper<std::optional<operation_failure>> refusal;
    std::size_t rank;

    capability_descriptor capabilities() const
    {
        return layer.get().capabilities();
    }

    std::optional<resolved_asset> locate(std::string_view package, std::string_view relative)
    {
        std::optional<resolved_asset> found = layer.get().locate(package, relative);
        if(found && !served.get())
            served.get() = rank;
        return found;
    }

    source_lookup_result try_locate(std::string_view package, std::string_view relative)
    {
        source_lookup_result found = layer.get().try_locate(package, relative);
        // A lookup with no path in the package was for the directory itself.
        if(found && !*found && !relative.empty())
            if(std::optional<operation_failure> directory = package_directory_refusal(layer.get(), package))
                found = unexpected<operation_failure>(*directory);
        if(found && *found && !served.get())
            served.get() = rank;
        if(!found && ends_lookup(found.error()))
            refusal.get() = found.error();
        return found;
    }

    bool answers(std::string_view package, std::string_view relative) const
    {
        return layer.get().answers(package, relative);
    }
};

source_stack observing(source_stack &sources, std::optional<std::size_t> &served, std::optional<operation_failure> &refusal)
{
    source_stack observed;
    for(std::size_t rank = 0; rank < sources.size(); ++rank)
        observed.push_back(source_handle(observed_layer{sources.layers()[rank], served, refusal, rank}));
    return observed;
}

}

served_lookup locate_served(source_stack &sources, std::string_view package, std::string_view relative, log_sink &log)
{
    std::optional<std::size_t> served;
    std::optional<operation_failure> refusal;
    source_stack observed             = observing(sources, served, refusal);
    std::optional<resolved_asset> hit = observed.locate(package, relative, log);
    if(hit)
        return std::optional{served_hit{std::move(*hit), *served}};
    if(refusal)
        return unexpected<operation_failure>(*refusal);
    return std::optional<served_hit>{};
}

served_lookup try_locate_served(source_stack &sources, std::string_view package, std::string_view relative, const source_location &where, log_sink &log)
{
    std::optional<std::size_t> served;
    std::optional<operation_failure> refusal;
    source_stack observed    = observing(sources, served, refusal);
    source_lookup_result hit = observed.try_locate(package, relative, where, log);
    if(!hit)
        return unexpected<operation_failure>(hit.error());
    if(!*hit)
        return std::optional<served_hit>{};
    return std::optional{served_hit{std::move(**hit), *served}};
}

}
