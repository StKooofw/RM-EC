"""Enforce the configured System Core runtime boundary before and after linking."""

import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
from pathlib import PurePosixPath
import re
import subprocess
import sys

from system_core_gate_support import (
    SOURCE,
    call,
    get_object,
    l6_inputs,
)

POLICY = {}


def read(path):
    return json.loads(Path(path).read_text(encoding="utf-8-sig"))


def real(path):
    return Path(path).expanduser().resolve()


def nm_symbols(nm, path, kind):
    if kind == "undefined":
        option = "--undefined-only"
    elif kind == "defined":
        option = "--defined-only"
    else:
        raise ContractError(f"Unsupported nm symbol query: {kind}")
    result = subprocess.run(
        [str(nm), "-g", "--format=posix", option, str(path)],
        check=True,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    return {line.split()[0] for line in result.stdout.splitlines() if len(line.split()) >= 2}


class ContractError(ValueError):
    pass


def runtime_sources(db, build):
    return {
        get_object(build, record): Path(record["file"]).relative_to(SOURCE).as_posix()
        for record in db
    }


def verify_providers(build, folder, db, runtime, elf, arm, board):
    nm = arm / "arm-none-eabi-nm.exe"
    obj = get_object(build, runtime)
    raw = call([nm, "-u", "--format=posix", obj], folder / "provider-imports.log")
    imports = {line.split()[0] for line in raw.splitlines() if line.strip()}
    text = elf.with_suffix(".map").read_text(encoding="utf-8")
    head, marker, cross = text.partition("\nCross Reference Table\n")
    if not marker or "\nSymbol " not in cross:
        raise ContractError("Missing GNU ld cross-reference table")
    suppliers = {}
    for line in cross.splitlines():
        parts = line.split(maxsplit=1)
        if line[:1].strip() and parts and parts[0] in imports:
            name, provider = parts
            if name in suppliers:
                raise ContractError(f"Duplicate provider row for {name}")
            suppliers[name] = provider
    if imports != suppliers.keys():
        raise ContractError(f"Missing resolved providers: {sorted(imports - suppliers.keys())}")
    by_object = runtime_sources(db, build)
    allowed_obj = POLICY["runtime_object_exports"].get(board, {})
    allowed_archives = POLICY["runtime_archives"]
    evidence = {}
    for name, provider in sorted(suppliers.items()):
        member = re.fullmatch(r"(.+\.a)\(([^()]+)\)", provider)
        if member:
            path, item = member.groups()
            archive = (build / path).resolve()
            identity = (
                archive.relative_to(build).as_posix()
                if archive.is_relative_to(build)
                else str(archive)
            )
            archive_policy = allowed_archives.get(identity, {})
            members = archive_policy.get("members", {})
            eligible = name in members.get(item, {}).get("symbols", ())
        else:
            source = by_object.get((build / provider).resolve())
            eligible = name in allowed_obj.get(source, ())
        if not eligible:
            raise ContractError(f"Unclassified runtime link provider for {name}: {provider}")
        evidence[name] = provider
    (folder / "providers.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    return imports, evidence


def verify_prelink_imports(args, runtime_record):
    runtime_object = get_object(args.build, runtime_record)
    nm = args.arm_bin / "arm-none-eabi-nm.exe"
    imports = nm_symbols(nm, runtime_object, "undefined")

    allowed = {
        symbol
        for symbols in POLICY["runtime_object_exports"].get(args.board, {}).values()
        for symbol in symbols
    }
    allowed.update(
        symbol
        for archive in POLICY["runtime_archives"].values()
        for member in archive.get("members", {}).values()
        for symbol in member.get("symbols", ())
    )
    unregistered = imports - allowed
    if unregistered:
        raise ContractError(f"Runtime has unregistered pre-link imports {sorted(unregistered)}")
    return imports


def selected_profile(args):
    manifest = read(args.manifest)
    profiles = [row for row in manifest["entries"] if row["id"] == args.profile]
    if len(profiles) != 1:
        raise ContractError(f"Profile ID {args.profile} is missing or duplicated")
    profile = profiles[0]
    if (profile["board"], profile["config"], profile["target"], profile["mode"]) != (
        args.board,
        args.config,
        args.target,
        "isolated",
    ):
        raise ContractError(f"Profile arguments mismatch: {profile}")
    text = (
        (args.build / "system-core-registration.tsv").read_text(encoding="utf-8-sig").splitlines()
    )
    if len(text) != 2:
        raise ContractError(f"Expected one actual CMake registration row, got {len(text) - 1}")
    row = dict(zip(text[0].split("\t"), text[1].split("\t")))
    wanted = dict(
        profile=args.profile,
        board=args.board,
        config=args.config,
        target=args.target,
        mode="isolated",
        effective=";".join(profile["effective"]),
    )
    if row != wanted:
        raise ContractError(f"Configured target registration mismatch: {row}")
    return profile


def runtime_relative_source(board, runtime_source):
    platform = {"board_c": "stm32f407", "dmmc02": "stm32h7"}.get(board)
    if platform is None:
        raise ContractError(f"Unsupported runtime board: {board}")

    source = str(runtime_source).replace("\\", "/")
    source_path = PurePosixPath(source)
    if source_path.is_absolute() or ".." in source_path.parts:
        raise ContractError(f"Invalid runtime source path: {runtime_source}")

    parts = source_path.parts
    if parts[:1] == ("rtos",):
        parts = parts[1:]
    if len(parts) != 1 or not parts[0] or parts[0] in {".", ".."}:
        raise ContractError(
            f"Runtime source must be a file under the board rtos directory, got {runtime_source!r}"
        )

    return f"platform/{platform}/firmware/rtos/{parts[0]}"


def exactly_one(records, description):
    if len(records) != 1:
        raise ContractError(f"Expected exactly one {description}, found {len(records)}")
    return records[0]


def actual_runtime(args):
    db = json.loads((args.build / "compile_commands.json").read_bytes())
    source = runtime_relative_source(args.board, args.runtime_source)
    rows = []
    for row in db:
        source_path = Path(row["file"]).resolve()
        if (
            not source_path.is_relative_to(SOURCE)
            or source_path.relative_to(SOURCE).as_posix() != source
        ):
            continue
        obj = get_object(args.build, row)
        if f"{args.runtime_target}.dir" in obj.parts:
            rows.append(row)
    runtime = exactly_one(rows, f"runtime source/object pair for {source} in {args.runtime_target}")

    entry_source = (
        "platform/stm32f407/firmware/main.c"
        if args.board == "board_c"
        else "platform/stm32h7/firmware/rtos/main.c"
    )
    entries = []
    for row in db:
        source_path = Path(row["file"]).resolve()
        if (
            source_path.is_relative_to(SOURCE)
            and source_path.relative_to(SOURCE).as_posix() == entry_source
        ):
            entries.append(row)
    entry = exactly_one(entries, f"assembly entry compile record {entry_source}")
    return db, runtime, entry


def actual_target(args, runtime_record):
    registration_file = args.build / f"system-core-runtime-{args.config}.tsv"
    try:
        rows = list(
            csv.reader(registration_file.open(encoding="utf-8-sig", newline=""), delimiter="\t")
        )
    except OSError as error:
        raise ContractError(f"Missing CMake runtime registration {registration_file}: {error}")
    if any(len(row) != 2 for row in rows):
        raise ContractError(f"Malformed CMake runtime registration {registration_file}")
    registration = {}
    for key, value in rows:
        if key in registration:
            raise ContractError(f"Duplicate CMake runtime registration key {key!r}")
        registration[key] = value

    expected = {
        "target": args.runtime_target,
        "source": args.runtime_source.replace("\\", "/"),
        "board": args.board,
        "config": args.config,
        "image": args.target,
        "profile": args.profile,
    }
    for key, value in expected.items():
        if registration.get(key) != value:
            raise ContractError(
                f"CMake runtime registration mismatch for {key}: "
                f"expected {value!r}, got {registration.get(key)!r}"
            )
    if registration.get("links", "").strip():
        raise ContractError(
            f"Isolated runtime target has unclassified link dependencies: {registration['links']}"
        )

    platform = "stm32f407" if args.board == "board_c" else "stm32h7"
    image_output = (
        Path("platform") / platform / "firmware" / f"{args.target}.elf"
        if args.board == "board_c"
        else Path(f"{args.target}.elf")
    )
    runtime_object = get_object(args.build, runtime_record).relative_to(args.build).as_posix()
    query = subprocess.run(
        [str(args.ninja), "-C", str(args.build), "-t", "query", image_output.as_posix()],
        check=True,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if runtime_object not in query.stdout.replace("\\", "/"):
        raise ContractError(
            f"Ninja image graph does not link the registered runtime object "
            f"{runtime_object} into {image_output.as_posix()}"
        )
    return registration, query.stdout


def actual_definitions(record):
    command = record["command"]
    flags = re.findall(r'(?:^|\s)-D([^\s"]+)', command)
    if len(flags) != len(set(flags)):
        raise ContractError(f"Duplicate -D entry in {record['file']}")
    return set(flags)


def post_link(args, profile, db, runtime_record, entry_record, provider_reports):
    nm = args.arm_bin / "arm-none-eabi-nm.exe"
    objdump = args.arm_bin / "arm-none-eabi-objdump.exe"
    elfs = list((args.build).rglob(profile["target"] + ".elf"))
    maps = list((args.build).rglob(profile["target"] + ".map"))
    hexes = list((args.build).rglob(profile["target"] + ".hex"))
    if len(elfs) != 1 or len(maps) != 1 or len(hexes) != 1:
        raise ContractError("Expected exactly one ELF/MAP/HEX image triplet")
    elf, mapfile, hex_file = elfs[0], maps[0], hexes[0]
    undefined = nm_symbols(nm, elf, "undefined")
    if undefined:
        raise ContractError(f"Final ELF has unresolved symbols {sorted(undefined)}")
    refs = nm_symbols(nm, get_object(args.build, runtime_record), "undefined")
    mapped = provider_reports
    if set(mapped) != refs:
        raise ContractError(f"MAP/runtime references mismatch missing={sorted(refs - set(mapped))}")
    main_refs = nm_symbols(nm, get_object(args.build, entry_record), "undefined")
    effective = set(profile["effective"])
    if "RMEC_WHEELED_ROBOT" in effective:
        expected = "rmec_wheeled_robot_create_task"
        if expected not in main_refs:
            raise ContractError(f"Assembly entry does not bind Robot callback {expected}")
    elif "RMEC_CAN_BENCH" in effective:
        if "rmec_can_bench_application" not in nm_symbols(nm, elf, "defined"):
            raise ContractError("CAN application creator missing from linked image")
    else:
        concrete = {
            "rmec_wheeled_robot_create_task",
            "create_wheeled_robot_task",
            "rmec_can_bench_create_task",
            "rmec_can_bench_application",
        }
        if main_refs & concrete:
            raise ContractError(
                f"Ordinary RTOS entry references an application creator {sorted(main_refs & concrete)}"
            )
    symbols = subprocess.check_output(
        [str(objdump), "-f", str(elf)], text=True, encoding="utf-8", errors="replace"
    )
    if "elf32-littlearm" not in symbols:
        raise ContractError("Final ELF has the wrong architecture")
    audit = {
        extension: hashlib.sha256(path.read_bytes()).hexdigest()
        for extension, path in ((".elf", elf), (".map", mapfile), (".hex", hex_file))
    }
    result = dict(
        profile=profile["id"],
        target=args.target,
        stage="postlink",
        elf=str(elf),
        map=str(mapfile),
        hex=str(hex_file),
        sha256=audit,
        runtime_imports=provider_reports,
    )
    output = args.workdir / f"{profile['id']}-postlink.json"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"PASS postlink {profile['id']} {args.target} {audit}", flush=True)


def gate(args):
    profile = selected_profile(args)
    db, runtime_record, entry_record = actual_runtime(args)
    registration, graph = actual_target(args, runtime_record)
    expected_definitions = set(POLICY["runtime_base"][args.board])
    expected_definitions.update(
        name
        for name in profile["effective"]
        if name in {"RMEC_CPU_PROFILE", "RMEC_DMMC02_FPU_DIAGNOSTIC"}
    )
    if args.config == "Release":
        expected_definitions.add("NDEBUG")
    if {"RMEC_CAN_BENCH", "RMEC_WHEELED_ROBOT"} & set(profile["effective"]):
        expected_definitions.add(POLICY["can_hal"][args.board])
    if "RMEC_DMMC02_FPU_DIAGNOSTIC" in profile["effective"]:
        expected_definitions.add("RMEC_DMMC02_FPU_DIAGNOSTIC")
    runtime_definitions = actual_definitions(runtime_record)
    if runtime_definitions != expected_definitions:
        raise ContractError(
            f"Runtime definitions mismatch missing={sorted(expected_definitions - runtime_definitions)} "
            f"extra={sorted(runtime_definitions - expected_definitions)}"
        )
    expected_image = set(POLICY["runtime_base"][args.board]) | set(profile["effective"])
    if args.board == "board_c":
        expected_image.add("HSE_VALUE=12000000U")
    if {"RMEC_CAN_BENCH", "RMEC_WHEELED_ROBOT"} & set(profile["effective"]):
        expected_image |= {"RMEC_CAN_INSTANCE_ENABLED", POLICY["can_hal"][args.board]}
        if args.board == "board_c":
            expected_image |= {"RMEC_CAN_BENCH_BOARD_C", "HSE_VALUE=12000000U"}
    if args.config == "Release":
        expected_image.add("NDEBUG")
    entry_definitions = actual_definitions(entry_record)
    if entry_definitions != expected_image:
        raise ContractError(
            f"Image-selector definitions mismatch missing={sorted(expected_image - entry_definitions)} "
            f"extra={sorted(entry_definitions - expected_image)}"
        )
    flags = re.findall(r'(?<!\S)-[A-Za-z0-9][^\s"]*', runtime_record["command"])
    flags = [
        x
        for x in flags
        if not x.startswith(("-I", "-isystem", "-D", "-o", "-c", "-MF", "-MT"))
        and x not in {"-MD", "-MMD", "-MP", "-MG"}
    ]
    cpu = POLICY["runtime_flags"][args.board]
    expected = ["-g"] if args.config == "Debug" else ["-O3"]
    expected += cpu
    if args.board == "board_c":
        expected += ["-Og" if args.config == "Debug" else "-Os", "-std=c11"]
    else:
        expected += ["-Og", "-g3"] if args.config == "Debug" else ["-Os"]
        expected += ["-Wall", "-Wextra", "-Werror", "-std=c11", "-Wall", "-Wextra", "-Werror"]
    actual_counts = Counter(flags)
    expected_counts = Counter(expected)
    if actual_counts != expected_counts:
        missing = sorted((expected_counts - actual_counts).elements())
        extra = sorted((actual_counts - expected_counts).elements())
        raise ContractError(f"Runtime flags differ missing={missing} extra={extra}")
    depfile = subprocess.check_output(
        [
            str(args.ninja),
            "-C",
            str(args.build),
            "-t",
            "deps",
            str(get_object(args.build, runtime_record).relative_to(args.build)),
        ],
        text=True,
    )
    dep_lines = [x.strip().replace("\\", "/") for x in depfile.splitlines() if x.startswith("    ")]
    if any(
        "/application/" in f"/{x}" or "/robots/" in f"/{x}" or x.endswith("/robot_ports.h")
        for x in dep_lines
    ):
        raise ContractError("Runtime depfile imports application headers")
    l6 = l6_inputs(db)
    imports = nm_symbols(
        args.arm_bin / "arm-none-eabi-nm.exe",
        get_object(args.build, runtime_record),
        "undefined",
    )
    exports = set()
    for item in l6:
        exports |= nm_symbols(
            args.arm_bin / "arm-none-eabi-nm.exe", get_object(args.build, item), "defined"
        )
    l6_imports = imports & exports
    if l6_imports:
        raise ContractError(f"Runtime references L6 exports {sorted(l6_imports)}")
    if args.stage == "prelink":
        verify_prelink_imports(args, runtime_record)
        approved = {}
    else:
        elf = exactly_one(
            list(args.build.rglob(profile["target"] + ".elf")),
            f"linked ELF for {profile['target']}",
        )
        imports, approved = verify_providers(
            args.build, args.workdir, db, runtime_record, elf, args.arm_bin, args.board
        )
    if args.stage == "prelink":
        elf_candidates = list(args.build.rglob(profile["target"] + ".elf"))
        # A stale image from a prior build must never make a gate pass against another build's obj graph.
        if elf_candidates:
            raise ContractError(
                "Pre-link gate expects a clean build directory before final ELF creation"
            )
        report = dict(
            profile=profile["id"],
            stage="prelink",
            target=args.target,
            runtime=str(get_object(args.build, runtime_record)),
            imports=sorted(imports),
            approved={k: v for k, v in approved.items()},
            l6_sources=[x["file"].replace("\\", "/") for x in l6],
            depfile_count=len(dep_lines),
            cmake_runtime_registration=registration,
            image_link_graph=graph,
        )
        args.workdir.mkdir(parents=True, exist_ok=True)
        (args.workdir / f"{profile['id']}-prelink.json").write_text(
            json.dumps(report, indent=2) + "\n", encoding="utf-8"
        )
        print(f"PASS prelink {profile['id']} {args.target}: {len(imports)} imports", flush=True)
    else:
        post_link(args, profile, db, runtime_record, entry_record, approved)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", choices=("prelink", "postlink"), required=True)
    for key in (
        "source",
        "build",
        "board",
        "config",
        "target",
        "runtime-target",
        "runtime-source",
        "profile",
        "manifest",
        "policy",
        "ninja",
        "workdir",
    ):
        parser.add_argument(
            "--" + key,
            required=True,
            type=Path
            if key in {"source", "build", "manifest", "policy", "ninja", "workdir"}
            else str,
        )
    parser.add_argument("--nm", required=True, type=Path)
    parser.add_argument("--arm-bin", required=True, type=Path)
    args = parser.parse_args()
    args.source = real(args.source)
    args.build = real(args.build)
    args.workdir = real(args.workdir)
    args.arm_bin = real(args.arm_bin)
    global POLICY, SOURCE
    SOURCE = args.source
    POLICY = read(args.policy)
    args.workdir.mkdir(parents=True, exist_ok=True)
    try:
        gate(args)
    except (
        ContractError,
        ValueError,
        OSError,
        KeyError,
        IndexError,
        subprocess.SubprocessError,
        StopIteration,
    ) as error:
        print(f"System Core gate rejected {args.stage}: {error}", file=sys.stderr)
        raise SystemExit(2)


if __name__ == "__main__":
    main()
