#!/usr/bin/env python3
"""Check the opt-in five-close experiment. Keep process budget results separate."""

import argparse
import json
import math
from pathlib import Path

MIB = 1024 * 1024


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def observation(report, log, exit_code, limit, injected):
    """Compare like-for-like closed states in one application lifetime."""
    extended = report["Extended"]
    require(report["Schema"] == "bpr.large-review-measurement.v1" and extended["Failure"] == "",
            "incomplete workload")
    require(extended["ReopenOwnersReleased"] is True and extended["CollectAtCleanup"] is True
            and extended["ResourceContracts"] is False, "wrong course or retained owners")
    samples = report["Resources"]
    releases = extended["AllocatorReleases"]
    require(len(samples) == 19 and len(releases) == 7, "incomplete measurement")
    closed = []
    for index in range(5):
        phase = f"review_closed_{index + 1}"
        release = releases[index]
        before = 4 + index * 2
        require(release["Phase"] == phase and release["Method"] == "mi_collect(true)"
                and release["BeforeSample"] == before and release["AfterSample"] == before + 1
                and math.isfinite(release["WallMs"]) and release["WallMs"] >= 0, phase)
        for offset, stage in enumerate(("before", "after")):
            sample = samples[before + offset]
            value = sample["PhysicalFootprintBytes"]
            require(sample["Phase"] == phase and sample["Stage"] == f"reopen-{stage}-collection"
                    and type(value) is int and value > 0, f"{phase} missing {stage} sample")
            require(all(sample[key] == 0 for key in ("DiffCacheEntries", "DiffCacheBytes",
                                                      "DiffJobs", "EpochJobs")), f"{phase} busy")
        closed.append(samples[before + 1]["PhysicalFootprintBytes"])

    change = closed[-1] - closed[0]
    summary = extended["ReopenFootprint"]
    require(summary["FirstBytes"] == closed[0] and summary["LastBytes"] == closed[-1]
            and summary["LimitBytes"] == limit
            and summary["InjectedBytes"] == (256 * MIB if injected else 0), "wrong summary")
    require((change > limit) == injected and summary["Exceeded"] is injected,
            f"unexpected growth of {change} bytes")

    budgets = extended["ResourceBudgets"]
    footprint_limits = [b["LimitBytes"] for b in budgets if b["Metric"] == "FootprintGrowthBytes"]
    require(len(budgets) == 15 and footprint_limits == [limit] * 6, "budget mismatch")
    missed = any(b["Enforced"] and not b["WithinLimit"] for b in budgets)
    require(extended["ResourceBudgetFailed"] is missed, "inconsistent budget result")
    markers = {"REVIEW_REOPEN_ALLOCATION_EXCESS_DETECTED", "REVIEW_REOPEN_ALLOCATION_CONTROL_ESCAPED",
               "LARGE_REVIEW_COLLECTED_CLEANUP_BUDGET_FAILED", "LARGE_REVIEW_COLLECTED_CLEANUP_OK"}
    expected = "REVIEW_REOPEN_ALLOCATION_EXCESS_DETECTED" if injected else (
        "LARGE_REVIEW_COLLECTED_CLEANUP_BUDGET_FAILED" if missed else "LARGE_REVIEW_COLLECTED_CLEANUP_OK")
    require(exit_code == int(injected or missed) and [s for s in log.splitlines() if s in markers] == [expected],
            "missing or unexpected terminal result")
    return change, missed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--platform", choices=("mac", "windows", "linux"), required=True)
    for course in ("ordinary", "injected"):
        parser.add_argument("--" + course, nargs=3, metavar=("JSON", "LOG", "EXIT"), required=True)
    args = parser.parse_args()
    limit = (168 if args.platform == "linux" else 160) * MIB
    for name, (path, log, code) in (("ordinary", args.ordinary), ("injected", args.injected)):
        try:
            growth, missed = observation(json.loads(Path(path).read_bytes()),
                                         Path(log).read_text(encoding="utf-8", errors="replace"),
                                         int(code), limit, name == "injected")
        except (OSError, ValueError, KeyError, IndexError, TypeError, OverflowError) as error:
            parser.error(f"{name} observation failed ({error})")
        print(f"{name} change {growth:+,} bytes, enforced budget missed = {missed}, exit = {code}")
    print("Five-close diagnostic distinguished the retained allocation. See both original reports for limits.")


if __name__ == "__main__":
    main()
