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
# Use the real registration recipe with a tiny translation unit, so stale mode
# flags are observable in the binary even on a filesystem with coarse timestamps.
mkdir -p build
fixture=$(mktemp -d build/environment-XXXXXX)
cleanup_mode_fixture() {
    rm -f "$fixture"/.env "$fixture"/Makefile "$fixture"/scripts/environment.awk \
        "$fixture"/tests/registration.c "$fixture"/src/host/windows_registration.c \
        "$fixture"/src/host/environment.h "$fixture"/src/host/windows_registration.h \
        "$fixture"/src/host/store_startup.h "$fixture"/src/host/windows_paths.h \
        "$fixture"/build/registration-check.exe "$fixture"/build/registration-check.exe.mode
    rmdir "$fixture"/build "$fixture"/tests "$fixture"/scripts "$fixture"/src/host "$fixture"/src "$fixture"
}
trap cleanup_mode_fixture EXIT
mkdir -p "$fixture"/scripts "$fixture"/src/host "$fixture"/tests "$fixture"/build
cp Makefile "$fixture/"
cp scripts/environment.awk "$fixture/scripts/"
(
    cd "$fixture"
    for name in environment.h windows_registration.c windows_registration.h store_startup.h windows_paths.h; do
        : > "src/host/$name"
    done
    printf '%s\n' '#include <stdio.h>' 'int wmain(void) { puts(ASCIIWALL_DEV ? "DEV" : "PROD"); return 0; }' > tests/registration.c
    echo ENVIRONMENT=PROD > .env
    test "$(check_make print-environment)" = PROD
    test "$(check_make ENVIRONMENT=DEV print-environment)" = DEV
    check_make build/registration-check.exe
    test "$(./build/registration-check.exe)" = PROD
    check_make ENVIRONMENT=DEV build/registration-check.exe
    test "$(./build/registration-check.exe)" = DEV
    check_make build/registration-check.exe
    test "$(./build/registration-check.exe)" = PROD
)
echo 'Environment checks passed'
