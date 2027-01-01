#!/bin/bash
# Checks that a checkout can be released under a tag: the tag is "v" and the version that
# ql/version.hpp defines, both build systems give the library that version, with its first number
# in the name programs load it by, and NEWS has a section for it.
#
# It builds in the checkout it checks, with CMake where the README's preset does and with
# autotools in the source tree, so it needs a fresh one; and the README's compiler first on PATH:
#
#   tools/check_release.sh vMAJOR.MINOR.PATCH [JOBS]

set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

tag=${1:?usage: tools/check_release.sh TAG [JOBS]}
jobs=${2:-$(nproc)}
if [[ ! $tag =~ ^v([0-9]+)\.([0-9]+)\.([0-9]+)$ ]]; then
  echo "$tag isn't vMAJOR.MINOR.PATCH"
  exit 1
fi
version=${tag#v}
major=${BASH_REMATCH[1]}
# as upstream writes a final version: 1.42.1 is 0x014201f0
hex=$(printf '0x%02d%02d%02df0' "${BASH_REMATCH[@]:1:3}")
library=libdudleylane-quantLib
build=build/linux-gcc-ninja-release
if [ -e "$build" ] || [ -e Makefile ]; then
  echo "There is a build in this checkout already: use a fresh one."
  exit 1
fi
work=$(mktemp -d "${TMPDIR:-/tmp}/check-release.XXXXXX") || exit 1

failed=0
same() {
  if [ "$2" = "$3" ]; then
    echo "ok     $1: $2"
  else
    echo "WRONG  $1: '${2:-nothing}', not '$3'"
    failed=1
  fi
}
run() {
  if ! "$@" > "$work/log" 2>&1; then
    tail -n 40 "$work/log"
    echo "WRONG  failed: $*"
    exit 1
  fi
}
soname() {
  readelf -d "$1" 2> /dev/null | sed -n 's/.*Library soname: \[\(.*\)\]$/\1/p'
}
defined() {
  sed -n "s/^#define $2 \"\{0,1\}\([^\"]*\)\"\{0,1\}\$/\1/p" "$1"
}

same "QL_FORK_HEX_VERSION" "$(defined ql/version.hpp QL_FORK_HEX_VERSION)" "$hex"
same "NEWS' section" \
  "$(awk -v v="$version" 'prev == v && /^-+$/ { print v; exit } { prev = $0 }' NEWS 2> /dev/null)" "$version"

# CMake: what an installed library says of itself.  Warnings are errors, as in CI's release job,
# whose objects the compile cache can then give
installed=$work/installed
run cmake --preset linux-gcc-ninja-release -DCMAKE_INSTALL_PREFIX="$installed" \
  -DQL_COMPILE_WARNING_AS_ERROR=ON -DQL_BUILD_TEST_SUITE=OFF -DQL_BUILD_EXAMPLES=OFF
run cmake --build "$build" -j "$jobs"
run cmake --install "$build"
same "CMake's ql/version.hpp" "$(defined "$installed/include/ql/version.hpp" QL_VERSION)" "$version"
same "CMake's quantlib-config" "$("$installed/bin/quantlib-config" --version)" "$version"
same "CMake's quantlib.pc" \
  "$(find "$installed" -name quantlib.pc -exec sed -n 's/^Version: //p' {} +)" "$version"
same "CMake's package version" \
  "$(find "$installed" -name QuantLibConfigVersion.cmake -exec sed -n 's/^set(PACKAGE_VERSION "\(.*\)")$/\1/p' {} +)" \
  "$version"
same "CMake's library, $library.so.$version" \
  "$(soname "$(find "$installed" -type f -name "$library.so.$version")")" "$library.so.$major"

# autotools: its version, and the name that libtool gives a library under the library's own flags
run ./autogen.sh
run ./configure --disable-static
same "configure's quantlib-config" "$(sh ./quantlib-config --version)" "$version"
same "configure's quantlib.pc" "$(sed -n 's/^Version: //p' quantlib.pc)" "$version"
# shellcheck disable=SC2016  # make expands it
printf 'print-flags:\n\t@echo $(%s_la_LDFLAGS)\n' "${library//-/_}" > "$work/flags.mk"
read -ra flags < <(make -s --no-print-directory -C ql -f Makefile -f "$work/flags.mk" print-flags)
echo 'int nothing;' > "$work/nothing.cpp"
run ./libtool --tag=CXX --mode=compile "${CXX:-g++}" -c "$work/nothing.cpp" -o "$work/nothing.lo"
run ./libtool --tag=CXX --mode=link "${CXX:-g++}" "${flags[@]}" -rpath /usr/local/lib \
  -o "$work/$library.la" "$work/nothing.lo"
same "libtool's library, $library.so.$version" \
  "$(soname "$work/.libs/$library.so.$version")" "$library.so.$major"

echo "(installed under $work)"
if [ "$failed" -ne 0 ]; then
  echo "This tree can't be released as $tag."
  exit 1
fi
echo "This tree can be released as $tag."
