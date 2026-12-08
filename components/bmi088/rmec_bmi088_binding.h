#ifndef RMEC_BMI088_BINDING_H
#define RMEC_BMI088_BINDING_H

#include "rmec_bmi088.h"

/* Polling clients may omit now_ms. The device adapter requires timestamps. */
static inline bool rmec_bmi088_binding_valid(const rmec_bmi088_binding_t *binding)
{
    return binding != NULL && binding->transfer != NULL &&
           binding->select_accel != NULL && binding->select_gyro != NULL &&
           binding->select_accel != binding->select_gyro &&
           binding->time != NULL && binding->time->delay_ms != NULL;
}

#endif
