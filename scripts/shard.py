#!/usr/bin/env python3
"""Print a semicolon-separated list of plugin folders for CI shard <index> of <count>.
Optional 3rd arg: list to restrict to (from the workflow input; commas, semicolons or spaces). Empty = all.
Names that aren't plug-ins stop the build with a clear message instead of silently building nothing."""
import json, re, sys
from pathlib import Path
idx, cnt = int(sys.argv[1]), int(sys.argv[2])
raw = sys.argv[3] if len(sys.argv) > 3 else ""
only = [s for s in re.split(r"[,;\s]+", raw) if s]
plugins = [p["folder"] for p in json.loads((Path(__file__).parent.parent / "plugins.json").read_text())["plugins"]]
if only:
    unknown = [s for s in only if s not in plugins]
    if unknown:
        sys.exit("plugins input %r: not plug-in folder names: %s (leave it empty to build all)" % (raw, ", ".join(unknown)))
    plugins = [p for p in plugins if p in only]
print(";".join(plugins[idx::cnt]))
