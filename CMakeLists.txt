cmake_minimum_required(VERSION 3.22.1)

project(
    ParamountCPP
    VERSION 0.1.0
    DESCRIPTION "A reusable C++ library for managing application settings."
    HOMEPAGE_URL "https://github.com/mewnoir/ParamountCPP"
    LANGUAGES CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(
    PARAMOUNTCPP_BUILD_JSON_ADAPTER
    "Build and install the optional nlohmann/json adapter."
    OFF
)

option(
    PARAMOUNTCPP_FETCH_JSON_DEPENDENCY
    "Fetch nlohmann/json when the JSON adapter is enabled and the package is unavailable."
    OFF
)

add_library(ParamountCPP
    src/paramount.cpp
)

add_library(Paramount::ParamountCPP ALIAS ParamountCPP)

target_compile_features(
    ParamountCPP
    PUBLIC
        cxx_std_20
)

target_include_directories(
    ParamountCPP
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(
    ParamountCPP
    PROPERTIES
        CXX_EXTENSIONS OFF
)

if(PARAMOUNTCPP_BUILD_JSON_ADAPTER)
    if(PARAMOUNTCPP_FETCH_JSON_DEPENDENCY)
        find_package(nlohmann_json 3.11 CONFIG QUIET)

        if(NOT nlohmann_json_FOUND)
            include(FetchContent)

            FetchContent_Declare(
                nlohmann_json
                GIT_REPOSITORY https://github.com/nlohmann/json.git
                GIT_TAG v3.12.0
                GIT_SHALLOW TRUE
            )

            FetchContent_MakeAvailable(nlohmann_json)
        endif()
    else()
        find_package(nlohmann_json 3.11 CONFIG REQUIRED)
    endif()

    add_library(ParamountCPPJson INTERFACE)
    add_library(Paramount::Json ALIAS ParamountCPPJson)

    set_target_properties(
        ParamountCPPJson
        PROPERTIES
            EXPORT_NAME Json
    )

    target_compile_features(
        ParamountCPPJson
        INTERFACE
            cxx_std_20
    )

    target_link_libraries(
        ParamountCPPJson
        INTERFACE
            "$<BUILD_INTERFACE:Paramount::ParamountCPP>"
            "$<BUILD_INTERFACE:nlohmann_json::nlohmann_json>"
            "$<INSTALL_INTERFACE:Paramount::ParamountCPP>"
    )

    install(
        TARGETS ParamountCPPJson
        EXPORT ParamountCPPJsonTargets
    )

    install(
        EXPORT ParamountCPPJsonTargets
        FILE ParamountCPPJsonTargets.cmake
        NAMESPACE Paramount::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParamountCPP"
    )
endif()

if(BUILD_TESTING)
    add_executable(ParamountCPPTests
        tests/paramount_tests.cpp
        tests/headers/setting_header.cpp
        tests/headers/registry_header.cpp
        tests/headers/paramount_header.cpp
    )

    target_link_libraries(
        ParamountCPPTests
        PRIVATE
            Paramount::ParamountCPP
    )

    add_test(
        NAME ParamountCPPTests
        COMMAND ParamountCPPTests
    )

    add_executable(ParamountCPPRegistryBulkTests
        tests/registry_bulk_apply_tests.cpp
    )

    target_link_libraries(
        ParamountCPPRegistryBulkTests
        PRIVATE
            Paramount::ParamountCPP
    )

    add_test(
        NAME ParamountCPPRegistryBulkTests
        COMMAND ParamountCPPRegistryBulkTests
    )

    if(PARAMOUNTCPP_BUILD_JSON_ADAPTER)
        add_executable(ParamountCPPJsonTests
            tests/json_adapter_tests.cpp
        )

        target_link_libraries(
            ParamountCPPJsonTests
            PRIVATE
                Paramount::Json
        )

        add_test(
            NAME ParamountCPPJsonTests
            COMMAND ParamountCPPJsonTests
        )

        add_test(
            NAME ParamountCPPJsonInstallConsumer
            COMMAND
                "${CMAKE_COMMAND}"
                "-DParamountCPPBuildDir=${CMAKE_BINARY_DIR}"
                "-DParamountCPPExampleSourceDir=${CMAKE_CURRENT_SOURCE_DIR}/tests/json_install_consumer"
                "-DParamountCPPTestDir=${CMAKE_CURRENT_BINARY_DIR}/tests/json-install-consumer"
                "-DParamountCPPGenerator=${CMAKE_GENERATOR}"
                "-DParamountCPPGeneratorPlatform=${CMAKE_GENERATOR_PLATFORM}"
                "-DParamountCPPGeneratorToolset=${CMAKE_GENERATOR_TOOLSET}"
                "-DParamountCPPBuildType=${CMAKE_BUILD_TYPE}"
                "-DParamountCPPCxxCompiler=${CMAKE_CXX_COMPILER}"
                "-DParamountCPPInstallBinDir=${CMAKE_INSTALL_BINDIR}"
                "-DParamountCPPInstallLibDir=${CMAKE_INSTALL_LIBDIR}"
                "-DParamountCPPInstallDataDir=${CMAKE_INSTALL_DATADIR}"
                "-Dnlohmann_json_DIR=${nlohmann_json_DIR}"
                "-Dnlohmann_json_SOURCE_DIR=${nlohmann_json_SOURCE_DIR}"
                "-DParamountCPPCtestCommand=${CMAKE_CTEST_COMMAND}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_install_consumer.cmake"
        )

        set_tests_properties(
            ParamountCPPJsonInstallConsumer
            PROPERTIES
                TIMEOUT 120
        )
    endif()

    add_test(
        NAME ParamountCPPInstallConsumer
        COMMAND
            "${CMAKE_COMMAND}"
            "-DParamountCPPBuildDir=${CMAKE_BINARY_DIR}"
            "-DParamountCPPExampleSourceDir=${CMAKE_CURRENT_SOURCE_DIR}/examples/basic_usage"
            "-DParamountCPPTestDir=${CMAKE_CURRENT_BINARY_DIR}/tests/install-consumer"
            "-DParamountCPPGenerator=${CMAKE_GENERATOR}"
            "-DParamountCPPGeneratorPlatform=${CMAKE_GENERATOR_PLATFORM}"
            "-DParamountCPPGeneratorToolset=${CMAKE_GENERATOR_TOOLSET}"
            "-DParamountCPPBuildType=${CMAKE_BUILD_TYPE}"
            "-DParamountCPPCxxCompiler=${CMAKE_CXX_COMPILER}"
            "-DParamountCPPInstallBinDir=${CMAKE_INSTALL_BINDIR}"
            "-DParamountCPPInstallLibDir=${CMAKE_INSTALL_LIBDIR}"
            "-DParamountCPPInstallDataDir=${CMAKE_INSTALL_DATADIR}"
            "-DParamountCPPCtestCommand=${CMAKE_CTEST_COMMAND}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_install_consumer.cmake"
    )

    set_tests_properties(
        ParamountCPPInstallConsumer
        PROPERTIES
            TIMEOUT 120
    )
endif()

install(
    TARGETS ParamountCPP
    EXPORT ParamountCPPTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)

install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ParamountCPP"
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ParamountCPPConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/ParamountCPPConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParamountCPP"
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/ParamountCPPConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)

install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/ParamountCPPConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/ParamountCPPConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParamountCPP"
)

install(
    EXPORT ParamountCPPTargets
    FILE ParamountCPPTargets.cmake
    NAMESPACE Paramount::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ParamountCPP"
)
