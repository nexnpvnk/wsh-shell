# Cortex-M0 memory and input tuning

Existing configurations keep the callback-backed history, native field widths,
complete menu and suffix redraw. Enable the switches independently in
`wsh_shell_cfg.h`. Rebuild **all** translation units that use shell headers,
including application command tables. Mixing layouts breaks the ABI.

## Example for a single-row ANSI terminal and volatile history

```c
#define WSH_SHELL_COMPACT_OPTIONS  1
#define WSH_SHELL_COMPACT_STATE    1
#define WSH_SHELL_HISTORY_RAM_ONLY 1
#define WSH_SHELL_ANSI_EDIT        1
#define WSH_SHELL_CLEAR_USED_ONLY  1
```

- **Compact options** use four byte fields followed by four aligned pointers.
  A record takes 20 bytes on a 32-bit target. Check every ID (including the end
  marker), access mask and argument count against 0–255. Build GCC ports with
  `-Werror=overflow` to catch out-of-range constant initializers. Validate dynamic
  values before assignment. Keep the native layout for wider fields.
  The end marker remains part of the API. Table validation checks it against
  `OptNum`, and both lookup and autocomplete use it.
- **Compact state** uses byte counters for input buffers up to 256 bytes and
  volatile rings up to 255 bytes. Larger buffers retain native counters. Guard
  direct access to `shell.SessionIO` with `#if WSH_SHELL_SESSION` in compact builds.
  The callback-backed history format is unchanged.
- **RAM-only history** puts one ring inside each shell. Initialize it with
  `WshShellHistory_Init(&shell.HistoryIO, NULL, NULL)`. Remove the external ring
  if the application previously supplied one. The callbacks are ignored.
  Initialization and logout clear the ring. Keep this option off for retained
  history or external storage. Serialize access to each shell, including output
  callbacks. Counting and listing use private cursors.
- **ANSI editing** requires ICH and DCH, single-column characters and room for
  the prompt and line on a single terminal row. Leave it off for legacy terminals.
  The mapping of Backspace, raw DEL and the forward Delete key is unchanged.
- **Clear used only** wipes the occupied span after ordinary command dispatch
  and removes a stale suffix after recalling a shorter line. Authentication,
  cancellation, interactive callbacks and explicit clears retain full wipes.
  Keep the default if application code stores data beyond the line terminator.

To bypass formatted output on frequent operations, define
`WSH_SHELL_WRITE(data, len)` and optionally `WSH_SHELL_PUTC(ch)` in the port.
WRITE supplies the single-byte fallback. Consume or copy exactly `len` bytes before
returning. Buffers can be temporary and need no terminator. Keep ordering with
`WSH_SHELL_PRINT`, including flushes and asynchronous log output. Test the actual
terminal and TX queue before enabling a custom backend.

The three menu switches `WSH_SHELL_CMD_USER_ENABLE`, `WSH_SHELL_CMD_HISTORY_ENABLE`
and `WSH_SHELL_CMD_TOKENIZE_ENABLE` default to 1. Disabling a menu entry also
removes its flat aliases. Authentication, history navigation and application
interactive callbacks remain independent of the menu.

## Measurements

A 64 KiB Flash, 8 KiB SRAM STM32F051 application built with Arm GNU 15.3.1,
`-Os`, LTO, a 128-byte input line, 128-byte ring, 16 arguments and 16 completion
candidates, with sessions disabled, gave the following clean Release link sizes.
All commands and descriptions were enabled. The compact profile used the five
settings above and the existing stdio port.

| Build | Flash bytes | RAM including 2048-byte stack reservation | Shell and history bytes |
| --- | ---: | ---: | ---: |
| 468f340 | 60504 | 5504 | 500 |
| Existing config | 60472 | 5504 | 500 |
| Compact | 59664 | 5472 | 468 |

The example harness measures executed Thumb instructions and bytes touched
below the initial SP using a fill pattern. It includes the input driver and
newlib-nano. The direct column uses a synchronous memory sink for raw output.
The last column reports baseline and compact stack usage for each sample.

| Input | 468f340 | Existing config | Compact | Compact + direct | Stack bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Append character | 341 | 336 | 334 | 164 | 432 → 208 |
| Enter after `wsh --ping` | 10126 | 10126 | 5495 | 5496 | 672 → 592 |
| Up | 6121 | 6074 | 1981 | 1633 | 688 → 408 |
| Down | 6457 | 6341 | 2318 | 1970 | 688 → 408 |
| Insert | 4059 | 4055 | 1204 | 512 | 608 → 384 |
| Backspace | 3979 | 3980 | 902 | 553 | 608 → 296 |
| Delete | 1303 | 1109 | 1096 | 780 | 528 → 296 |
| Tab | 4546 | 4498 | 4531 | 4183 | 624 → 408 |

With 64 characters after the cursor, insertion went from 76 to 4 transmitted
bytes and Backspace from 73 to 4. Counts depend on compiler, layout, transport
and workload. They do not measure CPU cycles, UART latency or a safe stack
limit for the application and its interrupts.

## Repeat the comparison

Use a trusted checkout including the baseline commit, Python 3, Unicorn 2.1,
pyelftools and an Arm GNU toolchain with nano and nosys specs. Supply the original
standalone port header, before adding the new switches or hooks. The example
expects a 128-byte input buffer, history, autocomplete, all default commands,
normal 0x7f Backspace mapping and stdio output.

```sh
python utils/benchmark-m0.py --baseline 468f340 --config /path/to/wsh_shell_cfg.h --check
```

The script compiles four temporary example binaries, checks 154 input chunks
for identical output outside intentional edit differences, and prints JSON.
The size check compares the linked example, including the harness, separately
from the application numbers above. The check also covers shell RAM, sampled
stack peak, edit lengths and instruction counts in both optimized profiles.
Recheck the application map and measure stack headroom on hardware before
changing the stack reservation.
