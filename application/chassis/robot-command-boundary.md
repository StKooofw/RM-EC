# Wheeled Robot command boundary

The DBUS adapter remains the input authority. `rmec_robot_remote` validates the packet, maps the configured chassis axes, stamps the command at its receive boundary and publishes it through the existing L5 Message Center Topic. `rmec_robot_poll_remote` owns command-source freshness.

Each L6 consumer owns a zero-initialized `rmec_subscription_t` and a cached `rmec_robot_command_t`. `rmec_robot_read_command` is the shared freshness boundary. `NEW` copies a new publication, `SAME` retains a cached command while it remains fresh, and `EMPTY` or `STALE` clears the cached command and its enable permission. A link fault also returns `STALE`. The API is task/foreground only, consistent with the existing Message Center ownership contract. It does not allocate, register objects dynamically, or add a layer.

The wheeled motion controller uses `robot.cursor` and `robot.command`. A monitor or future application consumer must provide an independent cursor and cached command. Its reads do not advance the controller cursor. A stale command cannot regain permission when UART recovers. The input producer must publish a newly received DBUS packet before either consumer can observe a fresh command.

The existing DBUS adapter exposes forward, lateral, yaw-rate and enable fields. Gimbal mode, vision intent, shooter permission and robot-specific arbitration remain owned by the relevant L6 assembly and producer. This change does not assign vehicle semantics to absent hardware or input channels. Add those fields only with a named owner, source, freshness limit, fail-safe value and supported-robot profile.

Host coverage verifies two independent Topic consumers, cached reads, timeout across 32-bit tick wrap, explicit link invalidation, zero permission during recovery, and acceptance of only the new sequence. The Board C CAN-motor-chain Host-linked source exercises the same two-reader contract. Dual-board Robot Debug and Release builds compile the common L6 implementation.
