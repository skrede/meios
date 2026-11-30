#include "value_builder.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/value_key.h"

#include <yaml-cpp/mark.h>
#include <yaml-cpp/anchor.h>

#include <cstddef>
#include <utility>

namespace meios::detail
{

// yaml-cpp reports an explicit key with no content as a headerless mapping in key position whose
// one entry is the null key and the entry's value, then reports the outer value as a null marked
// before that mapping. Only that shape reads as the null key; any other held mapping refuses.
void value_builder::hold(frame done)
{
    if(done.entries.size() != 1 || !done.merged.empty() || done.anchor != YAML::NullAnchor
       || done.entries.front().first.kind() != value_kind::null)
        throw stopped("a mapping as a mapping key", done.at, yaml_failure::refused);
    admit_key(scalar_key{});
    m_frames.back().held =
        held_key{ std::move(done.entries.front().second), done.at, done.denoted };
}

void value_builder::refuse_held()
{
    if(!m_frames.empty() && m_frames.back().held)
        throw stopped("a mapping as a mapping key", m_frames.back().held->at,
                      yaml_failure::refused);
}

// yaml-cpp marks a written null key on its own text but a key left out on the ':' that follows
// it, so outside a mapping held in key position the byte under the mark tells the two apart.
void value_builder::refuse_keyless(const YAML::Mark &mark)
{
    const std::size_t at = static_cast<std::size_t>(mark.pos);
    if(!m_frames.back().as_key && mark.pos >= 0 && at < m_bytes.size() && m_bytes[at] == ':')
        throw stopped("a value with no key", mark, yaml_failure::refused);
}

bool value_builder::release_held(const YAML::Mark &mark, YAML::anchor_t anchor)
{
    if(m_frames.empty() || !m_frames.back().held)
        return false;
    held_key one = std::move(*m_frames.back().held);
    m_frames.back().held.reset();
    if(anchor != YAML::NullAnchor || mark.pos >= one.at.pos)
        throw stopped("a mapping as a mapping key", one.at, yaml_failure::refused);
    deliver(std::move(one.item), one.denoted, YAML::NullAnchor, mark);
    return true;
}

}
