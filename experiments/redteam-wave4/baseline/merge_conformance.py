#!/usr/bin/env python3
"""Merge chunked conformance results into baseline/conformance/results.json."""
import json
import sys
from pathlib import Path

BASE = Path(__file__).resolve().parent
MAIN = BASE / "conformance" / "results.json"
CHUNKS = ["b", "c", "d", "e", "extra"]
sys.path.insert(0, str(BASE.parents[2] / "tools"))
import conformance  # noqa: E402


def entry_key(e):
    return conformance._entry_corpus_key(e)


def main():
    results = json.loads(MAIN.read_text())
    results.setdefault("experiments", {})
    results.setdefault("corpora", {})
    results.setdefault("skipped", {})
    results.setdefault("probe_failures", {})
    added = 0
    for tag in CHUNKS:
        p = BASE / f"conformance-{tag}" / "results.json"
        if not p.is_file():
            continue
        chunk = json.loads(p.read_text())
        results["corpora"].update(chunk.get("corpora", {}))
        results["skipped"].update(chunk.get("skipped", {}))
        results["probe_failures"].update(chunk.get("probe_failures", {}))
        if chunk.get("build"):
            results["build"] = chunk["build"]
        for key, exp in chunk.get("experiments", {}).items():
            old = results["experiments"].get(key, {}).get("entries", [])
            by_ck = {entry_key(e): e for e in old}
            for e in exp.get("entries", []):
                by_ck[entry_key(e)] = e
                added += 1
            merged = []
            seen = set()
            for e in old:
                ck = entry_key(e)
                merged.append(by_ck[ck])
                seen.add(ck)
            for e in exp.get("entries", []):
                ck = entry_key(e)
                if ck not in seen:
                    merged.append(e)
                    seen.add(ck)
            results["experiments"][key] = {"experiment": key, "entries": merged}
    results["updated_at"] = conformance.now_iso()
    MAIN.write_text(json.dumps(results, indent=2, sort_keys=False) + "\n")
    lb = conformance.render_leaderboard(results, MAIN.parent)
    (MAIN.parent / "leaderboard.md").write_text(lb)
    entries = [e for v in results["experiments"].values() for e in v.get("entries", [])]
    fails = [(k, e.get("corpus_key"), e.get("status"), e.get("error"))
             for k, v in results["experiments"].items() for e in v.get("entries", [])
             if e.get("status") != "pass"]
    print(f"merged {added} entries; total experiments={len(results['experiments'])} "
          f"entries={len(entries)} fails={len(fails)} probe_failures={len(results['probe_failures'])}")
    for f in fails:
        print("FAIL", f)


if __name__ == "__main__":
    main()
