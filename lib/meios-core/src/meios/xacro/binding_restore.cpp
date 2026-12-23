#include "binding_restore.h"

#include <pugixml.hpp>

#include <map>
#include <memory>
#include <string>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <functional>

namespace meios::detail
{

namespace
{

// Ids grow along the list.
bool in_force(const expand_ctx &ctx, std::size_t id)
{
    return id == 0 || std::ranges::binary_search(ctx.kept, id, std::ranges::less{}, &kept_binding::id);
}

std::optional<std::size_t> standing(const expand_ctx &ctx, const binding_mark &mark)
{
    if(in_force(ctx, mark.id))
        return mark.id;
    if(in_force(ctx, mark.origin))
        return mark.origin;
    return std::nullopt;
}

// The kept bindings of one name above the one some content was written under: the first holds the value to bring back,
// the last has the value now in effect.
struct hiding
{
    std::size_t first;
    std::size_t last;
    std::size_t origin;
};

}

kept_scope::kept_scope(expand_ctx &ctx)
        : m_ctx(ctx)
        , m_count(ctx.kept.size())
{
}

kept_scope::~kept_scope()
{
    m_ctx.kept.resize(m_count);
}

void keep_binding(expand_ctx &ctx, const std::string &name, const std::string &value, const std::string &held, std::optional<std::size_t> origin)
{
    const std::size_t id = ++ctx.kept_ids;
    ctx.kept.push_back(kept_binding{ name, value, held, id, origin.value_or(id) });
}

// The innermost binding names the whole list under it, so many definitions of one file share the marks.
std::shared_ptr<const binding_marks> mark_bindings(expand_ctx &ctx, pugi::xml_node at)
{
    const std::size_t under = ctx.kept.empty() ? 0 : ctx.kept.back().id;
    if(ctx.marked && ctx.marked_under == under)
        return ctx.marked;
    auto marks = std::make_shared<binding_marks>();
    for(const kept_binding &one : ctx.kept)
    {
        if(!ctx.charge_work(at))
            return nullptr;
        marks->insert_or_assign(one.name, binding_mark{ one.id, one.origin });
    }
    ctx.marked       = marks;
    ctx.marked_under = under;
    return marks;
}

bool restore_bindings(expand_ctx &ctx, pugi::xml_node at, const binding_marks &written)
{
    std::map<std::string, hiding> hidden;
    for(std::size_t i = 0; i < ctx.kept.size(); ++i)
    {
        if(!ctx.charge_work(at))
            return false;
        const kept_binding &one               = ctx.kept[i];
        const auto found                      = written.find(one.name);
        const binding_mark mark               = found == written.end() ? binding_mark{ 0, 0 } : found->second;
        const std::optional<std::size_t> from = standing(ctx, mark);
        if(from && one.id > *from)
            hidden.try_emplace(one.name, hiding{ i, i, mark.origin }).first->second.last = i;
    }
    for(const auto &[name, over] : hidden)
    {
        const std::string value = ctx.kept[over.first].held;
        const kept_binding last = ctx.kept[over.last];
        if(last.value != value || last.origin != over.origin)
            keep_binding(ctx, name, value, last.value, over.origin);
    }
    return true;
}

bool declare_kept(expand_ctx &ctx, pugi::xml_node in, pugi::xml_node element)
{
    const bool parked = !ctx.emitting.empty() && ctx.emitting.back().binding;
    for(std::size_t i = ctx.kept.size(); i > ctx.kept_written; --i)
    {
        const kept_binding &one = ctx.kept[i - 1];
        if(!ctx.charge_output(in))
            return false;
        if(parked)
            ctx.declared[element].try_emplace(one.name, one.value);
        if(one.value != one.held && !element.attribute(one.name.c_str()))
            element.append_attribute(one.name.c_str()).set_value(one.value.c_str());
    }
    return true;
}

bool restore_declared(expand_ctx &ctx, pugi::xml_node parked)
{
    const auto found = ctx.declared.find(parked);
    if(found == ctx.declared.end())
        return true;
    std::map<std::string, std::string> now;
    for(const kept_binding &one : ctx.kept)
    {
        if(!ctx.charge_work(parked))
            return false;
        now.insert_or_assign(one.name, one.value);
    }
    for(const auto &[name, value] : found->second)
        if(const std::string &held = now.try_emplace(name).first->second; held != value)
            keep_binding(ctx, name, value, held, std::nullopt);
    return true;
}

// The values found for the element first are those its content was written under, whatever its copy is parked under.
bool forward_declared(expand_ctx &ctx, pugi::xml_node parked, pugi::xml_node copy)
{
    const auto found = ctx.declared.find(parked);
    if(found == ctx.declared.end())
        return true;
    std::map<std::string, std::string> &values = ctx.declared[copy];
    for(const auto &[name, value] : found->second)
    {
        if(!ctx.charge_work(parked))
            return false;
        values.insert_or_assign(name, value);
    }
    return true;
}

}
