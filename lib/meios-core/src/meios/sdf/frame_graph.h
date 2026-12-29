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

// The model is the first node of a graph.
constexpr std::size_t sdf_model_node = 0;

// What the <parent> of a joint calls the world.
constexpr std::string_view sdf_world_name = "world";

// Leads to the frame that a pose is measured in or that a frame is attached to, or nowhere where a chain ends. A fault of
// the edge is reported at the attribute that writes it, or at the element itself where the attribute is empty.
struct sdf_frame_edge
{
    std::optional<std::size_t> to;
    pugi::xml_node element;
    pugi::xml_attribute attribute;
};

// One of each for each node.
struct sdf_frame_edges
{
    std::vector<sdf_frame_edge> measured;
    std::vector<sdf_frame_edge> attached;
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

    // One past the last node. The world is no frame of the model, so no name finds it, but it has a pose in the model: the
    // inverse of the one written for the model.
    std::size_t world() const;

    // False after a refusal. The functions below answer only once this was true.
    bool resolve(const sdf_frame_edges &edges, const sdf_input &in);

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

    void place_world();

    void measure(std::size_t at, std::size_t base);

    bool check_reach(const std::vector<sdf_frame_edge> &edges, const sdf_input &in) const;
};

// Looks up every frame that the model, its joints and named frames, the poses of its nodes and those of the given visuals
// and collisions name. Empty after a refusal.
std::optional<sdf_frame_edges> find_sdf_edges(const sdf_frame_graph &graph, const std::vector<pugi::xml_node> &parts, const sdf_input &in);

// The frame that a pose names, which has to be one of the graph, or the other one given where it names none.
std::size_t sdf_base(const sdf_frame_graph &graph, const std::optional<authored_pose<double>> &written, std::size_t otherwise);

// The frame that the <parent> or <child> of a joint names, which has to be one of the graph or its world.
std::size_t sdf_joint_end(const sdf_frame_graph &graph, pugi::xml_node joint, const char *end);

// For a pose of finite numbers that composes to one that is not finite. Reports at the owner itself where it has no pose.
void refuse_sdf_far_pose(pugi::xml_node owner, const sdf_input &in, bool &ok);

}

#endif
