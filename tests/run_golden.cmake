# Runs one golden-image test (design D8/D9): capture a frame of a golden
# scene, compare against the committed golden under the tolerance policy.
#
# usage:
#   cmake -DGOLDEN_NAME=<name> -DGOLDEN_PLAYER=<player> -DGOLDEN_IMGDIFF=<imgdiff>
#         -DGOLDEN_SCENE=<dir> -DBINARY_DIR=<build-dir>
#         [-DGOLDEN_REPEAT=<n>] [-DGOLDEN_FRAME=<n>]
#         -P run_golden.cmake

if(NOT GOLDEN_NAME OR NOT GOLDEN_PLAYER OR NOT GOLDEN_IMGDIFF OR NOT GOLDEN_SCENE OR NOT BINARY_DIR)
    message(FATAL_ERROR "run_golden.cmake: missing arguments")
endif()

set(OUT_DIR ${BINARY_DIR}/goldens)
file(MAKE_DIRECTORY ${OUT_DIR})
set(GOLDEN ${GOLDEN_SCENE}/golden.png)

if(NOT EXISTS ${GOLDEN})
    message(FATAL_ERROR "golden test '${GOLDEN_NAME}': committed golden missing: ${GOLDEN}")
endif()

if(NOT GOLDEN_REPEAT)
    set(GOLDEN_REPEAT 1)
endif()

if(NOT GOLDEN_FRAME)
    set(GOLDEN_FRAME 2)
endif()

# Repeat capture is opt-in (default 1) so the ordinary goldens keep their
# single-artifact behavior. The interleaved 2D/3D regression asks for several
# runs: every run must capture and match the golden, and a failure names the
# run while retaining that run's artifact.
foreach(RUN RANGE 1 ${GOLDEN_REPEAT})
    if(GOLDEN_REPEAT GREATER 1)
        set(ACTUAL ${OUT_DIR}/${GOLDEN_NAME}-run${RUN}.png)
        set(DIFF ${OUT_DIR}/${GOLDEN_NAME}-run${RUN}-diff.png)
        set(RUN_LABEL " run ${RUN}/${GOLDEN_REPEAT}")
    else()
        set(ACTUAL ${OUT_DIR}/${GOLDEN_NAME}-actual.png)
        set(DIFF ${OUT_DIR}/${GOLDEN_NAME}-diff.png)
        set(RUN_LABEL "")
    endif()

    execute_process(
        COMMAND ${GOLDEN_PLAYER} --capture-frame ${GOLDEN_FRAME} --capture-output ${ACTUAL} ${GOLDEN_SCENE}
        RESULT_VARIABLE RC
        ERROR_VARIABLE ERR
    )
    if(NOT RC EQUAL 0)
        message(FATAL_ERROR "golden test '${GOLDEN_NAME}'${RUN_LABEL}: capture failed (exit ${RC})\n${ERR}")
    endif()

    execute_process(
        COMMAND ${GOLDEN_IMGDIFF} ${ACTUAL} ${GOLDEN} ${DIFF}
        RESULT_VARIABLE RC
        OUTPUT_VARIABLE OUT
        ERROR_VARIABLE ERR
    )
    if(NOT RC EQUAL 0)
        message(FATAL_ERROR "golden test '${GOLDEN_NAME}'${RUN_LABEL}: mismatch\n${OUT}\n${ERR}\nartifacts: ${ACTUAL} ${DIFF}")
    endif()
endforeach()
