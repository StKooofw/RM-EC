import unittest

from system_core_gate import (
    ContractError,
    reject_reverse_symbol_dependencies,
    verify_diagnostic_entry_relocations,
)


class LayerDependencyTests(unittest.TestCase):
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

    def test_allows_platform_backend_symbols_without_board_binding(self):
        reject_reverse_symbol_dependencies(
            "Platform backend object stm32h7_rs485.c",
            "BSP",
            {"HAL_UART_Transmit", "rmec_rs485_hardware_apply"},
            {"dmmc02_rs485_pins"},
        )


class DiagnosticEntryTests(unittest.TestCase):
    def test_topic_entry_uses_address_and_calls_board_runtime(self):
        for startup in ("board_c_rtos_start", "dmmc02_rtos_start"):
            for section in (".text.main", ".text.startup.main"):
                with self.subTest(startup=startup, section=section):
                    verify_diagnostic_entry_relocations(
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
                with self.assertRaisesRegex(ContractError, "Diagnostic rmec_topic_board_create"):
                    verify_diagnostic_entry_relocations(output, startup, "rmec_topic_board_create")
