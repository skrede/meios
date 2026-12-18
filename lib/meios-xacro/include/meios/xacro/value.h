#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_H

#include "meios/xacro/value_kind.h"

#include "meios/xacro/detail/timestamp.h"
#include "meios/xacro/detail/value_key.h"
#include "meios/xacro/detail/value_node.h"
#include "meios/xacro/detail/wide_integer.h"

#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <variant>
#include <optional>
#include <string_view>

namespace meios
{

// Immutable, so a copy shares its collection storage; that is what lets a mapping cross a property, a macro argument
// and a nested scope by value.
class value
{
public:
    value() : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data() {}
    explicit value(bool flag) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(flag) {}
    explicit value(std::int64_t number) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(number) {}
    explicit value(double number) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(number) {}
    explicit value(std::string text) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(std::move(text)) {}
    explicit value(detail::wide_integer number) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(std::move(number)) {}
    explicit value(detail::timestamp stamp) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(stamp) {}

    // A character pointer would convert to bool ahead of std::string, turning an authored literal into a boolean.
    value(const char *) = delete;

    using entry = std::pair<detail::scalar_key, value>;

    // Unlike the constructor, answers nothing for an infinity or a NaN.
    static std::optional<value> make_real(double number);
    static value make_sequence(std::vector<value> items);
    static value make_mapping(std::vector<entry> entries);
    // The answer of a mapping's keys(): of the sequence kind, though Python neither indexes nor joins one.
    static value make_keys_view(std::vector<value> keys);
    // The source text of an expression a lenient policy left unevaluated. It is written as any string is, but no
    // expression computes on it.
    static value make_kept_source(std::string text);

    value_kind kind() const { return static_cast<value_kind>(m_data.index()); }

    bool from_yaml() const { return m_from_yaml; }
    bool is_keys_view() const { return m_keys_view; }
    bool is_kept_source() const { return m_kept_source; }

    value with_yaml_origin() const;
    // Clears the mark of this value alone, not of what it holds.
    value without_yaml_origin() const;

    std::optional<bool> boolean() const { return held<bool>(); }
    std::optional<double> real() const { return held<double>(); }
    std::optional<std::int64_t> integer() const { return held<std::int64_t>(); }
    std::optional<std::string> text() const { return held<std::string>(); }
    std::optional<detail::wide_integer> wide() const { return held<detail::wide_integer>(); }
    std::optional<detail::timestamp> timestamp_value() const { return held<detail::timestamp>(); }

    std::size_t size() const;
    // Zero for a scalar, and one more than its deepest element for a container.
    std::size_t depth() const;
    std::optional<value> at(std::size_t index) const;
    std::optional<value> at(std::string_view key) const;
    std::optional<value> at(const detail::scalar_key &key) const;
    std::optional<detail::scalar_key> key_at(std::size_t index) const;

    bool operator==(const value &other) const;

private:
    using sequence_ref = std::shared_ptr<const detail::sequence_node>;
    using mapping_ref = std::shared_ptr<const detail::mapping_node>;

    bool m_from_yaml;
    bool m_keys_view;
    bool m_kept_source;
    std::variant<std::monostate, bool, std::int64_t, double, std::string, sequence_ref,
                 mapping_ref, detail::wide_integer, detail::timestamp>
        m_data;

    explicit value(sequence_ref node) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(std::move(node)) {}
    explicit value(mapping_ref node) : m_from_yaml(false), m_keys_view(false), m_kept_source(false), m_data(std::move(node)) {}

    template <typename T>
    std::optional<T> held() const
    {
        const T *stored = std::get_if<T>(&m_data);
        return stored == nullptr ? std::nullopt : std::optional<T>(*stored);
    }

    static std::optional<value> copied(const value *found);

    template <typename Node>
    const Node *node_or_null() const
    {
        const std::shared_ptr<const Node> *held = std::get_if<std::shared_ptr<const Node>>(&m_data);
        return held == nullptr ? nullptr : held->get();
    }
};

}

// Included here, not at the top: these definitions index a vector of value, so they compile
// only where value is complete.
#include "meios/xacro/detail/value_node_access.h"

// Likewise at the bottom: value's own out-of-line members need value complete.
#include "meios/xacro/detail/value_access.h"

#endif
