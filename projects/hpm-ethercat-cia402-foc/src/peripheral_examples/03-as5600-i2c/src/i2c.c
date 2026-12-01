/*
 * Copyright (c) 2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include "board.h"
#include "hpm_i2c_drv.h"

#define AS5600_I2C              BOARD_APP_I2C_BASE
#define AS5600_I2C_ADDRESS      (0x36U)
#define AS5600_REG_RAW_ANGLE_H  (0x0CU)

static hpm_stat_t as5600_read_raw_angle(uint16_t *raw_angle)
{
    uint8_t reg = AS5600_REG_RAW_ANGLE_H;
    uint8_t data[2];
    hpm_stat_t status;

    status = i2c_master_address_read(AS5600_I2C, AS5600_I2C_ADDRESS,
                                    &reg, 1U, data, sizeof(data));
    if (status == status_success) {
        *raw_angle = (uint16_t)((((uint16_t)data[0] << 8) | data[1]) & 0x0FFFU);
    }

    return status;
}

int main(void)
{
    uint16_t raw_angle;
    uint32_t angle_centi_degrees;

    board_init();
    board_init_i2c(AS5600_I2C);

    printf("AS5600 I2C angle example\n");
    printf("I2C address: 0x%02X, RAW ANGLE registers: 0x0C-0x0D\n",
           AS5600_I2C_ADDRESS);

    while (1) {
        if (as5600_read_raw_angle(&raw_angle) == status_success) {
            angle_centi_degrees = ((uint32_t)raw_angle * 36000U + 2048U) / 4096U;
            printf("RAW ANGLE: %4u / 4095, angle: %3lu.%02lu deg\n",
                   raw_angle,
                   (unsigned long)(angle_centi_degrees / 100U),
                   (unsigned long)(angle_centi_degrees % 100U));
        } else {
            printf("AS5600 I2C read failed; check power, wiring, and address.\n");
        }

        board_delay_ms(100);
    }
}
