"""Export one stable RA-03g snapshot in reconcile.py's input format."""

import json

CAPTURE_FIELDS = ("polls", "sampled_ms", "max_poll_interval_ms", "hold_start_ms", "hold_end_ms")
PORT_FIELDS = ("data_bytes", "byte_hash", "idle_events", "gap_events", "last_data_ms",
               "last_gap_ms", "last_gap_generation")
STATUS_FIELDS = ("state", "run_generation", "rx_generation", "rx_gaps", "rx_known_dropped",
                 "rx_unknown_loss_events", "rx_high_water", "fault_status", "last_gap_reasons")
GAP_FIELDS = ("overrun", "framing", "noise", "parity", "overflow", "ambiguous", "hardware")
PROTOCOL_FIELDS = {
    "dbus": ("dbus_frames", "dbus_last_frame_ms", "dbus_used_generation"),
    "referee": ("referee_state_frames", "referee_power_frames", "referee_last_frame_ms",
                "referee_parser_rejected"),
}
RECOVERY_FIELDS = ("attempts", "restarts", "fault", "last_result")


def integer_fields(record, fields):
    return {field: int(record[field]) for field in fields}


def capture_snapshot(evaluate, protocol, trial, window):
    if protocol not in ("dbus", "referee") or not trial.strip() or not window.strip():
        raise ValueError("expected dbus or referee and nonempty trial and window identifiers")
    before = int(evaluate("ra03g_capture_sequence"))
    if before & 1:
        raise ValueError("snapshot publication in progress; resume and retry")
    capture = evaluate("ra03g_capture")
    result = integer_fields(capture, CAPTURE_FIELDS + PROTOCOL_FIELDS[protocol])
    port = capture[protocol]
    status = port["status"]
    result[protocol] = integer_fields(port, PORT_FIELDS)
    result[protocol]["status"] = integer_fields(status, STATUS_FIELDS)
    result[protocol]["status"]["gap_counts"] = integer_fields(status["gap_counts"], GAP_FIELDS)
    recovery = f"{protocol}_recovery"
    result["input"] = integer_fields(capture["input"], ("drain_limit_hits", f"{protocol}_start"))
    result["input"][recovery] = integer_fields(capture["input"][recovery], RECOVERY_FIELDS)
    after = int(evaluate("ra03g_capture_sequence"))
    if not before == after == (2 * result["polls"]) & 0xFFFFFFFF:
        raise ValueError("snapshot sequence changed or disagrees with polls; resume and retry")
    return {"window": window, "trial_id": trial, "sequence_before": before,
            "sequence_after": after, "capture": result}


def register(gdb):
    class Snapshot(gdb.Command):
        def __init__(self):
            super().__init__("rmec-uart-snapshot", gdb.COMMAND_DATA)

        def invoke(self, argument, from_tty):
            self.dont_repeat()
            args = gdb.string_to_argv(argument)
            if len(args) != 4:
                raise gdb.GdbError("Usage: rmec-uart-snapshot dbus|referee TRIAL WINDOW OUTPUT.json")
            protocol, trial, window, output = args
            inferior = gdb.selected_inferior()
            thread = gdb.selected_thread()
            if (inferior.connection is None or inferior.connection.type not in ("remote", "extended-remote")
                    or thread is None or not thread.is_stopped() or gdb.parameter("non-stop")):
                raise gdb.GdbError("Connect over GDB remote and stop the target in all-stop mode")
            if gdb.parameter("trust-readonly-sections"):
                raise gdb.GdbError("Set trust-readonly-sections off before capturing")
            gdb.execute("maintenance flush dcache", to_string=True)
            try:
                record = capture_snapshot(gdb.parse_and_eval, protocol, trial, window)
                with open(output, "x", encoding="utf-8") as stream:
                    stream.write(json.dumps(record, indent=2) + "\n")
            except (ValueError, OSError) as error:
                raise gdb.GdbError(str(error)) from error
            gdb.write(f"RA-03g snapshot saved to {output}\n")

    Snapshot()


if __name__ == "__main__":
    import gdb

    register(gdb)
