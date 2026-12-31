#ifndef HPP_GUARD_MEIOS_CLI_TREE_H
#define HPP_GUARD_MEIOS_CLI_TREE_H

#include "meios/model/model.h"

#include "meios/records/joint.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>
#include <cstddef>
#include <string_view>
#include <unordered_set>

namespace meios::cli
{

struct tree_edge
{
    std::size_t child;
    std::size_t joint;
};

using child_map = std::vector<std::vector<tree_edge>>;

std::string_view joint_kind_label(joint_kind kind);

// Each link stands below the one joint that holds it. A joint that closes a loop and a second parent joint are no edges.
child_map build_children(const model<double> &robot, const std::vector<int> &joint_of);

// The joints that close loops, by parent link. The drawing never goes down through one: round a ring it would not end.
child_map build_closing(const model<double> &robot);

std::vector<std::size_t> roots_of(const std::vector<int> &parent_of);

inline constexpr std::string_view floating_mark = " (floating)";
inline constexpr std::string_view closing_mark  = " (closes a loop)";

// Views into the model. A root that floats is known by its record, never by the shape of the tree.
std::unordered_set<std::string_view> floating_links(const model<double> &robot);

// False after an error in the log if the drawing below the link of a root would have no end or go too deep.
bool is_drawable(const model<double> &robot, const child_map &children, const std::vector<std::size_t> &roots, log_sink &log);

std::string render_ascii(const model<double> &robot, const child_map &children,
                         const std::vector<std::size_t> &roots);

std::string render_dot(const model<double> &robot);

}

#endif
