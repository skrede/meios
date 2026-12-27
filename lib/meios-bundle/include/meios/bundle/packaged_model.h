#ifndef HPP_GUARD_MEIOS_BUNDLE_PACKAGED_MODEL_H
#define HPP_GUARD_MEIOS_BUNDLE_PACKAGED_MODEL_H

#include "meios/model/model.h"

#include "meios/io/source_stack.h"

#include "meios/diagnostic/log_sink.h"

#include <cstdint>
#include <optional>
#include <functional>

namespace meios::detail
{

enum class packaged_scope : std::uint8_t
{
    extensions,
    references_too,
};

// The model as a document that outlives the stack may hold it: each path below a layer's unpacked tree is named by
// package, with a warning where the stack answers that text with another file. The given model must outlive this one,
// which copies it only where a layer unpacks.
class packaged_model
{
public:
    packaged_model(const model<double> &robot, packaged_scope scope, source_stack &sources, log_sink &log);

    const model<double> &robot() const;

private:
    std::optional<model<double>> m_mapped;
    std::reference_wrapper<const model<double>> m_given;
};

}

#endif
