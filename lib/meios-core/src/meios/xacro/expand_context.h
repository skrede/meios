#ifndef HPP_GUARD_MEIOS_XACRO_EXPAND_CONTEXT_H
#define HPP_GUARD_MEIOS_XACRO_EXPAND_CONTEXT_H

#include "eval_session.h"
#include "kept_binding.h"
#include "macro_tables.h"
#include "block_entries.h"
#include "deferred_read.h"
#include "include_locate.h"
#include "deferred_demand.h"

#include "meios/xacro/budget.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/eval_policy.h"
#include "meios/xacro/include_options.h"
#include "meios/xacro/evaluator_limits.h"

#include "meios/io/containment.h"

#include "meios/detail/asset_origins.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <pugixml.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>

namespace meios
{
class source_stack;
class evaluator_handle;
}

namespace meios::detail
{

// Forwards every record and keeps the first coded, located error as the cause: a layer beneath expansion names the
// specific failure, while the walk knows only the site it stopped at. A message-only error has neither and is not kept.
class terminal_latch final : public log_sink
{
public:
    using log_sink::log;

    explicit terminal_latch(log_sink &inner);

    void log(level lvl, const std::string &message) override;
    void log(level lvl, const source_location &where, const std::string &message) override;
    void log(level lvl, diagnostic_code code, const source_location &where,
             const std::string &message) override;
    void log(level lvl, diagnostic_code code, const source_location &where,
             const operation_failure &cause, const std::string &message) override;

    const std::optional<expansion_error> &first() const { return m_first; }

private:
    log_sink &m_inner;
    std::optional<expansion_error> m_first;

    void latch(level lvl, const source_location &where, diagnostic_code code,
               const std::string &message, std::optional<operation_failure> cause);
};

// `binding` marks a call's arguments being bound into a parked root, which never reaches the output.
struct emission
{
    pugi::xml_node in;
    pugi::xml_node out;
    bool binding;
};

// Where an attribute set on an element parked as a call's argument lands is decided when the argument is inserted,
// since an insertion of only the element's content discards the element.
struct placed_attribute
{
    pugi::xml_node element;
    std::string name;
    source_location where;
    bool moved;
    bool forwarded;
};

// Parsed include documents are parked in `owned` so macro bodies stay live across files.
struct expand_ctx
{
    expand_ctx(eval_scope &s, source_stack &src, const expansion_limits &lim, const include_options &inc,
               const std::vector<std::filesystem::path> &roots, eval_policy policy,
               const std::shared_ptr<evaluator_handle> &inject, log_sink &lg);

    eval_scope &scope;
    source_stack &sources;
    const expansion_limits &limits;
    const include_options &includes;
    const std::vector<std::filesystem::path> &package_roots;
    // Built once when the top-level document is seeded; each include puts its own document's directories in front.
    root_set admitted;
    // Owned per load, so nothing a caller may share between two loads reaches the evaluator's ceilings and counters.
    evaluator_limits eval_limits;
    eval_session session;
    terminal_latch observer;
    log_sink &log;
    eval_policy mode;
    std::shared_ptr<evaluator_handle> backend;
    expansion_counters counters;
    // Carried here rather than passed down because the walk's arms recurse into each other across four files, and a
    // depth threaded through their parameters is one any of them may forget to pass on.
    std::size_t depth;
    macro_chain macros;
    // A block entry indexes this list.
    std::vector<parked_block> blocks;
    std::vector<std::filesystem::path> include_stack;
    std::optional<served_document> served;
    // The include being routed may be skipped when its own file cannot be read.
    bool optional_include;
    // The element a namespace declaration lifted out of an included root or a macro definition lands on.
    pugi::xml_node lift_onto;
    // Those before `kept_written` stand on an enclosing output element already.
    std::vector<kept_binding> kept;
    std::size_t kept_written;
    std::size_t kept_ids;
    // The marks last taken, and the id of the innermost binding they were taken under.
    std::shared_ptr<const binding_marks> marked;
    std::size_t marked_under;
    // The values declare_kept found for an element parked as a call's argument, by name.
    std::map<pugi::xml_node, std::map<std::string, std::string>> declared;
    std::vector<emission> emitting;
    std::vector<placed_attribute> placed;
    std::vector<std::unique_ptr<pugi::xml_document>> owned;
    std::vector<std::unique_ptr<std::string>> owned_text;
    std::vector<emit_origin> origins;
    origin_recorder writers;
    // Where the block being walked again was inserted: a node the call's first walk produced has no offset of its own, so
    // a refusal on it is located here.
    std::optional<source_location> insert_site;
    // A deferred entry in the scope indexes this list.
    std::vector<deferred_origin> deferred;
    // The first terminal failure: a later one neither replaces it nor emits a second error-level diagnostic.
    std::optional<expansion_error> terminal;
    bool ok;
    chain_state chain;

    bool charge_work(pugi::xml_node in);
    bool charge_output(pugi::xml_node in);
    bool enter_node(pugi::xml_node in);
    void leave_node();
    pugi::xml_document &park();
};

// Every arm of the walk returns on several paths, so the matching leave is tied to a scope rather than written out at
// each, where one would eventually be missed and the depth would never unwind.
class depth_guard
{
public:
    depth_guard(expand_ctx &ctx, pugi::xml_node in);
    depth_guard(const depth_guard &) = delete;
    depth_guard &operator=(const depth_guard &) = delete;
    ~depth_guard();

    bool admitted() const { return m_admitted; }

private:
    expand_ctx &m_ctx;
    bool m_admitted;
};

bool fail(expand_ctx &ctx, const source_location &loc, diagnostic_code code,
          const std::string &message);
bool fail(expand_ctx &ctx, pugi::xml_node in, diagnostic_code code, const std::string &message);
bool fail(expand_ctx &ctx, const source_location &loc, diagnostic_code code,
          const operation_failure &cause, const std::string &message);

void record_terminal(expand_ctx &ctx, const source_location &loc, diagnostic_code code,
                     const std::string &message);

// A cause a lower layer already composed, such as a substitution's own terminal, is recorded whole, so both report the
// same code and location.
void record_terminal(expand_ctx &ctx, const expansion_error &cause);

// The first coded error any layer emitted, falling back to the site the walk recorded and, failing both, to the document.
expansion_error terminal_of(const expand_ctx &ctx, const std::filesystem::path &document);

source_location locate(const expand_ctx &ctx, pugi::xml_node in);

}

#endif
