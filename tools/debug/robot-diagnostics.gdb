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
    if $rmec_left > $rmec_capacity
      printf "Robot log retained count exceeds ring capacity. Log export skipped.\n"
    else
      set $rmec_first = (unsigned int)(rmec_robot_diag.count - $rmec_left)
      set $rmec_row = 0
      set $rmec_valid = 1
      while $rmec_row < $rmec_left && $rmec_valid
        set $rmec_slot = (unsigned int)($rmec_first + $rmec_row) % $rmec_capacity
        if rmec_robot_diag.lines[$rmec_slot].length > sizeof(rmec_robot_diag.lines[$rmec_slot].bytes)
          set $rmec_valid = 0
        end
        set $rmec_row = $rmec_row + 1
      end
      if $rmec_valid
        set $rmec_row = 0
        while $rmec_row < $rmec_left
          set $rmec_slot = (unsigned int)($rmec_first + $rmec_row) % $rmec_capacity
          set $rmec_j = 0
          while $rmec_j < rmec_robot_diag.lines[$rmec_slot].length
            printf "%c", rmec_robot_diag.lines[$rmec_slot].bytes[$rmec_j]
            set $rmec_j = $rmec_j + 1
          end
          set $rmec_row = $rmec_row + 1
        end
      else
        printf "Robot log record length exceeds capacity. Log export skipped.\n"
      end
    end
  end
end

# The Robot task owns robot.log. Read only after a completed control cycle.
define rmec-robot-link-log
  set $rmec_link_owner = &rmec_robot_tasks.slots[0]
  if !$rmec_link_owner->occupied || $rmec_link_owner->running || !$rmec_link_owner->stats.runs
    printf "Robot link log unavailable. Halt between completed Robot cycles.\n"
  else
    set $rmec_links = &robot.log
    set $rmec_link_capacity = sizeof($rmec_links->records) / sizeof($rmec_links->records[0])
    set $rmec_link_partial_mismatch = $rmec_links->count < $rmec_link_capacity && $rmec_links->next != $rmec_links->count
    if $rmec_links->count > $rmec_link_capacity || $rmec_links->next >= $rmec_link_capacity || $rmec_link_partial_mismatch
      printf "Robot link log metadata is invalid. Export skipped.\n"
    else
      set $rmec_link_first = ($rmec_links->next + $rmec_link_capacity - $rmec_links->count) % $rmec_link_capacity
      set $rmec_link_row = 0
      set $rmec_link_valid = 1
      while $rmec_link_row < $rmec_links->count && $rmec_link_valid
        set $rmec_link_event = &$rmec_links->records[($rmec_link_first + $rmec_link_row) % $rmec_link_capacity]
        if $rmec_link_event->source > 10 || ($rmec_link_event->state != RMEC_LINK_ONLINE && $rmec_link_event->state != RMEC_LINK_OFFLINE)
          set $rmec_link_valid = 0
        end
        set $rmec_link_row = $rmec_link_row + 1
      end
      if $rmec_link_valid
        set $rmec_link_row = 0
        while $rmec_link_row < $rmec_links->count
          set $rmec_link_event = &$rmec_links->records[($rmec_link_first + $rmec_link_row) % $rmec_link_capacity]
          printf "RMEC_ROBOT_LINK_V1 %u %u %u\n", $rmec_link_event->ms, $rmec_link_event->source, $rmec_link_event->state
          set $rmec_link_row = $rmec_link_row + 1
        end
      else
        printf "Robot link log contains an invalid event. Export skipped.\n"
      end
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
