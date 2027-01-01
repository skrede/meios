#include "big_integer.h"

#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <functional>

namespace meios::detail
{
namespace
{

using limbs = std::vector<std::uint32_t>;

void negate_in_place(limbs &number)
{
    std::uint64_t carry = 1;
    for(std::uint32_t &limb : number)
    {
        carry += static_cast<std::uint32_t>(~limb);
        limb = static_cast<std::uint32_t>(carry);
        carry >>= 32;
    }
}

limbs twos_complement(limbs magnitude, bool negative, std::size_t width)
{
    magnitude.resize(width, 0);
    if(negative)
        negate_in_place(magnitude);
    return magnitude;
}

}

// Two's complement of one limb more than the longer magnitude, so the top limb of either operand and of the result holds
// nothing but its sign.
template <typename Combine>
big_integer big_integer::combined(const big_integer &a, const big_integer &b, Combine combine)
{
    const std::size_t width = std::max(a.m_limbs.size(), b.m_limbs.size()) + 1;
    limbs bits              = twos_complement(a.m_limbs, a.m_negative, width);
    const limbs other       = twos_complement(b.m_limbs, b.m_negative, width);
    std::ranges::transform(bits, other, bits.begin(), combine);

    const bool negative = bits.back() != 0;
    if(negative)
        negate_in_place(bits);
    return big_integer(std::move(bits), negative);
}

big_integer operator&(const big_integer &a, const big_integer &b)
{
    return big_integer::combined(a, b, std::bit_and<>{});
}

big_integer operator|(const big_integer &a, const big_integer &b)
{
    return big_integer::combined(a, b, std::bit_or<>{});
}

big_integer operator^(const big_integer &a, const big_integer &b)
{
    return big_integer::combined(a, b, std::bit_xor<>{});
}

}
