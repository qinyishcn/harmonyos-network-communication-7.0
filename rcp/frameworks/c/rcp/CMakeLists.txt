# Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE RCP_C_SOURCES
    "*.cpp"
    "*.c"
)

add_compile_definitions(NODE_ARKNET)
add_compile_definitions(USE_RCP_LOG)

add_library(rcp_c STATIC
    ${RCP_C_SOURCES}
    )

target_compile_options(rcp_c
    PUBLIC -g -O0 -fprofile-arcs -ftest-coverage
)

target_link_options(rcp_c
    PUBLIC -lgcov --coverage
)

target_link_directories(rcp_c PUBLIC ${PROJECT_SOURCE_DIR}/c_utils/build)
target_link_directories(rcp_c PUBLIC ${PROJECT_SOURCE_DIR}/jsoncpp/build/lib)
target_link_directories(rcp_c PUBLIC ${PROJECT_SOURCE_DIR}/securec)
target_link_directories(rcp_c PUBLIC ${PROJECT_SOURCE_DIR}/curl/build/lib)
target_link_directories(rcp_c PUBLIC ${PROJECT_SOURCE_DIR}/build_native/netstack_ext)
target_link_libraries(rcp_c securec)
target_link_libraries(rcp_c curl)
target_link_libraries(rcp_c uv)
target_link_libraries(rcp_c rcp_native)

target_include_directories(rcp_c PUBLIC
    ../../../interfaces/kits/c
    ../../../interfaces/innerkits/include
    ../../../frameworks/native/rcp/src/net_conn_stub
    ../../../frameworks/native/rcp/include
    ../../../utils/include
    "common"
    "http_session"
    "."
    )

add_dependencies(rcp_c rcp_native)