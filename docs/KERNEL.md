# Interrupts, SMP and threads (milestone 2)

## Interrupt controllers
| SoC | Controller | Lines used |
|---|---|---|
| BCM2711 (Pi 4 / Pi 400) | ARM GIC-400 (GICv2) at `0xFF841000` / `0xFF842000` | PPI 30 timer, SGI 0 reschedule IPI, SPI 153 UART0 |
| BCM2837 (QEMU raspi3b) | ARM local controller `0x40000000` + legacy VideoCore controller | CNTPNS timer, mailbox 0 IPI, VC IRQ 57 UART0 |

The firmware's armstub puts every GIC interrupt in Group 1 (non-secure)
before the kernel starts, so the kernel only programs enables, priorities,
targets and each core's CPU interface. Drivers use logical lines
(`IRQ_TIMER`, `IRQ_IPI`, `IRQ_UART0`) and never touch the controller.

`irq_handle()` acknowledges and EOIs everything pending, **then** preempts
if the time slice ran out, so a thread can resume on another core safely.

## Cores
Cores 1–3 wait in the firmware spin table (release addresses `0xE0`,
`0xE8`, `0xF0`). `smp_start()` writes the address of `secondary_entry`,
cleans the cache line and issues `SEV`. Each secondary core drops to EL1,
loads core 0's page tables from `smp_boot` (cleaned to memory first),
turns on MMU and caches, then enters its scheduler. Secondary cores never
do set/way cache invalidation: it would throw away core 0's dirty lines in
the shared L2.

## Locks
`spinlock_t` uses acquire/release exclusives and masks IRQs on the local
core while held (`push_off`/`pop_off` nesting), so IRQ handlers can't
deadlock against the code they interrupted. Exclusives need Normal
cacheable memory, so no lock is taken before the MMU is on (`kprintf`
checks this).

Lock order: `events` → `sched`; `heap` → `pmm`. `print` is a leaf.

## Threads and scheduling
* Kernel threads (`thread_create`) with 16 KiB stacks, optional core
  affinity, round-robin across all cores, 500 Hz tick (100 before 0.996), 20 ms time slice.
* `sleep_on(chan, lock, timeout)` / `wakeup(chan)` with no lost wakeups.
  `thread_sleep_ms()` is built on top of them.
* Idle cores `WFI`; creating or waking a thread sends an IPI to idle cores.
* The kernel is built with `-mgeneral-regs-only`, so a switch saves only
  x19–x30 and sp. FP/SIMD context switching arrives with the PPC engine,
  which needs it.

Classic Mac applications are cooperatively scheduled among themselves.
That policy belongs to the future Process Manager, which runs on top of a
kernel thread. Preemption here is for the kernel, drivers and helpers.

## Event queue
`event_post()` (IRQ-safe) and `event_wait(deadline)` form a small
Event-Manager-style queue (`EV_KEY_DOWN`, `EV_APP`). The UART interrupt
posts key events. The desktop thread, pinned to core 0, sleeps until an
event or its next clock update. The idle desktop uses no CPU.

## Verifying on hardware
* **CPU Monitor** (Special menu with Option held, as the next two are): a graph of each core's last minute, its load and interrupts,
  and the threads, the busiest first (redrawn in 1.0).
* **Parallel Demo**: renders a fractal with 1 thread, then with one thread
  per core, and shows the speed-up.
* **Memory Test**: single-core allocator test plus a concurrent heap stress
  on all cores. Since 0.90 it says in an alert how it went.
