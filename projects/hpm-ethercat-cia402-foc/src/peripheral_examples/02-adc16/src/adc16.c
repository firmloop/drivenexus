/*
 * Copyright (c) 2021-2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "board.h"
#include "hpm_debug_console.h"
#include "hpm_adc16_drv.h"
#include "hpm_sysctl_drv.h"
#include "hpm_tsns_drv.h"

#define ADC_VREF_MV       (3300U)
#define ADC_FULL_SCALE    (65535U)
#define SAMPLE_INTERVAL_MS (500U)
#define SAMPLE_CYCLE      (100U)
#define POLL_INTERVAL_US  (10U)
#define POLL_RETRIES      (1000U)

typedef struct {
    const char *name;
    uint8_t channel;
} adc_input_t;

static bool tsns_ready;

static const adc_input_t inputs[] = {
    {"NTC PF18", BOARD_APP_ADC16_CH_NTC},
    {"COM PF26", BOARD_APP_ADC16_CH_COM},
    {"IA PF21",  BOARD_APP_ADC16_CH_IA},
    {"IB PF23",  BOARD_APP_ADC16_CH_IB},
    {"IC PF20",  BOARD_APP_ADC16_CH_IC},
    {"VA PF16",  BOARD_APP_ADC16_CH_VA},
    {"VB PF22",  BOARD_APP_ADC16_CH_VB},
    {"VC PF19",  BOARD_APP_ADC16_CH_VC},
    {"VBUS PF24", BOARD_APP_ADC16_CH_VBUS},
};

static hpm_stat_t adc_read(uint8_t channel, uint16_t *raw)
{
    uint32_t retry;

    /* BUS_RESULT returns the previous sample and requests the next conversion. */
    (void)adc16_get_oneshot_result(BOARD_APP_ADC16_BASE, channel, raw);
    for (retry = 0; retry < POLL_RETRIES; ++retry) {
        board_delay_us(POLL_INTERVAL_US);
        if (adc16_get_oneshot_result(BOARD_APP_ADC16_BASE, channel, raw) == status_success) {
            board_delay_us(POLL_INTERVAL_US);
            return status_success;
        }
    }
    return status_timeout;
}

static void print_voltage(const char *name, uint8_t channel, uint16_t raw)
{
    uint32_t voltage_0p1mv = (uint32_t)(((uint64_t)raw * ADC_VREF_MV * 10U)
                                        / ADC_FULL_SCALE);

    printf("%s ADC0_IN%u raw=%u, voltage=%u.%u mV\n",
           name, (unsigned int)channel, (unsigned int)raw,
           (unsigned int)(voltage_0p1mv / 10U),
           (unsigned int)(voltage_0p1mv % 10U));
}

static void print_cpu_temperature(void)
{
    int32_t temp_raw;
    int32_t temp_abs;

    if (!tsns_ready || !tsns_temperature_is_valid(HPM_TSNS)) {
        printf("VT CPU temperature invalid\n");
        return;
    }
    temp_raw = (int32_t)tsns_get_current_temp_in_raw(HPM_TSNS);
    temp_abs = temp_raw < 0 ? -temp_raw : temp_raw;
    printf("VT CPU temperature=%s%ld.%02ld C\n",
           temp_raw < 0 ? "-" : "",
           (long)(temp_abs / TSNS_TEMP_SCALE),
           (long)(((temp_abs % TSNS_TEMP_SCALE) * 100) / TSNS_TEMP_SCALE));
}

int main(void)
{
    adc16_config_t adc_cfg;
    adc16_channel_config_t channel_cfg;
    uint16_t raw;
    hpm_stat_t status;

    board_init();
    printf("\r\nADC app start: ADC0 external inputs + VT\r\n");
    board_init_adc16_pins();
    printf("ADC pins ready\r\n");
    board_init_adc_clock(BOARD_APP_ADC16_BASE, true);
    printf("ADC clock ready\r\n");

    adc16_get_default_config(&adc_cfg);
    adc_cfg.res = adc16_res_16_bits;
    adc_cfg.conv_mode = adc16_conv_mode_oneshot;
    adc_cfg.adc_clk_div = adc16_clock_divider_4;
    adc_cfg.wait_dis = true;
    adc_cfg.sel_sync_ahb = true;
    printf("ADC init...\r\n");
    status = adc16_init(BOARD_APP_ADC16_BASE, &adc_cfg);
    if (status != status_success) {
        printf("ADC initialization failed (status=%d)\n", (int)status);
        while (1) {
            board_delay_ms(1000);
        }
    }

    adc16_get_channel_default_config(&channel_cfg);
    channel_cfg.sample_cycle = SAMPLE_CYCLE;
    status = status_success;
    for (uint32_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
        channel_cfg.ch = inputs[i].channel;
        printf("ADC channel %u init...\r\n", (unsigned int)channel_cfg.ch);
        status = adc16_init_channel(BOARD_APP_ADC16_BASE, &channel_cfg);
        if (status != status_success) {
            printf("ADC channel %u initialization failed (status=%d)\n",
                   (unsigned int)inputs[i].channel, (int)status);
            while (1) {
                board_delay_ms(1000);
            }
        }
    }

    adc16_set_nonblocking_read(BOARD_APP_ADC16_BASE);
#if defined(ADC_SOC_BUSMODE_ENABLE_CTRL_SUPPORT) && ADC_SOC_BUSMODE_ENABLE_CTRL_SUPPORT
    adc16_enable_oneshot_mode(BOARD_APP_ADC16_BASE);
#endif
    board_delay_ms(10);
    printf("ADC ready\r\n");

    /* TSNS is on a gated system resource. Enable it only after ADC is ready,
     * so a missing/disabled TSNS clock can never hide ADC diagnostics. */
    status = sysctl_add_resource_to_cpu0(HPM_SYSCTL, sysctl_resource_tsns);
    printf("TSNS resource enable status=%d\r\n", (int)status);
    if (status == status_success) {
        tsns_set_speed(HPM_TSNS, 24);
        tsns_set_average(HPM_TSNS, 0);
        tsns_enable_continuous_mode(HPM_TSNS);
        tsns_enable(HPM_TSNS);
        tsns_ready = true;
        printf("TSNS started\r\n");
    }

    while (1) {
        for (uint32_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
            status = adc_read(inputs[i].channel, &raw);
            if (status == status_success) {
                print_voltage(inputs[i].name, inputs[i].channel, raw);
            } else {
                printf("%s ADC read failed (status=%d)\n",
                       inputs[i].name, (int)status);
            }
        }
        print_cpu_temperature();
        board_delay_ms(SAMPLE_INTERVAL_MS);
    }
}
