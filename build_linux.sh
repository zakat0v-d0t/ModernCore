#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

CLANG_CL="${CLANG_CL:-/usr/bin/clang-cl}"
LLD_LINK="${LLD_LINK:-/usr/bin/lld-link}"
if [[ -n "${XWIN_SDK:-}" ]]; then
    SDK_DIR="$XWIN_SDK"
elif [[ -d "${SCRIPT_DIR}/.xwin/sdk" ]]; then
    SDK_DIR="${SCRIPT_DIR}/.xwin/sdk"
elif [[ -d "/home/zakat0v/temp/ModernCore/.xwin/sdk" ]]; then
    SDK_DIR="/home/zakat0v/temp/ModernCore/.xwin/sdk"
else
    SDK_DIR="${SCRIPT_DIR}/.xwin/sdk"
fi
OBJ_DIR="build/obj"
OUT_ASI="build/ModernCore.asi"

if [[ ! -x "$CLANG_CL" ]]; then
    echo "ERROR: clang-cl not found at $CLANG_CL" >&2
    exit 1
fi
if [[ ! -x "$LLD_LINK" ]]; then
    echo "ERROR: lld-link not found at $LLD_LINK" >&2
    exit 1
fi
if [[ ! -d "${SDK_DIR}/crt/include" || ! -d "${SDK_DIR}/sdk/include/um" ]]; then
    echo "ERROR: xwin SDK not found at $SDK_DIR" >&2
    echo "Run: ${SCRIPT_DIR}/.xwin/bin/xwin --accept-license --arch x86 splat --output ${SDK_DIR}" >&2
    exit 1
fi

rm -rf "$OBJ_DIR"
mkdir -p "$OBJ_DIR"

SDK_INC_FLAGS=(
    "/imsvc${SDK_DIR}/crt/include"
    "/imsvc${SDK_DIR}/sdk/include/ucrt"
    "/imsvc${SDK_DIR}/sdk/include/um"
    "/imsvc${SDK_DIR}/sdk/include/shared"
)

SDK_LIB_FLAGS=(
    "/LIBPATH:${SDK_DIR}/crt/lib/x86"
    "/LIBPATH:${SDK_DIR}/sdk/lib/ucrt/x86"
    "/LIBPATH:${SDK_DIR}/sdk/lib/um/x86"
)

PRECOMP_FLAGS=()
if [[ -f "tools/gen_shaders.cpp" ]] && command -v wine >/dev/null 2>&1; then
    echo "[1/3] Building and running tools/gen_shaders.cpp under Wine..."
    D3DCOMPILER_DLL=""
    for candidate in \
        "${MC_D3DCOMPILER_DLL:-}" \
        "/home/zakat0v/Storage/Arizona/PortProton/data/prefixes/ARIZONA_GAMES_LAUNCHER/drive_c/users/steamuser/AppData/Local/Programs/Arizona Games Launcher/bin/arizona/cef/d3dcompiler_47.dll" \
        "/home/zakat0v/Storage/Arizona/PortProton/data/tmp/plugins_v20/d3d_extras/x32/d3dcompiler_47.dll"; do
        if [[ -n "$candidate" && -f "$candidate" ]]; then
            D3DCOMPILER_DLL="$candidate"
            break
        fi
    done

    if "$CLANG_CL" -m32 --target=i686-pc-windows-msvc /nologo /c /O2 /MT /EHsc /std:c++20 /utf-8 /DNOMINMAX \
        "${SDK_INC_FLAGS[@]}" /Fo"build/gen_shaders.obj" "tools/gen_shaders.cpp" && \
       "$LLD_LINK" /NOLOGO /MACHINE:X86 /OPT:REF /OPT:ICF /OUT:"build/gen_shaders.exe" \
        "${SDK_LIB_FLAGS[@]}" "build/gen_shaders.obj" d3dcompiler.lib && \
       [[ -n "$D3DCOMPILER_DLL" ]] && \
       cp -f "$D3DCOMPILER_DLL" "build/d3dcompiler_47.dll" && \
       WINEDEBUG=-all WINEDLLOVERRIDES="d3dcompiler_47=n" wine "build/gen_shaders.exe" "build/precompiled_shaders.h" && \
       [[ -s "build/precompiled_shaders.h" ]]; then
        PRECOMP_FLAGS=("/DMC_HAS_PRECOMPILED_SHADERS" "/Ibuild")
        echo "      Generated build/precompiled_shaders.h (using ${D3DCOMPILER_DLL})"
    else
        echo "WARN: gen_shaders under Wine failed; continuing without MC_HAS_PRECOMPILED_SHADERS" >&2
        rm -f "build/precompiled_shaders.h"
    fi
fi

SRCS=(
    src/main.cpp
    src/core/*.cpp
    src/input/*.cpp
    src/sim/*.cpp
    src/gfx/*.cpp
    src/retained/*.cpp
    src/ui/*.cpp
)

JOBS="$(nproc)"
echo "[2/3] Compiling ${#SRCS[@]} translation units with clang-cl (-P${JOBS})..."

COMMON_CFLAGS=(
    -m32 --target=i686-pc-windows-msvc
    /nologo /c
    /O2 /arch:SSE2 /MT /GR- /EHs-c-
    /W4 /WX
    /std:c++20 /utf-8
    /DNDEBUG /DNOMINMAX
    -Wno-c++11-narrowing
    -Wno-missing-field-initializers
    -Wno-unused-const-variable
    -Wno-unused-but-set-variable
    -Wno-unused-but-set-global
    -Wno-unused-private-field
    -Wno-unused-function
    -Wno-unused-parameter
    -Wno-ignored-pragmas
    -Wno-cast-function-type-mismatch
    -Wno-unsequenced
    "${SDK_INC_FLAGS[@]}"
    /Isrc
)
if [[ ${#PRECOMP_FLAGS[@]} -gt 0 ]]; then
    COMMON_CFLAGS+=("${PRECOMP_FLAGS[@]}")
fi
if [[ -n "${MC_EXTRA_CFLAGS:-}" ]]; then
    # shellcheck disable=SC2206
    COMMON_CFLAGS+=(${MC_EXTRA_CFLAGS})
fi

export CLANG_CL OBJ_DIR
export COMMON_CFLAGS_STR
COMMON_CFLAGS_STR="$(printf '%s\0' "${COMMON_CFLAGS[@]}" | base64 -w0)"

compile_one() {
    local src="$1"
    local base="${src//\//__}"
    local obj="${OBJ_DIR}/${base%.cpp}.obj"
    local flags=()
    while IFS= read -r -d '' f; do
        flags+=("$f")
    done < <(printf '%s' "$COMMON_CFLAGS_STR" | base64 -d)
    "$CLANG_CL" "${flags[@]}" "/Fo${obj}" "$src"
}
export -f compile_one

printf '%s\0' "${SRCS[@]}" | xargs -0 -P"$JOBS" -n1 bash -c 'compile_one "$1"' _

echo "[3/3] Linking ${OUT_ASI} with lld-link..."
"$LLD_LINK" /NOLOGO /DLL /MACHINE:X86 /OPT:REF /OPT:ICF /INCREMENTAL:NO /OUT:"${OUT_ASI}" \
    "${SDK_LIB_FLAGS[@]}" \
    "${OBJ_DIR}"/*.obj \
    /DELAYLOAD:dxgi.dll /DELAYLOAD:d3d11.dll /DELAYLOAD:D3DCOMPILER_47.dll \
    delayimp.lib user32.lib gdi32.lib kernel32.lib advapi32.lib shell32.lib psapi.lib winmm.lib \
    dxgi.lib d3d11.lib dxguid.lib d3dcompiler.lib

echo "OK: ${OUT_ASI} ($(stat -c%s "${OUT_ASI}") bytes)"
