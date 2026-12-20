#!/bin/sh
set -eu
parse() { printf '%s\n' "$1" | awk -f scripts/environment.awk; }
test "$(parse '# ENVIRONMENT=PROD')" = DEV
test "$(parse 'ENVIRONMENT=DEV')" = DEV
test "$(parse ' ENVIRONMENT = PROD ')" = PROD
test -z "$(parse 'ENVIRONMENT=production')"
test -z "$(parse 'ENVIRONMENT=')"
test "$(parse 'ENVIRONMENT=DEV
ENVIRONMENT=PROD')" = INVALID

make_bin=$1
shell=$2
# Exercise each invocation independently of the caller's command-line mode.
unset MAKEFLAGS MFLAGS MAKEOVERRIDES
check_make() { "$make_bin" --no-print-directory -s "SHELL=$shell" "$@"; }
test "$(check_make ENVIRONMENT=DEV print-environment)" = DEV
test "$(check_make ENVIRONMENT=PROD print-environment)" = PROD
for mode in DEV PROD; do
    app=dist/asciiwall
    if test "$mode" = DEV; then app=dist/asciiwall-dev; fi
    case "$(check_make -n ENVIRONMENT="$mode" all)" in *"cp $app.exe $app.scr"*) ;; *) exit 1 ;; esac
    case "$(check_make -n ENVIRONMENT="$mode" stop)" in *"./$app.exe --quit"*) ;; *) exit 1 ;; esac
done
if check_make ENVIRONMENT=invalid print-environment >/dev/null 2>&1; then exit 1; fi
for target in package installer; do
    if check_make -n ENVIRONMENT=DEV "$target" >/dev/null 2>&1; then exit 1; fi
    commands=$(check_make -n "$target")
    case "$commands" in *-DASCIIWALL_DEV=0*) ;; *) exit 1 ;; esac
done
echo 'Environment checks passed'
