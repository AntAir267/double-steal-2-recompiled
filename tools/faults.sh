#!/usr/bin/env bash
# tools/faults.sh LOG: how many lines of a run's log report a crash or a freeze (0 = none). Every check uses it.
# AntBox writes "[CRASH] signal N" at a crash, "[CRASH] report: DIR" after a bugcheck or a hang, and "[HANG] no flip for N s" when the
# game shows no new frame for 15 s (60 s before the first one; RECOMP_HANG_WATCHDOG). A run without either
# prints no such line. Until 2026-12-21 the checks looked for "crash report", which matches none of them.
[[ -f ${1:-} ]] || { echo "faults: no log ${1:-}" >&2; echo 1; exit 1; }
grep -aciE '\[CRASH\] (signal|report:|KeBugCheck)|\[HANG\]|crash report|SIGSEGV|fatal' "$1"
exit 0
