"""Derive the CP932 input identities from the pinned upstream parser."""
import re
import sys
from pathlib import Path
src = Path("src/main.c").read_text(encoding="utf8")
games = set(re.findall(r"\| +([a-z][a-z0-9-]+) +\|", Path("README.md").read_text(encoding="utf8").split("Additional Features")[0]))
assert len(games) == 8
output = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(".local/profiles.inc")
with output.open("w") as out:
    for title, profile in re.findall(r'strcmp\(config.title, "([^"]+)"\)\) \{\s+name = "([^"]+)"', src):
        if profile in games:
            raw = ''.join(r'\x%02x' % b for b in title.encode('cp932'))
            print('{"%s","%s"},' % (raw,profile),file=out)
