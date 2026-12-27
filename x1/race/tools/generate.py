"""Generate the full resident profile from local sources with restartable steps."""

import hashlib
import json
import os
from pathlib import Path
import subprocess
import argparse

ROOT = Path(__file__).resolve().parents[1]
pins = json.loads((ROOT / "tools/tables.json").read_text())
base = "data/stress.switch.rcp " + pins["stress.switch.rcp"]
jobs = {
    "stress.switch.rcp": "profiles --compact --distance 8 --policies 7 --switch --table",
    "cap.rcp": "profiles --compact --switch --all-counts --distance 8 --policies 7 --table",
    "pair.rcp": "profiles --compact --switch --all-counts --distance 23 --outside 2 --policies 7 --table",
    "bank.rcp": "profiles --stages --distance 23 --shapes tools/bank.txt --layout-limit 17500000 --policies 5 --table",
    "outer.rci": "profiles --stages --distance 23 --shapes tools/outer.txt --layout-limit 15000000 --policies 5 --table",
    "all.rab": f"abstract --profiles {base} --table",
    "stress5.rpk": f"packets {base} 5 16",
    "home.rdp": "sweep --distance 6 --men 15 --bits 39 --memory-mib 28000 --ledger build/home.tsv --table",
}


def verify(path, name):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(8 << 20), b""):
            h.update(block)
    if h.hexdigest() != pins[name]:
        raise SystemExit(
            f"Unexpected digest for {path}: {h.hexdigest()}. Check the build before retrying."
        )
    print(f"Checked {name}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--compact", action="store_true")
    options = parser.parse_args()
    os.chdir(ROOT)
    os.environ.setdefault("OMP_NUM_THREADS", "16")
    for name, job in jobs.items():
        if options.compact and name not in ("stress.switch.rcp", "cap.rcp"):
            continue
        target = Path("data") / name
        if target.exists():
            verify(target, name)
            continue
        tmp = target.with_name(name + ".part")
        print(f"Building {name}", flush=True)
        subprocess.run([*("build/" + job).split(), tmp], check=True)
        verify(tmp, name)
        tmp.replace(target)
