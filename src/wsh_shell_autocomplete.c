#include "wsh_shell_autocomplete.h"

#if WSH_SHELL_AUTOCOMPLETE

/*
 * Print available options + subcommands of pcCmd as autocomplete hints.
 * Used whenever the cursor is at a position where either a flag or a
 * subcommand name would be the next valid token (top-level cmd fully typed,
 * subcommand exact-match, or a flag's value just consumed).
 */
static void WshShellAutocomplete_PrintOptsAndSubcmds(const WshShell_Char_t* pad, int width,
                                                     const WshShellCmd_t* pcCmd) {
    WSH_SHELL_PRINT_SYS("%.*s /autocomplete flags found: ", width, pad);

    WshShell_Bool_t anyFound = false;

    const WshShellOption_t* pOpt = pcCmd->Options;
    if (pOpt != NULL) {
        for (; pOpt->Type != WSH_SHELL_OPTION_END; pOpt++) {
            if (pOpt->Type == WSH_SHELL_OPTION_NO || pOpt->Type == WSH_SHELL_OPTION_WAITS_INPUT)
                continue;

            anyFound = true;
            WSH_SHELL_PRINT("[%s/%s] ", pOpt->ShortName ? pOpt->ShortName : "", pOpt->LongName ? pOpt->LongName : "");
        }
    }

#if WSH_SHELL_SUBCOMMANDS
    if (pcCmd->SubCmdNum > 0 && pcCmd->SubCmds != NULL) {
        for (WshShell_Size_t i = 0; i < pcCmd->SubCmdNum; i++) {
            const WshShellCmd_t* pcSub = pcCmd->SubCmds[i];
            if (!pcSub || !pcSub->Name)
                continue;

            anyFound = true;
            WSH_SHELL_PRINT("[%s] ", pcSub->Name);
        }
    }
#endif

    WSH_SHELL_PRINT("%s\r\n", anyFound ? "" : "none");
}

#if WSH_SHELL_AUTOCOMPLETE_MAX_CANDIDATES < 1
#error Autocomplete requires at least one candidate
#endif

/* Only the list shown to the user is capped. Every match participates in
 * common-prefix calculation, including names beyond the display limit. */
typedef struct {
    const WshShell_Char_t* Names[WSH_SHELL_AUTOCOMPLETE_MAX_CANDIDATES];
    WshShell_Size_t Count;
    WshShell_Size_t Common;
} WshShellAutocomplete_Matches_t;

static void WshShellAutocomplete_Add(WshShellAutocomplete_Matches_t* matches, const WshShell_Char_t* name,
                                     const WshShell_Char_t* prefix, WshShell_Size_t len) {
    if (!name || !*name || WSH_SHELL_STRNCMP(name, prefix, len) != 0)
        return;

    if (!matches->Count) {
        matches->Common = WSH_SHELL_STRLEN(name);
    } else {
        WshShell_Size_t i = len;
        while (i < matches->Common && matches->Names[0][i] == name[i])
            i++;
        matches->Common = i;
    }
    if (matches->Count < WSH_SHELL_ARR_LEN(matches->Names))
        matches->Names[matches->Count] = name;
    matches->Count++;
}

static const WshShellCmd_t* WshShellAutocomplete_Root(const WshShellCmd_Table_t* commands, const char* name) {
    const WshShellCmd_t* def = WshShellDefCmd_GetPtr();
    if (def && WSH_SHELL_STRCMP(def->Name, name) == 0)
        return def;
    return WshShellCmd_SearchCmd(commands, name);
}

/* Resolve complete tokens in place, restoring every delimiter before returning.
 * The unfinished last token is the only part completion may overwrite. */
static WshShell_Char_t* WshShellAutocomplete_Scan(WshShell_Char_t* line, const WshShellCmd_Table_t* commands,
                                                  const WshShellCmd_t** cmd, const WshShellOptionEnum_t** values) {
    WshShell_Size_t remaining = 0;
    while (*line) {
        if (*line == ' ' || *line == '\t') {
            line++;
            continue;
        }
        WshShell_Char_t* end   = line;
        WshShell_Bool_t quoted = false;
        while (*end && (quoted || (*end != ' ' && *end != '\t'))) {
            if (*end == '"')
                quoted = !quoted;
            end++;
        }
        if (!*end)
            break;

        WshShell_Char_t delimiter = *end;
        *end                      = '\0';
        if (!*cmd) {
            *cmd = WshShellAutocomplete_Root(commands, line);
        } else if (remaining) {
            remaining--;
            *values = NULL;
        } else if (*line == '-') {
            const WshShellOption_t* opt = WshShellCmd_FindOptByName(*cmd, line);
            /* A flag can precede its subcommand and belong to that child. */
            if (opt) {
                remaining = opt->ArgNum;
                *values   = opt->Enum;
            }
        } else {
#if WSH_SHELL_SUBCOMMANDS
            *cmd = WshShellCmd_SearchSubCmd(*cmd, line);
#else
            *cmd = NULL;
#endif
        }
        *end = delimiter;
        if (!*cmd)
            return NULL;
        line = end + 1;
    }
    return remaining && !*values ? NULL : line;
}

/* With LTO, keep the parser and completion workspaces off the stack of
 * every keypress. The callback-backed history profile has a different peak. */
#if defined(__GNUC__) && WSH_SHELL_COMPACT_STATE && WSH_SHELL_HISTORY_RAM_ONLY
__attribute__((noinline))
#endif
WshShell_Bool_t WshShellAutocomplete_Try(WshShell_Char_t* pInBuff, WshShell_Size_t inBuffLen,
                                         const WshShellCmd_Table_t* pcShellCommands) {
    if (!pInBuff || !pcShellCommands || inBuffLen >= WSH_SHELL_INTR_BUFF_LEN ||
        WSH_SHELL_STRNLEN(pInBuff, inBuffLen + 1) != inBuffLen)
        return false;

    /* The common dot leader lives in Flash. Custom leaders retain the
     * configured character and width, including zero padding. */
    WshShell_Size_t n = inBuffLen < WSH_SHELL_AUTOCOMPLETE_PAD_LEN ? WSH_SHELL_AUTOCOMPLETE_PAD_LEN - inBuffLen : 0;
#if WSH_SHELL_AUTOCOMPLETE_PAD_SYM == '.' && WSH_SHELL_AUTOCOMPLETE_PAD_LEN <= 32
    static const char pad[] = " ...............................";
#else
    WshShell_Char_t pad[WSH_SHELL_AUTOCOMPLETE_PAD_LEN + 1];
    WSH_SHELL_MEMSET(pad, WSH_SHELL_AUTOCOMPLETE_PAD_SYM, n);
    pad[0] = ' ';
    pad[n] = '\0';
#endif

    const WshShellCmd_t* cmd           = NULL;
    const WshShellOptionEnum_t* values = NULL;
    WshShell_Char_t* token             = WshShellAutocomplete_Scan(pInBuff, pcShellCommands, &cmd, &values);
    if (!token) {
        WSH_SHELL_PRINT_SYS("%.*s /autocomplete: no matches\r\n", (int)n, pad);
        return false;
    }

    WshShell_Size_t offset = (WshShell_Size_t)(token - pInBuff);
    WshShell_Size_t len    = inBuffLen - offset;
    WshShellAutocomplete_Matches_t matches;
    matches.Count              = 0;
    matches.Common             = 0;
    const WshShellCmd_t* exact = NULL;

    if (values && values->Values) {
        for (WshShell_Size_t i = 0; i < values->Count; i++)
            WshShellAutocomplete_Add(&matches, values->Values[i], token, len);
    } else if (!cmd) {
        exact                    = WshShellAutocomplete_Root(pcShellCommands, token);
        const WshShellCmd_t* def = WshShellDefCmd_GetPtr();
        if (def)
            WshShellAutocomplete_Add(&matches, def->Name, token, len);
        WshShell_Size_t count = WshShellCmd_GetCmdNum(pcShellCommands);
        for (WshShell_Size_t i = 0; i < count; i++) {
            const WshShellCmd_t* item = WshShellCmd_GetCmdByIndex(pcShellCommands, i);
            if (item)
                WshShellAutocomplete_Add(&matches, item->Name, token, len);
        }
    } else if (!len) {
        exact = cmd;
    } else if (*token == '-') {
        for (const WshShellOption_t* opt = cmd->Options; opt && opt->Type != WSH_SHELL_OPTION_END; opt++) {
            if (opt->Type == WSH_SHELL_OPTION_NO || opt->Type == WSH_SHELL_OPTION_WAITS_INPUT)
                continue;
            WshShellAutocomplete_Add(&matches, opt->LongName, token, len);
            if (len > 1 && token[1] != '-')
                WshShellAutocomplete_Add(&matches, opt->ShortName, token, len);
        }
#if WSH_SHELL_SUBCOMMANDS
    } else {
        exact = WshShellCmd_SearchSubCmd(cmd, token);
        for (WshShell_Size_t i = 0; i < WshShellCmd_GetSubCmdNum(cmd); i++) {
            const WshShellCmd_t* sub = WshShellCmd_GetSubCmdByIndex(cmd, i);
            if (sub)
                WshShellAutocomplete_Add(&matches, sub->Name, token, len);
        }
#endif
    }

    if (exact) {
        WshShellAutocomplete_PrintOptsAndSubcmds(pad, (int)n, exact);
        return false;
    }
    if (!matches.Count) {
        WSH_SHELL_PRINT_SYS("%.*s /autocomplete: no matches\r\n", (int)n, pad);
        return false;
    }
    if (matches.Count == 1 || matches.Common > len) {
        WshShell_Size_t extra = matches.Count == 1 ? 1 : 0;
        if (matches.Common + extra >= WSH_SHELL_INTR_BUFF_LEN - offset) {
            WSH_SHELL_PRINT_WARN("Completion too long for buffer\r\n");
            return false;
        }
        WSH_SHELL_MEMCPY(token + len, matches.Names[0] + len, matches.Common - len);
        if (extra)
            token[matches.Common] = ' ';
        token[matches.Common + extra] = '\0';
        return true;
    }

    WSH_SHELL_PRINT_SYS("%.*s /autocomplete %s: ", (int)n, pad, values ? "values" : "matches");
    for (WshShell_Size_t i = 0; i < matches.Count && i < WSH_SHELL_ARR_LEN(matches.Names); i++)
        WSH_SHELL_PRINT("[%s] ", matches.Names[i]);
    WSH_SHELL_PRINT("%s\r\n", matches.Count > WSH_SHELL_ARR_LEN(matches.Names) ? "..." : "");
    return false;
}

#else /* WSH_SHELL_AUTOCOMPLETE */

/*
 * Autocomplete compiled out. Returning false makes the Tab handler redraw the
 * prompt + input, so emit the notice on its own line first (leading newline)
 * to avoid gluing it onto the current input. Returning false (not true) is what
 * triggers that redraw.
 */
WshShell_Bool_t WshShellAutocomplete_Try(WshShell_Char_t* pInBuff, WshShell_Size_t inBuffLen,
                                         const WshShellCmd_Table_t* pcShellCommands) {
    (void)inBuffLen;
    WSH_SHELL_ASSERT(pInBuff && pcShellCommands);
    if (!pInBuff || !pcShellCommands)
        return false;

    WSH_SHELL_PRINT("\r\n");
    WSH_SHELL_PRINT_WARN("autocomplete disabled\r\n");

    return false;
}

#endif /* WSH_SHELL_AUTOCOMPLETE */
