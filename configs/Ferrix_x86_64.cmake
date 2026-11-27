#!/usr/bin/env -S cmake -P
#
# Ferrix x86_64 — release configuration (K1)
#
# Target: x86_64 / pc99 / QEMU and real hardware
#
# Key decisions vs upstream X64_verified.cmake:
#   - MCS ON:  scheduling contexts enable the POSIX fault-reply mechanism
#              (sendFaultIPC donates SC to handler; non-MCS restart() is broken)
#   - SMP ON:  up to 4 cores; KernelEnableSMPSupport derives from MaxNumNodes>1
#   - FPU:     XSAVE (variable-size region, required for AVX / FreeBSD libc)
#   - Fastpath ON: IPC fastpath for seL4 native threads
#   - Printing OFF: kernel serial output disabled in release; use burmalda write()
#   - VerificationBuild OFF: we need MCS + SMP which are not verified
#   - FSGSBase inst: use RDFSBASE/WRFSBASE instructions (Ivy Bridge+)
#   - Microarch generic: compatible with QEMU and most x86_64 hosts
#
# SPDX-License-Identifier: BSD-2-Clause
#

# Allow direct cmake -P invocation to build kernel.elf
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
# MCS — required for the POSIX fault-reply path
# -------------------------------------------------------------------------
set(KernelIsMCS           ON       CACHE BOOL   "")

# MCS static max period: 1 hour (same as AARCH64_MCS_verified)
set(KernelStaticMaxPeriodUs "(60 * 60 * MS_IN_S * US_IN_MS)" CACHE STRING "")

# -------------------------------------------------------------------------
# SMP
# -------------------------------------------------------------------------
set(KernelMaxNumNodes     "4"      CACHE STRING "")

# -------------------------------------------------------------------------
# IPC fastpath
# -------------------------------------------------------------------------
set(KernelFastpath        ON       CACHE BOOL   "")

# -------------------------------------------------------------------------
# FPU — XSAVE for full AVX / FreeBSD libc compatibility
# -------------------------------------------------------------------------
set(KernelFPU             "XSAVE"  CACHE STRING "")

# -------------------------------------------------------------------------
# x86-specific
# -------------------------------------------------------------------------
set(KernelX86MicroArch    "generic" CACHE STRING "")  # QEMU-compatible
set(KernelFSGSBase        "inst"    CACHE STRING "")  # RDFSBASE/WRFSBASE

# -------------------------------------------------------------------------
# Build type — not a verification build; we have MCS + SMP
# -------------------------------------------------------------------------
set(KernelVerificationBuild OFF     CACHE BOOL   "")
set(KernelDebugBuild        OFF     CACHE BOOL   "")
set(KernelPrinting          OFF     CACHE BOOL   "")

# -------------------------------------------------------------------------
# Sizing — generous CNode for a real OS workload
# -------------------------------------------------------------------------
set(KernelRootCNodeSizeBits        "12" CACHE STRING "")
set(KernelMaxNumBootinfoUntypedCaps "200" CACHE STRING "")
set(KernelRetypeFanOutLimit         "256" CACHE STRING "")

# -------------------------------------------------------------------------
# Scheduler / domains
# -------------------------------------------------------------------------
set(KernelNumDomains      "1"       CACHE STRING "")  # single domain for now
set(KernelOptimisation    "-O2"     CACHE STRING "")

# -------------------------------------------------------------------------
# Benchmarks / dangerous options — all off in release
# -------------------------------------------------------------------------
set(KernelBenchmarks              "none" CACHE STRING "")
set(KernelDangerousCodeInjection  OFF    CACHE BOOL   "")


# -------------------------------------------------------------------------
# VGA framebuffer (GRUB multiboot1 VBE -> bootinfo -> burmalda console)
# -------------------------------------------------------------------------
set(KernelMultibootGFXMode   "linear" CACHE STRING "")
set(KernelMultibootGFXWidth  "1024"  CACHE STRING "")
set(KernelMultibootGFXHeight "768"   CACHE STRING "")
set(KernelMultibootGFXDepth  "32"    CACHE STRING "")
