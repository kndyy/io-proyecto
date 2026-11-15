#!/usr/bin/env python3
"""Verify the published transport portfolio against local files and platform records.

Checks, for each instance 01-10:
  1. candidate TXT passes the official format validator;
  2. candidate TXT passes the independent machine/buffer replay;
  3. recomputed mean and sha256 match results/transport_search.csv;
  4. platform mean matches results/platform_transport_validation.csv;
  5. gap vs results/public_targets.csv is reported (target = 1.01 x public).
"""
import csv
import hashlib
from pathlib import Path

from validate_txt import load_instance, parse_txt, validate
from validate_transport import validate_buffers


def main():
    root = Path(__file__).resolve().parent.parent
    with (root / "results/public_targets.csv").open() as file:
        targets = {row["instance"]: row for row in csv.DictReader(file)}
    with (root / "results/transport_search.csv").open() as file:
        published = {row["instance"]: row for row in csv.DictReader(file)}
    with (root / "results/platform_transport_validation.csv").open() as file:
        platform = {row["instance"]: row for row in csv.DictReader(file)}
    met = 0
    for number in range(1, 11):
        key = f"{number:02}"
        instance = load_instance(root / f"instances/instancia_{key}.io1")
        path = root / f"proposed_submissions/transport_search/instancia_{key}.txt"
        events = parse_txt(path, instance)
        mean = validate(instance, events)
        validate_buffers(instance, events)
        sha = hashlib.sha256(path.read_bytes()).hexdigest()
        pub = published[key]
        plat = platform[key]
        target = targets[key]
        assert abs(float(pub["candidate_mean"]) - mean) < 1e-9, f"{key} mean mismatch"
        assert pub["candidate_sha256"] == sha, f"{key} sha mismatch"
        assert abs(float(plat["platform_mean"]) - mean) < 1e-6, f"{key} platform mismatch"
        assert plat["feasible"] == "1" and plat["ranking_eligible"] == "1", f"{key} not accepted"
        assert plat["candidate_sha256"] == sha, f"{key} platform sha mismatch"
        gap = 100 * (mean / float(target["public_mean"]) - 1)
        ok = mean <= float(target["target_mean"])
        met += int(ok)
        print(f"{key}: mean={mean:.9f} platform={float(plat['platform_mean']):.9f} "
              f"public_gap={gap:.3f}% target_met={int(ok)}")
    print(f"Validated 10/10 schedules; within_1pct={met}/10; platform_accepted=10/10")


if __name__ == "__main__":
    main()
