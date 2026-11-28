#include "rmec_task_registry.h"

bool rmec_task_register(rmec_task_registry_t *registry, unsigned int id,
                        rmec_task_kind_t kind, rmec_task_contract_t contract) {
  if (id >= RMEC_TASK_CAPACITY || registry->slots[id].occupied ||
      (unsigned int)kind > RMEC_TASK_BACKGROUND || !contract.name ||
      !contract.stack_words || !contract.budget_ms ||
      ((kind == RMEC_TASK_PERIODIC) != (contract.period_ms != 0))) {
    return false;
  }
  registry->slots[id] =
      (rmec_task_slot_t){.contract = contract, .kind = kind, .occupied = true};
  return true;
}

bool rmec_task_start(rmec_task_registry_t *registry, unsigned int id,
                     uint32_t now) {
  if (id >= RMEC_TASK_CAPACITY || !registry->slots[id].occupied ||
      registry->slots[id].running) {
    return false;
  }
  rmec_task_slot_t *slot = &registry->slots[id];
  rmec_task_begin(&slot->stats, &slot->contract, now);
  slot->running = true;
  return true;
}

bool rmec_task_finish(rmec_task_registry_t *registry, unsigned int id,
                      uint32_t now, uint32_t stack) {
  if (id >= RMEC_TASK_CAPACITY || !registry->slots[id].running) {
    return false;
  }
  rmec_task_slot_t *slot = &registry->slots[id];
  rmec_task_end(&slot->stats, &slot->contract, now, stack);
  slot->running = false;
  return true;
}

bool rmec_task_snapshot(const rmec_task_registry_t *registry, unsigned int id,
                        rmec_task_slot_t *out) {
  if (id >= RMEC_TASK_CAPACITY || !registry->slots[id].occupied) {
    return false;
  }
  *out = registry->slots[id];
  return true;
}
