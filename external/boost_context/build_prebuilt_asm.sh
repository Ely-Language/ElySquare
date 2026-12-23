#!/usr/bin/env bash
set -euo pipefail

CLANG="${CLANG:-clang}"
ROOT="$(cd "$(dirname "$0")" && pwd)"
OUT="${1:-$ROOT/prebuilt}"
ASM="$ROOT/src/asm"

build_target() {
    local triple="$1"
    shift
    local dir="$OUT/$triple"
    mkdir -p "$dir"
    while [ "$#" -gt 0 ]; do
        local src="$1"
        local obj="$2"
        shift 2
        "$CLANG" -c -target "$triple" "$ASM/$src" -o "$dir/$obj"
        echo "assembled $triple: $obj"
    done
}

build_target x86_64-w64-windows-gnu \
    jump_x86_64_ms_pe_clang_gas.S jump_fcontext.o \
    make_x86_64_ms_pe_clang_gas.S make_fcontext.o \
    ontop_x86_64_ms_pe_clang_gas.S ontop_fcontext.o

build_target aarch64-w64-windows-gnu \
    jump_arm64_aapcs_pe_armclang.S jump_fcontext.o \
    make_arm64_aapcs_pe_armclang.S make_fcontext.o \
    ontop_arm64_aapcs_pe_armclang.S ontop_fcontext.o

build_target x86_64-unknown-linux-musl \
    jump_x86_64_sysv_elf_gas.S jump_fcontext.o \
    make_x86_64_sysv_elf_gas.S make_fcontext.o \
    ontop_x86_64_sysv_elf_gas.S ontop_fcontext.o

build_target aarch64-unknown-linux-musl \
    jump_arm64_aapcs_elf_gas.S jump_fcontext.o \
    make_arm64_aapcs_elf_gas.S make_fcontext.o \
    ontop_arm64_aapcs_elf_gas.S ontop_fcontext.o
