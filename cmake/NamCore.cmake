# Pinned upstream; never invoke its tools CMake (which enables fast-math).
set(PORTO_NAM_PATH "${PROJECT_SOURCE_DIR}/third_party/NeuralAmpModelerCore" CACHE PATH
    "Local NeuralAmpModelerCore checkout")
if(NOT EXISTS "${PORTO_NAM_PATH}/Dependencies/eigen/Eigen/Core")
    message(FATAL_ERROR "NAM Core/eigen missing. See third_party/README.md")
endif()
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${PORTO_NAM_PATH}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PORTO_NAM_PATH}" rev-parse HEAD
        OUTPUT_VARIABLE PORTO_NAM_HEAD OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE PORTO_NAM_GIT_RESULT)
    if(PORTO_NAM_GIT_RESULT EQUAL 0 AND NOT PORTO_NAM_HEAD STREQUAL "d3189ed482ded880c128bf312941266c4fa5ceec")
        message(FATAL_ERROR "NAM Core revision differs from the tested pin. See third_party/README.md")
    endif()
endif()
file(GLOB NAM_SOURCES CONFIGURE_DEPENDS "${PORTO_NAM_PATH}/NAM/*.cpp" "${PORTO_NAM_PATH}/NAM/*/*.cpp")
# OBJECT keeps all architecture registrations, including A2, in the executable.
add_library(porto_models OBJECT ${NAM_SOURCES} "${PROJECT_SOURCE_DIR}/apps/standalone/audio/ModelChain.cpp")
target_include_directories(porto_models PUBLIC "${PROJECT_SOURCE_DIR}/apps/standalone/audio")
target_include_directories(porto_models SYSTEM PUBLIC "${PORTO_NAM_PATH}" "${PORTO_NAM_PATH}/Dependencies/eigen"
    "${PORTO_NAM_PATH}/Dependencies/nlohmann")
target_compile_definitions(porto_models PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST EIGEN_RUNTIME_NO_MALLOC)
# Real-time inference needs optimization even when the application is Debug.
# -O3 preserves isfinite; never add -ffast-math/-Ofast.
target_compile_options(porto_models PRIVATE -O3)
target_link_libraries(porto_models PUBLIC porto_dsp)
if(BUILD_TESTING)
    add_executable(porto_model_tests "${PROJECT_SOURCE_DIR}/tests/ModelChainTests.cpp")
    target_link_libraries(porto_model_tests PRIVATE porto_models)
    target_compile_definitions(porto_model_tests PRIVATE PORTO_NAM_EXAMPLES="${PORTO_NAM_PATH}/example_models")
    add_test(NAME porto_model_tests COMMAND porto_model_tests)
endif()
