if(NOT TEST_NAME OR NOT PLAYER_COMMAND OR NOT BINARY_DIR)
    message(FATAL_ERROR "usage: cmake -DTEST_NAME=<name> -DPLAYER_COMMAND=<cmd> -DBINARY_DIR=<dir> [-DPREP_MODE=pack|fixture] [-DARTIFACT_MODE=<mode>] [-DARTIFACT_NAME=<name>] [-DPLATFORM=windows|linux|macos] [-DGAME_ZIP=<zip>] [-DARG_LINE=<args...>] [-DEXPECT=<code|nonzero>] [-DEXPECT_OUT=<regex>] [-DEXPECT_OUT_FILE=<file>] [-DEXPECT_ERR=<regex>] [-DEXPECT_OUT_NOT=<regex>] [-DEXPECT_FILE=<file>] [-DINPUT_FILE=<file>] -P run_standalone.cmake")
endif()

if(NOT ARTIFACT_NAME)
    set(ARTIFACT_NAME "MyGame")
endif()
if(NOT GAME_ZIP)
    message(FATAL_ERROR "run_standalone.cmake: GAME_ZIP is required")
endif()
if(NOT PREP_MODE)
    set(PREP_MODE pack)
endif()

set(PREP_DIR "${BINARY_DIR}/standalone/${TEST_NAME}")
file(REMOVE_RECURSE "${PREP_DIR}")
file(MAKE_DIRECTORY "${PREP_DIR}")

if(PREP_MODE STREQUAL "pack")
    if(NOT PACK_COMMAND)
        message(FATAL_ERROR "run_standalone.cmake: PACK_COMMAND is required for pack mode")
    endif()
    execute_process(
        COMMAND "${PACK_COMMAND}"
            --player "${PLAYER_COMMAND}"
            --game "${GAME_ZIP}"
            --name "${ARTIFACT_NAME}"
            --platform "${PLATFORM}"
            --out "${PREP_DIR}"
        RESULT_VARIABLE PREP_RC
        OUTPUT_VARIABLE PREP_OUT
        ERROR_VARIABLE PREP_ERR)
    if(NOT PREP_RC EQUAL 0)
        message(FATAL_ERROR "test '${TEST_NAME}': artifact packing failed (${PREP_RC})\n--- stdout ---\n${PREP_OUT}\n--- stderr ---\n${PREP_ERR}")
    endif()
    if(PLATFORM STREQUAL "windows")
        set(ARTIFACT "${PREP_DIR}/${ARTIFACT_NAME}.exe")
    elseif(PLATFORM STREQUAL "macos")
        set(ARTIFACT "${PREP_DIR}/${ARTIFACT_NAME}.app/Contents/MacOS/${ARTIFACT_NAME}")
    else()
        set(ARTIFACT "${PREP_DIR}/${ARTIFACT_NAME}")
    endif()
elseif(PREP_MODE STREQUAL "fixture")
    if(NOT FIXTURE_COMMAND)
        message(FATAL_ERROR "run_standalone.cmake: FIXTURE_COMMAND is required for fixture mode")
    endif()
    if(NOT ARTIFACT_MODE)
        set(ARTIFACT_MODE valid)
    endif()
    set(ARTIFACT "${PREP_DIR}/artifact")
    if(PLATFORM STREQUAL "windows")
        set(ARTIFACT "${PREP_DIR}/artifact.exe")
    endif()
    execute_process(
        COMMAND "${FIXTURE_COMMAND}"
            --player "${PLAYER_COMMAND}"
            --game "${GAME_ZIP}"
            --mode "${ARTIFACT_MODE}"
            --out "${ARTIFACT}"
        RESULT_VARIABLE PREP_RC
        OUTPUT_VARIABLE PREP_OUT
        ERROR_VARIABLE PREP_ERR)
    if(NOT PREP_RC EQUAL 0)
        message(FATAL_ERROR "test '${TEST_NAME}': fixture preparation failed (${PREP_RC})\n--- stdout ---\n${PREP_OUT}\n--- stderr ---\n${PREP_ERR}")
    endif()
else()
    message(FATAL_ERROR "run_standalone.cmake: unknown PREP_MODE '${PREP_MODE}'")
endif()

if(NOT EXISTS "${ARTIFACT}")
    message(FATAL_ERROR "test '${TEST_NAME}': prepared artifact is missing: ${ARTIFACT}")
endif()

set(FULL_COMMAND "${ARTIFACT}")
if(ARG_LINE)
    separate_arguments(ARG_LINE)
    list(APPEND FULL_COMMAND ${ARG_LINE})
endif()
set(INPUT_ARGS "")
if(INPUT_FILE)
    set(INPUT_ARGS INPUT_FILE "${INPUT_FILE}")
endif()

execute_process(
    COMMAND ${FULL_COMMAND}
    ${INPUT_ARGS}
    RESULT_VARIABLE RC
    OUTPUT_VARIABLE OUT
    ERROR_VARIABLE ERR)

if(EXPECT STREQUAL "nonzero")
    if(RC EQUAL 0)
        message(FATAL_ERROR "test '${TEST_NAME}': expected non-zero exit, got 0\n--- stdout ---\n${OUT}\n--- stderr ---\n${ERR}")
    endif()
elseif(NOT RC EQUAL EXPECT)
    message(FATAL_ERROR "test '${TEST_NAME}': expected exit ${EXPECT}, got ${RC}\n--- stdout ---\n${OUT}\n--- stderr ---\n${ERR}")
endif()

if(EXPECT_OUT)
    if(NOT OUT MATCHES "${EXPECT_OUT}")
        message(FATAL_ERROR "test '${TEST_NAME}': stdout did not match '${EXPECT_OUT}'\n--- stdout ---\n${OUT}\n--- stderr ---\n${ERR}")
    endif()
endif()

if(EXPECT_OUT_NOT)
    if(OUT MATCHES "${EXPECT_OUT_NOT}")
        message(FATAL_ERROR "test '${TEST_NAME}': stdout matched forbidden '${EXPECT_OUT_NOT}'\n--- stdout ---\n${OUT}\n--- stderr ---\n${ERR}")
    endif()
endif()

if(EXPECT_OUT_FILE)
    file(READ "${EXPECT_OUT_FILE}" EXPECTED_OUT)
    if(NOT OUT STREQUAL EXPECTED_OUT)
        message(FATAL_ERROR "test '${TEST_NAME}': stdout did not match ${EXPECT_OUT_FILE}\n--- stdout ---\n${OUT}\n--- expected ---\n${EXPECTED_OUT}\n--- stderr ---\n${ERR}")
    endif()
endif()

if(EXPECT_ERR)
    if(NOT ERR MATCHES "${EXPECT_ERR}")
        message(FATAL_ERROR "test '${TEST_NAME}': stderr did not match '${EXPECT_ERR}'\n--- stdout ---\n${OUT}\n--- stderr ---\n${ERR}")
    endif()
endif()

if(EXPECT_FILE)
    if(NOT EXISTS "${EXPECT_FILE}")
        message(FATAL_ERROR "test '${TEST_NAME}': expected file is missing: ${EXPECT_FILE}\n--- stdout ---\n${OUT}\n--- stderr ---\n${ERR}")
    endif()
endif()
