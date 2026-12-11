#ifndef HPP_GUARD_MEIOS_XACRO_DEFERRED_RESOLVER_H
#define HPP_GUARD_MEIOS_XACRO_DEFERRED_RESOLVER_H

#include "meios/xacro/detail/name_table.h"
#include "meios/xacro/detail/scope_entry.h"
#include "meios/xacro/detail/scoped_exchange.h"

#include "meios/xacro/eval_failure_kind.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace meios
{

namespace detail
{

struct resolve_step
{
    std::size_t table;
    std::string name;
    std::size_t origin;
};

using deferred_resolve = std::function<name_read(const deferred_text &, std::size_t)>;
using deferred_cycle = std::function<eval_failure_kind(const std::vector<resolve_step> &, std::string_view)>;
using deferred_replay = std::function<void(std::size_t)>;

struct memo_undo
{
    std::reference_wrapper<name_table> table;
    std::string name;
    scope_entry before;
};

// A name is being resolved per table, so reading a name of the same spelling in another table while
// the first resolves is no cycle. While a demand is pending, every level it unwinds through is left
// unresolved, so the attempt can be retried once the demanded property has its answer.
class deferred_resolver
{
public:
    deferred_resolver()
            : m_demanding(false)
            , m_journaling(false)
            , m_cycle_cb()
            , m_replay_cb()
            , m_resolve_cb()
            , m_resolving()
            , m_journal()
    {
    }

    void attach(deferred_resolve resolve, deferred_cycle cycle, deferred_replay replay)
    {
        m_resolve_cb = std::move(resolve);
        m_cycle_cb = std::move(cycle);
        m_replay_cb = std::move(replay);
    }

    void detach()
    {
        m_resolve_cb = nullptr;
        m_cycle_cb = nullptr;
        m_replay_cb = nullptr;
        m_resolving.clear();
        m_journal.clear();
        m_demanding = false;
        m_journaling = false;
    }

    void set_demanding(bool pending)
    {
        m_demanding = pending;
    }

    bool demanding() const
    {
        return m_demanding;
    }

    std::vector<resolve_step> &path()
    {
        return m_resolving;
    }

    // An attempt that is abandoned undoes every answer it memoized, so its retry finds the tables, and
    // re-emits the records, as a single pass would.
    void begin_attempt()
    {
        m_journal.clear();
        m_journaling = true;
    }

    void end_attempt(bool abandoned)
    {
        if(abandoned)
            for(std::vector<memo_undo>::reverse_iterator undo = m_journal.rbegin(); undo != m_journal.rend(); ++undo)
                undo->table.get().set(undo->name, std::move(undo->before));
        m_journal.clear();
        m_journaling = false;
    }

    void memoize(name_table &table, std::string_view name, scope_entry entry)
    {
        if(m_journaling)
            m_journal.push_back(memo_undo{ table, std::string(name), *table.find(name) });
        table.set(name, std::move(entry));
    }

    bool attached() const
    {
        return static_cast<bool>(m_resolve_cb);
    }

    std::optional<eval_failure_kind> cycle(std::size_t table, std::string_view name) const
    {
        for(const resolve_step &step : m_resolving)
            if(step.table == table && step.name == name)
                return m_cycle_cb(m_resolving, name);
        return std::nullopt;
    }

    name_read evaluate(std::size_t table, std::string_view name, const deferred_text &deferred, std::size_t carried)
    {
        const scoped_push<std::vector<resolve_step>> step(m_resolving, resolve_step{ table, std::string(name), deferred.origin });
        return m_resolve_cb(deferred, carried);
    }

    // A refusal resolved on demand keeps its record back for the read that demanded it, so that read
    // composes it as if it had recursed; the record is handed over once.
    name_read replayed(name_table &table, std::string_view name, failed_read failed)
    {
        if(failed.record)
        {
            memoize(table, name, failed_read{ failed.kind, std::nullopt });
            m_replay_cb(*failed.record);
        }
        return name_read{ std::nullopt, failed.kind, std::nullopt };
    }

private:
    bool m_demanding;
    bool m_journaling;
    deferred_cycle m_cycle_cb;
    deferred_replay m_replay_cb;
    deferred_resolve m_resolve_cb;
    std::vector<resolve_step> m_resolving;
    std::vector<memo_undo> m_journal;
};

}

}

#endif
