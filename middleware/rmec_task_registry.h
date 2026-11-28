#ifndef RMEC_TASK_REGISTRY_H
#define RMEC_TASK_REGISTRY_H
#include "rmec_diagnostics.h"

enum { RMEC_TASK_CAPACITY = 8 };
typedef enum {
  RMEC_TASK_PERIODIC,
  RMEC_TASK_EVENT,
  RMEC_TASK_BACKGROUND
} rmec_task_kind_t;
typedef struct {
  rmec_task_contract_t contract;
  rmec_task_stats_t stats;
  rmec_task_kind_t kind;
  bool occupied, running;
} rmec_task_slot_t;
typedef struct {
  rmec_task_slot_t slots[RMEC_TASK_CAPACITY];
} rmec_task_registry_t;

/* Zero before registration. Names have static lifetime. Owner serializes
 * updates and snapshots (e.g. use the same task critical section for shared
 * access). */
bool rmec_task_register(rmec_task_registry_t *registry, unsigned int id,
                        rmec_task_kind_t kind, rmec_task_contract_t contract);
bool rmec_task_start(rmec_task_registry_t *registry, unsigned int id,
                     uint32_t now);
bool rmec_task_finish(rmec_task_registry_t *registry, unsigned int id,
                      uint32_t now, uint32_t stack);
bool rmec_task_snapshot(const rmec_task_registry_t *registry, unsigned int id,
                        rmec_task_slot_t *out);
#endif
