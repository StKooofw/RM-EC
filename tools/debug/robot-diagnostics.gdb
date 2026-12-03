# Load with: source tools/debug/robot-diagnostics.gdb
# Run while the target is halted. Capture stdout to a text file for timeline.
define rmec-robot-log
  set $rmec_capacity = sizeof(rmec_robot_diag.lines) / sizeof(rmec_robot_diag.lines[0])
  set $rmec_left = rmec_robot_diag.count > $rmec_capacity ? $rmec_capacity : rmec_robot_diag.count
  set $rmec_writing = 0
  # Legacy images contain only the count and line array.
  if sizeof(rmec_robot_diag) > sizeof(rmec_robot_diag.count) + sizeof(rmec_robot_diag.lines)
    set $rmec_left = rmec_robot_diag.retained
    set $rmec_writing = rmec_robot_diag.writing
  end
  if $rmec_writing
    printf "Robot log write in progress. Resume and halt outside the log writer.\n"
  else
    set $rmec_i = (unsigned int)(rmec_robot_diag.count - $rmec_left)
    while $rmec_left > 0
      set $rmec_slot = $rmec_i % $rmec_capacity
      set $rmec_j = 0
      while $rmec_j < rmec_robot_diag.lines[$rmec_slot].length && $rmec_j < sizeof(rmec_robot_diag.lines[$rmec_slot].bytes)
        printf "%c", rmec_robot_diag.lines[$rmec_slot].bytes[$rmec_j]
        set $rmec_j = $rmec_j + 1
      end
      set $rmec_i = (unsigned int)($rmec_i + 1)
      set $rmec_left = $rmec_left - 1
    end
  end
end

define rmec-task-profile
  if (rmec_cpu_profile.generation & 1)
    printf "Snapshot being updated. Resume and halt outside the sampler.\n"
  else
    printf "capture_ms=%u window_cycles=%llu count=%u\n", rmec_cpu_profile.capture_ms, rmec_cpu_profile.window_cycles, rmec_cpu_profile.count
    set $rmec_i = 0
    while $rmec_i < rmec_cpu_profile.count
      printf "%s id=%u priority=%u stack_free_words=%u permille=%u total_cycles=%llu\n", &rmec_cpu_profile.rows[$rmec_i].name[0], rmec_cpu_profile.rows[$rmec_i].id, rmec_cpu_profile.rows[$rmec_i].priority, rmec_cpu_profile.rows[$rmec_i].stack_free_words, rmec_cpu_profile.rows[$rmec_i].permille, rmec_cpu_profile.rows[$rmec_i].total_cycles
      set $rmec_i = $rmec_i + 1
    end
  end
end

# Internal data formatter used by robot-imu-capture.py.
define rmec-imu-values
  if $argc != 1
    printf "Usage: rmec-imu-values ID\n"
  else
    set $rmec_slot = &rmec_robot_tasks.slots[0]
    if !$rmec_slot->occupied || $rmec_slot->running || !$rmec_slot->stats.runs
      printf "RMEC_IMU_SKIP %u (Robot task has no completed snapshot or is running)\n", $arg0
    else
      printf "RMEC_IMU_V1 %u %u %u %u %u %u %u %u %u %u %u %u %u %.9g %.9g %.9g\n", $arg0, uwTick, $rmec_slot->stats.runs, $rmec_slot->stats.overruns, $rmec_slot->stats.max_execution_ms, $rmec_slot->stats.max_jitter_ms, $rmec_slot->stats.stack_free_words, $rmec_slot->contract.budget_ms, $rmec_slot->contract.stack_words, rmec_bmi088_example_output.valid_samples, rmec_wheeled_tilt.valid, rmec_wheeled_tilt.sequence, rmec_wheeled_tilt.completed_ms, rmec_wheeled_tilt.up[0], rmec_wheeled_tilt.up[1], rmec_wheeled_tilt.up[2]
    end
  end
end
