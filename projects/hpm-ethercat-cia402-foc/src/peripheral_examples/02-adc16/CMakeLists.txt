# Copyright (c) 2021-2024,2026 HPMicro
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.13)


# the following lines before "### END ###" are added during project localization
### START ###
set(ENV{HPM_SDK_BASE} "${CMAKE_CURRENT_SOURCE_DIR}/hpm_sdk_localized_for_hpm5e00evk")
set(LOCALIZED_BOARD "hpm5e00evk")
if(BOARD)
  if(NOT ${BOARD} MATCHES ${LOCALIZED_BOARD})
    message(FATAL_ERROR "ABORT:\n hpm sdk has been localized for ${LOCALIZED_BOARD} already.")
  endif()
endif()
set(BOARD ${LOCALIZED_BOARD})
### END ###

# A downloadable image must contain the Flash configuration and Boot Header.
# Keep Flash XIP as the project default; use -DHPM_BUILD_TYPE=ram only for
# debugger-loaded RAM images.
if(NOT DEFINED HPM_BUILD_TYPE)
  set(HPM_BUILD_TYPE "flash_xip" CACHE STRING "HPM image type (flash_xip or ram)")
endif()

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})

project(adc16_example)

#sdk_compile_definitions(-D__ADC16_USE_SW_TRIG)
#sdk_compile_definitions(-DAPP_ADC16_TRIG_SRC_FREQUENCY=20000)
#sdk_compile_definitions(-DAPP_ADC16_CH_ADC_LOOP_EXP=0)
#sdk_compile_definitions(-DAPP_ADC16_ENABLE_LOOP_EXP_LOG=1)
#sdk_compile_definitions(-DAPP_ADC16_CAPTURE_MAX=1000)
#sdk_compile_definitions(-DAPP_ADC16_ENABLE_SEQ_DMA_16BIT=1)
sdk_app_src(src/adc16.c)
generate_ide_projects()
