#!/bin/bash
# Prints the time limit, in seconds, of one run of a test program (a part of it counts as the program): usage  ci_limits.sh <program name>
# tools/ci_tests.sh and tools/gate.sh end a program that is still running when its limit has passed, and fail it as "TIMED OUT: <program>". CI_PROGRAM_LIMIT (seconds) overrides it.
# From the seconds each program takes on the slowest machine (the table in tools/ci_targets.sh, hosted Windows, four processors, programs side by side), which is the most it takes anywhere:
#   crunchtests 1004 in all (its parts up to ~800), jptests 629-920, sheettests 256-867, flowtests 344-687, writetests 576, jdtests 450-505, a part of an app-check program 240-1213:
#     1800 s (about twice the longest, and inside the 45 minutes of the Test step and the 25 of the App checks step with one program to spare)
#   every other program takes 2 to 130 s (officetests 72, writedrawtests 130, the rest seconds): 600 s, four times the longest
case ${1:-} in
crunchtests | jptests | sheettests | flowtests | writetests | jdtests | *checks) echo "${CI_PROGRAM_LIMIT:-1800}" ;;
*) echo "${CI_PROGRAM_LIMIT:-600}" ;;
esac
