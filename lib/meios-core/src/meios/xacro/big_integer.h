#ifndef HPP_GUARD_MEIOS_XACRO_BIG_INTEGER_H
#define HPP_GUARD_MEIOS_XACRO_BIG_INTEGER_H

#include <string>
#include <vector>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

// Past this bit length no integer has wide_digit_ceiling or fewer decimal digits.
inline constexpr std::size_t widest_bits = 14285;

// A sign and a little-endian magnitude of 32-bit limbs with no high zero limb, so zero has no
// limbs and is never negative, and two equal integers hold equal members.
class big_integer
{
public:
    explicit big_integer(std::int64_t number);

    // An optional '-' and one or more decimal digits; nothing for any other text.
    static std::optional<big_integer> from_spelling(std::string_view text);

    // Digits of base 2**bits_per_digit, for bits_per_digit 1 to 4; nothing for a digit outside the base.
    static std::optional<big_integer> from_power_of_two_digits(std::string_view digits, std::uint32_t bits_per_digit);

    std::string spelling() const;

    // The magnitude's digits in base 2**bits_per_digit, lowercase, for bits_per_digit 1 to 4.
    std::string power_of_two_spelling(std::uint32_t bits_per_digit) const;

    std::optional<std::int64_t> int64() const;

    bool negative() const { return m_negative; }

    std::size_t bit_length() const;

    std::strong_ordering operator<=>(const big_integer &other) const;

    bool operator==(const big_integer &other) const = default;

    friend big_integer operator-(const big_integer &a) { return big_integer(a.m_limbs, !a.m_negative); }

    friend big_integer abs(const big_integer &a) { return big_integer(a.m_limbs, false); }

    friend big_integer operator+(const big_integer &a, const big_integer &b) { return signed_sum(a, b, b.m_negative); }

    friend big_integer operator-(const big_integer &a, const big_integer &b) { return signed_sum(a, b, !b.m_negative); }

    friend big_integer operator*(const big_integer &a, const big_integer &b);
    friend big_integer pow(const big_integer &base, std::uint64_t exponent);
    friend big_integer operator<<(const big_integer &a, std::size_t bits);

    // As over two's complement of unbounded width, where a negative integer has ones above its highest limb.
    friend big_integer operator&(const big_integer &a, const big_integer &b);
    friend big_integer operator|(const big_integer &a, const big_integer &b);
    friend big_integer operator^(const big_integer &a, const big_integer &b);

    // The remainder takes the divisor's sign; the divisor must not be zero.
    friend std::pair<big_integer, big_integer> floor_divmod(const big_integer &dividend, const big_integer &divisor);

private:
    bool m_negative;
    std::vector<std::uint32_t> m_limbs;

    big_integer(std::vector<std::uint32_t> limbs, bool negative);

    static big_integer signed_sum(const big_integer &a, const big_integer &b, bool b_negative);

    template <typename Combine>
    static big_integer combined(const big_integer &a, const big_integer &b, Combine combine);

    static std::uint32_t divide_in_place(std::vector<std::uint32_t> &magnitude, std::uint32_t divisor);
};

// The quotient rounded once to the nearest real, ties to even, and nothing past the double range;
// the divisor must not be zero.
std::optional<double> true_quotient(const big_integer &dividend, const big_integer &divisor);

}

#endif
