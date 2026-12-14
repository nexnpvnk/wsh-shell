# Wsh-Shell

Wsh-Shell is a lightweight, portable, and fully static shell interpreter written in C, designed for embedded systems. It requires no dynamic memory allocation and is built to run in constrained environments like microcontrollers, either bare-metal or under RTOS (e.g., FreeRTOS).

## 🚀 Features

- **Cross-platform, Highly Portable** — only one header file to include
- **Modular Design** — ability to disable submodules for memory footprint optimization
- **Single State Structure** — all shell state contained in a single `WshShell_t` instance  
- **Static Memory Only** — no `malloc`, no heap; all buffers are statically allocated  
- **Command-line Editing** — supports cursor movement, character deletion, and insert mode  
- **Command Parsing & Options**:  
    - Supports short (`-h`) and long (`--help`) flags  
    - Supports int, float, string and other option types
    - Supports double-quoted strings
- **Multi-User Support** — multiple users, groups, access rights, and more  
- **Group-based Access Control** — each command belongs to one or more logical groups; users are granted access only if their group set intersects with the command’s group set
- **Fine-grained Option Access Rights** — every command option (-f, --reset, etc.) has an associated access flag (read, write, execute, admin); the shell enforces these permissions at runtime and reports mismatches
- **Escape Sequence Handling**:  
    - Parses VT100/ANSI sequences  
    - **Del** (`ESC [ 3 ~`) removes the character under the cursor. At the end of the line it does nothing. The terminal must support ANSI DCH (`ESC [ P`) to display the change.
    - **Backspace** (`0x08` or `0x7F`) removes the character on the left. If your terminal sends `0x08` for Backspace and `0x7F` for Del, set `WSH_SHELL_DEL_7F_FORWARD` to `1` in `wsh_shell_cfg.h`.
    - Handles key combinations (Ctrl+C, Ctrl+D, etc.)  
- **Command History**:  
    - Implemented as a circular buffer  
    - Efficient with hash-based integrity checks  
    - Navigable with arrow keys (↑, ↓)  
- **Autocomplete**:  
    - Tab / double-Tab completion for commands and flags  
- **Interactive Command Mode** — commands can take exclusive control over user input, temporarily suspending the shell and routing all data to a single handler
- **Customizable PS1 Prompt** — user-defined templates for prompt appearance
- **Await Prompt** — await for a specific key press; the "press ..." hint repeats only
  `WSH_SHELL_PROMPT_WAIT_HINT_RETRIES` times before the wait goes quiet (the bell still answers every
  refused key), and Ctrl+C always escapes the wait
- **Different New Line Support** - handle different terminals setup (`\r`, `\n` or `\r\n`)
- **Passwords Stored Salted & Hashed** — passwords are supplied and verified through a user-provided callback and always stored in a salted, hashed form; by default the module uses a lightweight Jenkins (non-cryptographic) hash, and no plaintext passwords are written to flash unless the integrator explicitly chooses to do so
- **Command Option Validation** — during command registration, the shell automatically checks for duplicate short or long option flags within the same command and triggers an ASSERT if duplicates are detected
- **Persistent Login Session** — `wsh --keep N` keeps the current login valid across up to `N` reboots, so a watchdog reset or a firmware crash does not force a re-login; the descriptor is integrity-hashed and lives in integrator-supplied storage (typically no-init RAM), the budget is a plain reboot counter so no RTC is needed, and while a session is armed the integrator can block the inactivity auto-logout; gated by `WSH_SHELL_SESSION`
- **Subcommand Trees** — commands can nest subcommands (`user list`, `user whoami`, etc.) with per-level access control, recursive validation, autocomplete that descends the tree, and automatic help listings; gated by `WSH_SHELL_SUBCOMMANDS` so flat-command builds pay no cost

## 📑 Docs

Find setup instructions, build guides, API references, and advanced usage examples in the [documentation](https://whoosh-bike.github.io/wsh-shell/main/) page

## 🐍 Python adapter

Repository also includes Python adapter utilities in [`wsh_shell_adapter/`](wsh_shell_adapter/):

- adapter usage and helper scripts: [`wsh_shell_adapter/README.md`](wsh_shell_adapter/README.md)
- adapter test guide: [`tests/README.md`](tests/README.md)

## 👾 Demo

![Demo](/docs/img/demo.gif)

## 💾 Memory footprint

See [Cortex-M0 tuning and benchmarks](docs/dev/cortex-m0.md) for configuration switches, stack samples and measurements with LTO.

Measured with `utils/measure-footprint.py`: the library is built for cortex-m7 with `-O1`, linked with `--gc-sections`, and only the bytes belonging to the shell's own object files are counted (libc, startup code and the integrator stub are excluded).

```bash
python3 utils/measure-footprint.py --markdown          # cumulative table below
python3 utils/measure-footprint.py --mode drop         # what turning a feature OFF saves
python3 utils/measure-footprint.py --mode each         # what a feature costs on its own
make footprint                                         # same as the first form
```

The table uses Cortex-M7, `-O1`, and arm-none-eabi-gcc 15.3.1. For a Cortex-M0 size comparison, run `python3 utils/measure-footprint.py --cpu cortex-m0 --opt=-Os --markdown`.

| Config | FLASH, KB | ΔFLASH, KB | RAM, KB | sizeof(WshShell_t), B |
| ------ | --------- | ---------- | ------- | --------------------- |
| All features disabled | 5.07910 | — | 0.00000 | 352 |
| +WSH_SHELL_PRINT_SYS/INFO/WARN/ERR | 6.22754 | +1.14844 | 0.00000 | 352 |
| +WSH_SHELL_INTERACTIVE_MODE | 6.31543 | +0.08789 | 0.00000 | 352 |
| +WSH_SHELL_HISTORY | 7.32129 | +1.00586 | 0.00000 | 352 |
| +WSH_SHELL_AUTOCOMPLETE | 8.78906 | +1.46777 | 0.00000 | 352 |
| +WSH_SHELL_PS1_CUSTOM | 8.79297 | +0.00391 | 0.00000 | 352 |
| +WSH_SHELL_PROMPT_WAIT | 9.01367 | +0.22070 | 0.00000 | 352 |
| +WSH_SHELL_DEF_COMMAND | 11.31836 | +2.30469 | 0.00000 | 352 |
| +WSH_SHELL_SESSION | 12.40820 | +1.08984 | 0.00000 | 352 |
| +WSH_SHELL_PRINT_OPT_HELP | 12.69336 | +0.28516 | 0.00000 | 352 |
| +WSH_SHELL_CMD_PRINT_OPT_OVERVIEW | 13.15039 | +0.45703 | 0.00000 | 352 |
| +WSH_SHELL_SUBCOMMANDS | 17.22266 | +4.07227 | 0.00000 | 352 |

The table counts live sections from the shell object files in units of 1024 bytes. Initialized data occupies both flash and RAM. The linker discards unused functions, including the generic option getter if no command calls it.

**Budget RAM separately for each shell instance.** The RAM column covers globals owned by the library. The application supplies `WshShell_t`, history storage, optional session storage and stack space. Their sizes depend on the target configuration. A zero in the RAM column still requires these allocations.

Each delta compares a row with the preceding row. Use `--mode drop` to measure the effect of removing a feature from a full build.

## ⌨️ Code counting

```markdown
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 Language              Files        Lines         Code     Comments       Blanks
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 C                        14         3594         2699          199          696
 C Header                 18         2393          797         1321          275
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 Total                    32         5987         3496         1520          971
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
```

## 👨‍💻 Authors

- **<abalyberdin@whoosh.bike>** — initial MVP  
- **<vignatov@whoosh.bike>** — improvements, refactoring
- **<akrestinin@whoosh.bike>** — project separation (for submodule usage), main structure, PC/MCU examples  
- **<sshilin@whoosh.bike>** — UX improvements, extra features, documentation, public release
- **<eshamaev@whoosh.bike>**  — CI/CD, docs deployment, high-level PC command app

## ⚖️ License

This project is licensed under the [MIT License](LICENSE).

You are free to use, modify, and distribute this software in both commercial and non-commercial projects, provided that the original copyright notice and this permission notice are included.

![Shell](/docs/img/shell_wide.png)
