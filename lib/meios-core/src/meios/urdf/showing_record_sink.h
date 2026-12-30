#ifndef HPP_GUARD_MEIOS_URDF_SHOWING_RECORD_SINK_H
#define HPP_GUARD_MEIOS_URDF_SHOWING_RECORD_SINK_H

#include "meios/io/unpacked_display.h"

#include "meios/sink/erased_sink.h"

namespace meios::detail
{

// Hands on each record with its locations naming the entry of an unpacked file. The paths of meshes and textures are
// there to be opened and stay as they are.
class showing_record_sink final : public erased_sink
{
public:
    showing_record_sink(const source_stack &sources, erased_sink &inner);

    bool accepts_loops() const override;

    void on_robot(const robot_info &robot) override;

    void on_material(const material<double> &mat) override;

    void on_link(const link<double> &node) override;

    void on_joint(const joint<double> &edge) override;

    void on_frame(const frame<double> &item) override;

    void on_extension(const extension &item) override;

    void on_floating_root(const floating_root<double> &item) override;

    void on_loop(const loop_constraint<double> &item) override;

    void finish() override;

private:
    erased_sink &m_inner;
    shown_names m_names;
};

}

#endif
