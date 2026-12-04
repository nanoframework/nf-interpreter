# CLR idle and events

## Wait
- Whenever no managed thread is ready, the CLR thread blocks on an RTOS primitive until the next CLR deadline,
  an event (`Events_Set`), a queued continuation, or a reboot/exit request. Nothing on this path polls.
- `Events_WaitForEvents` blocks at most once. Returning early is harmless: the execution engine schedules,
  recomputes the deadline (`ProcessTimer`) and waits again.
- Timing uses only the RTOS timed wait. No `Time_SetCompare`/`HAL_COMPLETION` arming and no expiry arithmetic,
  so the RTOS timer (tickless where available) does the wake up.
- win32/netcore and posix have their own events storage and `Events_WaitForEvents`, with a condition variable.

## Wake primitive
- `Events_WakeupInitialize` / `Events_WakeupSignal` / `Events_WakeupWait`, implemented per platform.
- Binary and latching: a signal between reading the flags and waiting makes the wait return at once, so no wake up
  is lost. A stale signal only costs one extra loop of the execution engine.
- It can be signalled at any time (before initialization, across soft reboots), so it is never deleted.
- Anything that has to be noticed by the CLR must signal it: `Events_Set`, `HAL_CONTINUATION::Enqueue`,
  reboot/exit requests and debugger commands that change execution state. Reboot/exit use
  `SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY`, which doesn't fake any peripheral event.
- ChibiOS: signalled from threads, ISRs, virtual timer callbacks and with the lock already held, hence
  `chSysGetStatusAndLockX`. `chSysRestoreStatusX` reschedules when it took the lock itself.
- ESP-IDF/FreeRTOS: a semaphore can't be given inside a critical section. Don't call `Events_Set` or
  `HAL_CONTINUATION::Enqueue` with `GLOBAL_LOCK` held. This is why `DequeueAndExec` links the continuations
  directly under the lock and signals after releasing it.

## Completions
- `Time_SetCompare` is called with the lock held (`EnqueueTicks`, `Abort`, `DequeueAndExec`), so it must never call
  `DequeueAndExec` itself: an expired compare value goes through the timer with a delay of one tick.
- `HAL_COMPLETION_IDLE_VALUE` stops the timer.

## Watchdog
- Only the CLR thread resets the watchdog, so a single sleep is limited to `Watchdog_GetMaxSleepMilliseconds()`
  (half of the timeout, the watchdog clock is inaccurate and keeps counting while the CPU sleeps).
  Weak default: unlimited.

## `EVENTS_HEART_BEAT`
- Runs once each time the CLR goes to sleep, so it shows real activity. Fully idle, it stays still.

## CPU low power
- Sleeping the CPU belongs to the RTOS idle thread, which knows about every thread and timer. There is no
  `CPU_Sleep` call from the CLR.
- ChibiOS: `CORTEX_ENABLE_WFI_IDLE`. ThreadX: `TX_ENABLE_WFI` (ticks are still periodic). NXP FreeRTOS:
  `configUSE_TICKLESS_IDLE`. CC3220: Power policy with LPDS disallowed
  (it would lose other GPIO interrupts).
- STM32 non-RTM builds set the debug-in-sleep bit, otherwise WFI breaks SWD debugging.
- ESP32: dynamic frequency scaling is always on; automatic light sleep is opt-in
  (`NF_ESP32_AUTO_LIGHT_SLEEP`) as it drops USB and can lose UART characters. The UART driver doesn't lock APB
  while receiving, so the minimum frequency is 80 MHz where the UART clock follows it.

## Wire Protocol receivers
- They block in the transport read. A transport path that can return at once must delay by itself.
