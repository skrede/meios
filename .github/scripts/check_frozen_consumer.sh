#!/usr/bin/env sh
# usage: check_frozen_consumer.sh MEIOS_SOURCE BUILD_DIR release|head [cmake arguments...]
#
# Builds the consumer frozen at the previous release against MEIOS_SOURCE and runs it. In release mode its exhaustive
# switches must compile as written. In head mode they must compile with the cases the announced_*.inc files add, and
# without those cases they must fail at a switch exactly when an enumerator is announced; every announced enumerator
# must be named in MEIOS_SOURCE/CHANGELOG.md.
set -eu

[ $# -ge 3 ] || { echo "usage: $0 MEIOS_SOURCE BUILD_DIR release|head [cmake arguments...]"; exit 2; }
source_dir=$1
build_dir=$2
mode=$3
shift 3
project=$(cd "$(dirname "$0")/../../tests/integration/frozen_consumer" && pwd)

fail() { echo "frozen consumer: $1"; exit 1; }
built() { cmake --build "$build_dir" --parallel 5 --target "$1"; }
announced() {
    awk '$1 == "case" { name = $2; sub(/:$/, "", name); count = split(name, part, "::"); print part[count] }' \
        "$project"/announced_*.inc
}

named_in_changelog() {
    for name in $(announced); do
        grep -qE '(`|::)'"$name"'`' "$source_dir/CHANGELOG.md" \
            || fail "the announced enumerator $name is not named in CHANGELOG.md"
    done
}

check_release() {
    built frozen_switches || fail "the exhaustive switches did not compile against $source_dir"
}

check_head() {
    built frozen_switches_announced || fail "the switches with the announced cases did not compile against $source_dir"
    count=$(announced | awk 'END { print NR }')
    if [ "$count" -eq 0 ]; then
        built frozen_switches || fail "the switches did not compile against $source_dir with nothing announced"
        return 0
    fi
    if built frozen_switches > "$build_dir/frozen_switches.out" 2>&1; then
        fail "the switches compiled without the $count announced cases"
    fi
    grep -qE 'not handled in switch|-Wswitch' "$build_dir/frozen_switches.out" \
        || fail "the switches failed without the announced cases, but not at a switch (see $build_dir/frozen_switches.out)"
    named_in_changelog
}

case $mode in
release|head) ;;
*) fail "unknown mode $mode" ;;
esac

cmake -S "$project" -B "$build_dir" -DMEIOS_FROZEN_SOURCE_DIR="$source_dir" -DCMAKE_BUILD_TYPE=Debug "$@" \
    || fail "configuring against $source_dir failed"
cmake --build "$build_dir" --parallel 5 || fail "building frozen_sink against $source_dir failed"
"$build_dir/frozen_sink" || fail "frozen_sink failed against $source_dir"

if [ "$mode" = release ]; then check_release; else check_head; fi
echo "The frozen consumer built and ran against $source_dir in $mode mode."
