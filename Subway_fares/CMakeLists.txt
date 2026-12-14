cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Subway_fares)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # 移植自裸机工程的用户源码
    Core/Src/WIFI.c
    Core/Src/lcd.c
    Core/Src/lcd_zh.c
    Core/Src/sccb.c
    Core/Src/ov2640.c
    Core/Src/G90.c
    Core/Src/Key.c
    Core/Src/cam_capture.c
    Core/Src/quirc/quirc.c
    Core/Src/quirc/identify.c
    Core/Src/quirc/decode.c
    Core/Src/quirc/version_db.c
    # FreeRTOS 任务封装
    Core/Src/cam_task.c
    Core/Src/app_task.c
    Core/Src/g90_task.c
    Core/Src/key_task.c
    Core/Src/wifi_task.c
)

# quirc 单独开 -O2: 全局仍是 Debug(-g), 只有解码库提速
set_source_files_properties(
    Core/Src/quirc/quirc.c
    Core/Src/quirc/identify.c
    Core/Src/quirc/decode.c
    Core/Src/quirc/version_db.c
    PROPERTIES COMPILE_OPTIONS "-O2")

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    Core/Inc
    Core/Inc/quirc
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # M4F 只有单精度 FPU: quirc 内部几何运算改用 float, 并用 tgmath 让 sqrt 走 sqrtf
    QUIRC_FLOAT_TYPE=float
    QUIRC_USE_TGMATH
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
