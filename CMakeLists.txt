cmake_minimum_required(VERSION 3.22.1)

project(
    ParamountCPP
    VERSION 0.1.0
    DESCRIPTION "A reusable C++ library for managing application settings."
    LANGUAGES CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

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

if(BUILD_TESTING)
    add_executable(ParamountCPPTests
        tests/paramount_tests.cpp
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
