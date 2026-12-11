#ifndef HPP_GUARD_MEIOS_UNIT_STACK_METER_WINDOWS_H
#define HPP_GUARD_MEIOS_UNIT_STACK_METER_WINDOWS_H

#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <malloc.h>
#include <windows.h>

#include <span>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <functional>

namespace stack_meter
{

// A debug build (_DEBUG) is the unoptimized one; optimization and sanitizer instrumentation each
// change the size of every frame.
#if defined(_DEBUG) && !defined(__SANITIZE_ADDRESS__)
inline constexpr bool headroom_measured = true;
#else
inline constexpr bool headroom_measured = false;
#endif

namespace detail
{

inline constexpr std::uint8_t fill        = 0xa5;
inline constexpr std::size_t paint_margin = 64 * 1024;

inline DWORD WINAPI trampoline(LPVOID work)
{
    (*static_cast<const std::function<void()> *>(work))();
    return 0;
}

// Paints the stack below the caller and returns the painted bytes. It must not be inlined, so its
// frame and the _alloca block are released before the measured call reuses that stack; _alloca's
// stack probe commits the pages in order.
__declspec(noinline) inline std::span<volatile std::uint8_t> paint_below(std::size_t length)
{
    volatile std::uint8_t *const low = static_cast<volatile std::uint8_t *>(_alloca(length));
    for(std::size_t at = 0; at < length; ++at)
        low[at] = fill;
    return {low, length};
}

inline std::size_t untouched(std::span<volatile std::uint8_t> painted)
{
    std::size_t count = 0;
    while(count < painted.size() && painted[count] == fill)
        ++count;
    return count;
}

inline std::size_t painted_use(std::size_t length, const std::function<void()> &work)
{
    const std::span<volatile std::uint8_t> painted = paint_below(length);
    work();
    return painted.size() - untouched(painted);
}

}

inline bool run_on_stack(std::size_t bytes, const std::function<void()> &work)
{
    const LPVOID handed = const_cast<std::function<void()> *>(&work);
    const HANDLE thread = CreateThread(nullptr, bytes, detail::trampoline, handed, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if(thread == nullptr)
        return false;
    const bool joined = WaitForSingleObject(thread, INFINITE) == WAIT_OBJECT_0;
    CloseHandle(thread);
    return joined;
}

// The figure is a lower bound, as on POSIX: a deepest frame's reserved but never-written bytes go
// uncounted. The margin leaves the thread's guard pages and its own entry frames unpainted.
inline std::optional<std::size_t> stack_used(std::size_t bytes, const std::function<void()> &work)
{
    const std::size_t length = bytes > detail::paint_margin ? bytes - detail::paint_margin : 0;
    std::size_t used         = 0;
    if(!run_on_stack(bytes, [&] { used = detail::painted_use(length, work); }))
        return std::nullopt;
    return used;
}

}

#endif
