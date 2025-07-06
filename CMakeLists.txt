cmake_minimum_required(VERSION 3.28)
project(Algo_Demo C)

get_filename_component(PARENT_DIR ${CMAKE_CURRENT_SOURCE_DIR} PATH)

set(CMAKE_C_STANDARD 11)

link_libraries(m)
add_executable(Algo_Demo
    main.c
    platform_mainwhile.c
    platform_10k.c
    udp_debug.c
)

target_link_libraries(Algo_Demo
    ${PARENT_DIR}/Algorithm_Framework/build/libAlgorithm_Framework.a
    
)
# 指定链接脚本
target_link_options(Algo_Demo PRIVATE
    "-T${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
    "-Wl,--sort-section=name,-Map=${CMAKE_BINARY_DIR}/Algo_Demo.map"
)

# set_target_properties(Algo_Demo PROPERTIES
#     LINK_FLAGS "-Wl,--sort-section=name,-Map=${CMAKE_BINARY_DIR}/Algo_Demo.map"
# )


