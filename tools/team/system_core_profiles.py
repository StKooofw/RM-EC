"""Generate the compact board/config/target/effective-option lookup from the reviewed candidate matrix."""

import argparse
import hashlib
import json
from collections import Counter
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "tools/team/system-core-candidates.json"
OUT = ROOT / "tools/team/system-core-profiles.json"
DM = {
    "RMEC_DM_COMMAND_ID",
    "RMEC_DM_FEEDBACK_ID",
    "RMEC_DM_TIMEOUT_MS",
    "RMEC_DM_POSITION_MAX",
    "RMEC_DM_VELOCITY_MAX",
    "RMEC_DM_TORQUE_MAX",
}
META = {
    "RMEC_TARGET",
    "RMEC_IS_TOP_LEVEL",
    "RMEC_SOURCE_DIR",
    "RMEC_BINARY_DIR",
    "RMEC_MATRIX_SCOPE_SKIP",
    "RMEC_SYSTEM_CORE_EXPECTED_PROFILE_ID",
    "RMEC_SYSTEM_CORE_PROFILE_ID",
    "RMEC_SYSTEM_CORE_RESOLVED_PROFILE_ID",
    "RMEC_UART_BOARD_C_CHECK_FIRMWARE_CONFIG",
    "RMEC_APPLICATION_SOURCE",
}
DYNAMIC = {
    "RMEC_DM_COMMAND_ID",
    "RMEC_DM_FEEDBACK_ID",
    "RMEC_DM_TIMEOUT_MS",
    "RMEC_DM_POSITION_MAX",
    "RMEC_DM_VELOCITY_MAX",
    "RMEC_DM_TORQUE_MAX",
    "RMEC_WHEELED_ROBOT",
    "RMEC_CAN_BENCH",
    "RMEC_TARGET",
    "RMEC_INFRA_BENCH",
    "RMEC_CPU_PROFILE",
    "RMEC_CUSTOM_APPLICATION",
}
EXPLICIT = {
    "RMEC_ADC_BENCH",
    "RMEC_CAN_CAPTURE",
    "RMEC_CAN_INSTANCE_VALIDATION",
    "RMEC_CAN_INTERNAL_TEST",
    "RMEC_CAN_MOTOR_CHAIN",
    "RMEC_CAN_MOTOR_DROP",
    "RMEC_DMMC02_REFEREE_921600",
    "RMEC_DM_LISTEN",
    "RMEC_M3508_12RPM",
    "RMEC_M3508_DROP",
    "RMEC_M3508_ONCE",
    "RMEC_M3508_POSITION",
    "RMEC_RS485_ASYNC_BENCH",
    "RMEC_RS485_BENCH",
    "RMEC_TOPIC_BOARD_BENCH",
}


def canonical_json(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    data = json.loads(SRC.read_bytes())
    rows = data.get("candidates", [])
    configs = Counter(row["config"] for row in rows)
    if (data.get("schema") != 1 or configs != {"Debug": 317, "Release": 317}
            or len({row["candidate"] for row in rows}) != len(rows)):
        raise ValueError("Need exactly 317 unique candidates per build configuration")
    opts = set(DM)
    for row in rows:
        opts.update(set(row["requested"]) - META)
        opts.update(row["effective"])
    declared = set()
    for path in ROOT.rglob("*"):
        if (
            path.is_file()
            and path.suffix in {".cmake", ".txt"}
            and not path.relative_to(ROOT).as_posix().startswith(("reference/", "out/"))
        ):
            declared.update(
                re.findall(
                    r"\boption\s*\(\s*(RMEC_[A-Z0-9_]+)",
                    path.read_text(encoding="utf-8", errors="ignore"),
                )
            )
    undeclared = opts - declared - DYNAMIC - EXPLICIT
    if undeclared:
        raise ValueError(
            f"Options absent from CMake declaration/consumer audit: {sorted(undeclared)}"
        )
    unregistered = declared - opts - META - DYNAMIC - EXPLICIT
    if unregistered:
        raise ValueError(
            f"New declared CMake options absent from candidate matrix: {sorted(unregistered)}"
        )
    # Keep one record per resolved CMake configuration. Every candidate aliases exactly one record.
    contexts = {}
    for row in rows:
        parameters = {name: value for name, value in row["requested"].items() if name in DM}
        effective = sorted(
            [option for option in row["effective"] if option not in DM]
            + [f"{name}={value}" for name, value in parameters.items()]
        )
        coordinate = dict(
            board=row["board"],
            config=row["config"],
            lane=row["lane"],
            target=row["target"],
            effective=effective,
        )
        signature = canonical_json(coordinate)
        identity = "sc-" + hashlib.sha256(signature.encode()).hexdigest()[:12]
        accepted = row["status"] == "allow"
        status = "allow" if accepted else "reject"
        if not accepted:
            mode = "reject"
        elif row["lane"] == "bare":
            mode = "bare-metal"
        else:
            mode = "legacy" if row["mode"] == "legacy-unlisted" else row["mode"]
        entry = contexts.setdefault(
            identity,
            dict(
                id=identity,
                **coordinate,
                mode=mode,
                status=status,
                reason=row.get("reason", "") if not accepted else "",
                aliases=[],
            ),
        )
        if (
            {key: entry[key] for key in coordinate} != coordinate
            or entry["status"] != status
            or entry["mode"] != mode
        ):
            raise ValueError(
                f"Conflicting profile for {row['candidate']} prior={entry!r} current={signature!r}"
            )
        entry["aliases"].append(row["candidate"])
    manifest = dict(
        schema=3,
        origin=data["origin"],
        known_options=sorted(opts - DM),
        dm_parameters=sorted(DM),
        entries=sorted(contexts.values(), key=lambda entry: entry["id"]),
        candidate_count=len(rows),
    )
    generated = (json.dumps(manifest, indent=2) + "\n").encode()
    if args.check:
        if not OUT.exists() or OUT.read_bytes().replace(b"\r\n", b"\n") != generated:
            raise SystemExit("Stale generated System Core lookup")
        print(f"PASS {len(rows)} candidates regenerate the committed CMake lookup")
    else:
        OUT.write_bytes(generated)
        print(
            f"Generated {len(contexts)} decisions from {len(rows)} candidates ({len(generated)} bytes)"
        )


if __name__ == "__main__":
    main()
