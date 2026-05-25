# Copyright (c) Orbbec Inc. All Rights Reserved.
# Licensed under the MIT License.

# AllInOne example programs CMake configuration

# Example 0: Single header usage
add_executable(example_single_header example_single_header.cpp)
target_link_libraries(example_single_header OrbbecAllInOne)

# Example 1: Basic usage
add_executable(example_basic example_basic.cpp)
target_link_libraries(example_basic OrbbecAllInOne)

# Example 2: Callback mode
add_executable(example_callback example_callback.cpp)
target_link_libraries(example_callback OrbbecAllInOne)

# Example 3: Device management
add_executable(example_devices example_devices.cpp)
target_link_libraries(example_devices OrbbecAllInOne)

# Example 4: Point cloud generation
add_executable(example_pointcloud example_pointcloud.cpp)
target_link_libraries(example_pointcloud OrbbecAllInOne)

# Example 5: Multi device
add_executable(example_multidevice example_multidevice.cpp)
target_link_libraries(example_multidevice OrbbecAllInOne)

# Example 6: Advanced configuration
add_executable(example_advanced example_advanced.cpp)
target_link_libraries(example_advanced OrbbecAllInOne)

# Copy DLLs on Windows
if(WIN32)
    foreach(target example_single_header example_basic example_callback example_devices 
                   example_pointcloud example_multidevice example_advanced)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:ob::OrbbecSDK>
                $<TARGET_FILE_DIR:${target}>
        )
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:OrbbecAllInOne>
                $<TARGET_FILE_DIR:${target}>
        )
    endforeach()
endif()

# Set output directory
set_target_properties(example_single_header example_basic example_callback example_devices
                      example_pointcloud example_multidevice example_advanced
    PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
