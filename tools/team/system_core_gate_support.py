"""External #17 matrix, build and boundary checks with CMake 3.21.4 and 4.2.3."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT
BOARDS = {
    "f407": ("board_c", "stm32f407", "rmec_board_c_rtos", "board_c_rtos.c"),
    "dmmc02": ("dmmc02", "stm32h7", "rmec_dmmc02_rtos", "dmmc02_rtos.c"),
}
IMAGES = {"robot": "_robot", "can-bench": "_can_bench", "rtos": ""}


def call(args, log, expect=0):
    args = [str(arg) for arg in args]
    result = subprocess.run(
        args, cwd=SOURCE, capture_output=True, text=True, encoding="utf-8", errors="replace"
    )
    output = result.stdout + result.stderr
    log.write_text(
        f"{subprocess.list2cmdline(args)}\nexit={result.returncode}\n{output}", encoding="utf-8"
    )
    if result.returncode != expect:
        raise RuntimeError(f"expected {expect}, saw {result.returncode}, see {log}")
    return output


def rows(path, data):
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(data[0]))
        writer.writeheader()
        writer.writerows(data)


def firmware_matrix():
    workflow = (SOURCE / ".github/workflows/build.yml").read_text(encoding="utf-8")
    ci = set(re.findall(r"^\s*- preset:\s*(\S+)\s*$", workflow, re.M))
    presets = {
        item["name"]
        for item in json.loads((SOURCE / "CMakePresets.json").read_bytes())["configurePresets"]
    }
    matrix = []
    for prefix, (board, platform, executable, runtime) in BOARDS.items():
        for image, suffix in IMAGES.items():
            for config in ["Debug", "Release"]:
                name = f"{prefix}-{image}-{config.lower()}"
                preset = name if name in presets else f"{prefix}-{image}-debug"
                assert preset in presets and (
                    name == preset or image == "can-bench" and config == "Release"
                )
                origin = (
                    "CI"
                    if name in ci
                    else "preset"
                    if name == preset
                    else "preset+Release override"
                )
                matrix.append(
                    dict(
                        profile=name,
                        board=board,
                        platform=platform,
                        image=image,
                        config=config,
                        preset=preset,
                        origin=origin,
                        target=executable + suffix,
                        runtime=runtime,
                    )
                )
    keys = {(item["board"], item["config"], item["target"]) for item in matrix}
    assert len(keys) == len(matrix) == 12
    assert sum(item["origin"] == "CI" for item in matrix) == 6
    return matrix


def codemodel(build):
    reply = build / ".cmake/api/v1/reply"
    (index,) = reply.glob("index-*.json")
    name = json.loads(index.read_bytes())["reply"]["codemodel-v2"]["jsonFile"]
    model = json.loads((reply / name).read_bytes())
    (configuration,) = model["configurations"]
    targets = {
        item["name"]: json.loads((reply / item["jsonFile"]).read_bytes())
        for item in configuration["targets"]
    }
    return model["version"], configuration["name"], targets


def configure(cmake, profile, folder, flags=(), expect=0):
    build = folder / "b"
    query = build / ".cmake/api/v1/query"
    query.mkdir(parents=True)
    (query / "codemodel-v2").touch()
    args = [cmake, "--preset", profile["preset"], "-B", build, *flags]
    if profile["origin"] == "preset+Release override":
        args.append("-DCMAKE_BUILD_TYPE=Release")
    return build, call(args, folder / "configure.log", expect)


def check_matrix(profile, build, registration):
    version, config, targets = codemodel(build)
    assert config == profile["config"], (config, profile)
    (executable,) = [item for item in targets.values() if item["type"] == "EXECUTABLE"]
    expected = profile["target"]
    assert executable["name"] == expected, (executable["name"], expected)
    (artifact,) = executable["artifacts"]
    assert Path(artifact["path"]).name == expected + ".elf", artifact
    db = json.loads((build / "compile_commands.json").read_bytes())
    (runtime,) = [entry for entry in db if Path(entry["file"]).name == profile["runtime"]]
    owner = "rmec_trial_runtime" if registration else expected
    assert f"{owner}.dir" in runtime["command"], runtime
    if registration:
        with (build / "registrations.tsv").open(newline="", encoding="utf-8") as stream:
            registered = list(csv.DictReader(stream, delimiter="\t"))
        expected_row = {key: profile[key] for key in ["board", "config", "target"]}
        if registered != [expected_row]:
            raise ValueError(f"Expected once {expected_row}, observed {registered}")
        assert targets[owner]["type"] == "OBJECT_LIBRARY"
    return version, executable, db, runtime


def get_object(build, record):
    if "output" in record:
        return (Path(record["directory"]) / record["output"]).resolve()
    # CMake 3.21 emits a command only. This is the Ninja/GCC -o field in this matrix.
    match = re.search(r'(?:^|\s)-o\s+(?:"([^"]+)"|(\S+))', record["command"])
    path = match[1] or match[2]
    return (build / path).resolve()


def l6_inputs(db):
    selected = []
    for record in db:
        source = Path(record["file"]).resolve()
        if not source.is_relative_to(SOURCE):
            continue
        relative = source.relative_to(SOURCE)
        if relative.parts and relative.parts[0] in ("application", "robots"):
            selected.append(record)
    return selected


def check_objects(nm, build, folder, db, runtime):
    obj = get_object(build, runtime)

    def symbols(path, flag, log):
        output = call([nm, "-g", "--format=posix", flag, path], log)
        return {line.split()[0] for line in output.splitlines() if len(line.split()) >= 2}

    l6_files = l6_inputs(db)
    exports = set()
    for index, record in enumerate(l6_files):
        exports |= symbols(
            get_object(build, record), "--defined-only", folder / f"l6-{index}-nm.log"
        )
    undefined = symbols(obj, "--undefined-only", folder / "runtime-nm.log")
    refs = undefined & exports
    if refs:
        raise ValueError(f"Runtime references L6 exports: {sorted(refs)}")
    assert "rmec_system_create_application_task" in undefined
    return len(l6_files), len(exports), obj


def check_includes(build, runtime, folder):
    obj = get_object(build, runtime)
    output = call(
        ["ninja", "-C", build, "-t", "deps", obj.relative_to(build)], folder / "runtime-deps.log"
    )
    dependencies = [
        line.strip().replace("\\", "/") for line in output.splitlines() if line.startswith("    ")
    ]
    assert any(dep.endswith("/rmec_system.h") for dep in dependencies), dependencies
    for name in dependencies:
        dep = Path(name)
        path = Path(os.path.abspath(build / dep))
        if path.is_relative_to(SOURCE) and (
            path.relative_to(SOURCE).parts[0] in {"application", "robots"}
            or path.name == "robot_ports.h"
        ):
            raise ValueError(f"Runtime includes L6 file: {path.relative_to(SOURCE)}")


def run_profile(cmake, nm, output, profile, mode):
    folder = output / profile["profile"]
    board = profile["board"]
    build, _ = configure(cmake, profile, folder)
    version, actual, db, runtime = check_matrix(profile, build, mode != "baseline")
    row = {
        **profile,
        "codemodel": f"{version['major']}.{version['minor']}",
        "actual": actual["name"],
        "runtime_object": str(get_object(build, runtime)),
        "l6_objects": "",
        "l6_exports": "",
        "sha256": "",
    }
    if mode != "baseline":
        firmware = build / actual["artifacts"][0]["path"]
        inputs = [
            get_object(build, record).relative_to(build).as_posix()
            for record in [runtime, *l6_inputs(db)]
        ]
        call(["ninja", "-C", build, "-j", "4", *inputs], folder / "build-gate-objects.log")
        assert not firmware.exists(), firmware
        l6, exports, obj = check_objects(nm, build, folder, db, runtime)
        assert (l6 != 0) == (profile["image"] != "rtos"), profile
        check_includes(build, runtime, folder)
        call([cmake, "--build", build, "--parallel", "4"], folder / "build.log")
        assert firmware.is_file()
        row.update(
            l6_objects=l6, l6_exports=exports, sha256=hashlib.sha256(obj.read_bytes()).hexdigest()
        )
    if mode == "enhanced":
        assert version["minor"] >= 9
        enhanced = (actual.get("objectDependencies", []), actual.get("linkLibraries", []))
        assert targets_id(build, "rmec_trial_runtime") in {item["id"] for item in enhanced[0]}
        assert targets_id(build, "rmec_trial_runtime") not in {
            item.get("id") for item in enhanced[1]
        }
        assert not codemodel(build)[2]["rmec_trial_runtime"].get("linkLibraries")
    print(
        f"PASS {mode} {board}/{profile['image']}/{profile['config']}: {actual['name']} (API {row['codemodel']})",
        flush=True,
    )
    return row


def targets_id(build, name):
    return codemodel(build)[2][name]["id"]


def controls(cmake, nm, matrix, output):
    records = []
    for profile in matrix:
        if profile["image"] != "can-bench" or profile["config"] != "Debug":
            continue
        for control in ("omit", "duplicate", "literal-link", "expression", "source-expr"):
            folder = output / profile["board"] / control
            rejects_config = control not in {"omit", "duplicate"}
            build, log = configure(
                cmake, profile, folder, [f"-DTRIAL_CONTROL={control}"], int(rejects_config)
            )
            if rejects_config:
                expected = (
                    "RMEC TRIAL unexpected runtime SOURCES"
                    if control == "source-expr"
                    else "RMEC TRIAL unmodeled runtime LINK_LIBRARIES"
                )
                flattened = " ".join(log.split())
                assert expected in flattened, flattened
                proof = flattened[flattened.index(expected) :].split("Call Stack", 1)[0].strip()
            else:
                try:
                    check_matrix(profile, build, True)
                except ValueError as error:
                    proof = str(error)
                else:
                    raise RuntimeError(f"Registration control unexpectedly passed {control}")
                assert "Expected once" in proof
            records.append(
                dict(board=profile["board"], control=control, result="rejected", diagnostic=proof)
            )
            print(f"PASS negative {profile['board']}/{control}: {proof}", flush=True)
    for profile in matrix:
        if profile["image"] != "can-bench" or profile["config"] != "Debug":
            continue
        runtime_path = (
            SOURCE / "platform" / profile["platform"] / "firmware/rtos" / profile["runtime"]
        )
        original = runtime_path.read_bytes()
        for control, code in {
            "local-symbol": (
                "\nextern bool rmec_can_bench_create_task(void);\n"
                "bool trial_local_call(void);\n"
                "bool trial_local_call(void) { return rmec_can_bench_create_task(); }\n"
            ),
            "l6-include": '\n#include "../../../../application/can_bench/assembly.h"\n',
        }.items():
            folder = output / profile["board"] / control
            try:
                runtime_path.write_bytes(original + code.encode())
                build, _ = configure(cmake, profile, folder)
                _, _, db, runtime = check_matrix(profile, build, True)
                call([cmake, "--build", build, "--parallel", "4"], folder / "build.log")
                try:
                    check_includes(build, runtime, folder)
                    check_objects(nm, build, folder, db, runtime)
                except ValueError as error:
                    proof = str(error)
                else:
                    raise RuntimeError(f"Source control unexpectedly passed {control}")
                expected = (
                    "Runtime references L6 exports"
                    if control == "local-symbol"
                    else "Runtime includes L6 file"
                )
                assert proof.startswith(expected), proof
                records.append(
                    dict(
                        board=profile["board"], control=control, result="rejected", diagnostic=proof
                    )
                )
                print(f"PASS negative {profile['board']}/{control}: {proof}", flush=True)
            finally:
                runtime_path.write_bytes(original)
    rows(output / "controls.csv", records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["baseline", "trial", "enhanced", "controls"])
    for arg in ["cmake", "arm-bin", "out"]:
        parser.add_argument(f"--{arg}", required=True, type=Path)
    args = parser.parse_args()
    assert __debug__
    out = args.out.resolve()
    assert out.is_relative_to(ROOT) and not out.is_relative_to(SOURCE), out
    out.mkdir()
    cmake, arm = args.cmake.resolve(), args.arm_bin.resolve()
    os.environ["ARM_GNU_TOOLCHAIN_BIN"] = str(arm)
    nm = arm / "arm-none-eabi-nm.exe"
    expected_version = "4.2.3" if args.mode == "enhanced" else "3.21.4"
    assert (
        call([cmake, "--version"], out / "cmake-version.log").splitlines()[0]
        == f"cmake version {expected_version}"
    )
    matrix = firmware_matrix()
    rows(out / "expected-matrix.csv", matrix)
    if args.mode == "controls":
        controls(cmake, nm, matrix, out)
        return
    if args.mode == "enhanced":
        matrix = [item for item in matrix if item["config"] == "Debug"]
    with ThreadPoolExecutor(max_workers=3) as pool:
        result = list(
            pool.map(lambda profile: run_profile(cmake, nm, out, profile, args.mode), matrix)
        )
    rows(out / "results.csv", result)
    print(f"PASS {args.mode}: {len(result)} profiles", flush=True)


if __name__ == "__main__":
    main()
