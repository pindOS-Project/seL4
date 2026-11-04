/*
 * Ferrix POSIX syscall smoke test.
 *
 * Validates seL4_TCBFlag_posixSyscalls: every system call issued by the child
 * thread must arrive at the root task as an seL4_Fault_UnknownSyscall fault,
 * including numbers that seL4 itself would otherwise dispatch.
 *
 * The root task acts as the userspace POSIX personality. It receives the fault,
 * checks the ABI-native syscall number and arguments, then replies with the
 * register set that resumes the child (rax = result, rip = fault_ip + 2).
 * Replying with registers is the portable way to return from a fault: it also
 * returns a scheduling context that the kernel may have donated to the fault
 * handler in the MCS configuration.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <sel4/sel4.h>
#include <sel4/bootinfo.h>
#include <sel4/constants.h>

#include <stdint.h>
#include <stdio.h>

#ifndef CONFIG_ARCH_X86_64
#error "ferrix-posix smoke test currently implements the x86_64 syscall ABI only"
#endif

/* seL4's x86_64 ABI takes the syscall number from rdx, while the SysV/POSIX
 * ABI uses rax. The kernel's POSIX mode reads rax, so the child only has to
 * set rax and the argument registers. */
#define FIRST_SYSCALL  0x1000
#define SECOND_SYSCALL (-3) /* SysSend: must be diverted, not executed */

/* The x86_64 syscall instruction is two bytes (0f 05). */
#define SYSCALL_INSN_SIZE 2

/* Reply message length for an UnknownSyscall fault reply on x86_64.
 *
 * The fault message carries 19 MRs (0 = RAX .. 17 = FLAGS, 18 = Syscall).
 * handleFaultReply() copies back exactly n_syscallMessage = 18 registers
 * (MRs 0..17) via copyMRsFaultReply(MessageID_Syscall, ...).  Sending 18 MRs
 * in the reply (i.e. length == seL4_UnknownSyscall_Syscall) is therefore the
 * right number: it covers every GPR the kernel will restore and excludes the
 * read-only Syscall MR (index 18). */
#define SYSCALL_MESSAGE_LEN seL4_UnknownSyscall_Syscall

static char child_stack[4096] __attribute__((aligned(16)));

static inline long ferrix_syscall3(long nr, long arg0, long arg1)
{
    register long rax asm("rax") = nr;
    register long rdi asm("rdi") = arg0;
    register long rsi asm("rsi") = arg1;

    asm volatile("syscall"
                 : "+a"(rax)
                 : "D"(rdi), "S"(rsi)
                 : "rcx", "r11", "memory");

    return rax;
}

static void child_entry(void)
{
    long result = ferrix_syscall3(FIRST_SYSCALL, 0x1111, 0x2222);
    if (result != 42) {
        for (;;) {
        }
    }

    /* This is an seL4 syscall number. With the POSIX flag set it must still be
     * delivered to the personality instead of being executed by the kernel. */
    (void)ferrix_syscall3(SECOND_SYSCALL, 0x3333, 0x4444);

    for (;;) {
    }
}

/* Allocate capabilities from the bootinfo "empty" slot region so that the test
 * does not depend on hard-coded slot numbers or on the root CNode size. */
static seL4_CPtr next_slot(seL4_BootInfo *bi)
{
    static seL4_Word offset;
    return bi->empty.start + offset++;
}

static seL4_CPtr retype_object(seL4_Word type, seL4_Word size_bits)
{
    seL4_BootInfo *bi = seL4_GetBootInfo();
    seL4_Word count = bi->untyped.end - bi->untyped.start;
    seL4_CPtr slot = next_slot(bi);

    for (seL4_Word i = 0; i < count; i++) {
        if (bi->untypedList[i].isDevice) {
            continue;
        }
        if (bi->untypedList[i].sizeBits < size_bits) {
            continue;
        }

        seL4_CPtr untyped = bi->untyped.start + i;
        /* node_depth == 0 means "the destination CNode is the root CNode
         * itself"; node_offset is then the slot within that CNode. */
        seL4_Error err = seL4_Untyped_Retype(untyped, type, size_bits,
                                             seL4_CapInitThreadCNode, 0, 0,
                                             slot, 1);
        if (err == seL4_NoError) {
            return slot;
        }
    }

    return seL4_CapNull;
}

static int fail(const char *what, seL4_Error err)
{
    printf("FERRIX POSIX SMOKE: FAIL: %s (%d)\n", what, (int)err);
    return 1;
}

static int check_fault(int index, seL4_MessageInfo_t info)
{
    static const seL4_Word expected_nr[2] = { FIRST_SYSCALL, (seL4_Word)SECOND_SYSCALL };
    static const seL4_Word expected_arg0[2] = { 0x1111, 0x3333 };
    static const seL4_Word expected_arg1[2] = { 0x2222, 0x4444 };

    if (seL4_MessageInfo_get_label(info) != seL4_Fault_UnknownSyscall) {
        printf("FERRIX POSIX SMOKE: FAIL: unexpected fault label %lu\n",
               (unsigned long)seL4_MessageInfo_get_label(info));
        return 1;
    }

    seL4_Word nr = seL4_GetMR(seL4_UnknownSyscall_Syscall);
    seL4_Word arg0 = seL4_GetMR(seL4_UnknownSyscall_RDI);
    seL4_Word arg1 = seL4_GetMR(seL4_UnknownSyscall_RSI);

    printf("FERRIX POSIX SMOKE: syscall %d nr=0x%lx arg0=0x%lx arg1=0x%lx\n",
           index, (unsigned long)nr, (unsigned long)arg0, (unsigned long)arg1);

    if (nr != expected_nr[index] || arg0 != expected_arg0[index] || arg1 != expected_arg1[index]) {
        printf("FERRIX POSIX SMOKE: FAIL: wrong syscall payload\n");
        return 1;
    }

    return 0;
}

/* Prepare the fault reply so that the child resumes after the syscall with
 * `result` in rax. The fault message already contains the complete register
 * set in MRs 0..17, so only rax and FaultIP have to be overwritten. */
static seL4_MessageInfo_t build_reply(seL4_Word result)
{
    seL4_Word fault_ip = seL4_GetMR(seL4_UnknownSyscall_FaultIP);

    seL4_SetMR(seL4_UnknownSyscall_RAX, result);
    seL4_SetMR(seL4_UnknownSyscall_FaultIP, fault_ip + SYSCALL_INSN_SIZE);

    return seL4_MessageInfo_new(0, 0, 0, SYSCALL_MESSAGE_LEN);
}

int main(void)
{
    seL4_BootInfo *bi = seL4_GetBootInfo();
    seL4_Error err;

    printf("FERRIX POSIX SMOKE: starting\n");

    seL4_CPtr ep = retype_object(seL4_EndpointObject, seL4_EndpointBits);
    if (ep == seL4_CapNull) {
        return fail("endpoint retype", seL4_NotEnoughMemory);
    }

    seL4_CPtr tcb = retype_object(seL4_TCBObject, seL4_TCBBits);
    if (tcb == seL4_CapNull) {
        return fail("tcb retype", seL4_NotEnoughMemory);
    }

#ifdef CONFIG_KERNEL_MCS
    seL4_CPtr sc = retype_object(seL4_SchedContextObject, seL4_MinSchedContextBits);
    if (sc == seL4_CapNull) {
        return fail("sched context retype", seL4_NotEnoughMemory);
    }

    seL4_CPtr reply_obj = retype_object(seL4_ReplyObject, seL4_ReplyBits);
    if (reply_obj == seL4_CapNull) {
        return fail("reply object retype", seL4_NotEnoughMemory);
    }

    err = seL4_TCB_Configure(tcb, seL4_CapInitThreadCNode, 0,
                             seL4_CapInitThreadVSpace, 0,
                             (seL4_Word)seL4_GetIPCBuffer(),
                             seL4_CapInitThreadIPCBuffer);
    if (err != seL4_NoError) {
        return fail("TCB_Configure", err);
    }

    err = seL4_SchedControl_Configure(bi->schedcontrol.start, sc, 1000, 1000, 0, 0);
    if (err != seL4_NoError) {
        return fail("SchedControl_Configure", err);
    }

    err = seL4_TCB_SetSchedParams(tcb, seL4_CapInitThreadTCB, 0, 0, sc, ep);
    if (err != seL4_NoError) {
        return fail("TCB_SetSchedParams", err);
    }
#else
    err = seL4_TCB_Configure(tcb, ep, seL4_CapInitThreadCNode, 0,
                             seL4_CapInitThreadVSpace, 0,
                             (seL4_Word)seL4_GetIPCBuffer(),
                             seL4_CapInitThreadIPCBuffer);
    if (err != seL4_NoError) {
        return fail("TCB_Configure", err);
    }

    err = seL4_TCB_SetPriority(tcb, seL4_CapInitThreadTCB, 0);
    if (err != seL4_NoError) {
        return fail("TCB_SetPriority", err);
    }
#endif

    /* SetFlags returns a result structure because it also reports the
     * resulting flag value in the first message register. */
    seL4_TCB_SetFlags_t flags = seL4_TCB_SetFlags(tcb, seL4_TCBFlag_NoFlag,
                                                  seL4_TCBFlag_posixSyscalls);
    if (flags.error != seL4_NoError) {
        return fail("TCB_SetFlags", flags.error);
    }
    if (flags.flags != seL4_TCBFlag_posixSyscalls) {
        return fail("TCB_SetFlags did not stick", (seL4_Error)flags.flags);
    }

    seL4_UserContext regs = {0};
    regs.rip = (seL4_Word)child_entry;
    regs.rsp = (seL4_Word)(child_stack + sizeof(child_stack) - 16);
    regs.rflags = 0x202;

    err = seL4_TCB_WriteRegisters(tcb, true, 0,
                                  sizeof(regs) / sizeof(seL4_Word), &regs);
    if (err != seL4_NoError) {
        return fail("TCB_WriteRegisters(start)", err);
    }

    static const seL4_Word result[2] = { 42, 0 };

#ifdef CONFIG_KERNEL_MCS
    seL4_Word badge = 0;
    seL4_MessageInfo_t info = seL4_Recv(ep, &badge, reply_obj);
    if (check_fault(0, info)) {
        return 1;
    }

    /* Reply to the first fault and wait for the second one in a single
     * invocation. Reusing the reply object for the next call is the intended
     * MCS pattern. */
    info = seL4_ReplyRecv(ep, build_reply(result[0]), &badge, reply_obj);
    if (check_fault(1, info)) {
        return 1;
    }

    printf("FERRIX POSIX SMOKE: PASS\n");
#else
    for (int i = 0; i < 2; i++) {
        seL4_Word badge = 0;
        seL4_MessageInfo_t info = seL4_Recv(ep, &badge);
        if (check_fault(i, info)) {
            return 1;
        }

        seL4_Reply(build_reply(result[i]));
    }

    printf("FERRIX POSIX SMOKE: PASS\n");
#endif

    return 0;
}
