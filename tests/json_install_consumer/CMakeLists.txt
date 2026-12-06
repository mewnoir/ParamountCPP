cmake_minimum_required(VERSION 3.22.1)

project(
    ParamountCPPJsonInstallConsumer
    VERSION 1.0.0
    LANGUAGES CXX
)

find_package(ParamountCPP CONFIG REQUIRED COMPONENTS Json)

add_executable(ParamountCPPJsonInstallConsumer
    main.cpp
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

enable_testing()

add_test(
    NAME ParamountCPPJsonInstallConsumer
    COMMAND ParamountCPPJsonInstallConsumer
)
