# Writing Commands

This page covers the standard pattern for defining a shell command — option table, enum, handler, and descriptor — and explains how option parsing works, including error detection via `ParseError`.

---

## Option Table (X-Macro Pattern)

Define options with an X-macro table so the enum and the `WshShellOption_t` array stay in sync automatically.

```c
/* clang-format off */
#define MY_CMD_OPT_TABLE() \
    X_CMD_ENTRY(MY_CMD_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "Default action")) \
    X_CMD_ENTRY(MY_CMD_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(MY_CMD_OPT_VERBOSE, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_READ, \
                                        "-v", "--verbose", "Enable verbose output")) \
    X_CMD_ENTRY(MY_CMD_OPT_NAME,   WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_WRITE, \
                                        "-n", "--name", "Set target name")) \
    X_CMD_ENTRY(MY_CMD_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    MY_CMD_OPT_TABLE() MY_CMD_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} MY_CMD_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t MyCmdOpts[] = {MY_CMD_OPT_TABLE()};
#undef X_CMD_ENTRY
```

Rules:

- Always start with `WSH_SHELL_OPT_NO` (the no-argument default) and end with `WSH_SHELL_OPT_END`.
- Keep flag names unique. Registration rejects duplicate flags and expects `OptNum` to include the final `WSH_SHELL_OPT_END()` entry.
- `ENUM_SIZE` sentinel at the end lets you range-check IDs if needed.

---

## Handler

```c
static WSH_SHELL_RET_STATE_t MyCmdHandler(const WshShellCmd_t* pcCmd,
                                           WshShell_Size_t argc,
                                           const WshShell_Char_t* pArgv[],
                                           void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    WshShell_t* pShell       = (WshShell_t*)pShellCtx;
    WshShell_Bool_t verbose  = false;
    const WshShell_Char_t* name = NULL;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pShell->CurrUser->Rights, &tokenPos);

        if (!optCtx.Option) {
            if (optCtx.ParseError)          /* invalid input or access denied */
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;                          /* end of options */
        }

        switch (optCtx.Option->ID) {
            case MY_CMD_OPT_HELP:
                WshShellCmd_PrintOptionsOverview(pcCmd);
                return WSH_SHELL_RET_STATE_SUCCESS;

            case MY_CMD_OPT_VERBOSE:
                verbose = true;
                break;

            case MY_CMD_OPT_NAME:
                /* TokenPos is the flag token; value is the next token */
                if (optCtx.TokenPos + 1 < argc)
                    name = pArgv[optCtx.TokenPos + 1];
                break;

            case MY_CMD_OPT_DEF:
            default:
                break;
        }
    }

    /* ... do the actual work using verbose / name ... */

    return WSH_SHELL_RET_STATE_SUCCESS;
}
```

---

## Command Descriptor

```c
static const WshShellCmd_t MyCmdDef = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "mycmd",
    .Descr   = "One-line description shown in wsh -x",
    .Options = MyCmdOpts,
    .OptNum  = WSH_SHELL_ARR_LEN(MyCmdOpts),
    .Handler = MyCmdHandler,
};
```

Register it at init time:

```c
static const WshShellCmd_t* commands[] = {&MyCmdDef};
if (WshShellCmd_Attach(&shell.Commands, commands, WSH_SHELL_ARR_LEN(commands)) != WSH_SHELL_RET_STATE_SUCCESS)
    return false;
```

---

## Handling parse errors

When `WshShellCmd_ParseOpt` returns `Option == NULL`, check `ParseError`. A value of `false` means there are no more options. A value of `true` indicates an unknown flag, a missing argument or a permissions failure. Return immediately on error.

```c
if (!optCtx.Option) {
    if (optCtx.ParseError)
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    break;
}
```

Validate all arguments and permissions before applying changes. A handler that ignores `ParseError` can still run after the shell has denied access.

---

## Option Types Reference

| Macro | Type constant | Arguments | Example |
|---|---|---|---|
| `WSH_SHELL_OPT_NO` | `WSH_SHELL_OPTION_NO` | 0 | default action when no flag given |
| `WSH_SHELL_OPT_HELP` | `WSH_SHELL_OPTION_HELP` | 0 | `-h / --help` |
| `WSH_SHELL_OPT_INTERACT` | `WSH_SHELL_OPTION_INTERACT` | 0 | `-i / --interactive` |
| `WSH_SHELL_OPT_WO_PARAM` | `WSH_SHELL_OPTION_WO_PARAM` | 0 | flag without value (`--verbose`) |
| `WSH_SHELL_OPT_STR` | `WSH_SHELL_OPTION_STR` | 1 | flag with any string value (`--name foo`) |
| `WSH_SHELL_OPT_INT` | `WSH_SHELL_OPTION_INT` | 1 | flag with integer value — decimal, `0x` hex, or `0` octal (`--count 5`, `--mask 0xFF`) |
| `WSH_SHELL_OPT_FLOAT` | `WSH_SHELL_OPTION_FLOAT` | 1 | flag with float value (`--rate 1.5`) |
| `WSH_SHELL_OPT_ENUM` | `WSH_SHELL_OPTION_ENUM` | 1 | flag with a closed set of string values — validated and Tab-completed (`--format table`) |
| `WSH_SHELL_OPT_MULTI_ARG` | `WSH_SHELL_OPTION_MULTI_ARG` | N | flag consuming N tokens |
| `WSH_SHELL_OPT_WAITS_INPUT` | `WSH_SHELL_OPTION_WAITS_INPUT` | 0 | handler waits for subsequent input |
| `WSH_SHELL_OPT_END` | `WSH_SHELL_OPTION_END` | — | terminator (required, always last) |

For single-argument options, check the return value of `WshShellCmd_GetOptValue` before using the destination. An error leaves the destination unchanged.

- `STR` and `ENUM` need room for the string and its terminating NUL. The function returns `ERR_OVERFLOW` if the destination is too small.
- `INT` accepts the signed 32-bit range with C base detection. Use an `int32_t` destination for signed values. The existing `size_t` destination is also supported.
- `FLOAT` accepts finite values representable as `float`. Set `WSH_SHELL_OPTION_FLOAT_ENABLE` to `0` to omit `strtof` when using the generic getter on a target without floating-point options.

---

## Enum Options

`WSH_SHELL_OPT_ENUM` accepts exactly one string argument validated against a fixed list defined at compile time. If the value is not in the list, `WshShellCmd_GetOptValue` prints a `[WARN]` and returns `ERR_PARAM`. Tab completion shows matching values automatically.

### Defining the allowed set

```c
static const WshShell_Char_t* const MyFmtVals[] = {"table", "short", "json"};
static const WshShellOptionEnum_t   MyFmt        = {
    MyFmtVals, WSH_SHELL_ARR_LEN(MyFmtVals)};
```

`WshShellOptionEnum_t` fields:

| Field | Type | Description |
|---|---|---|
| `Values` | `const WshShell_Char_t* const*` | NULL-terminated-free array of allowed strings |
| `Count` | `WshShell_Size_t` | Number of entries in `Values` |

Each string must be shorter than `WSH_SHELL_ENUM_VALUE_MAX_LEN` (default `16`).

### Declaring in the option table

Pass a pointer to the enum descriptor as the fourth argument:

```c
#define MY_CMD_OPT_TABLE() \
    /* ... */ \
    X_CMD_ENTRY(MY_CMD_OPT_FORMAT, WSH_SHELL_OPT_ENUM(WSH_SHELL_OPT_ACCESS_READ, \
                    "-f", "--format", &MyFmt, "Output format")) \
    X_CMD_ENTRY(MY_CMD_OPT_END_ID, WSH_SHELL_OPT_END())
```

### Reading the value in the handler

Use `WshShellCmd_GetOptValue` — it validates the value against the list before copying:

```c
case MY_CMD_OPT_FORMAT: {
    WshShell_Char_t fmt[WSH_SHELL_ENUM_VALUE_MAX_LEN] = {0};
    WSH_SHELL_RET_STATE_t result = WshShellCmd_GetOptValue(&optCtx, argc, pArgv, sizeof(fmt), fmt);
    if (result != WSH_SHELL_RET_STATE_SUCCESS)
        return result;
    shortForm = WSH_SHELL_STRCMP(fmt, "short") == 0;
} break;
```

### Tab completion behaviour

| What the user typed | Tab result |
|---|---|
| `mycmd --format <Tab>` | lists all values: `[table] [short] [json]` |
| `mycmd --format ta<Tab>` | completes to `mycmd --format table ` |
| `mycmd --form<Tab>` | completes the flag to `mycmd --format ` |

---

## Access Control

Pass `pShell->CurrUser->Rights` as the `rights` argument. A denied option ends parsing with `ParseError` set. See [Permission Rules](permission-rules.md) for the full bitmask reference and group-based command access.

---

## Adding Subcommands

Once a command has its own handler and options defined, it can be a parent by adding `.SubCmds` and `.SubCmdNum`:

```c
static const WshShellCmd_t* const MySubCmds[] = {
    &MySubCmdA,
    &MySubCmdB,
};

static const WshShellCmd_t MyCmdDef = {
    /* ... */
    .SubCmds   = MySubCmds,
    .SubCmdNum = WSH_SHELL_ARR_LEN(MySubCmds),
};
```

See [Subcommands](subcommands.md) for the full dispatch and autocomplete details.

---

## Interactive Mode

A command can enter **interactive mode**: instead of running once and returning, the shell routes every subsequent line of input to a callback until the user exits with **Ctrl+D** or **Ctrl+C**.

### Attaching a callback

Call `WshShellInteract_Attach` from inside the command handler:

```c
static void MyCmd_LineCallback(WshShellIO_CommandLine_t* pLine) {
    WshShellInteract_AppendLineBreak(pLine);   /* append \r\n so Buff is null-terminated */
    WSH_SHELL_PRINT("got: %s", pLine->Buff);
}

static WSH_SHELL_RET_STATE_t MyCmd_Handler(const WshShellCmd_t* pcCmd,
                                           WshShell_Size_t argc,
                                           const WshShell_Char_t* pArgv[],
                                           void* pShellCtx) {
    WshShell_t* pShell = (WshShell_t*)pShellCtx;
    WshShellInteract_Attach(&pShell->Interact, pcCmd->Name, MyCmd_LineCallback);
    return WSH_SHELL_RET_STATE_SUCCESS;
}
```

The PS1 prompt changes to show the interactive command name. The callback receives the raw input buffer (`pLine->Buff`) on every Enter press; `pLine->Len` holds the current character count before the line break is appended.

### Exiting interactive mode

| Key | Effect |
|-----|--------|
| **Ctrl+D** | Clean exit — interactive session ends, normal prompt returns |
| **Ctrl+C** | Cancel — same as Ctrl+D but prints `^C`; also cancels any pending `PromptWait` |

Both keys are handled by the shell core; your callback does not need to check for them.

### Limitations

- Only one interactive command can be active at a time.
- The line editor handles arrow keys, Backspace and Del before the interactive callback receives the line.
- Double-quoted strings in the interactive buffer are not re-tokenised — the raw line is delivered as-is.

---

## Shell Utilities

### `WshShellMisc_HexDump`

Prints a buffer in `hexdump -C` style — byte offset, hex bytes in two groups of 8, and printable ASCII on the right (`.` for non-printable bytes).

```c
#include "wsh_shell_misc.h"

WshShellMisc_HexDump(pBuff, len, offset);
```

| Parameter | Description |
|-----------|-------------|
| `pBuff`   | Pointer to the data buffer |
| `len`     | Number of bytes to dump |
| `offset`  | Value printed in the offset column (use `0` for relative, or a real address) |

Row width is controlled by `WSH_HEXDUMP_COLS` in `wsh_shell_cfg_def.h` (default `16`).

Example output:

```
00000000  1b 5b 33 35 6d 72 6f 6f  74 40 4d 61 63 20 3e 20  |.[35mroot@Mac > |
00000010  1b 5b 30 6d                                        |.[0m            |
```
