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
cmake_minimum_required(VERSION 3.13)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(PICO_BOARD pico CACHE STRING "Board type")   # RP2040 simples (nao e o Pico W)

# Extensao Raspberry Pi Pico do VS Code (se existir, ela configura SDK e toolchain)
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
if(EXISTS ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
    include(${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
endif()

include(pico_sdk_import.cmake)
project(umidor_pico C CXX ASM)
pico_sdk_init()

# ---------- FreeRTOS (baixado automaticamente na 1a compilacao) ----------
include(FetchContent)
set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_LIST_DIR}/lib/FreeRTOS-Kernel" CACHE PATH "")
if(NOT EXISTS ${FREERTOS_KERNEL_PATH}/tasks.c)
    FetchContent_Declare(freertos_kernel
        GIT_REPOSITORY https://github.com/FreeRTOS/FreeRTOS-Kernel.git
        GIT_TAG        V11.1.0)
    if(POLICY CMP0169)
        cmake_policy(SET CMP0169 OLD)
    endif()
    FetchContent_GetProperties(freertos_kernel)
    if(NOT freertos_kernel_POPULATED)
        FetchContent_Populate(freertos_kernel)
    endif()
    set(FREERTOS_KERNEL_PATH ${freertos_kernel_SOURCE_DIR})
endif()

# o kernel procura este alvo para achar o FreeRTOSConfig.h
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM INTERFACE ${CMAKE_CURRENT_LIST_DIR}/src)
target_compile_definitions(freertos_config INTERFACE projCOVERAGE_TEST=0)

include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2040/FreeRTOS_Kernel_import.cmake)

# ---------- Firmware ----------
add_executable(umidor
    src/main.c
    src/ntc.c
    src/dht11.c
    src/control.c
    src/proto.c
)
target_include_directories(umidor PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)
target_link_libraries(umidor
    pico_stdlib hardware_adc hardware_pwm hardware_uart hardware_gpio
    FreeRTOS-Kernel FreeRTOS-Kernel-Heap4)
pico_enable_stdio_usb(umidor 1)    # USB serial (depuracao e GUI por cabo)
pico_enable_stdio_uart(umidor 0)   # UART0 e do Bluetooth, nao do printf
pico_add_extra_outputs(umidor)     # gera umidor.uf2
