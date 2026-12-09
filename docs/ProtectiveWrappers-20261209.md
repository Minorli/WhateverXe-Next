# Two paths where a protective wrapper became the failure

**Date**: 2026-12-09
**Scope**: driver/G83 (`WhateverXe` 0.8.6 line, local recovery work)
**Evidence level**: one panic + spin report from the live machine, plus source reading.
Neither change has run on hardware yet at the time of writing.

This note is about a pattern, not about one bug. Both items below are wrappers added
to make the donor *safer*, and in both cases the wrapper itself turned a recoverable
hardware condition into a machine panic. Reviewing 267 wrappers found these two; the
remainder are read-only observation or write MMIO only in ordinary driver context.

---

## 1. The interrupt-disabled forcewake transaction

`IntelAccelerator::SafeForceWake` holds a non-IRQ-safe spinlock across its refcount and
the multithreaded register/ACK transaction. The wrapper guards IRQ re-entry like this
(`caacea3`, 2026-10-10, upstream author):

```cpp
const auto prior = ml_set_interrupts_enabled(false);
native_force_wake(...);            // register write + wait for the GT ACK
ml_set_interrupts_enabled(prior);
```

**Failure mode.** If the GT stops acknowledging, the native call never returns. IF is
never restored, the spinlock is never released, and every later submission queues
behind it. This is not a rare theoretical case: it is what the 2026-12-09 16:00 freeze
looked like.

Evidence from that boot:

- `watchdogd` panicked: `userspace watchdog timeout: no successful checkins from
  WindowServer (2 induced crashes) in 120 seconds`.
- The WindowServer spin has exactly one blocked chain:
  `ws_main_thread → SkyLight → Metal → IOAccelerator → IOAcceleratorFactory2(+183837)
  → kernel → blocked by turnstile waiting for kernel_task thread 0x6f`.
- **No GPU reset happened during the freeze.** The driver's own reset counter stayed
  at 00 from 15:58 to 16:01, so this was not the restart loop and not a failed
  post-reset register restore.

The healthy handshake is very fast, which is why this was not suspected earlier. From
the machine's own counters (`WhateverXeForceWakeIRQ`) this boot: 425,356 calls, longest
single call 0.33 ms, zero calls at or above 1 ms.

**Mitigation.** Read `FORCEWAKE_MT_ACK` (0xA278) and `FORCEWAKE_ACK_GT` (0xD84) before
masking interrupts. All-ones on either means the GT is not answering; skip the native
transaction and count the event. Two resident reads on the already-mapped BAR, no lock,
no wake, so a healthy path is untouched. Placed in the wrapper rather than at the call
sites, so submission, hang pre-stop and CSB intake are all covered by one check.

This is a mitigation, not a cure for whatever makes the GT stop acknowledging.

---

## 2. Panicking because a log slot was taken

`TGLFatalLogStorage::claim()` is a compare-and-swap that decides which thread may write
the single persisted fatal record. Two call sites made a lost claim fatal:

```cpp
if (!tglFatalLogStorage.claim())
    PANIC("igfx", "concurrent CSB fatal: ...");      // tglHostCSBFatal
if (!tglFatalLogStorage.claim())
    PANIC("igfx", "concurrent GuC CSS-header fatal"); // wrapTGLGuCHeaderPanic
```

**Failure mode.** Two threads reaching a fatal condition at the same time is exactly
when the second one loses the claim. The result was a machine panic caused by the
*diagnostic* path, for a condition the donor would have handled by taking its own
failure branch. A log slot is not a resource worth a panic.

**Change.** A lost claim counts the event and continues into the native failure path.
`TGLFatalLogSkipped` records how often it happens, so if it turns out to be common
there is data rather than a guess.

---

## What was deliberately not changed

The CSB head-mismatch panic (`wrapTGLCSBProcess`) looks similar but is not:

```cpp
if (engine.streamer != streamer ||
    *reinterpret_cast<uint32_t *>(io.streamer+0x1C04) != engine.state.head)
    PANIC("igfx", "CSB12 native/software head mismatch e=%u", io.engine);
```

Here the software head is the only record of how far the intake has consumed. A
mismatch means the next drain could re-consume or skip real completion events and then
advance the hardware tail over unfinished client work. "Continue anyway" would be a
worse outcome than stopping, so this panic stays as an honest refusal to proceed. The
distinction that matters: losing a log slot changes nothing on the hardware; losing the
intake head does.

## Observation only

`Display13Power` and `Display13DBUF` latch `faulted` permanently once any step fails,
and every later call returns `Status::Faulted` until reboot. That is defensible while
the hardware state is unknown, and it has never triggered on this machine
(`N97FBFirstResourceFault` is absent after ~9 days of uptime). No behaviour change was
made for it; the existing first-fault record already captures `bridge.faulted`,
`memoryFaulted`, `clockFaulted`, `dbuf.faulted` and the watermark state at the moment
it happens.

---

## Method note

The two findings came from following a live failure, not from reading for style. A
static sweep of "native call inside a locked region" produced nine hits, and all nine
were correct code — each one releases the lock, or restores interrupts, before calling
into the donor. Two earlier hypotheses in this same investigation (a stale stack frame
in `pendingSleepDisplays`, and `EXC_GUARD` errors in the log) were also wrong on
inspection: the first is removed under the same lock before the callback returns, and
the second was my own query text matching itself.

The useful signal is the panic chain plus the hardware counters, not pattern matching
over the source.
