"""The verdicts of a comparison as lines of a log, annotations of a job and a table in Markdown.

A document chooses its own names, so none may end a line, start a command of the job or bring markup along.
"""
import re
from pathlib import Path
from typing import NamedTuple

REPO = Path(__file__).resolve().parents[3]
TITLE = "### meios and libsdformat\n\n"
HEAD = "\n| File | Quantity | meios | libsdformat | Apart |\n|---|---|---|---|---|\n"
SETTLED = "\n#### Known differences\n\n| File | Quantity | Reason | Source |\n|---|---|---|---|\n"
# GitHub shows nothing of a step's summary above 1 MiB. Each of the two tables gets this many characters, all of them ASCII.
ROOM = 400_000


class difference(NamedTuple):
    quantity: str
    ours: str
    theirs: str
    gap: str


class known(NamedTuple):
    path: Path
    quantity: str
    reason: str
    source: str


class result(NamedTuple):
    path: Path
    count: int
    open: list
    known: list
    stale: list


def named(path):
    return path.relative_to(REPO).as_posix() if path.is_relative_to(REPO) else path.as_posix()


# The runner takes ##[command] anywhere in a line, and the form with colons only at its start.
def shown(text):
    text = "".join(one if one.isprintable() else one.encode("unicode_escape").decode("ascii") for one in text)
    return text.replace("##[", r"##\x5b")


def spelled(value):
    if isinstance(value, frozenset):
        return " or ".join(sorted(value))
    return shown(value) if isinstance(value, str) else repr(value)


# https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-commands
def annotation(path, text):
    place = shown(named(path)).replace("%", "%25").replace(":", "%3A").replace(",", "%2C")
    return "::warning file={}::{}\n".format(place, shown(text).replace("%", "%25"))


def row(*fields):
    cells = (re.sub(r"[^0-9A-Za-z .+/-]", lambda one: "&#{};".format(ord(one[0])), shown(field)) for field in fields)
    return "| {} |\n".format(" | ".join(cells))


def verdict(one):
    text = "{} differ".format(len(one.open)) if one.open else "agree"
    settled = ", {} known besides".format(len(one.known)) if one.known else ""
    return "{}: {} quantities, {}{}\n".format(shown(named(one.path)), one.count, text, settled)


def fitting(rows):
    used, kept = 0, 0
    for one in rows:
        used += len(one)
        if used > ROOM:
            break
        kept += 1
    rest = "\n{} more are left out here\n".format(len(rows) - kept) if kept < len(rows) else ""
    return "".join(rows[:kept]) + rest


def written(results, gone, out, summary):
    rows = []
    for one in results:
        out.write(verdict(one))
        for each in one.open:
            out.write(annotation(one.path, "{}: meios has {}, libsdformat has {}: {}".format(*each)))
            rows.append(row(named(one.path), *each))
    for entry in [*gone, *(entry for one in results for entry in one.stale)]:
        out.write(annotation(entry.path, "the known difference {!r} no longer applies".format(entry.quantity)))
        rows.append(row(named(entry.path), entry.quantity, "", "", "known, and no longer there"))
    settled = [row(named(each.path), *each[1:]) for one in results for each in one.known]
    counts = [sum(each) for each in zip(*((one.count, len(one.open), len(one.known)) for one in results))]
    total = "{} files, {} quantities, {} open differences, {} known\n".format(len(results), *counts)
    summary.write(TITLE + total + HEAD + fitting(rows) + SETTLED + fitting(settled))
    out.write(total)
