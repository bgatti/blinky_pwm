# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(blinky_pwm)

# Add AD5940 library sources
target_sources(app PRIVATE 
    src/main.c
    src/ad5940_platform.c
    src/ble_service.c
    src/spi_diagnostic.c
    src/spi_scope_test.c
    src/potentiostat.c
    ad5940lib/ad5940.c
)

# Add AD5940 library include path
target_include_directories(app PRIVATE 
    ad5940lib
    src
)

# Define chip select for AD5940
target_compile_definitions(app PRIVATE
    CHIPSEL_594X
)
