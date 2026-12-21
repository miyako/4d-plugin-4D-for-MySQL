#!/usr/bin/env python3
"""Generate the command reference pages under src/content/docs/reference/.

Inputs:
  mysql/manifest.json            command order (selector order) — via the repo checkout
  docs/compatibility-matrix.md   signatures and behavior decisions (synced doc)
  site/reference/commands.json   parameter names, directions and descriptions extracted
                                 once from the 2004 *4D for MySQL* reference guide
                                 (references/4D_for_MySQL_2004.pdf, not committed;
                                 regenerate it with scripts/extract-commands.py)

Output: site/src/content/docs/reference/<group>.mdx — committed documentation,
regenerate after compatibility-matrix.md signature/behavior changes:

    python3 site/scripts/gen-reference.py
    MYSQL_REPO=/path/to/checkout python3 site/scripts/gen-reference.py
"""

import json
import os
import re
import sys
from pathlib import Path

site = Path(__file__).resolve().parent.parent
repo = Path(os.environ.get("MYSQL_REPO") or site.parent)

# Manifest tokens -> 4D v21 types shown on the site.
TYPE_NAMES = {"T": "Text", "L": "Longint", "8": "Real", "R": "Real",
              "D": "Date", "P": "Picture", "O": "Blob", "I": "Integer"}
# PDF types -> 4D v21 types, for commands missing from the manifest.
PDF_TYPES = {"String": "Text", "Text": "Text", "Integer": "Longint",
             "Longint": "Longint", "Real": "Real", "Date": "Date",
             "Time": "Time", "Blob": "Blob", "Picture": "Picture",
             "Array": "Array", "Boolean": "Boolean"}

GROUPS = [
    ("connection", "Connection", "connect, inspect and close connections"),
    ("parameters", "Bound parameters", "register values for %key placeholders"),
    ("execution", "Execution and errors", "run statements and read error state"),
    ("cursors", "Result cursors", "field counts, names and row iteration"),
    ("values", "Field values", "read fields as 4D types, including Picture and BLOB"),
]

GROUP_OF = {}
for group, _, _ in GROUPS:
    for name in {
        "connection": ["MySQL_Connect", "MySQL_LastConnectFailure", "MySQL_Close"],
        "parameters": ["MySQL_AddIntegerParameter", "MySQL_AddLongintParameter",
                       "MySQL_AddRealParameter", "MySQL_AddStringParameter",
                       "MySQL_AddTextParameter", "MySQL_AddDateParameter",
                       "MySQL_AddPictureParameter", "MySQL_AddBlobParameter"],
        "execution": ["MySQL_Select", "MySQL_Execute", "MySQL_ErrorCode",
                      "MySQL_ErrorString", "MySQL_CloseSelect"],
        "cursors": ["MySQL_FieldCount", "MySQL_GetFieldName", "MySQL_NextRow"],
        "values": ["MySQL_GetStringField", "MySQL_GetDateField",
                   "MySQL_GetIntegerField", "MySQL_GetLongIntField",
                   "MySQL_GetTextField", "MySQL_GetRealField",
                   "MySQL_GetTimeField", "MySQL_GetPictureField",
                   "MySQL_GetBlobField"],
    }[group]:
        GROUP_OF[name] = group

# Extra prose appended to a group's page, after the per-command entries.
GROUP_NOTES = {
    "connection": """
## Connecting

`MySQL_Connect(server; database; user; password)` accepts a DNS name or
`x.x.x.x`, `host:port`, bracketed IPv6, or a bare IPv6 literal; an empty host
means `localhost`. Transport is always TCP and the client negotiates `utf8mb4`.
It returns a connection ID, or 0 on failure — read `MySQL_LastConnectFailure`
for the reason (kept per 4D process). Timeouts are fixed: 15 s connect,
300 s read/write. See
[the compatibility matrix](../../docs/compatibility/) for the full decision list,
including TLS "preferred" mode.
""",
    "parameters": """
## Placeholders and binding

Keys are `%name` placeholders in the SQL text. Values are **never** pasted into
the statement: each occurrence becomes a `?` in a server-side prepared
statement, so quoting and escaping are the server's job. Keys are matched only
in executable SQL — never inside strings, quoted identifiers or comments — and
the longest key wins (`%10` before `%1`).

**Lifetime:** all registrations on a connection are consumed by the next
`MySQL_Select` or `MySQL_Execute` on that connection, whether it succeeds or
fails — they never accumulate. Re-registering a key replaces its value. A key
that is never registered is left in the SQL and the server reports it.
""",
    "execution": """
## Results and errors

`MySQL_Select` returns a select ID (0 on failure) and stores the whole result
on the client, so several selects can be open on one connection. Statements
without registered parameters use the text protocol, so anything that cannot be
prepared still runs; `CLIENT_MULTI_STATEMENTS` is off — one statement per call.

Errors are reported through `MySQL_ErrorCode` / `MySQL_ErrorString` on the
connection, not through return values: `MySQL_Execute` has no result, and a
failed `MySQL_Select` returns 0. `MySQL_CloseSelect` releases a stored result;
`MySQL_Close` closes the connection and every select it owns.
""",
    "cursors": """
## Iterating a result

Field indexes are **zero-based** (`0…FieldCount-1`). `MySQL_NextRow` returns 1
while rows remain and 0 at the end. `MySQL_GetFieldName` writes the column name
into its last parameter. Connection and select IDs come from one monotonic
counter and are never reused within a plugin session.
""",
    "values": """
## Reading values

All getters take `(selectID; fieldIndex; outputs…)` with zero-based indexes and
write their value into the trailing parameter(s), as in the 2004 manual — there
is no function result. `MySQL_GetDateField` returns day/month/year Longints and
`MySQL_GetTimeField` hour/minutes/seconds.

On failure (invalid ID, no current row, bad index, NULL, conversion error) the
output receives the type's empty value — **except Picture**, which the SDK
cannot set to empty and is therefore left unchanged; check `MySQL_ErrorCode`.
Pictures are stored as ordinary image files (PNG, PDF, SVG, TIFF, BMP, JPEG or
GIF), never as 4D containers.
""",
}

# ---------------------------------------------------------------------------
# Parse docs/compatibility-matrix.md command table: name -> (signature tokens, return)
#
# Rows look like: | 1 | `MySQL_Connect` | `MySQL_Connect(&T;&T;&T;&T):L` | notes |

compat = (repo / "docs/compatibility-matrix.md").read_text()
matrix = {}
for m in re.finditer(r"\|\s*\d+\s*\|\s*`(MySQL_\w+)`\s*\|\s*`([^`]+)`\s*\|", compat):
    name, cell = m.group(1), m.group(2).strip()
    ret = None
    rm = re.search(r"\)\s*:\s*([A-Za-z0-9]+)\s*$", cell)
    if rm:
        ret = rm.group(1)
        cell = cell[: rm.start() + 1]
    inner = cell.strip()
    im = re.search(r"\((.*)\)\s*$", inner)
    inner = im.group(1) if im else ""
    tokens = []
    for tok in inner.split(";"):
        tok = tok.strip()
        tm = re.match(r"^(\w+):&([A-Za-z0-9]+)(:?)([←↔→]?)$", tok)
        if tm:
            tokens.append({"name": tm.group(1), "type": tm.group(2),
                           "dir": tm.group(4)})
        elif tok:
            tokens.append({"name": tok, "type": "", "dir": ""})
    matrix[name] = {"tokens": tokens, "ret": ret}

# PDF extract: name -> params (name, dir, desc), description
pdf = {e["name"]: e for e in
       json.loads((site / "reference/commands.json").read_text())}

manifest = json.loads((repo / "mysql/manifest.json").read_text())
order = [re.match(r"(MySQL_\w+)", c["syntax"]).group(1)
         for c in manifest["commands"]]


def esc(s):
    return s.replace("|", "\\|")


def render_command(name):
    e = pdf[name]
    info = matrix.get(name)
    tokens = info["tokens"] if info else []
    pdf_params = e["params"]
    if len(tokens) != len(pdf_params):
        print(f"warning: {name}: {len(tokens)} compat tokens vs "
              f"{len(pdf_params)} pdf params", file=sys.stderr)

    parts = []
    for i, p in enumerate(pdf_params):
        tok = tokens[i] if i < len(tokens) else {}
        typ = TYPE_NAMES.get(tok.get("type", ""),
                             PDF_TYPES.get(p["type"], p["type"]))
        direction = p["dir"] or tok.get("dir", "")
        suffix = {"→": "", "←": "←", "↔": "↔"}.get(direction, "")
        parts.append(f"{p['name']}: {typ}{suffix}")
    sig_params = "; ".join(parts) if parts else ""
    ret = info["ret"] if info else (e["return"] or "")
    ret_name = TYPE_NAMES.get(ret, PDF_TYPES.get(ret, ret or ""))
    signature = f"`{name}({sig_params})" + (f" : {ret_name}" if ret_name else "") + "`"

    lines = [f"### `{name}`", "", signature, ""]
    if pdf_params:
        lines += ["| Parameter | Type | Description |", "|---|---|---|"]
        for i, p in enumerate(pdf_params):
            tok = tokens[i] if i < len(tokens) else {}
            typ = TYPE_NAMES.get(tok.get("type", ""),
                                 PDF_TYPES.get(p["type"], p["type"]))
            direction = p["dir"] or tok.get("dir", "")
            arrow = {"→": "→", "←": "←", "↔": "↔"}.get(direction, "")
            desc = esc(p["desc"])
            if arrow:
                desc = f"{arrow} {desc}"
            lines.append(f"| `{p['name']}` | {typ} | {desc} |")
        lines.append("")
    if e["result"] and e["result"].get("desc"):
        lines.append(f"**Returns:** {esc(e['result']['desc'])}")
        lines.append("")
    if e["description"]:
        lines.append(esc(e["description"]))
        lines.append("")
    return "\n".join(lines)


outdir = site / "src/content/docs/reference"
outdir.mkdir(parents=True, exist_ok=True)

for group, title, blurb in GROUPS:
    names = [n for n in order if GROUP_OF.get(n) == group]
    fm = (
        "---\n"
        f'title: "Command reference: {title}"\n'
        f'description: "{blurb} — signatures, parameters and behavior of the MySQL_* commands in this group."\n'
        "sidebar:\n"
        f"  order: {GROUPS.index((group, title, blurb)) + 1}\n"
        "editUrl: false\n"
        "---\n\n"
    )
    body = (
        f"The {len(names)} command{'s' if len(names) != 1 else ''} of the *{title}* group, in manifest order. "
        "Parameter descriptions come from the 2004 reference guide; signatures reflect this "
        "implementation — see [the compatibility matrix](../../docs/compatibility/) for "
        "decisions and pinned tests.\n\n"
    )
    body += "\n".join(render_command(n) for n in names)
    body += GROUP_NOTES.get(group, "")
    (outdir / f"{group}.mdx").write_text(fm + body)
    print(f"reference/{group}.mdx: {len(names)} commands")
