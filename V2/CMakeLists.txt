# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

# FreeRTOS-Kernel (porta SMP do RP2040) - deve vir antes de project()
# Usa o FreeRTOS que ja esta em C:/FreeRTOS-Kernel; se nao existir, usa a copia desta pasta
if (EXISTS "C:/FreeRTOS-Kernel/portable/ThirdParty/GCC/RP2040")
    set(FREERTOS_KERNEL_PATH "C:/FreeRTOS-Kernel")
else()
    set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_LIST_DIR}/FreeRTOS-Kernel")
endif()
include(FreeRTOS_Kernel_import.cmake)

project(geladeira_charutos C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(geladeira_charutos
        main.c
        sensores.c
        logica.c
)

pico_set_program_name(geladeira_charutos "geladeira_charutos")
pico_set_program_version(geladeira_charutos "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(geladeira_charutos 0)
pico_enable_stdio_usb(geladeira_charutos 0)

# Add the standard library to the build
target_link_libraries(geladeira_charutos
        pico_stdlib
        hardware_adc
        hardware_pwm
        hardware_uart
        FreeRTOS-Kernel
        FreeRTOS-Kernel-Heap4
        m
)

# Add the standard include files to the build
target_include_directories(geladeira_charutos PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

pico_add_extra_outputs(geladeira_charutos)

