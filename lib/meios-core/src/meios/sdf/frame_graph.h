#ifndef HPP_GUARD_MEIOS_SDF_FRAME_GRAPH_H
#define HPP_GUARD_MEIOS_SDF_FRAME_GRAPH_H

#include "rigid_pose.h"
#include "sdf_detail.h"

#include "meios/records/frame.h"
#include "meios/records/authored_pose.h"

#include <pugixml.hpp>

#include <map>
#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct sdf_frame_node
{
    std::string_view name;
    frame_kind kind;
    pugi::xml_node element;
    std::optional<authored_pose<double>> authored;
};

// The frames of a model. The pose of each is measured in another one, up to the model, and each is attached to another one,
// up to a link, its body. The names stay in the document, which has to outlive this.
class sdf_frame_graph
{
public:
    // Takes the model first, then the links, the joints and the frames, each kind in document order.
    explicit sdf_frame_graph(std::vector<sdf_frame_node> nodes);

    const std::vector<sdf_frame_node> &nodes() const;

    std::optional<std::size_t> find(std::string_view name) const;

    // False after a refusal. The functions below answer only once this was true.
    bool resolve(const sdf_input &in);

    const rigid_pose &in_model(std::size_t at) const;

    std::size_t body(std::size_t at) const;

    // The frame nearest to the model that this one equals because no pose, or the identity, stands between them. Two frames
    // with the same answer need no computed pose between them, which rounding would keep from being the identity.
    std::size_t coincident(std::size_t at) const;

private:
    std::vector<std::size_t> m_body;
    std::vector<rigid_pose> m_in_model;
    std::vector<sdf_frame_node> m_nodes;
    std::vector<std::size_t> m_coincident;
    std::map<std::string_view, std::size_t> m_names;

    void attach(const std::vector<std::size_t> &edges);

    void measure(const std::vector<std::size_t> &edges);
};

}

#endif
