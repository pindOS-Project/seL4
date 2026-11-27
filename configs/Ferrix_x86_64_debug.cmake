#!/usr/bin/env -S cmake -P
#
# Ferrix x86_64 — debug / development configuration (K1)
#
# Inherits all settings from Ferrix_x86_64.cmake and adds:
#   - KernelDebugBuild ON  — assertions, debug symbols
#   - KernelPrinting ON    — kernel serial output (printf, userError)
#   - KernelBenchmarks track_kernel_entries — entry tracing for K2 validation
#   - KernelHardwareDebugAPI ON — hardware breakpoints / watchpoints
#   - SMP reduced to 1 node — easier to debug single-threaded
#   - Optimisation -O1     — keep debug symbols readable
#
# SPDX-License-Identifier: BSD-2-Clause
#

include(${CMAKE_CURRENT_LIST_DIR}/../tools/helpers.cmake OPTIONAL)
if(COMMAND cmake_script_build_kernel)
    cmake_script_build_kernel(..)
endif()

# -------------------------------------------------------------------------
# Platform / arch (same as release)
# -------------------------------------------------------------------------
set(KernelPlatform        "pc99"   CACHE STRING "")
set(KernelSel4Arch        "x86_64" CACHE STRING "")

# -------------------------------------------------------------------------
# MCS (same as release)
# -------------------------------------------------------------------------
set(KernelIsMCS           ON       CACHE BOOL   "")
set(KernelStaticMaxPeriodUs "(60 * 60 * MS_IN_S * US_IN_MS)" CACHE STRING "")

# -------------------------------------------------------------------------
# SMP — single node for easier debugging
# -------------------------------------------------------------------------
set(KernelMaxNumNodes     "1"      CACHE STRING "")

# -------------------------------------------------------------------------
# IPC fastpath
# -------------------------------------------------------------------------
set(KernelFastpath        ON       CACHE BOOL   "")

# -------------------------------------------------------------------------
# FPU
# -------------------------------------------------------------------------
set(KernelFPU             "XSAVE"  CACHE STRING "")

# -------------------------------------------------------------------------
# x86-specific
# -------------------------------------------------------------------------
set(KernelX86MicroArch    "generic" CACHE STRING "")
set(KernelFSGSBase        "inst"    CACHE STRING "")

# -------------------------------------------------------------------------
# Debug build — full output + assertions
# -------------------------------------------------------------------------
set(KernelVerificationBuild OFF     CACHE BOOL   "")
set(KernelDebugBuild        ON      CACHE BOOL   "")
set(KernelPrinting          ON      CACHE BOOL   "")

# Track kernel entries: lets us verify that POSIX syscalls hit
# Entry_UnknownSyscall in TRACK_KERNEL_ENTRIES builds (K2 test aid)
set(KernelBenchmarks "track_kernel_entries" CACHE STRING "")

# Hardware debug API: breakpoints and watchpoints via ptrace-like interface
set(KernelHardwareDebugAPI ON CACHE BOOL "")

# -------------------------------------------------------------------------
# Sizing (same as release but smaller CNode for fast boot in QEMU)
# -------------------------------------------------------------------------
set(KernelRootCNodeSizeBits         "12"  CACHE STRING "")
set(KernelMaxNumBootinfoUntypedCaps "200" CACHE STRING "")
set(KernelRetypeFanOutLimit         "256" CACHE STRING "")

# -------------------------------------------------------------------------
# Scheduler / domains
# -------------------------------------------------------------------------
set(KernelNumDomains      "1"   CACHE STRING "")
set(KernelOptimisation    "-O1" CACHE STRING "")

# -------------------------------------------------------------------------
# Dangerous options — still off even in debug
# -------------------------------------------------------------------------
set(KernelDangerousCodeInjection OFF CACHE BOOL "")


# -------------------------------------------------------------------------
# VGA framebuffer (GRUB multiboot1 VBE -> bootinfo -> burmalda console)
# -------------------------------------------------------------------------
set(KernelMultibootGFXMode   "linear" CACHE STRING "")
set(KernelMultibootGFXWidth  "1024"  CACHE STRING "")
set(KernelMultibootGFXHeight "768"   CACHE STRING "")
set(KernelMultibootGFXDepth  "32"    CACHE STRING "")
