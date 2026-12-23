"""Derive the CP932 input identities from the pinned upstream parser."""
import re
from pathlib import Path
src = Path("src/main.c").read_text(encoding="utf8")
games = set(re.findall(r"\| +([a-z][a-z0-9-]+) +\|", Path("README.md").read_text(encoding="utf8").split("Additional Features")[0]))
assert len(games) == 8
with Path(".local/profiles.inc").open("w") as out:
    for title, profile in re.findall(r'strcmp\(config.title, "([^"]+)"\)\) \{\s+name = "([^"]+)"', src):
        if profile in games:
            raw = ''.join(r'\x%02x' % b for b in title.encode('cp932'))
            print('{"%s","%s"},' % (raw,profile),file=out)
