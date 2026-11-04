# Ferrix POSIX syscall smoke test (K2)

This test validates `seL4_TCBFlag_posixSyscalls` — the K2 kernel feature that
routes every system call issued by a flagged thread to its fault endpoint,
regardless of whether the syscall number is a valid seL4 number or not.

**Platform scope:** x86_64 / pc99 / QEMU only.  A compile-time `#error` gate
prevents the test from being built for other architectures; ABI register
conventions differ and each would require its own `ferrix_syscall3` stub.

---

## What is exercised

| Step | Kernel / API surface |
|------|----------------------|
| `seL4_TCB_SetFlags(..., seL4_TCBFlag_posixSyscalls)` | flag storage in `tcb->tcbFlags` |
| `syscall` from child (positive number `0x1000`) | `c_handle_syscall` → `tcbInPosixMode` → `handlePosixSyscall` |
| `syscall` from child (negative number `-3` / `SysSend`) | same path; negative seL4 numbers must **not** execute |
| Fault delivery to root-task endpoint | `seL4_Fault_UnknownSyscall` message, 19 MRs (0–18) |
| Payload verification | `RAX` (syscall nr), `RDI` (arg0), `RSI` (arg1) |
| Fault **reply** restores registers | `handleFaultReply` → `copyMRsFaultReply(MessageID_Syscall, 18)` |
| Child resumes after first syscall | proves `rax = 42` and `rip = FaultIP + 2` worked |
| Child issues second syscall | proves POSIX mode persisted |

---

## Fault-reply mechanism

The root task acts as the userspace POSIX personality.  After receiving a fault
it must reply with a register set that the kernel copies back into the child:

```
seL4_UnknownSyscall fault message (19 MRs, read-only):
  MR  0  RAX       MR  1  RBX       MR  2  RCX       MR  3  RDX
  MR  4  RSI       MR  5  RDI       MR  6  RBP
  MR  7  R8        MR  8  R9        MR  9  R10        MR 10  R11
  MR 11  R12       MR 12  R13       MR 13  R14        MR 14  R15
  MR 15  FaultIP   MR 16  SP        MR 17  FLAGS
  MR 18  Syscall   (read-only context; kernel ignores it in the reply)

Reply message (18 MRs, MRs 0–17 written back):
  Set MR  0  (RAX)     = syscall return value
  Set MR 15  (FaultIP) = FaultIP + 2   (skip the two-byte `syscall` insn)
  Leave all other MRs as received (kernel snapshot of child's registers)
  seL4_MessageInfo_new(label=0, caps=0, extra_caps=0, length=18)
```

`handleFaultReply()` in `src/api/faults.c` calls
`copyMRsFaultReply(sender, receiver, MessageID_Syscall, MIN(length, 18))`.
Sending `length = 18` (= `seL4_UnknownSyscall_Syscall`) is therefore correct:
it covers every GPR the kernel restores and omits the read-only Syscall MR.

> **Why not `seL4_TCB_WriteRegisters` + resume?**
>
> In MCS builds, `sendFaultIPC` donates the faulting thread's scheduling
> context to the fault handler.  After the donation `tcbSchedContext == NULL`
> on the child, so calling `restart()` would immediately yield back without
> resuming it.  The fault-reply path is the correct and portable mechanism: the
> kernel uses the reply to restore registers *and* return the donated SC.

---

## MCS vs non-MCS paths

### Non-MCS

```c
seL4_MessageInfo_t info = seL4_Recv(ep, &badge);
/* inspect info */
seL4_Reply(build_reply(result));
```

The fault endpoint is passed to `seL4_TCB_Configure` (8-argument form).

### MCS

```c
seL4_MessageInfo_t info = seL4_Recv(ep, &badge, reply_obj);
/* inspect info */
info = seL4_ReplyRecv(ep, build_reply(result[0]), &badge, reply_obj);
/* inspect second fault */
seL4_Reply(build_reply(result[1]));
```

A `seL4_ReplyObject` is allocated and passed to both `seL4_Recv` and
`seL4_ReplyRecv`.  The object can be reused across rounds (intended MCS
pattern).  There is no standalone `seL4_Reply` in MCS — `seL4_ReplyRecv` both
sends the reply and arms for the next receive in a single invocation.

The fault endpoint is set via `seL4_TCB_SetSchedParams(tcb, authority, 0, 0, sc, ep)`.
`seL4_TCB_Configure` in MCS takes 7 arguments (no fault-EP parameter).

---

## x86_64 register mismatch

seL4's own ABI passes the syscall number in **RDX** (see
`syscalls_syscall.h`).  The SysV/POSIX ABI uses **RAX**.  The kernel's
`getPosixSyscallNumber()` reads RAX directly from the saved register state, so
the child only needs to place the number in RAX and the arguments in the
standard registers (RDI, RSI, RDX, R10, R8, R9).

---

## Object allocation

All capabilities are carved out of `bi->empty` (the boot-info free-slot
region) so the test does not hard-code slot numbers.  `seL4_Untyped_Retype`
uses:

```c
seL4_Untyped_Retype(
    untyped,
    type, size_bits,
    seL4_CapInitThreadCNode,   /* node_root  */
    0,                         /* node_index (unused when depth = 0) */
    0,                         /* node_depth = 0 → root CNode is destination */
    slot,                      /* node_offset = target slot */
    1                          /* num_objects */
);
```

`node_depth = 0` means "the destination CNode **is** the root CNode";
`node_offset` is then the slot within it.

---

## Building

The test is a standard seL4 application.  It requires:

- `seL4_tools` / `cmake-tool` project scaffolding,
- `sel4runtime` (root-task `_start`, `seL4_GetBootInfo()`),
- `muslc` (libc — for `printf`),
- a cross toolchain for x86_64 (`x86_64-linux-gnu-gcc` or clang with
  the right sysroot).

> **Note:** The current Windows host has no CMake, Ninja, cross toolchain, or
> QEMU.  Builds must run in WSL, a Linux VM, or Docker.

### Recommended project layout

```
my-project/
  seL4/              ← this fork (later renamed ferrix)
  seL4_tools/        ← cmake-tool, elfloader-tool
  sel4runtime/
  musllibc/          ← or musl from the seL4 SDK
  ferrix-posix/      ← this directory (or leave inside seL4/tests/)
  CMakeLists.txt     ← top-level, adds the subdirectory
```

### Configure and build (non-MCS)

```sh
# From a Linux/WSL host, inside the project root:
mkdir build && cd build
cmake -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=../seL4_tools/gcc-11.cmake \
  -DKernelPlatform=pc99 \
  -DKernelSel4Arch=x86_64 \
  -DKernelIsMCS=OFF \
  ..
ninja
./simulate          # launches QEMU via the elfloader simulation script
```

For MCS: `-DKernelIsMCS=ON`.

---

## Expected output

```
FERRIX POSIX SMOKE: starting
FERRIX POSIX SMOKE: syscall 0 nr=0x1000 arg0=0x1111 arg1=0x2222
FERRIX POSIX SMOKE: syscall 1 nr=0xfffffffffffffffd arg0=0x3333 arg1=0x4444
FERRIX POSIX SMOKE: PASS
```

(`-3` as `unsigned long` = `0xfffffffffffffffd` on x86_64.)

If `seL4_TCBFlag_posixSyscalls` is not applied, the child's first `syscall`
is dispatched as a normal seL4 invocation.  `0x1000` is not a valid seL4
syscall number; the kernel faults or hangs — the test never prints PASS.

---

## Notes

- The child shares the root task's VSpace and CNode.  It has no seL4
  capabilities of its own and never performs seL4 IPC — POSIX mode intercepts
  every `syscall` before the kernel interprets it.
- The root task reuses its own IPC buffer for the child.  This is safe because
  the child never performs seL4 IPC concurrently.
- On x86_64, `syscall` is two bytes (`0F 05`); the personality advances
  `FaultIP` by 2.  On AArch64 and RISC-V the instruction is 4 bytes.
