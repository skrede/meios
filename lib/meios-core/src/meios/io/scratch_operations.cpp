#include "meios/io/scratch_operations.h"

#include <random>
#include <string>
#include <cerrno>
#include <fstream>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{
namespace
{

scratch_step_result refuse(operation_kind operation, std::error_code error)
{
    return unexpected<operation_failure>({operation, error});
}

// A stream reports failure without a code, so errno is the only native cause on offer; an
// implementation that leaves it unset would otherwise spell a failure as success.
std::error_code stream_error()
{
    return errno != 0 ? std::error_code(errno, std::generic_category()) : make_error_code(std::errc::io_error);
}

// The 128 bits defend against a local user racing a name into place, not against chance: an unpredictable name makes
// the create a race the attacker cannot win.
std::string hex_stem()
{
    static const char digits[] = "0123456789abcdef";
    std::random_device device;
    std::string stem = "meios-";
    for(int i = 0; i < 16; ++i)
    {
        const unsigned value = device() & 0xffu;
        stem.push_back(digits[value >> 4]);
        stem.push_back(digits[value & 0xfu]);
    }
    return stem;
}

class native_scratch_operations final : public scratch_operations
{
public:
    // random_device throws when entropy cannot be obtained and the stem's growth allocates; both become values so a
    // byte-backed source's construction stays nonthrowing. The catch is unrestricted because a consumer's replaced
    // allocator may throw a type outside std::exception, which would terminate this noexcept verb.
    scratch_stem_result stem() const noexcept override
    {
        try
        {
            return hex_stem();
        }
        catch(...)
        {
            return unexpected<operation_failure>({operation_kind::create, make_error_code(std::errc::io_error)});
        }
    }

    // create_directory is as-if POSIX mkdir: atomic, never following a final symlink. It reports an occupied name both
    // as false with no error and as file_exists, and both answer file_exists so the policy sees one collision.
    scratch_step_result create_exclusive(const std::filesystem::path &path) const noexcept override
    {
        std::error_code ec;
        if(std::filesystem::create_directory(path, ec))
            return {};
        if(!ec || ec == std::errc::file_exists)
            return refuse(operation_kind::create, make_error_code(std::errc::file_exists));
        return refuse(operation_kind::create, ec);
    }

    scratch_step_result narrow_to_owner(const std::filesystem::path &path) const noexcept override
    {
        std::error_code ec;
        std::filesystem::permissions(path, std::filesystem::perms::owner_all,
                                     std::filesystem::perm_options::replace, ec);
        return ec ? refuse(operation_kind::permissions, ec) : scratch_step_result{};
    }

    // Removal answers nothing: the failure a caller is told about is the one that made the root unfit. remove_all and
    // an ofstream's buffer may throw on allocation, so this verb and write_bytes catch it.
    void remove_tree(const std::filesystem::path &path) const noexcept override
    {
        try
        {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
        catch(...)
        {
        }
    }

    // The close is checked because a buffered write reaches the file there, so a full disk surfaces on close and
    // nowhere earlier. A failed open (an occupied path) and a failed write (a full disk) are spelled apart.
    scratch_step_result write_bytes(const std::filesystem::path &path, std::string_view bytes) const noexcept override
    {
        try
        {
            errno = 0;
            std::ofstream out(path, std::ios::binary | std::ios::out | std::ios::trunc);
            if(!out.is_open())
                return refuse(operation_kind::open, stream_error());
            out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            out.close();
            if(out.fail())
                return refuse(operation_kind::write, stream_error());
            return {};
        }
        catch(...)
        {
            return refuse(operation_kind::open, make_error_code(std::errc::not_enough_memory));
        }
    }
};

}

scratch_step_result scratch_operations::publish(const std::filesystem::path &from, const std::filesystem::path &to) const noexcept
{
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
    return ec ? refuse(operation_kind::publish, ec) : scratch_step_result{};
}

const scratch_operations &default_scratch_operations() noexcept
{
    static const native_scratch_operations operations;
    return operations;
}

}
