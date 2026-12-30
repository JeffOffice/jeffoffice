#!/bin/bash
# The crash a test program wrote about itself (tests/crashstack.h) with function names:
#     tools/crash_names.sh <log> <folder of the programs> <addr2line>
# Prints the part of the log from "CRASH" to "END OF CRASH"; a line "  <module> <address>" whose module is in the folder gets the function and its place. Nothing for a log with none.
log=$1; folder=$2; tool=$3
tr -d '\r' < "$log" 2>/dev/null | awk '/^CRASH 0x/ {on = 1} on {print} /^END OF CRASH/ {on = 0}' | head -600 | while IFS= read -r line; do
    module=$(printf '%s\n' "$line" | sed -nE 's/^  ([^ ]+) 0x[0-9a-f]+$/\1/p')
    if [ -n "$module" ] && [ -f "$folder/$module" ]; then
        printf '%s  %s\n' "$line" "$("$tool" -Cfpe "$folder/$module" "${line##* }" 2>/dev/null </dev/null | head -1 | cut -c1-200)"
    else
        printf '%s\n' "$line"
    fi
done
