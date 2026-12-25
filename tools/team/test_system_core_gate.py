from contextlib import redirect_stdout
import io
import os
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from system_core_gate import (
    ContractError,
    application_compile_records,
    custom_application_dependencies,
    is_platform_peripheral_backend,
    reject_reverse_symbol_dependencies,
    runtime_sources,
    verify_custom_runtime_dependencies,
    verify_entry_address_binding,
    verify_layer_objects,
    verify_mixed_startup_argument,
    verify_runtime_options,
)


class LayerDependencyTests(unittest.TestCase):
    def test_shared_board_sdk_junction_keeps_application_headers_private(self):
        root = Path.cwd()
        sdk = root.parent / "sdk-cache" / "board_c"
        can_header = sdk / "14.CAN/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_can.h"
        app = sdk.parent / "app/main.c"
        private_header = app.with_name("config.h")
        args = SimpleNamespace(board="board_c", build=root / "out", source=root,
                               arm_bin=root / "toolchain/bin", application_sources=[app])
        record = {"file": str(app), "directory": str(args.build), "output": "app.obj"}

        def resolve(path):
            binding = root / "reference/board_c"
            return sdk / path.relative_to(binding) if path.is_relative_to(binding) else path

        with (
            patch("system_core_gate.POLICY", {"runtime_includes": {"board_c": ["reference/board_c/11.ist8310"]}}),
            patch("system_core_gate.real", side_effect=lambda path: resolve(Path(path))),
            patch("system_core_gate.object_dependencies", return_value={can_header, app, private_header}),
        ):
            self.assertEqual(custom_application_dependencies(args, [record]), {app, private_header})

    def test_custom_runtime_cannot_include_an_external_application_header(self):
        root = Path.cwd().resolve()
        runtime = root / "platform" / "runtime.c"
        app = root.parent / "custom_app" / "application.c"
        args = SimpleNamespace(
            board="board_c", build=root / "out", source=root,
            arm_bin=root / "toolchain" / "bin", application_sources=[app],
        )
        deps = (
            "runtime.obj: #deps 3 (VALID)\n"
            f"    {runtime}\n"
            "    ../components/system/rmec_system.h\n"
            f"    {args.arm_bin.parent / 'include/stdint.h'}\n"
        )
        policy = {"runtime_includes": {"board_c": ["platform", "components/system"]}}
        with patch("system_core_gate.POLICY", policy):
            verify_custom_runtime_dependencies(args, deps, {"file": str(runtime)})
            for forbidden in (app.with_name("custom_contract.h"), app):
                with self.subTest(forbidden=forbidden), self.assertRaisesRegex(
                    ContractError, "outside approved roots"
                ):
                    verify_custom_runtime_dependencies(
                        args, deps + f"    {forbidden}\n", {"file": str(runtime)}
                    )
            with self.assertRaisesRegex(ContractError, "Missing Ninja dependencies"):
                verify_custom_runtime_dependencies(
                    args, deps.replace("(VALID)", "(STALE)"), {"file": str(runtime)}
                )

    def test_external_application_must_be_a_link_input(self):
        source = Path.cwd() / "framework"
        build = source / "out"
        application = source.parent / "independent" / "application.c"
        external = {"file": str(application), "directory": str(build), "output": "app.obj"}
        internal = {"file": str(source / "runtime.c"), "directory": str(build), "output": "core.obj"}
        args = SimpleNamespace(build=build, application_sources=[application])
        graph = "image.elf:\n  input: LINK\n    core.obj\n    app.obj\n  outputs:\n"
        with patch("system_core_gate.SOURCE", source):
            self.assertEqual(runtime_sources([external, internal], build), {
                (build / "app.obj").resolve(): application.as_posix(),
                (build / "core.obj").resolve(): "runtime.c",
            })
        self.assertEqual(application_compile_records(args, [internal, external], graph), [external])
        for edge in ("    other.obj", "    || app.obj"):
            with self.subTest(edge=edge), self.assertRaisesRegex(ContractError, "linked compile record"):
                application_compile_records(args, [internal, external], graph.replace("    app.obj", edge))

    def test_all_application_sources_must_be_link_inputs(self):
        build = (Path.cwd() / "out").resolve()
        sources = [build.parent / "assembly.c", build.parent / "task.c"]
        args = SimpleNamespace(build=build, application_sources=sources)
        db = [dict(file=str(src), directory=str(build), output=f"{src.stem}.obj") for src in sources]
        graph = "image.elf:\n  input: LINK\n    assembly.obj\n    task.obj\n  outputs:\n"
        self.assertEqual(application_compile_records(args, db, graph), db)
        with self.assertRaisesRegex(ContractError, "task.c"):
            application_compile_records(args, db, graph.replace("    task.obj\n", ""))

    def test_custom_application_uses_physical_paths_for_approved_sdk_includes(self):
        root = Path.cwd().resolve()
        source = root / "framework"
        app = root / "external" / "application.c"
        cache = root / "sdk-cache"
        include = "reference/board_c/11.ist8310/Drivers/CMSIS/Include"
        physical_include = cache / "CMSIS/Include"
        sdk_header = physical_include / "core_cm4.h"
        private_header = app.with_name("private.h")
        unapproved_header = physical_include.with_name("Extra") / "private.h"
        args = SimpleNamespace(board="board_c", source=source, build=source / "out",
                               arm_bin=root / "toolchain/bin", application_sources=[app])
        record = {"file": str(app), "directory": str(args.build), "output": "app.obj"}
        policy = {"runtime_includes": {"board_c": [include]}}

        def physical_path(path):
            return physical_include if path == source / include else Path(path).resolve()

        with (
            patch("system_core_gate.POLICY", policy),
            patch("system_core_gate.real", side_effect=physical_path),
            patch("system_core_gate.object_dependencies",
                  return_value={app, sdk_header, private_header, unapproved_header}),
        ):
            self.assertEqual(custom_application_dependencies(args, [record]),
                             {app, private_header, unapproved_header})

    def test_platform_backend_filter_excludes_runtime_and_non_c_files(self):
        self.assertTrue(
            is_platform_peripheral_backend(
                "platform/stm32h7/firmware/stm32h7_uart_async.c"
            )
        )
        self.assertFalse(
            is_platform_peripheral_backend(
                "platform/stm32h7/firmware/rtos/stm32h7_clock_config.c"
            )
        )
        self.assertFalse(
            is_platform_peripheral_backend(
                "platform/stm32h7/firmware/stm32h7_vector.s"
            )
        )

    def test_rejects_platform_backend_reference_to_board_binding(self):
        with self.assertRaisesRegex(
            ContractError, "Platform backend object .* references BSP exports"
        ):
            reject_reverse_symbol_dependencies(
                "Platform backend object stm32h7_rs485.c",
                "BSP",
                {"dmmc02_rs485_pins", "HAL_UART_Transmit"},
                {"dmmc02_rs485_pins"},
            )

    def test_layer_gate_allows_runtime_binding_and_rejects_backend_binding(self):
        source = Path.cwd()
        build = source / "out" / "system-core-gate-test"
        objects = {
            build / "core.obj": "components/system/rmec_time.c",
            build / "bsp.obj": "bsp/dmmc02/dmmc02_gpio.c",
            build / "runtime.obj": "platform/stm32h7/firmware/rtos/dmmc02_rtos.c",
            build / "entry.obj": "platform/stm32h7/firmware/rtos/main.c",
            build / "backend.obj": "platform/stm32h7/firmware/stm32h7_uart_async.c",
            build / "nested_backend.obj": (
                "platform/stm32h7/firmware/rtos/stm32h7_clock_config.c"
            ),
            build / "vector.obj": "platform/stm32h7/firmware/stm32h7_vector.s",
            build / "device.obj": "components/dbus/rmec_dbus.c",
            build / "port.obj": "components/spi/rmec_spi.c",
        }
        backend_imports = set()
        port_imports = set()
        bsp_imports = set()
        extra_dependencies = {}

        def symbols(_nm, obj, kind):
            if kind == "defined":
                if obj.name == "device.obj":
                    return {"decode_frame"}
                return {"bsp_binding"} if obj.name == "bsp.obj" else set()
            if obj.name in {"runtime.obj", "entry.obj", "nested_backend.obj", "vector.obj"}:
                return {"bsp_binding"}
            if obj.name == "port.obj":
                return port_imports
            if obj.name == "bsp.obj":
                return bsp_imports
            if obj.name == "backend.obj":
                return backend_imports
            return set()

        def dependencies(_command, **_kwargs):
            obj = build / _command[-1]
            source_file = (source / objects[obj]).resolve()
            source_from_build = Path(os.path.relpath(source_file, build)).as_posix()
            return (f"{obj}: #deps 1, deps mtime 1 (VALID)\n    {source_from_build}\n"
                    + extra_dependencies.get(obj.name, ""))

        args = SimpleNamespace(
            source=source,
            build=build,
            board="dmmc02",
            nm="arm-none-eabi-nm",
            ninja="ninja",
            arm_bin=source / "toolchain" / "bin",
        )
        with (
            patch("system_core_gate.nm_symbols", side_effect=symbols),
            patch("system_core_gate.subprocess.check_output", side_effect=dependencies),
            redirect_stdout(io.StringIO()) as output,
        ):
            verify_layer_objects(args, objects, {"robot_application"})
        self.assertIn("1 Platform backend objects", output.getvalue())

        backend_imports.add("bsp_binding")
        with (
            patch("system_core_gate.nm_symbols", side_effect=symbols),
            patch("system_core_gate.subprocess.check_output", side_effect=dependencies),
        ):
            with self.assertRaisesRegex(
                ContractError, "Platform backend object .* references BSP exports"
            ):
                verify_layer_objects(args, objects, {"robot_application"})

        backend_imports.clear()
        with (
            patch("system_core_gate.nm_symbols", side_effect=symbols),
            patch("system_core_gate.subprocess.check_output", side_effect=dependencies),
            redirect_stdout(io.StringIO()),
        ):
            for name, imports in (("bsp.obj", bsp_imports), ("backend.obj", backend_imports),
                                  ("port.obj", port_imports)):
                for header in ("dbus/rmec_dbus.h", "algorithms/rmec_pid.h", "bmi088/rmec_bmi088_port.h"):
                    with self.subTest(obj=name, header=header):
                        extra_dependencies[name] = f"    {source / 'components' / header}\n"
                        with self.assertRaisesRegex(ContractError, "includes L4/L5"):
                            verify_layer_objects(args, objects, {"robot_application"})
                extra_dependencies[name] = f"    {source / 'components/bmi088/rmec_bmi088_board.h'}\n"
                verify_layer_objects(args, objects, {"robot_application"})
                for symbol, layer in (("decode_frame", "L4/L5"), ("robot_application", "L6")):
                    with self.subTest(obj=name, symbol=symbol):
                        imports.add(symbol)
                        with self.assertRaisesRegex(ContractError, f"references {layer} exports"):
                            verify_layer_objects(args, objects, {"robot_application"})
                        imports.clear()

        for app_root in (source.parent / "external", source / "my_app"):
            app_source = app_root / "src/app.c"
            private_header = app_root / "include/app_config.h"
            public_header = source / "components/system/rmec_system.h"
            args.application_sources = [app_source]
            objects[build / "app.obj"] = app_source
            record = {"file": str(app_source), "directory": str(build), "output": "app.obj"}
            extra_dependencies["app.obj"] = f"    {private_header}\n    {public_header}\n"
            extra_dependencies["bsp.obj"] = f"    {public_header}\n"
            with (
                self.subTest(app_root=app_root),
                patch("system_core_gate.POLICY", {"runtime_includes": {"dmmc02": []}}),
                patch("system_core_gate.nm_symbols", side_effect=symbols),
                patch("system_core_gate.subprocess.check_output", side_effect=dependencies),
                redirect_stdout(io.StringIO()),
            ):
                private_files = custom_application_dependencies(args, [record])
                self.assertEqual(private_files, {app_source, private_header})
                verify_layer_objects(args, objects, {"robot_application"}, private_files)
                extra_dependencies["bsp.obj"] += f"    {private_header}\n"
                with self.assertRaisesRegex(ContractError, "BSP object .* includes L6 headers"):
                    verify_layer_objects(args, objects, {"robot_application"}, private_files)

    def test_allows_platform_backend_symbols_without_board_binding(self):
        reject_reverse_symbol_dependencies(
            "Platform backend object stm32h7_rs485.c",
            "BSP",
            {"HAL_UART_Transmit", "rmec_rs485_hardware_apply"},
            {"dmmc02_rs485_pins"},
        )


class EntryAddressBindingTests(unittest.TestCase):
    def test_topic_entry_uses_address_and_calls_board_runtime(self):
        for startup in ("board_c_rtos_start", "dmmc02_rtos_start"):
            for section in (".text.main", ".text.startup.main"):
                with self.subTest(startup=startup, section=section):
                    verify_entry_address_binding(
                        f"""RELOCATION RECORDS FOR [{section}]:
OFFSET   TYPE              VALUE
00000006 R_ARM_THM_CALL    {startup}
0000000c R_ARM_ABS32       rmec_topic_board_create
""",
                        startup,
                        "rmec_topic_board_create",
                    )

    def test_rejects_calls_and_bindings_outside_main(self):
        startup = "dmmc02_rtos_start"
        main = f"""RELOCATION RECORDS FOR [.text.main]:
OFFSET   TYPE              VALUE
00000006 R_ARM_THM_CALL    {startup}
"""
        address = "0000000c R_ARM_ABS32       rmec_topic_board_create\n"
        call = "00000004 R_ARM_THM_CALL    rmec_topic_board_create\n"
        tail = "00000000 R_ARM_THM_JUMP24  rmec_topic_board_create\n"
        helper = "\nRELOCATION RECORDS FOR [.text.helper]:\n"
        for label, output in (
            ("early call", main + call),
            ("early call and binding", main + call + address),
            ("tail call from helper", main + address + helper + tail),
            ("address only in helper", main + helper + address),
            ("missing runtime call", "RELOCATION RECORDS FOR [.text.main]:\n" + address),
            (
                "separate main sections",
                main + "RELOCATION RECORDS FOR [.text.startup.main]:\n" + address,
            ),
        ):
            with self.subTest(label=label):
                with self.assertRaisesRegex(ContractError, "rmec_topic_board_create must"):
                    verify_entry_address_binding(output, startup, "rmec_topic_board_create")

    def test_custom_application_requires_descriptor_in_both_board_entries(self):
        for startup in ("board_c_rtos_start", "dmmc02_rtos_start"):
            with self.subTest(startup=startup):
                call = f"""RELOCATION RECORDS FOR [.text.startup.main]:
OFFSET   TYPE              VALUE
00000008 R_ARM_THM_CALL    {startup}
"""
                with self.assertRaisesRegex(ContractError, "rmec_application must"):
                    verify_entry_address_binding(call, startup, "rmec_application")
                verify_entry_address_binding(
                    call + "0000000c R_ARM_ABS32       rmec_application\n", startup, "rmec_application"
                )

    def test_mixed_sensor_entry_requires_the_bound_application_callback(self):
        creator = 'rmec_bmi088_example_create_task'
        callback = 'create_wheeled_robot_task'
        for startup, application in (('board_c_rtos_start', '.rodata.application'),
                                     ('dmmc02_rtos_start', '.rodata.robot_application')):
            with self.subTest(startup=startup):
                output = f'''RELOCATION RECORDS FOR [.text.startup.main]:
00000006 R_ARM_THM_CALL {startup}
0000000c R_ARM_ABS32 {application}
RELOCATION RECORDS FOR [{application}]:
00000000 R_ARM_ABS32 {callback}
RELOCATION RECORDS FOR [.text.{callback}]:
00000002 R_ARM_THM_CALL {creator}
'''
                verify_entry_address_binding(output, startup, creator, application)
                for old, new in ((f'R_ARM_ABS32 {application}', 'R_ARM_ABS32 .rodata.other'),
                                 (f'R_ARM_ABS32 {callback}', 'R_ARM_ABS32 other_callback'),
                                 (f'.text.{callback}', '.text.unused_helper'),
                                 (f'R_ARM_THM_CALL {creator}', f'R_ARM_ABS32 {creator}'),
                                 (f'R_ARM_THM_CALL {startup}', 'R_ARM_THM_CALL other_startup')):
                    with self.subTest(old=old), self.assertRaisesRegex(ContractError, 'bound Robot'):
                        verify_entry_address_binding(output.replace(old, new), startup, creator, application)


class ReleaseFlagTests(unittest.TestCase):
    def test_release_symbols_are_optional_for_mixed_and_external_apps(self):
        args = SimpleNamespace(source=Path.cwd(), board="board_c", config="Release")
        policy = {"runtime_includes": {"board_c": []}, "runtime_can_includes": {}, "runtime_flags": {"board_c": []}}
        command = "cc -O3 -Os -std=c11"
        with patch("system_core_gate.POLICY", policy):
            for effective in ({"RMEC_WHEELED_ROBOT", "RMEC_BMI088_EXAMPLE"}, {"RMEC_CUSTOM_APPLICATION"}):
                for suffix in ("", " -g"):
                    registered = command + suffix
                    with self.subTest(registered=registered, flags=effective):
                        with patch("system_core_gate.object_compile_commands", return_value=[("Ninja", registered)]):
                            verify_runtime_options(args, {"command": registered}, effective)
                for registered, ninja in (
                    (command + " -g", command),
                    (command, command + " -g"),
                    (command + " -g -g", command + " -g -g"),
                    (command + " -g3", command + " -g3"),
                    (command + " -g", "cc -Os -O3 -std=c11 -g"),
                ):
                    with self.subTest(registered=registered, ninja=ninja, flags=effective), patch(
                        "system_core_gate.object_compile_commands", return_value=[("Ninja", ninja)]
                    ):
                        with self.assertRaises(ContractError):
                            verify_runtime_options(args, {"command": registered}, effective)
            registered = command + " -g"
            with patch("system_core_gate.object_compile_commands", return_value=[("Ninja", registered)]):
                with self.assertRaises(ContractError):
                    verify_runtime_options(args, {"command": registered}, {"RMEC_WHEELED_ROBOT"})


class MixedStartupArgumentTests(unittest.TestCase):
    def test_board_c_uses_descriptor_in_r2_even_after_system_init(self):
        main = """8000578 <main>:
 8000578: b510 push {r4, lr}
 800057a: 4c05 ldr r4, [pc, #20] @ (8000590 <main+0x18>)
 800057c: 4905 ldr r1, [pc, #20] @ (8000594 <main+0x1c>)
 800057e: 4620 mov r0, r4
 8000580: f007 fe30 bl 80081e4 <rmec_system_init>
 8000584: 4a04 ldr r2, [pc, #16] @ (8000598 <main+0x20>)
 8000586: 4601 mov r1, r0
 8000588: 2300 movs r3, #0
 800058a: 4620 mov r0, r4
 800058c: f7ff ff0e bl 80003ac <board_c_rtos_start>
 8000590: 20000f00 .word 0x20000f00
 8000594: 08008aa4 .word 0x08008aa4
 8000598: 08008ad8 .word 0x08008ad8
"""
        symbols = "08008ad8 t application\n"
        verify_mixed_startup_argument(main, symbols, "board_c")
        for wrong in (main.replace("2300 movs r3, #0", "2200 movs r2, #0"),
                      main.replace(".word 0x08008ad8", ".word 0x08008aa4"),
                      main.replace("2300 movs r3, #0", "2301 movs r3, #1")):
            with self.assertRaisesRegex(ContractError, "does not pass"):
                verify_mixed_startup_argument(wrong, symbols, "board_c")

    def test_mc02_rejects_loading_descriptor_but_passing_null(self):
        main = """80004f4 <main>:
 80004f4: 2100 movs r1, #0
 80004f6: 4802 ldr r0, [pc, #8] @ (8000500 <main+0xc>)
 80004f8: b508 push {r3, lr}
 80004fa: f7ff ff99 bl 8000430 <dmmc02_rtos_start>
 80004fe: bf00 nop
 8000500: 0800b31c .word 0x0800b31c
"""
        symbols = "0800b31c r robot_application\n"
        verify_mixed_startup_argument(main, symbols, "dmmc02")
        wrong = main.replace("b508 push {r3, lr}", "2000 movs r0, #0")
        with self.assertRaisesRegex(ContractError, "does not pass"):
            verify_mixed_startup_argument(wrong, symbols, "dmmc02")
