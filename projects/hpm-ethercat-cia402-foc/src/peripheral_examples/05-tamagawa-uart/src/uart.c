/*
 * Copyright (c) 2021,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "board.h"
#include "hpm_clock_drv.h"
#include "hpm_uart_drv.h"
#include "hpm_gpio_drv.h"
#ifdef HPMSOC_HAS_HPMSDK_TRGM
#include "hpm_trgm_drv.h"
#ifdef HPMSOC_HAS_HPMSDK_GPTMRV2
#include "hpm_gptmrv2_drv.h"
#else
#include "hpm_gptmr_drv.h"
#endif
#endif

#define TEST_UART          BOARD_APP_UART_BASE
#define TEST_UART_IRQ      BOARD_APP_UART_IRQ
#define TEST_UART_CLK_NAME BOARD_APP_UART_CLK_NAME
#define TEST_UART_TRIG     BOARD_APP_UART_TRIG

#ifndef APP_GPTMR_TARGET_FREQ
#define APP_GPTMR_TARGET_FREQ         (100000UL) /* 100KHz */
#endif

volatile bool receive_spec_count_data_complete;
volatile bool timeout_before_receive_spec_count_data;
volatile uint8_t receive_data_count;
volatile uint8_t receive_data_buff[UART_SOC_FIFO_SIZE];
volatile uint8_t receive_unexcept_data_buff[UART_SOC_FIFO_SIZE];

SDK_DECLARE_EXT_ISR_M(TEST_UART_IRQ, uart_isr)
void uart_isr(void)
{
    if (uart_get_irq_id(TEST_UART) == uart_intr_id_rx_data_avail) {
        receive_data_count = uart_get_data_count_in_rx_fifo(TEST_UART);
        /* read data from rx fifo */
        for (uint8_t i = 0; i < receive_data_count; i++) {
            receive_data_buff[i] = uart_read_byte(TEST_UART);
        }
        receive_spec_count_data_complete = true;
        /* uart_disable_irq(TEST_UART, uart_intr_rx_data_avail_or_timeout); */
    }
    if (uart_get_irq_id(TEST_UART) == uart_intr_id_rx_timeout) {
        receive_data_count = uart_get_data_count_in_rx_fifo(TEST_UART);
        /* read data from rx fifo */
        for (uint8_t i = 0; i < receive_data_count; i++) {
            receive_unexcept_data_buff[i] = uart_read_byte(TEST_UART);
        }
        timeout_before_receive_spec_count_data = true;
        /* uart_disable_irq(TEST_UART, uart_intr_rx_data_avail_or_timeout); */
    }

}

#ifdef HPMSOC_HAS_HPMSDK_TRGM
void uart_hardware_trig(void)
{
    /* config gptmr to generate sync signal, period 2s */
    gptmr_channel_config_t config;
    clock_add_to_group(BOARD_UART_TRGM_GPTMR_CLK, (BOARD_RUNNING_CORE & 0x1));
    gptmr_channel_get_default_config(BOARD_UART_TRGM_GPTMR, &config);
    uint32_t freq = clock_get_frequency(BOARD_UART_TRGM_GPTMR_CLK);
#ifdef HPMSOC_HAS_HPMSDK_GPTMRV2
    /* Target timer clock = 100KHz.
     * prescaler = source_clock / target = gptmr_freq / 100000
     * E.g. 100MHz / 1000 = 100KHz, each tick = 10us.
     */
    config.prescaler = freq / APP_GPTMR_TARGET_FREQ;
    config.reload = (2U * freq) / config.prescaler; /* 2s */
    config.cmp[0] = (1U * freq) / config.prescaler; /* 1s */
    config.cmp[1] = config.reload;
#else
    config.reload = 2 * freq; /* 2s */
    config.cmp[0] = 1 * freq; /* 1s */
    config.cmp[1] = config.reload;
#endif
    config.cmp_initial_polarity_high = false;
    if (gptmr_channel_config(BOARD_UART_TRGM_GPTMR, BOARD_UART_TRGM_GPTMR_CH, &config, false) != status_success) {
        printf("config gptmr channel failed\n");
        return;
    }
    gptmr_start_counter(BOARD_UART_TRGM_GPTMR, BOARD_UART_TRGM_GPTMR_CH);

    trgm_output_t trgm_config = {0};
    trgm_config.invert = false;
    trgm_config.type = trgm_output_pulse_at_input_rising_edge;
    trgm_config.input = BOARD_UART_TRGM_GPTMR_INPUT;
    trgm_output_config(BOARD_UART_TRGM, TEST_UART_TRIG, &trgm_config);
}
#endif

int main(void)
{
    hpm_stat_t stat;
    board_init();
    board_init_uart(TEST_UART);
    gpio_set_pin_output_with_initial(HPM_GPIO0, GPIO_DO_GPIOC, 15, 0);

    printf("uart tamagawa encoder example\n");

    uart_config_t config = {0};
    uart_default_config(TEST_UART, &config);
    config.baudrate = 2500000U;
    config.fifo_enable = true;
    config.src_freq_in_hz = clock_get_frequency(TEST_UART_CLK_NAME);
    config.rx_fifo_level = uart_fifo_6_bytes;
    config.tx_fifo_level = uart_fifo_16_bytes;

    stat = uart_init(TEST_UART, &config);
    if (stat != status_success) {
        /* uart failed to be initialized */
        printf("failed to initialize uart\n");
        while (1) {
        }
    }

    /* Use the ordinary UART transmitter.  The Tamagawa request is one byte;
     * the UART trigger mode is intended for periodic sampling and can clear
     * the RX FIFO while the encoder is replying. */
    uart_disable_irq(TEST_UART, uart_intr_rx_data_avail_or_timeout);
    uart_clear_rx_fifo(TEST_UART);

    while (1) {
        board_delay_ms(200);
        /* Send one Tamagawa request while the RS-485 transceiver is in TX. */
        uint8_t cmd = 0x2;
        uint8_t response_count = 0;
        uint32_t wait_us = 0;
        gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 15, 1);
        uart_write_byte(TEST_UART, cmd);
        while (!uart_check_status(TEST_UART, uart_stat_transmitter_empty)) {
        }
        gpio_write_pin(HPM_GPIO0, GPIO_DO_GPIOC, 15, 0);

        /* A normal response is 6 bytes.  Poll the FIFO so an RX-timeout
         * interrupt cannot prematurely report the first 0x00 byte. */
        while ((response_count < 6U) && (wait_us < 10000U)) {
            while ((uart_get_data_count_in_rx_fifo(TEST_UART) != 0U) && (response_count < 6U)) {
                receive_data_buff[response_count++] = uart_read_byte(TEST_UART);
            }
            if (response_count >= 6U) {
                break;
            }
            board_delay_us(1);
            wait_us++;
        }

        printf("uart tamagawa transfer complete.\n");
        printf("uart sent cmd: 0x%02x\n", cmd);
        receive_data_count = response_count;
        if (response_count == 6U) {
            printf("uart receive excepted count data: ");
            for (uint8_t i = 0; i < response_count; i++) {
                printf("0x%02x ", receive_data_buff[i]);
            }
        } else {
            printf("uart receive unexcepted count data: ");
            for (uint8_t i = 0; i < response_count; i++) {
                printf("0x%02x ", receive_data_buff[i]);
            }
        }
        printf("\n");
    }

    return 0;
}
