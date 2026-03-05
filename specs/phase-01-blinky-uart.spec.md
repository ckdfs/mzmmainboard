# SPEC Phase 01: Blinky + UART Bring-up

## Objective
- Verify minimum firmware execution path with periodic GPIO toggle and UART log output.

## Scope
- GPIO output for status LED blink.
- UART TX periodic text output.
- Basic runtime heartbeat timing.

## Functional Requirements
- LED toggles at `1 Hz` nominal.
- UART outputs one heartbeat line per second:
- fields: firmware version, uptime ms, build timestamp.
- Default LED pin:
- primary: `PC13` (netlist-backed LED path)
- optional compatibility test: `PA13` only if SWD disabled and user explicitly requests

## Non-Functional Requirements
- Heartbeat jitter < `50 ms` over 60 s observation.
- UART baud configurable (default `115200`).

## Interfaces
- `app_heartbeat_init()`
- `app_heartbeat_tick_1ms()`
- `bsp_led_set(bool on)`
- `bsp_uart_log(const char* s)`

## Test Procedure
1. Flash firmware and monitor UART.
2. Observe LED for 60 s.
3. Confirm heartbeat line count and format.

## Acceptance Criteria
- LED behavior matches configured pin and frequency.
- UART heartbeat is stable and parseable.
- No blocking delays in main control path (use timer tick or non-blocking scheduler).

## Exit Checklist
- [ ] LED toggles as specified
- [ ] UART output stable
- [ ] Timing and format verified
