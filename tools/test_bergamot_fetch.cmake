# One case of tools/test_bergamot_fetch.sh. Run as
#   cmake -DCASE=<name> -DFILE=<cmake/bergamot_fetch.cmake> -DJO_GIT=<git or a fake> -DJO_BERGAMOT_GIT=<url> -DJO_BERGAMOT_COMMIT=<sha> -DRAW=<folder> -P tools/test_bergamot_fetch.cmake
# (JO_BERGAMOT_KEPT, JO_FETCH_TRIES, and JO_FETCH_PAUSE come from the environment, as on a build machine). Prints "origin <folder>" and "head <sha>" when it succeeds.
set(JO_BERGAMOT_MARIAN_SUBMODULES src/3rd_party/intgemm src/3rd_party/ruy src/3rd_party/sentencepiece src/3rd_party/simd_utils)
include(${FILE})
if(CASE STREQUAL "net")
  jo_git_net(${RAW} fetch origin)
  message(STATUS "output ${JO_GIT_OUTPUT}")
elseif(CASE STREQUAL "clone")
  jo_bergamot_clone(${RAW})
  message(STATUS "origin ${JO_BERGAMOT_ORIGIN}")
  execute_process(COMMAND ${JO_GIT} rev-parse HEAD WORKING_DIRECTORY ${JO_BERGAMOT_ORIGIN} OUTPUT_VARIABLE _h)
  string(STRIP "${_h}" _h)
  message(STATUS "head ${_h}")
endif()
