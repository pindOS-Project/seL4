#!/usr/bin/env -S cmake -P
#
# Ferrix x86_64 — QEMU smoke-test configuration (K1)
#
# Stripped-down config for rapid iteration in QEMU:
#   - MCS OFF  — simpler scheduling, matches non-MCS smoke test path
#   - SMP OFF  — single core, deterministic
#   - Printing ON  — see kernel output immediately
#   - Debug ON — assertions catch regressions early
#   - CNode smaller — boots faster
#
# Use this config to verify K2 smoke test first, then switch to
# Ferrix_x86_64_debug.cmake for MCS path testing.
#
# cmake -G Ninja \
#   -C ../seL4/configs/Ferrix_x86_64_qemu.cmake \
#   -DCMAKE_TOOLCHAIN_FILE=../seL4_tools/gcc-11.cmake \
#   ..
#
# SPDX-License-Identifier: BSD-2-Clause
#

include(${CMAKE_CURRENT_LIST_DIR}/../tools/helpers.cmake OPTIONAL)
if(COMMAND cmake_script_build_kernel)
    cmake_script_build_kernel(..)
endif()

# -------------------------------------------------------------------------
# Platform / arch
# -------------------------------------------------------------------------
set(KernelPlatform        "pc99"   CACHE STRING "")
set(KernelSel4Arch        "x86_64" CACHE STRING "")

# -------------------------------------------------------------------------
# MCS OFF — start simple, matches ferrix-posix non-MCS smoke path
# -------------------------------------------------------------------------
set(KernelIsMCS           OFF      CACHE BOOL   "")

# -------------------------------------------------------------------------
# Single core
# -------------------------------------------------------------------------
set(KernelMaxNumNodes     "1"      CACHE STRING "")

# -------------------------------------------------------------------------
# Fastpath ON — keep the fastpath divert path exercised
# -------------------------------------------------------------------------
set(KernelFastpath        ON       CACHE BOOL   "")

# -------------------------------------------------------------------------
# FPU — FXSAVE is simpler for QEMU (no XSAVE emulation quirks)
# -------------------------------------------------------------------------
set(KernelFPU             "FXSAVE" CACHE STRING "")

# -------------------------------------------------------------------------
# x86-specific
# -------------------------------------------------------------------------
set(KernelX86MicroArch    "generic" CACHE STRING "")
set(KernelSupportPCID     OFF       CACHE BOOL   "")
set(KernelFSGSBase        "inst"    CACHE STRING "")

# -------------------------------------------------------------------------
# Debug + printing — maximum visibility during bringup
# -------------------------------------------------------------------------
set(KernelVerificationBuild OFF     CACHE BOOL   "")
set(KernelDebugBuild        ON      CACHE BOOL   "")
set(KernelPrinting          ON      CACHE BOOL   "")
set(KernelBenchmarks        "none"  CACHE STRING "")

# -------------------------------------------------------------------------
# Sizing — small for fast QEMU boot
# -------------------------------------------------------------------------
set(KernelRootCNodeSizeBits         "12"  CACHE STRING "")
set(KernelMaxNumBootinfoUntypedCaps "50"  CACHE STRING "")
set(KernelRetypeFanOutLimit         "256" CACHE STRING "")

# -------------------------------------------------------------------------
# Scheduler / domains
# -------------------------------------------------------------------------
set(KernelNumDomains      "1"   CACHE STRING "")
set(KernelOptimisation    "-O1" CACHE STRING "")

set(KernelDangerousCodeInjection OFF CACHE BOOL "")


# -------------------------------------------------------------------------
# VGA framebuffer (GRUB multiboot1 VBE -> bootinfo -> burmalda console)
# -------------------------------------------------------------------------
set(KernelMultibootGFXMode   "linear" CACHE STRING "")
set(KernelMultibootGFXWidth  "1024"  CACHE STRING "")
set(KernelMultibootGFXHeight "768"   CACHE STRING "")
set(KernelMultibootGFXDepth  "32"    CACHE STRING "")
