#!/usr/bin/env bash
#
# mayhem/build.sh — builds switchfin's fuzz harnesses and the known-answer oracle.
#
# switchfin is a GUI app (borealis + mpv + libcurl) with no library target, so this compiles just the
# sources the harnesses reach: the remote directory clients (app/src/client/{client,webdav,apache,local}.cpp),
# the theme loader (app/src/utils/theme_file.cpp), the vendored lunasvg/plutovg, tinyxml2, fmt, nanovg
# and the borealis logger. The libcurl transport (app/src/api/http.cpp) is replaced by a mock
# (mayhem/harnesses/http_mock.cpp) that returns the fuzz input as the server response.
# Objects go to mayhem/out/ (gitignored); binaries to /mayhem/<target>(-standalone).
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
for d in library/borealis/library library/lunasvg/source; do
  [ -d "$d" ] || { echo "missing submodule $d (check out with submodules)" >&2; exit 1; }
done

B=library/borealis/library
INC=(-Iapp/include -I$B/include -I$B/include/borealis/extern -I$B/lib/extern/fmt/include
     -I$B/include/borealis/extern/nanovg -I$B/include/borealis/extern/tinyxml2 -I$B/lib/extern/yoga/src -I$B/lib/extern/tweeny/include
     -Ilibrary/lunasvg/include -Ilibrary/lunasvg/plutovg/include -Ilibrary/lunasvg/source
     -Ilibrary/lunasvg/plutovg/source -I/usr/include/x86_64-linux-gnu)
DEFS=(-D__LINUX__ -DBRLS_RESOURCES=\"/nonexistent/resources/\" -DLUNASVG_BUILD -DLUNASVG_BUILD_STATIC
      -DLUNASVG_DISABLE_LOAD_SYSTEM_FONTS -DPLUTOVG_BUILD -DPLUTOVG_BUILD_STATIC
      -DPLUTOVG_DISABLE_FONT_FACE_CACHE_LOAD)

LIB_SRCS=(
  app/src/client/client.cpp app/src/client/webdav.cpp app/src/client/apache.cpp app/src/client/local.cpp
  app/src/utils/theme_file.cpp
  $B/lib/core/logger.cpp
  $B/lib/extern/tinyxml2/tinyxml2.cpp
  $B/lib/extern/fmt/src/format.cc $B/lib/extern/fmt/src/os.cc
  $B/lib/extern/nanovg/nanovg.c
  library/lunasvg/source/*.cpp
  library/lunasvg/plutovg/source/*.c
  mayhem/harnesses/http_mock.cpp mayhem/harnesses/support.cpp
)

# compile_all <outdir> <cflags...>: one object per source, in parallel.
compile_all() {
  local out="$1"; shift
  mkdir -p "$out"
  printf '%s\n' "${LIB_SRCS[@]}" | OUT="$out" FLAGS="$*" INCS="${INC[*]}" DEFS_="${DEFS[*]}" \
    xargs -P "$MAYHEM_JOBS" -I{} bash -c '
      src="{}"; obj="$OUT/$(echo "$src" | tr / _).o"
      case "$src" in
        *.c) $CC -std=gnu11 $FLAGS $INCS $DEFS_ -c "$src" -o "$obj" ;;
        *)   $CXX -std=c++17 $FLAGS $INCS $DEFS_ -c "$src" -o "$obj" ;;
      esac' 
}

TARGETS=(fuzz_webdav_list fuzz_apache_list fuzz_jellyfin_json fuzz_theme_load fuzz_lunasvg)

# 1) The project sources + harnesses, instrumented (ASan+UBSan, DWARF 3), each harness linked twice:
#    libFuzzer binary and run-once standalone reproducer.
FUZZ_OUT=mayhem/out/fuzz
FUZZ_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link"
compile_all "$FUZZ_OUT/lib" $FUZZ_FLAGS
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$FUZZ_OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FUZZ_OUT/standalone_main.o"
for t in "${TARGETS[@]}"; do
  $CXX -std=c++17 $FUZZ_FLAGS "${INC[@]}" "${DEFS[@]}" -c "mayhem/harnesses/$t.cpp" -o "$FUZZ_OUT/$t.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FUZZ_OUT/$t.o" "$FUZZ_OUT"/lib/*.o \
    "$FUZZ_OUT/lsan_off.o" -lcurl -lpthread -lm -o "/mayhem/$t"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$FUZZ_OUT/$t.o" "$FUZZ_OUT"/lib/*.o "$FUZZ_OUT/lsan_off.o" \
    "$FUZZ_OUT/standalone_main.o" -lcurl -lpthread -lm -o "/mayhem/$t-standalone"
done

# 2) The known-answer oracle (mayhem/tests/oracle.cpp) with normal flags, run by mayhem/test.sh.
TEST_OUT=mayhem/out/test
compile_all "$TEST_OUT" -O1 $COVERAGE_FLAGS
$CXX -std=c++17 -O1 $COVERAGE_FLAGS "${INC[@]}" "${DEFS[@]}" -c mayhem/tests/oracle.cpp -o "$TEST_OUT/oracle_main.o"
$CXX $COVERAGE_FLAGS "$TEST_OUT"/*.o -lcurl -lpthread -lm -o mayhem/out/switchfin_oracle
echo "build.sh: built ${TARGETS[*]} and mayhem/out/switchfin_oracle"
