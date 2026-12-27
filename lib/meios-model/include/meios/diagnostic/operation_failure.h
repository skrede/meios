#ifndef HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_OPERATION_FAILURE_H
#define HPP_GUARD_MEIOS_MODEL_DIAGNOSTIC_OPERATION_FAILURE_H

#include <string_view>
#include <system_error>

namespace meios
{

enum class operation_kind
{
    status,
    canonicalize,
    open,
    read,
    close,
    create,
    permissions,
    write,
    publish,
    contain,
    unpack,
};

constexpr std::string_view to_string(operation_kind operation) noexcept
{
    switch(operation)
    {
        case operation_kind::status:
            return "status";
        case operation_kind::canonicalize:
            return "canonicalize";
        case operation_kind::open:
            return "open";
        case operation_kind::read:
            return "read";
        case operation_kind::close:
            return "close";
        case operation_kind::create:
            return "create";
        case operation_kind::permissions:
            return "permissions";
        case operation_kind::write:
            return "write";
        case operation_kind::publish:
            return "publish";
        case operation_kind::contain:
            return "contain";
        case operation_kind::unpack:
            return "unpack";
    }
    return "unknown";
}

struct operation_failure
{
    operation_kind operation;
    std::error_code native;
};

// Whether a layer refused what it was asked for, so that no lower layer's copy may stand in; after any other failure the
// next layer is asked.
constexpr bool ends_lookup(const operation_failure &failure) noexcept
{
    return failure.operation == operation_kind::contain || failure.operation == operation_kind::unpack;
}

}

#endif
