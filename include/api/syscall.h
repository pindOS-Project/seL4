/*
 * Copyright 2014, General Dynamics C4 Systems
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#pragma once

#include <config.h> // for arch/api/syscall.h
#include <machine.h>
#include <api/failures.h>
#include <model/statedata.h>
#include <kernel/vspace.h>
#include <arch/api/syscall.h>
#include <api/debug.h>

#define TIME_ARG_SIZE (sizeof(ticks_t) / sizeof(word_t))

#ifdef CONFIG_KERNEL_MCS
#define MCS_DO_IF_BUDGET(_block) \
    updateTimestamp(); \
    if (likely(checkBudgetRestart())) { \
        _block \
    }
#else
#define MCS_DO_IF_BUDGET(_block) \
    { \
        _block \
    }
#endif

exception_t handleSyscall(syscall_t syscall);
exception_t handleInterruptEntry(void);
exception_t handleUnknownSyscall(word_t w);
/* Deliver a foreign (POSIX) system call to the current thread's fault
 * endpoint. `syscallNumber` is the ABI-native syscall number and is placed in
 * the fault message, so the userspace personality can decode it directly. */
exception_t handlePosixSyscall(word_t syscallNumber);
exception_t handleUserLevelFault(word_t w_a, word_t w_b);
exception_t handleVMFaultEvent(vm_fault_type_t vm_faultType);

/* Return the syscall number as encoded by the ABI that the thread is using.
 *
 * seL4 and the foreign ABI do not always agree on the syscall number register:
 * on x86_64 seL4 uses rdx while the SysV ABI uses rax, and on AArch64 seL4
 * uses x7 while the platform ABI uses x8. The other architectures happen to
 * agree, but reading the ABI register directly keeps this uniform and avoids
 * depending on what the kernel's syscall register happened to contain. */
static inline word_t PURE getPosixSyscallNumber(void)
{
#if defined(CONFIG_ARCH_X86_64)
    return getRegister(NODE_STATE(ksCurThread), RAX);
#elif defined(CONFIG_ARCH_IA32)
    return getRegister(NODE_STATE(ksCurThread), EAX);
#elif defined(CONFIG_ARCH_AARCH64)
    return getRegister(NODE_STATE(ksCurThread), X8);
#elif defined(CONFIG_ARCH_AARCH32) || defined(CONFIG_ARCH_ARM_HYP)
    return getRegister(NODE_STATE(ksCurThread), R7);
#elif defined(CONFIG_ARCH_RISCV32) || defined(CONFIG_ARCH_RISCV64)
    return getRegister(NODE_STATE(ksCurThread), a7);
#else
#error "Unsupported architecture for the POSIX syscall personality"
#endif
}

static inline word_t PURE getSyscallArg(word_t i, word_t *ipc_buffer)
{
    if (i < n_msgRegisters) {
        return getRegister(NODE_STATE(ksCurThread), msgRegisters[i]);
    }

    assert(ipc_buffer != NULL);
    return ipc_buffer[i + 1];
}

extern extra_caps_t current_extra_caps;

