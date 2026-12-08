"""Run with xPack GDB Python support. Captures a halted remote target read-only."""
import hashlib
import os
import sys
from pathlib import Path

import gdb

sys.path.insert(0, str(Path(__file__).resolve().parent))
from firmware_evidence import payload_sha256, read_hex

TARGETS = {
    'board_c': (0xe0042000, 0x1fff7a22),
    'dmmc02': (0x5c001000, 0x1ff1e880),
}
SESSION = os.urandom(16).hex()


class ImuSnapshot(gdb.Command):
    def __init__(self):
        super().__init__('rmec-imu-snapshot', gdb.COMMAND_DATA)

    def invoke(self, argument, from_tty):
        self.dont_repeat()
        args = gdb.string_to_argv(argument)
        if len(args) != 3 or args[0] not in ('1', '2') or args[1] not in TARGETS:
            raise gdb.GdbError('Usage: rmec-imu-snapshot ID board_c|dmmc02 candidate.hex')
        snapshot, board, hex_file = args
        inferior = gdb.selected_inferior()
        thread = gdb.selected_thread()
        connection = inferior.connection
        if (connection is None or connection.type not in ('remote', 'extended-remote')
                or thread is None or not thread.is_stopped()):
            raise gdb.GdbError('Connect to the board and halt it before capturing a snapshot')
        if gdb.parameter('non-stop') or gdb.parameter('trust-readonly-sections'):
            raise gdb.GdbError('Use all-stop mode and set trust-readonly-sections off')
        elf = gdb.current_progspace().filename
        if not elf:
            raise gdb.GdbError('Load the candidate ELF before capturing a snapshot')
        for name in ('uwTick', 'rmec_robot_tasks', 'rmec_bmi088_example_output', 'rmec_wheeled_tilt'):
            symbol = gdb.lookup_global_symbol(name)
            if symbol is None or symbol.symtab is None or symbol.symtab.objfile.filename != elf:
                raise gdb.GdbError(f'{name} must resolve to the loaded candidate ELF with debug types')
        try:
            elf_hash = hashlib.sha256(Path(elf).read_bytes()).hexdigest()
            ranges = read_hex(Path(hex_file).read_text(encoding='ascii'))
        except (OSError, ValueError) as error:
            raise gdb.GdbError(f'Cannot read candidate ELF/HEX: {error}') from error

        gdb.execute('maintenance flush dcache', to_string=True)
        output = gdb.execute(f'rmec-imu-values {snapshot}', to_string=True)
        rows = [line for line in output.splitlines() if line.startswith(('RMEC_IMU_V1 ', 'RMEC_IMU_SKIP '))]
        if len(rows) != 1:
            raise gdb.GdbError('Expected one snapshot record from robot-diagnostics.gdb')
        values = rows[0].split()
        if values[:1] == ['RMEC_IMU_SKIP']:
            gdb.write(' '.join(values) + '\n')
            return
        if len(values) != 17 or values[:2] != ['RMEC_IMU_V1', snapshot]:
            raise gdb.GdbError('Load the matching robot-diagnostics.gdb and retry')
        id_address, size_address = TARGETS[board]
        mcu_id = int.from_bytes(inferior.read_memory(id_address, 4), 'little')
        flash_kib = int.from_bytes(inferior.read_memory(size_address, 2), 'little')
        payload_hash = payload_sha256(
            (address, inferior.read_memory(address, len(data))) for address, data in ranges
        )
        session = hashlib.sha256(f'{SESSION}:{connection.num}:{inferior.num}'.encode('ascii')).hexdigest()[:32]
        gdb.write(f'RMEC_IMU_V3 {session} {elf_hash} {payload_hash} {mcu_id:08x} {flash_kib} '
                  + ' '.join(values[1:]) + '\n')


ImuSnapshot()
