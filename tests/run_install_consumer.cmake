if(NOT DEFINED ParamountCPPBuildDir
    OR NOT DEFINED ParamountCPPExampleSourceDir
    OR NOT DEFINED ParamountCPPTestDir
    OR NOT DEFINED ParamountCPPGenerator
    OR NOT DEFINED ParamountCPPCxxCompiler
    OR NOT DEFINED ParamountCPPInstallBinDir
    OR NOT DEFINED ParamountCPPInstallLibDir
    OR NOT DEFINED ParamountCPPInstallDataDir
    OR NOT DEFINED ParamountCPPCtestCommand
    OR NOT DEFINED ParamountCPPTestJsonAdapter)
    message(FATAL_ERROR "The install-consumer test is missing required configuration.")
endif()

set(install_dir "${ParamountCPPTestDir}/install")
set(consumer_build_dir "${ParamountCPPTestDir}/build")

file(REMOVE_RECURSE "${ParamountCPPTestDir}")
file(MAKE_DIRECTORY "${ParamountCPPTestDir}")

set(install_command
    "${CMAKE_COMMAND}"
    --install "${ParamountCPPBuildDir}"
    --prefix "${install_dir}"
)

if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
    list(APPEND install_command --config "${ParamountCPPBuildType}")
endif()

execute_process(
    COMMAND ${install_command}
    RESULT_VARIABLE install_result
    OUTPUT_VARIABLE install_output
    ERROR_VARIABLE install_error
)

if(NOT install_result EQUAL 0)
    message(FATAL_ERROR
        "Installing ParamountCPP for the consumer test failed.\n"
        "${install_output}\n"
        "${install_error}"
    )
endif()

set(license_file
    "${install_dir}/${ParamountCPPInstallDataDir}/licenses/ParamountCPP/LICENSE"
)

if(NOT EXISTS "${license_file}")
    message(FATAL_ERROR
        "The installed ParamountCPP package is missing its MIT license: ${license_file}"
    )
endif()

set(configure_command
    "${CMAKE_COMMAND}"
    -S "${ParamountCPPExampleSourceDir}"
    -B "${consumer_build_dir}"
    -G "${ParamountCPPGenerator}"
    "-DCMAKE_PREFIX_PATH=${install_dir}"
    "-DCMAKE_CXX_COMPILER=${ParamountCPPCxxCompiler}"
)

if(DEFINED nlohmann_json_DIR
    AND EXISTS "${nlohmann_json_DIR}/nlohmann_jsonConfig.cmake")
    list(APPEND configure_command "-Dnlohmann_json_DIR=${nlohmann_json_DIR}")
elseif(DEFINED nlohmann_json_SOURCE_DIR
    AND EXISTS "${nlohmann_json_SOURCE_DIR}/include/nlohmann/json.hpp")
    set(nlohmann_package_dir "${ParamountCPPTestDir}/nlohmann-package")
    file(MAKE_DIRECTORY "${nlohmann_package_dir}")

    file(WRITE
        "${nlohmann_package_dir}/nlohmann_jsonConfig.cmake"
        "if(NOT TARGET nlohmann_json::nlohmann_json)\n"
        "    add_library(nlohmann_json::nlohmann_json INTERFACE IMPORTED)\n"
        "    set_target_properties(nlohmann_json::nlohmann_json PROPERTIES\n"
        "        INTERFACE_INCLUDE_DIRECTORIES \"${nlohmann_json_SOURCE_DIR}/include\")\n"
        "endif()\n"
    )

    file(WRITE
        "${nlohmann_package_dir}/nlohmann_jsonConfigVersion.cmake"
        "set(PACKAGE_VERSION \"3.12.0\")\n"
        "if(PACKAGE_FIND_VERSION VERSION_LESS_EQUAL PACKAGE_VERSION)\n"
        "    set(PACKAGE_VERSION_COMPATIBLE TRUE)\n"
        "    if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)\n"
        "        set(PACKAGE_VERSION_EXACT TRUE)\n"
        "    endif()\n"
        "endif()\n"
    )

    list(APPEND configure_command "-Dnlohmann_json_DIR=${nlohmann_package_dir}")
endif()

if(DEFINED ParamountCPPGeneratorPlatform
    AND NOT ParamountCPPGeneratorPlatform STREQUAL "")
    list(APPEND configure_command -A "${ParamountCPPGeneratorPlatform}")
endif()

if(DEFINED ParamountCPPGeneratorToolset
    AND NOT ParamountCPPGeneratorToolset STREQUAL "")
    list(APPEND configure_command -T "${ParamountCPPGeneratorToolset}")
endif()

if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
    list(APPEND configure_command "-DCMAKE_BUILD_TYPE=${ParamountCPPBuildType}")
endif()

execute_process(
    COMMAND ${configure_command}
    RESULT_VARIABLE configure_result
    OUTPUT_VARIABLE configure_output
    ERROR_VARIABLE configure_error
)

if(NOT configure_result EQUAL 0)
    message(FATAL_ERROR
        "Configuring the installed-package consumer failed.\n"
        "${configure_output}\n"
        "${configure_error}"
    )
endif()

set(build_command
    "${CMAKE_COMMAND}"
    --build "${consumer_build_dir}"
)

if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
    list(APPEND build_command --config "${ParamountCPPBuildType}")
endif()

execute_process(
    COMMAND ${build_command}
    RESULT_VARIABLE build_result
    OUTPUT_VARIABLE build_output
    ERROR_VARIABLE build_error
)

if(NOT build_result EQUAL 0)
    message(FATAL_ERROR
        "Building the installed-package consumer failed.\n"
        "${build_output}\n"
        "${build_error}"
    )
endif()

set(test_command
    "${ParamountCPPCtestCommand}"
    --test-dir "${consumer_build_dir}"
    --output-on-failure
)

if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
    list(APPEND test_command -C "${ParamountCPPBuildType}")
endif()

if(WIN32)
    set(ENV{PATH} "${install_dir}/${ParamountCPPInstallBinDir};$ENV{PATH}")
elseif(APPLE)
    set(ENV{DYLD_LIBRARY_PATH} "${install_dir}/${ParamountCPPInstallLibDir}:$ENV{DYLD_LIBRARY_PATH}")
else()
    set(ENV{LD_LIBRARY_PATH} "${install_dir}/${ParamountCPPInstallLibDir}:$ENV{LD_LIBRARY_PATH}")
endif()

execute_process(
    COMMAND ${test_command}
    RESULT_VARIABLE test_result
    OUTPUT_VARIABLE test_output
    ERROR_VARIABLE test_error
)

if(NOT test_result EQUAL 0)
    message(FATAL_ERROR
        "Running the installed-package consumer failed.\n"
        "${test_output}\n"
        "${test_error}"
    )
endif()

message(STATUS "The installed-package consumer configured, built, and ran successfully.")

if(ParamountCPPTestJsonAdapter)
    set(json_consumer_build_dir "${ParamountCPPTestDir}/json-build")

    set(json_configure_command
        "${CMAKE_COMMAND}"
        -S "${CMAKE_CURRENT_LIST_DIR}/install-consumer-json"
        -B "${json_consumer_build_dir}"
        -G "${ParamountCPPGenerator}"
        "-DCMAKE_PREFIX_PATH=${install_dir}"
        "-DCMAKE_CXX_COMPILER=${ParamountCPPCxxCompiler}"
    )

    if(DEFINED nlohmann_json_DIR
        AND EXISTS "${nlohmann_json_DIR}/nlohmann_jsonConfig.cmake")
        list(APPEND json_configure_command "-Dnlohmann_json_DIR=${nlohmann_json_DIR}")
    elseif(DEFINED nlohmann_package_dir
        AND EXISTS "${nlohmann_package_dir}/nlohmann_jsonConfig.cmake")
        list(APPEND json_configure_command "-Dnlohmann_json_DIR=${nlohmann_package_dir}")
    else()
        message(FATAL_ERROR
            "The JSON adapter consumer test could not locate the nlohmann/json CMake package."
        )
    endif()

    if(DEFINED ParamountCPPGeneratorPlatform
        AND NOT ParamountCPPGeneratorPlatform STREQUAL "")
        list(APPEND json_configure_command -A "${ParamountCPPGeneratorPlatform}")
    endif()

    if(DEFINED ParamountCPPGeneratorToolset
        AND NOT ParamountCPPGeneratorToolset STREQUAL "")
        list(APPEND json_configure_command -T "${ParamountCPPGeneratorToolset}")
    endif()

    if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
        list(APPEND json_configure_command "-DCMAKE_BUILD_TYPE=${ParamountCPPBuildType}")
    endif()

    execute_process(
        COMMAND ${json_configure_command}
        RESULT_VARIABLE json_configure_result
        OUTPUT_VARIABLE json_configure_output
        ERROR_VARIABLE json_configure_error
    )

    if(NOT json_configure_result EQUAL 0)
        message(FATAL_ERROR
            "Configuring the installed JSON adapter consumer failed.\n"
            "${json_configure_output}\n"
            "${json_configure_error}"
        )
    endif()

    set(json_build_command
        "${CMAKE_COMMAND}"
        --build "${json_consumer_build_dir}"
    )

    if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
        list(APPEND json_build_command --config "${ParamountCPPBuildType}")
    endif()

    execute_process(
        COMMAND ${json_build_command}
        RESULT_VARIABLE json_build_result
        OUTPUT_VARIABLE json_build_output
        ERROR_VARIABLE json_build_error
    )

    if(NOT json_build_result EQUAL 0)
        message(FATAL_ERROR
            "Building the installed JSON adapter consumer failed.\n"
            "${json_build_output}\n"
            "${json_build_error}"
        )
    endif()

    set(json_test_command
        "${ParamountCPPCtestCommand}"
        --test-dir "${json_consumer_build_dir}"
        --output-on-failure
    )

    if(DEFINED ParamountCPPBuildType AND NOT ParamountCPPBuildType STREQUAL "")
        list(APPEND json_test_command -C "${ParamountCPPBuildType}")
    endif()

    execute_process(
        COMMAND ${json_test_command}
        RESULT_VARIABLE json_test_result
        OUTPUT_VARIABLE json_test_output
        ERROR_VARIABLE json_test_error
    )

    if(NOT json_test_result EQUAL 0)
        message(FATAL_ERROR
            "Running the installed JSON adapter consumer failed.\n"
            "${json_test_output}\n"
            "${json_test_error}"
        )
    endif()

    message(STATUS "The installed JSON adapter consumer configured, built, and ran successfully.")
endif()
