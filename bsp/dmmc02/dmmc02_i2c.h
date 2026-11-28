#ifndef DMMC02_I2C_H
#define DMMC02_I2C_H

#include "rmec_i2c.h"

/* P16 pins 22/24 also connect to the camera SCCB nets. */
extern rmec_i2c_t dmmc02_i2c1;

/* External LCD connector U13 pins 6/7. Exclusive with LCD GPIO use. */
extern rmec_i2c_t dmmc02_i2c2;

#endif
