# Bug Register

Known defects, latent hazards, and their resolutions. Entries stay here after
fixing (moved to Resolved) so the analysis travels with the code.

## Open

- **Q43 identity format**: the Q43 DIA table gives nine MUI words and eight
  EUI words at `0x2C0014`, not the K42 six and ten. Revisit the serial-number
  length and read command before adopting on Q43. Changing the externally
  visible identifier needs a compatibility decision.

- **uart_impl.h baud table assumes 64 MHz FOSC**: `baudTable[]` values are only
  correct at 64 MHz HFINTOSC with BRGS=1. No compile-time guard. Same class as
  the `delay_us()` clock dependency noted in project roadmaps.
- **9-bit address ordering**: `tx_set_address` writes `UxP1` immediately.
  In address mode the new address can pass old data in the software ring or
  `UxTXB`. Drain the queue and wait for `TXMTIF` before changing destinations
  (K42 DS40001919G §31.3). Not used by the AT-200 console.

## Resolved

- **[UART TX](../src/uart_buffer.h), XC8 2.45 compiled stack**: AT-200 development
  maps for 18F57K42 and 18LF57K42 assigned both `UARTx_tx_char@data` and
  `tx_buffer_is_full@head` to `0x0C`. The check overwrote the live argument
  with the next head index. Single-character output counted modulo 128 while
  `tx_string` literals survived. Keep the test free of a local index. Check
  the `.as` for stores across the call, not just C behavior. On the 18F bench
  `help` returned 282 bytes both ways: check the actual command names over
  more than one wrap, then `version -j` and fresh JUDI RF across `judi reset`.

- **[Critical entry](../src/interrupt.c), same XC8 overlay one call later**:
  on the Z-30 18F57K42, `UART2_tx_char@data` and `begin_critical_section@enabled`
  both landed at `0x0B`. The shell echoed `01` bytes (incoming GIE), while JUDI
  strings were readable. Branch on GIE before masking instead of saving it in
  a local. Check both the UART argument and every callee up to the enqueue.

- **[Interrupt init](../src/interrupt.c)** skipped PIE0 and PIE10, plus
  PIE11–15 where present. Preload HLVDIE and CLC4IE before calling it;
  both must clear before global enable. Reset defaults hid the omission.
- **[HLVD](../src/hlvd.c)** waited for RDY even when disabled. Configure
  trip point and direction with EN clear; only wait for a new threshold
  when re-enabling a previously running detector (K42 §39).
- **[NCO increments](../src/numerically_controlled_oscillator.c)** must be
  written U, H, L. XC8 2.45 emits L, H, U for a combined assignment. INCL
  initiates the buffered load when running. Startup sets it before enable.
- **[SPI1](../src/spi.c)** checked RXIF with receive storage disabled and
  let registration overrun the four-device array. Block exchanges now enable
  RXR and guard IDs. [Hardware verification still needed](quickstart.md#spi).

- **[K42 device information](../src/device_information.c)** previously selected
  program flash. DS40001919G Register 13-1 requires REG=x1 for DIA and DCI.
  Read through `read_config_data()` and return to REG=10 for ROM. Verify PCNT
  (28 or 48) and the six MUI words on a real chip. MPLAB SIM returned 255 for
  PCNT and did not distinguish the two selectors. `hexMUI` supplies JUDI's
  serial number; EEPROM allocation uses `_EEPROMSIZE`, not DCI.

- **[Timer0 sync](../timer.h)** is active low: enabling clock synchronization
  clears ASYNC. Verified against the K42, Q41 and Q43 register descriptions.
  No AT-200 caller relies on the former inverted macros.
- **[K42 PPS](../src/pps_values.h)** assigned CCP4's output code to CCP3 too.
  The [K42 output table](../docs/pps_k42.md) has the correct selectors: `0x0B`
  for CCP3 and `0x0C` for CCP4. Verified both output functions in MPLAB SIM.

- **[K42 NVM](../src/nonvolatile_memory.c): reads could race an EEPROM write.**
  Writes intentionally return before completion. Poll WR before setting up
  the next EEPROM access or loading TBLPTR for a controller operation, outside
  the unlock window (DS40001919G §13.3.4). MPLAB SIM cleared WR too early to
  test contention. On silicon, write one byte and immediately read a *different*
  known byte to avoid mistaking the last NVMDAT value for a successful read.
- **K42 flash byte writes** tested each masked bit against 1, missing erase
  requests above bit zero. MPLAB SIM: write `00`, `80`, `81` to the same scratch
  byte and read after each. Formerly `00 00 81`; now `00 80 81`. Also verify a
  sentinel in the last byte of the same row. The tuner table has its own test
  for transitions; this path matters for `flash` and `romedit`.
- **[Critical sections](../src/interrupt.c)** used to enable interrupts on every
  exit. The outermost pair now preserves GIE. Exercise a nested EEPROM write
  with interrupts initially on and off; neither inner exit may enable them.
  Don't block waiting for ISR-driven UART space inside a critical section.

- **[UART RX ISR](../src/uart_impl.h): hardware FIFO overflow stopped reception.**
  The earlier benign assessment confused software drop-newest with hardware
  recovery. K42 DS40001919G §§31.2.2.6, 31.10: `RUNOVF` defaults to zero.
  Enable it to preserve synchronization; the ISR samples parity and framing
  flags, reads `UxRXB` to free a slot, then clears `RXFOIF` even if discarding
  the byte. Q41 and Q43 also require both actions. This won't prevent loss:
  the AT-200 button scan alone took 438 cycles in MPLAB SIM (XC8 2.45),
  enough for three characters to finish 160 cycles apart at 64 MHz, 1 Mbaud
  8N1 with nested interrupts disabled. Confirm recovery on hardware.
- **Buffer size narrowing**: 256 became zero, selecting the eight-byte fallback.
  The [allocation macros](../uart.h) now reject sizes outside 8–255 at compile time.
- **921600 baud** at 64 MHz: BRG 16 (941,176, +2.12%) replaces 17 (888,889, −3.55%).

- **uart_buffer.h: RX overflow silently emptied the buffer** (fixed 2026-07-27).
  `rx_buffer_write()` (ISR side) had no full-check — `rx_buffer_is_full()`
  existed but was commented out, likely triaged out during original driver
  development because an ISR-side *blocking* full-check would deadlock (nothing
  can drain while inside the ISR). On overflow, head wrapped and caught tail,
  after which `is_empty()` read true and the entire backlog vanished at once —
  the failure signature is a *disappeared* frame, not a garbled one, which
  presents as an unreproducible hiccup. Only machine-paced RX can trigger it
  (human typing never will); the CI-V radio link on MC-7300 is the fleet's main
  exposure. Fix: drop-newest — the incoming byte is discarded when full.

- **uart_impl.h: TX full-buffer wait was `delay_ms(20)`** (fixed 2026-07-27).
  Right order of magnitude for an 8-byte buffer at 9600 baud circa the driver's
  creation; 400× oversized at 1 Mbaud, and a 20ms stall inside a cooperative
  superloop blows any 10ms task budget. Also made the peripherals layer include
  `os/system_time.h` — a layering inversion. Fix: tight spin with `TXIE = 1`;
  the TX ISR drains at line rate so the wait is one byte-time at the configured
  baud. The os include is gone with it.

- **uart_impl.h: `_config` stored the caller's config pointer** (fixed
  2026-07-27). Every fleet call site passes a pointer to an init-function local.
  Under XC8's compiled stack those locals aren't popped — they're *overlaid*:
  the linker reassigns the same RAM to other functions' locals once init
  returns. Verified in a live map: `OS_init@config` shared its bytes with
  `civ_send_command` / `meter_calculate_target` locals. Nothing read `_config`
  post-init in current products, but `tx_set_address`/`rx_set_address` write
  through it — the first 9-bit-address product to call those at runtime would
  corrupt whichever locals the linker overlaid that build. Fix: `_config` is now
  a driver-owned struct copied by value at init. Side effect: `UART_init()` no
  longer writes default buffer pointers back into the caller's config.

- **uart.h: `EMPTY_UART_INTERFACE(name)` ignored its argument** (fixed
  2026-07-27). The macro always declared the variable `uart` regardless of the
  name passed. Worked by coincidence — both fleet call sites happened to pass
  `uart`.
