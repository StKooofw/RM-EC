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
from tempfile import TemporaryDirectory

from system_core_gate_support import (
    SOURCE,
    call,
    get_object,
    l6_inputs,
)

POLICY = {}
DIAGNOSTIC_CREATORS = {
    "RMEC_DMMC02_UART_DIAGNOSTIC": "dmmc02_uart_validation_create_task",
    "RMEC_BMI088_EXAMPLE": "rmec_bmi088_example_create_task",
    "RMEC_TOPIC_BOARD_BENCH": "rmec_topic_board_create",
    "RMEC_INFRA_BENCH": "rmec_infra_create_task",
}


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
    sources = {}
    for record in db:
        path = Path(record["file"])
        if path.is_relative_to(SOURCE):
            path = path.relative_to(SOURCE)
        sources[get_object(build, record)] = path.as_posix()
    return sources


def application_compile_records(args, db, graph):
    inputs = graph.partition("\n  outputs:")[0]
    paths = {line.strip().replace("\\", "/") for line in inputs.splitlines()[2:]}
    linked = {}
    for record in db:
        source = real(record["file"])
        if source not in args.application_sources:
            continue
        obj = get_object(args.build, record).relative_to(args.build).as_posix()
        if obj in paths:
            linked.setdefault(source, []).append(record)
    return [exactly_one(linked.get(source, []), f"linked compile record for application source {source}")
            for source in args.application_sources]


def verify_custom_runtime_dependencies(args, depfile, runtime_record):
    lines = depfile.splitlines()
    dependencies = {
        (args.build / line.strip()).resolve() for line in lines[1:] if line.startswith("    ")
    }
    if not lines or not lines[0].endswith(" (VALID)") or real(runtime_record["file"]) not in dependencies:
        raise ContractError("Missing Ninja dependencies for the custom application runtime")

    roots = [(args.source / root).resolve() for root in POLICY["runtime_includes"][args.board]]
    roots.append(args.arm_bin.parent)
    forbidden = sorted(
        path for path in dependencies
        if path in args.application_sources or not any(path.is_relative_to(root) for root in roots)
    )
    if forbidden:
        raise ContractError(f"Runtime depfile includes files outside approved roots: {forbidden}")


def verify_archive_member(args, archive, item, symbol, policy, sources):
    source = policy["source"]
    compiled = exactly_one(
        [obj for obj, path in sources.items() if path == source],
        f"compile object for archive provider source {source}",
    )
    if compiled.name != item or not compiled.is_relative_to(args.build):
        raise ContractError(
            f"Archive provider {archive.name}({item}) has invalid object {compiled}"
        )
    members = subprocess.check_output([args.ar, "t", archive], text=True).splitlines()
    if members.count(item) != 1:
        raise ContractError(f"Expected exactly one archive member {archive.name}({item})")
    with TemporaryDirectory(dir=args.workdir) as temporary:
        subprocess.run([args.ar, "x", archive, item], cwd=temporary, check=True)
        extracted = Path(temporary) / item
        member_bytes = extracted.read_bytes()
        if member_bytes != compiled.read_bytes():
            raise ContractError(
                f"Archive member provenance mismatch for {archive.name}({item}): "
                f"contents differ from the same-build object for {source}"
            )
        exports = nm_symbols(args.nm, extracted, "defined")
        if symbol not in policy["symbols"] or symbol not in exports:
            raise ContractError(
                f"Archive provider {archive.name}({item}) does not provide approved symbol {symbol}"
            )
    return {
        "source": source,
        "object": str(compiled),
        "sha256": hashlib.sha256(member_bytes).hexdigest(),
    }


def verify_providers(args, db, runtime, elf):
    build, folder = args.build, args.workdir
    obj = get_object(build, runtime)
    raw = call([args.nm, "-u", "--format=posix", obj], folder / "provider-imports.log")
    imports = {line.split()[0] for line in raw.splitlines() if line.strip()}
    text = elf.with_suffix(".map").read_text(encoding="utf-8")
    _, marker, cross = text.partition("\nCross Reference Table\n")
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
    allowed_obj = POLICY["runtime_object_exports"].get(args.board, {})
    allowed_archives = POLICY["runtime_archives"]
    evidence = {}
    verified_members = {}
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
            member_policy = allowed_archives.get(identity, {}).get("members", {}).get(item)
            eligible = member_policy is not None and name in member_policy["symbols"]
            if eligible and provider not in verified_members:
                verified_members[provider] = verify_archive_member(
                    args, archive, item, name, member_policy, by_object
                )
        else:
            source = by_object.get((build / provider).resolve())
            eligible = name in allowed_obj.get(source, ())
        if not eligible:
            raise ContractError(f"Unclassified runtime link provider for {name}: {provider}")
        evidence[name] = provider
    (folder / "providers.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    return imports, evidence, verified_members


def verify_prelink_imports(args, runtime_record):
    runtime_object = get_object(args.build, runtime_record)
    imports = nm_symbols(args.nm, runtime_object, "undefined")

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


def firmware_artifacts(args):
    directory = args.build
    if args.board == "board_c":
        directory /= "platform/stm32f407/firmware"
    return tuple(directory / f"{args.target}.{suffix}" for suffix in ("elf", "map", "hex"))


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

    image_output = firmware_artifacts(args)[0].relative_to(args.build).as_posix()
    runtime_object = get_object(args.build, runtime_record).relative_to(args.build).as_posix()
    query = subprocess.run(
        [str(args.ninja), "-C", str(args.build), "-t", "query", image_output],
        check=True,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    inputs, separator, _ = query.stdout.replace("\\", "/").partition("\n  outputs:")
    lines = inputs.splitlines()
    if (
        not separator
        or len(lines) < 3
        or lines[0] != f"{image_output}:"
        or not lines[1].startswith(f"  input: C_EXECUTABLE_LINKER__{args.target}_")
        or f"    {runtime_object}" not in lines[2:]
    ):
        raise ContractError(
            f"Ninja image graph does not link the registered runtime object "
            f"{runtime_object} into {image_output}"
        )
    return registration, query.stdout


def actual_definitions(record):
    command = record["command"]
    flags = re.findall(r'(?:^|\s)-D([^\s"]+)', command)
    if len(flags) != len(set(flags)):
        raise ContractError(f"Duplicate -D entry in {record['file']}")
    return set(flags)


def runtime_compile_options(record):
    # CMake's Ninja compile commands use double quotes and native path separators.
    tokens = re.findall(r'(?:[^\s"]+|"[^"]*")+', record["command"])
    arguments = iter(token.replace('"', "") for token in tokens[1:])
    includes, flags = [], []
    for argument in arguments:
        if argument in {"-c", "-o", "-MF", "-MT", "-MQ", "-D"}:
            next(arguments)
        elif argument in {"-MD", "-MMD", "-MP", "-MG"} or argument.startswith("-D"):
            continue
        elif argument in {"-I", "-isystem", "-iquote", "-idirafter"}:
            directory = next(arguments)
            includes.append((argument, (Path(record["directory"]) / directory).resolve()))
        elif argument.startswith("-isystem"):
            directory = argument[len("-isystem") :]
            includes.append(("-isystem", (Path(record["directory"]) / directory).resolve()))
        elif argument.startswith("-iquote"):
            directory = argument[len("-iquote") :]
            includes.append(("-iquote", (Path(record["directory"]) / directory).resolve()))
        elif argument.startswith("-idirafter"):
            directory = argument[len("-idirafter") :]
            includes.append(("-idirafter", (Path(record["directory"]) / directory).resolve()))
        elif argument.startswith("-I"):
            directory = argument[2:]
            includes.append(("-I", (Path(record["directory"]) / directory).resolve()))
        else:
            flags.append(argument)
    return includes, flags


def verify_runtime_options(args, record, effective):
    allowed_roots = list(POLICY["runtime_includes"][args.board])
    if {"RMEC_CAN_BENCH", "RMEC_WHEELED_ROBOT"} & effective:
        allowed_roots.extend(POLICY["runtime_can_includes"].get(args.board, []))
    expected_includes = [("-I", (args.source / path).resolve()) for path in allowed_roots]

    expected = ["-g"] if args.config == "Debug" else ["-O3"]
    expected += POLICY["runtime_flags"][args.board]
    if args.board == "board_c":
        expected += ["-Og" if args.config == "Debug" else "-Os", "-std=c11"]
    else:
        if args.config == "Debug":
            expected += ["-Og", "-g3"]
        elif "RMEC_DMMC02_REFEREE_921600" not in effective:
            expected.append("-Os")
        expected += ["-Wall", "-Wextra", "-Werror", "-std=c11", "-Wall", "-Wextra", "-Werror"]
    typed_release = "RMEC_CUSTOM_APPLICATION" in effective or {
        "RMEC_WHEELED_ROBOT", "RMEC_BMI088_EXAMPLE"
    } <= effective
    if args.config == "Release" and typed_release:
        # Field capture needs typed debugger symbols without changing Release
        # optimization. The same exact -g must appear in both build records.
        _, registered_flags = runtime_compile_options(record)
        if "-g" in registered_flags:
            expected.append("-g")
    expected_counts = Counter(expected)
    for origin, command in object_compile_commands(args, record):
        actual_includes, flags = runtime_compile_options({**record, "command": command})
        if actual_includes != expected_includes:
            raise ContractError(
                f"Runtime include roots differ in {origin}: "
                f"expected={expected_includes} actual={actual_includes}"
            )
        actual_counts = Counter(flags)
        if actual_counts != expected_counts:
            missing = sorted((expected_counts - actual_counts).elements())
            extra = sorted((actual_counts - expected_counts).elements())
            raise ContractError(
                f"Runtime flags differ in {origin}: missing={missing} extra={extra}"
            )
        # GCC uses the last -O option. The -g and -g3 ordering likewise selects the debug level.
        for prefix in ("-O", "-g"):
            required = [flag for flag in expected if flag.startswith(prefix)]
            observed = [flag for flag in flags if flag.startswith(prefix)]
            if observed != required:
                raise ContractError(
                    f"Runtime {prefix} precedence differs in {origin}: "
                    f"expected={required} actual={observed}"
                )


def object_compile_commands(args, record):
    yield "compile_commands.json", record["command"]
    obj = get_object(args.build, record).relative_to(args.build).as_posix()
    command = subprocess.check_output(
        [args.ninja, "-C", args.build, "-t", "commands", "-s", obj], text=True
    )
    yield "Ninja", exactly_one(command.splitlines(), f"Ninja compiler command for {obj}")


def verify_referee_921600_assembly(args, db, linked_objects):
    macro = "RMEC_DMMC02_REFEREE_921600"
    source = args.source / "robots/wheeled/assembly_dmmc02.c"
    assembly = exactly_one(
        [
            row for row in db
            if Path(row["file"]).resolve() == source
            and get_object(args.build, row) in linked_objects
        ],
        f"linked compile record for {source}",
    )
    for origin, command in object_compile_commands(args, assembly):
        definitions = actual_definitions({**assembly, "command": command})
        if macro not in definitions or re.search(rf'(?:^|\s)-U\s*"?{macro}(?=["\s]|$)', command):
            raise ContractError(f"Robot assembly is missing an active {macro} in {origin}")


def verify_entry_address_binding(output, startup, binding, application=None):
    main_sections = {".text.main", ".text.startup.main"}
    section = None
    binding_refs = []
    startup_sections = set()
    application_refs = []
    callback_refs = []
    callback = "create_wheeled_robot_task"
    calls = {"R_ARM_THM_CALL", "R_ARM_THM_JUMP24"}
    for line in output.splitlines():
        header = re.fullmatch(r"RELOCATION RECORDS FOR \[(.+)\]:", line)
        if header:
            section = header[1]
            continue
        row = re.fullmatch(r"\s*[0-9a-fA-F]+\s+(R_ARM_\w+)\s+(\S+)\s*", line)
        if not row:
            continue
        kind, symbol = row.groups()
        if re.split(r"[+-]", symbol, maxsplit=1)[0] == binding:
            binding_refs.append((section, kind, symbol))
        if section in main_sections and symbol == startup and kind in calls:
            startup_sections.add(section)
        if application and symbol == application and kind == "R_ARM_ABS32" and section in main_sections:
            application_refs.append(section)
        if application and section == application and symbol == callback and kind == "R_ARM_ABS32":
            callback_refs.append(section)

    if application:
        if (len(binding_refs) == 1 and binding_refs[0][0] == f".text.{callback}" and
                binding_refs[0][1] in calls and binding_refs[0][2] == binding and
                len(application_refs) == 1 and application_refs[0] in startup_sections and
                callback_refs == [application]):
            return
        raise ContractError(f"Diagnostic {binding} must be called from the bound Robot application callback")

    # The firmware toolchain emits the callback or descriptor address in main.
    if not any(binding_refs == [(section, "R_ARM_ABS32", binding)] for section in startup_sections):
        raise ContractError(
            f"{binding} must have one address binding in main's section with a call to "
            f"{startup}; binding relocations={binding_refs}, startup calls={sorted(startup_sections)}"
        )


def verify_custom_application_argument(arm_bin, board, elf):
    startup = f"{board}_rtos_start"
    argument = "$r2" if board == "board_c" else "$r0"
    startup_address = f"((unsigned int)&{startup} & ~1)"
    commands = [
        "target sim",
        "sim memory-region 0x08000000,0x100000",
        "sim memory-region 0x20000000,0x20000",
        "load",
        "starti",
        "set $pc = (unsigned int)&main & ~1",
        "set $sp = 0x2001fff0",
        "set $steps = 0",
        f"while $pc != {startup_address} && $steps < 64",
    ]
    if board == "board_c":
        # Stand in for successful System Core initialization, which needs the real board.
        commands.extend([
            "  if $pc == ((unsigned int)&rmec_system_init & ~1)",
            "    set $pc = $lr & ~1",
            "    set $r0 = 0",
            "  else",
            "    stepi",
            "  end",
        ])
    else:
        commands.append("  stepi")
    commands.extend([
        "  set $steps = $steps + 1",
        "end",
        f"if $pc == {startup_address}",
        f'  printf "RMEC_APPLICATION_ARGUMENT %x %x\\n", {argument}, &rmec_application',
        "end",
    ])
    with TemporaryDirectory(prefix="rmec-startup-") as directory:
        script = Path(directory) / "application.gdb"
        script.write_text("\n".join(commands) + "\n", encoding="ascii")
        completed = subprocess.run(
            [arm_bin / "arm-none-eabi-gdb.exe", "-nx", "-batch", elf, "-x", script],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", timeout=30,
        )
    observed = re.findall(r"^RMEC_APPLICATION_ARGUMENT ([0-9a-f]+) ([0-9a-f]+)$", completed.stdout, re.M)
    if completed.returncode != 0 or len(observed) != 1:
        raise ContractError(f"Could not observe the application argument at {startup}:\n{completed.stdout}")
    actual, expected = (int(value, 16) for value in observed[0])
    if actual != expected or expected == 0:
        raise ContractError(f"{startup} received application argument {actual:#x}, expected {expected:#x}")
    return f"{actual:#x}"


def post_link(args, profile, runtime_record, entry_record, provider_reports, verified_members):
    nm = args.nm
    objdump = args.arm_bin / "arm-none-eabi-objdump.exe"
    elf, mapfile, hex_file = firmware_artifacts(args)
    undefined = nm_symbols(nm, elf, "undefined")
    if undefined:
        raise ContractError(f"Final ELF has unresolved symbols {sorted(undefined)}")
    refs = nm_symbols(nm, get_object(args.build, runtime_record), "undefined")
    mapped = provider_reports
    if set(mapped) != refs:
        raise ContractError(f"MAP/runtime references mismatch missing={sorted(refs - set(mapped))}")
    main_refs = nm_symbols(nm, get_object(args.build, entry_record), "undefined")
    effective = set(profile["effective"])
    application_argument = None
    verify_diagnostic_binding(nm, elf, effective, main_refs)
    if {"RMEC_WHEELED_ROBOT", "RMEC_BMI088_EXAMPLE"} <= effective:
        verify_mixed_startup_argument(
            subprocess.check_output([objdump, "-d", "--disassemble=main", elf], text=True),
            subprocess.check_output([nm, "--defined-only", elf], text=True),
            args.board,
        )
    if "RMEC_WHEELED_ROBOT" in effective:
        expected = "rmec_wheeled_robot_create_task"
        if expected not in main_refs:
            raise ContractError(f"Assembly entry does not bind Robot callback {expected}")
    elif "RMEC_CAN_BENCH" in effective:
        if "rmec_can_bench_application" not in nm_symbols(nm, elf, "defined"):
            raise ContractError("CAN application creator missing from linked image")
    elif "RMEC_CUSTOM_APPLICATION" in effective:
        if "rmec_application" not in nm_symbols(nm, elf, "defined"):
            raise ContractError("Custom application descriptor missing from linked image")
        application_argument = verify_custom_application_argument(args.arm_bin, args.board, elf)
    else:
        concrete = {
            "rmec_wheeled_robot_create_task",
            "create_wheeled_robot_task",
            "rmec_can_bench_create_task",
            "rmec_can_bench_application",
            "rmec_application",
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
    if args.objcopy:
        subprocess.run([args.objcopy, "-O", "ihex", elf, hex_file], check=True)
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
        archive_members=verified_members,
    )
    if application_argument is not None:
        result["application_argument"] = application_argument
    output = args.workdir / f"{profile['id']}-postlink.json"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"PASS postlink {profile['id']} {args.target} {audit}", flush=True)


def linked_image_objects(args, graph, objects):
    image = firmware_artifacts(args)[0]
    rule = graph.splitlines()[1].removeprefix("  input: ")
    commands = json.loads(
        subprocess.check_output(
            [args.ninja, "-C", args.build, "-t", "compdb", "-x", rule], encoding="utf-8"
        )
    )
    link = exactly_one(
        [record for record in commands if (args.build / record["output"]).resolve() == image],
        f"Ninja link command for {args.target}",
    )
    # The expanded command distinguishes libraries from LINK_DEPENDS and order-only edges.
    # Strip the surrounding shell commands before interpreting the compiler arguments.
    link_arguments = exactly_one(
        [
            part[compiler.end() :]
            for part in link["command"].split("&&")
            if (compiler := re.search(r'arm-none-eabi-gcc(?:\.exe)?"?\s', part))
        ],
        f"ARM linker invocation for {args.target}",
    )
    inputs = {
        (args.build / token).resolve()
        for value in re.findall(r'(?:[^\s"]+|"[^"]*")+', link_arguments)
        if not (token := value.replace('"', "")).startswith("-")
        and Path(token).suffix in {".o", ".obj", ".a"}
    }
    selected = {path for path in inputs if path.suffix in {".o", ".obj"}}
    if not selected:
        raise ContractError(f"Missing Ninja linker object inputs for {args.target}")
    for archive in sorted(path for path in inputs if path.suffix == ".a"):
        query = subprocess.check_output(
            [
                args.ninja,
                "-C",
                args.build,
                "-t",
                "query",
                archive.relative_to(args.build).as_posix(),
            ],
            encoding="utf-8",
        )
        dependencies, separator, _ = query.partition("\n  outputs:")
        lines = dependencies.splitlines()
        if (
            not separator
            or len(lines) < 3
            or not lines[1].startswith("  input: C_STATIC_LIBRARY_LINKER__")
        ):
            raise ContractError(f"Missing Ninja archive inputs for {archive}")
        members = [
            (args.build / value).resolve()
            for line in lines[2:]
            if not (value := line.strip()).startswith("|") and Path(value).suffix in {".o", ".obj"}
        ]
        if not members:
            raise ContractError(f"Missing Ninja archive members for {archive}")
        selected.update(members)
    missing = selected - objects.keys()
    if missing:
        raise ContractError(
            f"Missing compile records for linked objects {sorted(str(path) for path in missing)}"
        )
    return {obj: objects[obj] for obj in sorted(selected)}


def reject_reverse_symbol_dependencies(caller, provider, imports, exports):
    forbidden = imports & exports
    if forbidden:
        raise ContractError(
            f"{caller} references {provider} exports {sorted(forbidden)}"
        )


def is_platform_peripheral_backend(source):
    parts = PurePosixPath(str(source).replace("\\", "/")).parts
    return (
        len(parts) == 4
        and parts[0] == "platform"
        and parts[1].startswith("stm32")
        and parts[2] == "firmware"
        and parts[3].startswith("stm32")
        and parts[3].endswith(".c")
    )


def object_dependencies(args, obj, source):
    relative = obj.relative_to(args.build).as_posix()
    output = subprocess.check_output([args.ninja, "-C", args.build, "-t", "deps", relative], text=True)
    lines = output.splitlines()
    deps = {(args.build / line.strip()).resolve() for line in lines if line.startswith("    ")}
    if not lines or not lines[0].endswith(" (VALID)") or source not in deps:
        raise ContractError(f"Missing Ninja dependencies for {source}")
    return deps


def custom_application_dependencies(args, records):
    shared = [args.source / name for name in
              ("bsp", "platform", "components", "middleware", "reference", "out/deps", "robots/framework")]
    shared.append(args.arm_bin.parent)
    # Compiler depfiles can report the physical path behind a prepared SDK junction.
    if args.board == "board_c":
        # The application also uses 14.CAN, outside the runtime's 11.ist8310 tree.
        shared.append(real(args.source / "reference/board_c"))
    sdk_includes = POLICY["runtime_includes"][args.board]
    shared.extend(real(args.source / name) for name in sdk_includes
                  if name.startswith(("reference/", "out/deps/")))
    private = set(args.application_sources)
    for record in records:
        source = real(record["file"])
        deps = object_dependencies(args, get_object(args.build, record), source)
        private.update(path for path in deps if not any(path.is_relative_to(root) for root in shared))
    return private


PORT_COMPONENTS = {"adc", "can", "gpio", "i2c", "pwm", "rs485", "spi", "uart"}


def is_device_or_algorithm(path, components):
    if not path.is_relative_to(components):
        return False
    relative = path.relative_to(components)
    if relative.as_posix() in {"bmi088/rmec_bmi088_board.h", "bmi088/rmec_imu_mount.h"}:
        return False
    return relative.parts[0] != "system" and relative.parts[0] not in PORT_COMPONENTS


def verify_layer_objects(args, objects, l6_exports, application_files=()):
    core_root = args.source / "components/system"
    bsp_root = args.source / "bsp" / args.board
    core = [
        obj for obj, source in objects.items() if (args.source / source).is_relative_to(core_root)
    ]
    bsp = [
        obj for obj, source in objects.items() if (args.source / source).is_relative_to(bsp_root)
    ]
    platform_backends = [
        obj for obj, source in objects.items() if is_platform_peripheral_backend(source)
    ]
    if not core or not bsp or not l6_exports:
        raise ContractError("Layer check requires built Core, BSP and L6 objects")

    components = args.source / "components"
    port_roots = {components / name for name in PORT_COMPONENTS}
    ports = [
        obj for obj, source in objects.items()
        if (args.source / source).parent in port_roots
    ]
    device_exports = set()
    for obj, source in objects.items():
        if is_device_or_algorithm(args.source / source, components):
            device_exports.update(nm_symbols(args.nm, obj, "defined"))
    core_exports = {"rmec_error_lock_enter", "rmec_error_lock_leave"}
    bsp_exports = set()
    for obj in core:
        core_exports.update(nm_symbols(args.nm, obj, "defined"))
    for obj in bsp:
        bsp_exports.update(nm_symbols(args.nm, obj, "defined"))
    adapters = {obj: "BSP" for obj in bsp}
    adapters.update({obj: "Platform backend" for obj in platform_backends})
    adapters.update({obj: "Port" for obj in ports})
    for obj in [*core, *adapters]:
        source = (args.source / objects[obj]).resolve()
        deps = object_dependencies(args, obj, source)
        imports = nm_symbols(args.nm, obj, "undefined")
        if obj in core:
            forbidden = [
                path
                for path in deps
                if not path.is_relative_to(core_root)
                and not path.is_relative_to(args.arm_bin.parent)
            ]
            if forbidden:
                raise ContractError(
                    f"Core object {objects[obj]} includes non-Core headers {forbidden}"
                )
            if imports - core_exports:
                raise ContractError(
                    f"Core object {objects[obj]} imports non-Core symbols {sorted(imports - core_exports)}"
                )
        else:
            caller = f"{adapters[obj]} object {objects[obj]}"
            upper_headers = [path for path in deps if is_device_or_algorithm(path, components)]
            if upper_headers:
                raise ContractError(f"{caller} includes L4/L5 headers {upper_headers}")
            reject_reverse_symbol_dependencies(caller, "L4/L5", imports, device_exports)
            forbidden = [
                path
                for path in deps
                if path.is_relative_to(args.source / "application")
                or path.is_relative_to(args.source / "robots")
                or path in application_files
            ]
            if forbidden:
                raise ContractError(f"{caller} includes L6 headers {forbidden}")
            reject_reverse_symbol_dependencies(caller, "L6", imports, l6_exports)
            if obj in platform_backends:
                reject_reverse_symbol_dependencies(caller, "BSP", imports, bsp_exports)
    print(
        f"PASS application layer dependencies: {len(core)} Core, {len(bsp)} BSP and "
        f"{len(platform_backends)} Platform backend objects, {len(ports)} ports",
        flush=True,
    )


def verify_mixed_startup_argument(disassembly, symbols, board):
    """Follow the pinned GCC Thumb entry's straight-line startup arguments."""
    descriptor, app_reg, diagnostic_reg = (
        ("application", "r2", "r3") if board == "board_c"
        else ("robot_application", "r0", "r1")
    )
    addresses = re.findall(rf"(?m)^([0-9a-f]+) [trd] {descriptor}$", symbols)
    if len(addresses) != 1:
        raise ContractError(f"Expected one mixed Robot descriptor {descriptor}")
    rows = re.findall(r"(?m)^[ \t]*([0-9a-f]+):[^\S\r\n]+(?:[0-9a-f]+[ \t]+)+([.a-z0-9]+)[ \t]*(.*)$", disassembly)
    literals = {address: int(value, 16) for address, op, value in rows if op == ".word"}
    registers = {}
    startup = f"<{board}_rtos_start>"
    for _, op, operands in rows:
        operands = operands.strip()
        if op in {"bl", "blx", "b", "b.w"} and operands.endswith(startup):
            if registers.get(app_reg) != int(addresses[0], 16) or registers.get(diagnostic_reg) != 0:
                raise ContractError("Mixed Robot entry does not pass the application descriptor and null diagnostic callback")
            return
        literal = re.fullmatch(r"(r\d+), \[pc, #\d+\]\s+@ \(([0-9a-f]+) <main\+0x[0-9a-f]+>\)", operands)
        immediate = re.fullmatch(r"(r\d+), #(\d+)", operands)
        move = re.fullmatch(r"(r\d+), (r\d+)", operands)
        if op in {"push", "nop", "nop.w", ".word"}:
            continue
        if op in {"ldr", "ldr.w"} and literal:
            registers[literal[1]] = literals.get(literal[2])
        elif op in {"mov", "movs", "mov.w"} and immediate:
            registers[immediate[1]] = int(immediate[2])
        elif op in {"mov", "movs", "mov.w"} and move:
            registers[move[1]] = registers.get(move[2])
        elif op in {"bl", "blx"} and operands.endswith("<rmec_system_init>"):
            for register in ("r0", "r1", "r2", "r3", "r12"):
                registers.pop(register, None)
        else:
            raise ContractError(f"Cannot verify mixed Robot entry instruction: {op} {operands}")
    raise ContractError(f"Mixed Robot entry does not call {startup}")


def verify_diagnostic_binding(nm, elf, effective, main_refs):
    required = {creator for option, creator in DIAGNOSTIC_CREATORS.items() if option in effective}
    observed = main_refs & set(DIAGNOSTIC_CREATORS.values())
    if observed != required:
        raise ContractError(f"Diagnostic entry binding mismatch: expected={sorted(required)} actual={sorted(observed)}")
    if "RMEC_INFRA_BENCH" in effective:
        required.update(("rmec_infra_tick_irq", "rmec_infra_reset_flags"))
    if required:
        missing = required - nm_symbols(nm, elf, "defined")
        if missing:
            raise ContractError(f"Linked diagnostic symbols missing: {sorted(missing)}")


def gate(args):
    profile = selected_profile(args)
    effective = set(profile["effective"])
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
    if "RMEC_INFRA_BENCH" in effective:
        expected_definitions.add("RMEC_SYSTEM_CORE_ISOLATED_INFRA")
    if "RMEC_BMI088_EXAMPLE" in effective and "RMEC_WHEELED_ROBOT" not in effective:
        expected_definitions.add("RMEC_SYSTEM_CORE_ISOLATED_BMI088")
    if "RMEC_DMMC02_UART_DIAGNOSTIC" in effective:
        expected_definitions.add("RMEC_SYSTEM_CORE_ISOLATED_UART_V1")
    runtime_definitions = actual_definitions(runtime_record)
    if runtime_definitions != expected_definitions:
        raise ContractError(
            f"Runtime definitions mismatch missing={sorted(expected_definitions - runtime_definitions)} "
            f"extra={sorted(runtime_definitions - expected_definitions)}"
        )
    expected_image = set(POLICY["runtime_base"][args.board]) | set(profile["effective"])
    if args.board == "board_c":
        expected_image.add("HSE_VALUE=12000000U")
    if "RMEC_INFRA_BENCH" in effective:
        expected_image.add("RMEC_SYSTEM_CORE_ISOLATED_INFRA")
        if args.board == "board_c":
            expected_image.add("RMEC_DIAG_F407")
    if "RMEC_BMI088_EXAMPLE" in effective and "RMEC_WHEELED_ROBOT" not in effective:
        expected_image.add("RMEC_SYSTEM_CORE_ISOLATED_BMI088")
    if "RMEC_DMMC02_UART_DIAGNOSTIC" in effective:
        expected_image.add("RMEC_SYSTEM_CORE_ISOLATED_UART_V1")
    if {"RMEC_CAN_BENCH", "RMEC_WHEELED_ROBOT"} & set(profile["effective"]):
        expected_image |= {"RMEC_CAN_INSTANCE_ENABLED", POLICY["can_hal"][args.board]}
        if args.board == "board_c":
            expected_image |= {"RMEC_CAN_BENCH_BOARD_C", "HSE_VALUE=12000000U"}
    if args.application_can:
        if "RMEC_CUSTOM_APPLICATION" not in effective:
            raise ContractError("The application CAN binding requires a custom application profile")
        expected_image |= {"RMEC_CAN_INSTANCE_ENABLED", POLICY["can_hal"][args.board]}
    if args.application_gpio:
        if "RMEC_CUSTOM_APPLICATION" not in effective:
            raise ContractError("The application GPIO binding requires a custom application profile")
        expected_image.add("RMEC_APPLICATION_GPIO" if args.board == "board_c" else "RMEC_DMMC02_GPIO_V1")
    if args.config == "Release":
        expected_image.add("NDEBUG")
    entry_definitions = actual_definitions(entry_record)
    if entry_definitions != expected_image:
        raise ContractError(
            f"Image-selector definitions mismatch missing={sorted(expected_image - entry_definitions)} "
            f"extra={sorted(entry_definitions - expected_image)}"
        )
    verify_runtime_options(args, runtime_record, effective)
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
    custom_records = []
    if "RMEC_CUSTOM_APPLICATION" in effective:
        if not args.application_sources:
            raise ContractError("Custom application profile requires an application source")
        verify_custom_runtime_dependencies(args, depfile, runtime_record)
        custom_records = application_compile_records(args, db, graph)
        for application_record in custom_records:
            if application_record not in l6:
                l6.append(application_record)
    application_objects = None
    if effective & {"RMEC_WHEELED_ROBOT", "RMEC_CUSTOM_APPLICATION", "RMEC_CAN_BENCH", "RMEC_BMI088_EXAMPLE"}:
        application_objects = linked_image_objects(args, graph, runtime_sources(db, args.build))
        l6 = [item for item in l6 if get_object(args.build, item) in application_objects]
    imports = nm_symbols(
        args.nm,
        get_object(args.build, runtime_record),
        "undefined",
    )
    exports = set()
    for item in l6:
        exports |= nm_symbols(args.nm, get_object(args.build, item), "defined")
    direct_creators = imports & set(DIAGNOSTIC_CREATORS.values())
    if direct_creators:
        raise ContractError(f"Runtime directly imports diagnostic creators {sorted(direct_creators)}")
    l6_imports = imports & exports
    if l6_imports:
        raise ContractError(f"Runtime references L6 exports {sorted(l6_imports)}")
    if args.stage == "prelink":
        verify_prelink_imports(args, runtime_record)
        bindings = [DIAGNOSTIC_CREATORS[option] for option in sorted(effective & DIAGNOSTIC_CREATORS.keys())]
        if "RMEC_CUSTOM_APPLICATION" in effective:
            bindings.append("rmec_application")
        if bindings:
            objdump = args.arm_bin / "arm-none-eabi-objdump.exe"
            relocations = subprocess.check_output(
                [objdump, "-r", get_object(args.build, entry_record)],
                text=True,
                encoding="utf-8",
            )
            for binding in bindings:
                application = None
                if (binding == DIAGNOSTIC_CREATORS["RMEC_BMI088_EXAMPLE"] and
                        "RMEC_WHEELED_ROBOT" in effective):
                    application = (".rodata.application" if args.board == "board_c"
                                   else ".rodata.robot_application")
                verify_entry_address_binding(relocations, f"{args.board}_rtos_start", binding, application)
        if application_objects is not None:
            if args.config == "Release" and "RMEC_DMMC02_REFEREE_921600" in effective:
                verify_referee_921600_assembly(args, db, application_objects)
            application_files = custom_application_dependencies(args, custom_records) if custom_records else ()
            verify_layer_objects(args, application_objects, exports, application_files)
        if firmware_artifacts(args)[0].exists():
            raise ContractError("Pre-link gate found a stale ELF at the registered link output")
        report = dict(
            profile=profile["id"],
            stage="prelink",
            target=args.target,
            runtime=str(get_object(args.build, runtime_record)),
            imports=sorted(imports),
            approved={},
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
        elf, _, _ = firmware_artifacts(args)
        _, providers, verified_members = verify_providers(args, db, runtime_record, elf)
        post_link(args, profile, runtime_record, entry_record, providers, verified_members)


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
    parser.add_argument("--ar", type=Path)
    parser.add_argument("--objcopy", type=Path)
    parser.add_argument("--arm-bin", required=True, type=Path)
    parser.add_argument("--application-can", action="store_true")
    parser.add_argument("--application-gpio", action="store_true")
    parser.add_argument("--application-source", dest="application_sources", action="append", type=Path, default=[])
    args = parser.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9_]+", args.target):
        parser.error("invalid firmware target name")
    args.source = real(args.source)
    args.build = real(args.build)
    args.workdir = real(args.workdir)
    args.arm_bin = real(args.arm_bin)
    args.application_sources = [real(path) for path in args.application_sources]
    if args.ar is None:
        args.ar = args.arm_bin / "arm-none-eabi-ar.exe"
    global POLICY, SOURCE
    SOURCE = args.source
    try:
        POLICY = read(args.policy)
        args.workdir.mkdir(parents=True, exist_ok=True)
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
        if args.stage == "postlink" and args.objcopy:
            for artifact in firmware_artifacts(args):
                try:
                    artifact.unlink(missing_ok=True)
                except OSError as cleanup_error:
                    print(
                        f"Cannot remove unaudited image artifact {artifact}: {cleanup_error}",
                        file=sys.stderr,
                    )
        print(f"System Core gate rejected {args.stage}: {error}", file=sys.stderr)
        raise SystemExit(2)


if __name__ == "__main__":
    main()
