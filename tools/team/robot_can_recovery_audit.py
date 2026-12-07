"""Check decoded Robot command traffic across withdrawal and explicit re-arm."""

import argparse
import json
import re
import sys
from pathlib import Path

from can_active_tx_audit import ATTEMPT_COLUMNS, read_capture, sha256_file, uint

GROUPS = (0x200, 0x1FF)
COLUMNS = (*ATTEMPT_COLUMNS, "ack_us")
MARKERS = ("capture_start_us", "withdrawal_earliest_us", "withdrawal_latest_us",
           "rearm_earliest_us", "rearm_latest_us", "capture_end_us")


def unique_fields(pairs):
    fields = dict(pairs)
    if len(fields) != len(pairs):
        raise ValueError("duplicate JSON member")
    return fields


def read_object(path):
    value = json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_fields)
    if not isinstance(value, dict):
        raise ValueError(f"{path} must contain a JSON object")
    return value


def verify_image(manifest, profile, image):
    source = manifest["source"]
    if not re.fullmatch(r"[a-f0-9]{40}", source):
        raise ValueError("manifest must name a full source SHA")
    entry = manifest["profiles"][profile]
    board = entry["board"]
    if board not in ("board_c", "dmmc02") or entry["config"] not in ("Debug", "Release"):
        raise ValueError("expected a dual-board Debug or Release profile")
    if (entry["target"] != f"rmec_{board}_rtos_robot" or entry["mode"] != "isolated"
            or not {"RMEC_CAN_BENCH_ACTIVE", "RMEC_ROBOT_FIXTURE", "RMEC_WHEELED_ROBOT"}
            <= set(entry["effective"].split(";"))):
        raise ValueError("expected an isolated active two-group Robot profile")
    expected = entry["assets"][".hex"]
    checksum = sha256_file(image)
    if checksum != expected["sha256"] or checksum != manifest["sha256"][expected["name"]]:
        raise ValueError("HEX digest differs from the selected profile")
    return {"source": source, "board": board, "profile": profile, "hex_sha256": checksum}


def audit(manifest, profile, image, analyzer, raw_analyzer, markers, raw_markers):
    paths = (manifest, image, analyzer, raw_analyzer, markers, raw_markers)
    for index, path in enumerate(paths):
        if not path.is_file() or path.stat().st_size == 0:
            raise ValueError(f"missing or empty evidence input: {path}")
        if any(path.samefile(other) for other in paths[:index]):
            raise ValueError("all evidence inputs must be separate files")
    firmware = verify_image(read_object(manifest), profile, image)
    report = read_object(markers)
    if report.get("schema") != "rmec-robot-can-recovery-markers/v1":
        raise ValueError("unexpected recovery marker schema")
    if report.get("hex_sha256") != firmware["hex_sha256"]:
        raise ValueError("markers are not bound to the selected firmware HEX")
    if not isinstance(report.get("trial"), str) or not report["trial"].strip():
        raise ValueError("markers must identify the trial")
    start, off_min, off_max, arm_min, arm_max, end = (
        uint(report.get(key), key, 0xFFFFFFFFFFFFFFFF) for key in MARKERS
    )
    if not start < off_min <= off_max < arm_min <= arm_max < end:
        raise ValueError("invalid or overlapping capture and marker bounds")

    frames = read_capture(analyzer, COLUMNS, "Robot analyzer attempts")
    observed = {}
    failures = []
    for frame in frames:
        if frame["can_id"] not in GROUPS or frame["dlc"] != 8:
            raise ValueError("expected only Robot command IDs 0x200 and 0x1ff with DLC 8")
        if not start <= frame["elapsed_us"] < frame["ack_us"] <= end:
            raise ValueError("command frame lies outside the declared capture")
    for group in GROUPS:
        selected = [frame for frame in frames if frame["can_id"] == group]
        before, zero, after, prohibited = [], [], [], []
        for frame in selected:
            stamp = frame["elapsed_us"]
            acked = frame["ack_slot"] == "dominant"
            nonzero = any(frame["data"])
            if nonzero and off_min <= stamp <= arm_max:
                prohibited.append(frame["attempt"])
            elif nonzero and acked and frame["ack_us"] < off_min:
                before.append(frame["attempt"])
            elif not nonzero and acked and off_max < stamp and frame["ack_us"] < arm_min:
                zero.append(frame["attempt"])
            elif nonzero and acked and stamp > arm_max:
                after.append(frame["attempt"])
        key = hex(group)
        observed[key] = {"before_acked_nonzero": before, "inhibited_acked_zero": zero,
                         "after_acked_nonzero": after, "prohibited_nonzero": prohibited}
        if prohibited:
            failures.append(f"{key}: nonzero attempt overlaps the withdrawal-to-rearm window")
        for label, attempts in (("pre-withdrawal nonzero", before), ("inhibited zero", zero),
                                ("post-rearm nonzero", after)):
            if not attempts:
                failures.append(f"{key}: missing acknowledged {label} frame")
    return {
        "schema": "rmec-robot-can-recovery-audit/v1",
        "trial": report["trial"], "firmware": firmware, "passed": not failures,
        "groups": observed, "failures": failures,
        "window": {key: report[key] for key in MARKERS},
        "evidence": {label: {"path": str(path), "sha256": sha256_file(path)}
                     for label, path in zip(("manifest", "image", "analyzer", "raw_analyzer",
                                             "markers", "raw_markers"), paths)},
        "raw_decode_and_clock_review": "MANUAL_REVIEW_REQUIRED",
        "individual_cancellation": "UNKNOWN",
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", required=True, help="active profile key in the field manifest")
    for name in ("manifest", "image", "analyzer", "raw-analyzer", "markers", "raw-markers"):
        parser.add_argument(f"--{name}", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        result = audit(args.manifest, args.profile, args.image, args.analyzer,
                       args.raw_analyzer, args.markers, args.raw_markers)
    except (OSError, ValueError, KeyError, TypeError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
