#ifndef HPP_GUARD_MEIOS_URDF_URDF_READER_H
#define HPP_GUARD_MEIOS_URDF_URDF_READER_H

#include "meios/urdf/parse_context.h"

#include "meios/sink/model_sink.h"
#include "meios/sink/erased_sink.h"
#include "meios/sink/format_reader.h"

#include "meios/model/tree.h"

#include "meios/math/rotations.h"

#include <string_view>

namespace meios
{

struct urdf_load_options;

struct urdf_reader
{
    using model   = tree<double, rpy<double>>;
    using options = urdf_load_options;
};

template <>
class basic_parser<urdf_reader>
{
public:
    explicit basic_parser(parse_context &context) : m_context(context) {}

    template <typename Sink>
        requires model_sink<Sink>
    void parse(std::string_view source, Sink &sink)
    {
        sink_adapter<Sink> adapter{ sink, m_context.log };
        parse_erased(source, adapter);
    }

private:
    void parse_erased(std::string_view source, erased_sink &sink);

    parse_context &m_context;
};

}

#endif
