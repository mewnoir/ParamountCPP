cmake_minimum_required(VERSION 3.22.1)

project(
    ParamountCPPBasicUsage
    VERSION 1.0.0
    LANGUAGES CXX
)

enable_testing()

find_package(ParamountCPP CONFIG REQUIRED)

add_executable(ParamountCPPBasicUsage
    main.cpp
)

target_compile_features(
    ParamountCPPBasicUsage
    PRIVATE
        cxx_std_20
)

target_link_libraries(
    ParamountCPPBasicUsage
    PRIVATE
        Paramount::ParamountCPP
)

add_test(
    NAME ParamountCPPBasicUsage
    COMMAND ParamountCPPBasicUsage
)
