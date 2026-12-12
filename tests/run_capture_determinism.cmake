# Runs the B2 repeated-capture determinism gate for one scene: capture the same
# frame N times, require every run to exit 0, be non-blank, and be byte-identical
# to the first run. When the scene has a committed golden image, every run must
# also match it under the ADR 0020 tolerance policy.
#
# usage:
#   cmake -DDET_NAME=<name> -DDET_PLAYER=<player> -DDET_IMGDIFF=<imgdiff>
#         -DDET_SCENE=<dir> [-DDET_RUNS=5] [-DDET_FRAME=2]
#         -DBINARY_DIR=<build-dir>
#         -P run_capture_determinism.cmake

if(NOT DET_NAME OR NOT DET_PLAYER OR NOT DET_IMGDIFF OR NOT DET_SCENE OR NOT BINARY_DIR)
    message(FATAL_ERROR "run_capture_determinism.cmake: missing arguments")
endif()

if(NOT DET_RUNS)
    set(DET_RUNS 5)
endif()
if(NOT DET_FRAME)
    set(DET_FRAME 2)
endif()

set(OUT_DIR ${BINARY_DIR}/goldens)
file(MAKE_DIRECTORY ${OUT_DIR})
set(GOLDEN ${DET_SCENE}/golden.png)
set(FIRST ${OUT_DIR}/${DET_NAME}-det-run1.png)

foreach(RUN RANGE 1 ${DET_RUNS})
    set(ACTUAL ${OUT_DIR}/${DET_NAME}-det-run${RUN}.png)
    set(DIFF ${OUT_DIR}/${DET_NAME}-det-run${RUN}-diff.png)
    set(RUN_LABEL "run ${RUN}/${DET_RUNS}")

    execute_process(
        COMMAND ${DET_PLAYER} --capture-frame ${DET_FRAME} --capture-output ${ACTUAL} ${DET_SCENE}
        RESULT_VARIABLE RC
        ERROR_VARIABLE ERR
    )
    if(NOT RC EQUAL 0)
        message(FATAL_ERROR "determinism test '${DET_NAME}' ${RUN_LABEL}: capture failed (exit ${RC})\n${ERR}")
    endif()
    if(NOT EXISTS ${ACTUAL})
        message(FATAL_ERROR "determinism test '${DET_NAME}' ${RUN_LABEL}: capture wrote no file: ${ACTUAL}")
    endif()

    execute_process(
        COMMAND ${DET_IMGDIFF} --nonblank ${ACTUAL}
        RESULT_VARIABLE RC
        OUTPUT_VARIABLE OUT
        ERROR_VARIABLE ERR
    )
    if(NOT RC EQUAL 0)
        message(FATAL_ERROR "determinism test '${DET_NAME}' ${RUN_LABEL}: blank/partial capture\n${OUT}\n${ERR}\nartifact: ${ACTUAL}")
    endif()

    if(RUN GREATER 1)
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E compare_files ${FIRST} ${ACTUAL}
            RESULT_VARIABLE RC
        )
        if(NOT RC EQUAL 0)
            message(FATAL_ERROR "determinism test '${DET_NAME}' ${RUN_LABEL}: capture differs from run 1\nartifacts: ${FIRST} ${ACTUAL}")
        endif()
    endif()

    if(EXISTS ${GOLDEN})
        execute_process(
            COMMAND ${DET_IMGDIFF} ${ACTUAL} ${GOLDEN} ${DIFF}
            RESULT_VARIABLE RC
            OUTPUT_VARIABLE OUT
            ERROR_VARIABLE ERR
        )
        if(NOT RC EQUAL 0)
            message(FATAL_ERROR "determinism test '${DET_NAME}' ${RUN_LABEL}: golden mismatch\n${OUT}\n${ERR}\nartifacts: ${ACTUAL} ${DIFF}")
        endif()
    endif()
endforeach()

message(STATUS "determinism test '${DET_NAME}': ${DET_RUNS}/${DET_RUNS} captures byte-identical, non-blank")
