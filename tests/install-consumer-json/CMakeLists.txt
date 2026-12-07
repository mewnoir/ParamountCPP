cmake_minimum_required(VERSION 3.22.1)

project(
    ParamountCPPJsonInstallConsumer
    VERSION 1.0.0
    LANGUAGES CXX
)

enable_testing()

find_package(ParamountCPP CONFIG REQUIRED COMPONENTS Json)

add_executable(ParamountCPPJsonInstallConsumer
    ../json_adapter_tests.cpp
)

target_compile_features(
    ParamountCPPJsonInstallConsumer
    PRIVATE
        cxx_std_20
)

target_link_libraries(
    ParamountCPPJsonInstallConsumer
    PRIVATE
        Paramount::Json
)

add_test(
    NAME ParamountCPPJsonInstallConsumer
    COMMAND ParamountCPPJsonInstallConsumer
)
