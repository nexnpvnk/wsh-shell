#include "wsh_shell_io.h"
#include "wsh_shell_str.h"

#ifndef WSH_SHELL_ANSI_EDIT
#define WSH_SHELL_ANSI_EDIT 0
#endif

#ifndef WSH_SHELL_MEMMOVE
#define WSH_SHELL_MEMMOVE memmove
#endif

#if WSH_SHELL_INTR_BUFF_LEN < 2
#error WSH_SHELL_INTR_BUFF_LEN must hold a character and a terminator
#endif

#ifdef WSH_SHELL_VPRINT_TAGGED
void WshShellIO_PrintTagged(WSH_SHELL_PRINT_t level, const char* format, ...) {
    const char* tag;
    switch (level) {
#if WSH_SHELL_PRINT_INFO_ENABLE
        case WSH_SHELL_PRINT_INFO:
            tag = WSH_SHELL_LOG_TAG_INFO;
            break;
#endif
#if WSH_SHELL_PRINT_WARN_ENABLE
        case WSH_SHELL_PRINT_WARN:
            tag = WSH_SHELL_LOG_TAG_WARN;
            break;
#endif
#if WSH_SHELL_PRINT_ERR_ENABLE
        case WSH_SHELL_PRINT_ERR:
            tag = WSH_SHELL_LOG_TAG_ERR;
            break;
#endif
        default:
            return;
    }

    va_list args;
    va_start(args, format);
    WSH_SHELL_VPRINT_TAGGED(tag, format, args);
    va_end(args);
}
#endif

void WshShellIO_ClearInterBuff(WshShellIO_CommandLine_t* pCommandLine) {
    WSH_SHELL_ASSERT(pCommandLine);
    if (!pCommandLine)
        return;

    WSH_SHELL_MEMSET(pCommandLine->Buff, 0, sizeof(pCommandLine->Buff));
    pCommandLine->Len       = 0;
    pCommandLine->CursorPos = 0;
}

/* Validate once for both the public write-only API and interactive echo. */
static WshShell_Bool_t WshShellIO_TryWrite(WshShellIO_CommandLine_t* pCommandLine, WshShell_Char_t symbol) {
    WSH_SHELL_ASSERT(pCommandLine);
    if (!pCommandLine || pCommandLine->CursorPos > pCommandLine->Len ||
        pCommandLine->Len >= sizeof(pCommandLine->Buff) - 1)
        return false;

    WshShell_Char_t* cursor = pCommandLine->Buff + pCommandLine->CursorPos;
    if (pCommandLine->CursorPos < pCommandLine->Len)
        WSH_SHELL_MEMMOVE(cursor + 1, cursor, pCommandLine->Len - pCommandLine->CursorPos);
    *cursor = symbol;
    pCommandLine->CursorPos++;
    pCommandLine->Buff[++pCommandLine->Len] = '\0';
    return true;
}

void WshShellIO_WriteToInterBuff(WshShellIO_CommandLine_t* pCommandLine, WshShell_Char_t symbol) {
    (void)WshShellIO_TryWrite(pCommandLine, symbol);
}

void WshShellIO_PrintInterBuff(const WshShellIO_CommandLine_t* pcCommandLine) {
    WSH_SHELL_ASSERT(pcCommandLine);
    if (!pcCommandLine)
        return;

    WSH_SHELL_PRINT("%s", pcCommandLine->Buff);
}

void WshShellIO_RefreshConsoleFromInterBuff(WshShellIO_CommandLine_t* pCommandLine) {
    WSH_SHELL_ASSERT(pCommandLine);
    if (!pCommandLine)
        return;

    if (pCommandLine->CursorPos)
        WSH_SHELL_PRINT(WSH_SHELL_ESC_SEQ_START_STR "[%uD", (unsigned)pCommandLine->CursorPos);
    WSH_SHELL_WRITE_LITERAL(WSH_SHELL_ESC_CLEAR_RIGHT_FROM_CURS);
#if WSH_SHELL_CLEAR_USED_ONLY
    /* A shorter recall may leave part of the old line beyond the new NUL. */
    WshShell_Size_t oldLen = pCommandLine->Len;
#endif
    pCommandLine->Buff[sizeof(pCommandLine->Buff) - 1] = '\0';
    pCommandLine->Len                                  = WSH_SHELL_STRLEN(pCommandLine->Buff);
    pCommandLine->CursorPos = pCommandLine->Len;
#if WSH_SHELL_CLEAR_USED_ONLY
    if (oldLen > pCommandLine->Len && oldLen < sizeof(pCommandLine->Buff))
        WSH_SHELL_MEMSET(pCommandLine->Buff + pCommandLine->Len, 0, oldLen - pCommandLine->Len);
#endif
    WshShellIO_PrintInterBuff(pCommandLine);
}

static void WshShellIO_RemoveSymbol(WshShellIO_CommandLine_t* line, WshShell_Bool_t backspace) {
    WSH_SHELL_ASSERT(line);
    if (!line || line->CursorPos > line->Len || line->Len >= sizeof(line->Buff))
        return;

    if (backspace) {
        if (!line->CursorPos)
            return;
        line->CursorPos--;
    } else if (line->CursorPos == line->Len) {
        return;
    }

    /* Shift the suffix including its terminating NUL. */
    WshShell_Char_t* cursor = line->Buff + line->CursorPos;
    WSH_SHELL_MEMMOVE(cursor, cursor + 1, line->Len - line->CursorPos);
    line->Len--;
    if (backspace) {
#if WSH_SHELL_ANSI_EDIT
        WSH_SHELL_WRITE_LITERAL("\b" WSH_SHELL_ESC_DELETE_CHAR);
#else
        WSH_SHELL_PRINT("\b" WSH_SHELL_ESC_SAVE_CURSOR WSH_SHELL_ESC_CLEAR_RIGHT_FROM_CURS
                        "%s" WSH_SHELL_ESC_RESTORE_CURSOR, cursor);
#endif
    } else {
        WSH_SHELL_WRITE_LITERAL(WSH_SHELL_ESC_DELETE_CHAR);
    }
}

void WshShellIO_RemoveLeftSymbol(WshShellIO_CommandLine_t* pCommandLine) {
    WshShellIO_RemoveSymbol(pCommandLine, true);
}

void WshShellIO_RemoveRightSymbol(WshShellIO_CommandLine_t* pCommandLine) {
    WshShellIO_RemoveSymbol(pCommandLine, false);
}

void WshShellIO_InsertSymbol(WshShellIO_CommandLine_t* pCommandLine, WshShell_Char_t ch, WshShell_Bool_t starsOrChars) {
    if (!WshShellIO_TryWrite(pCommandLine, ch))
        return;
    if (pCommandLine->CursorPos == pCommandLine->Len || starsOrChars) {
        WSH_SHELL_PUTC(starsOrChars ? '*' : ch);
        return;
    }
#if WSH_SHELL_ANSI_EDIT
    /* ICH shifts the suffix right without moving the cursor. Echo advances it. */
#ifdef WSH_SHELL_WRITE
    WshShell_Char_t insert[] = WSH_SHELL_ESC_INSERT_CHAR;
    insert[sizeof(insert) - 1] = ch;
    WSH_SHELL_WRITE(insert, sizeof(insert));
#else
    WSH_SHELL_PRINT(WSH_SHELL_ESC_INSERT_CHAR "%c", ch);
#endif
#else
    WSH_SHELL_PRINT(WSH_SHELL_ESC_SAVE_CURSOR WSH_SHELL_ESC_CLEAR_RIGHT_FROM_CURS
                    "%s" WSH_SHELL_ESC_RESTORE_CURSOR WSH_SHELL_ESC_ARROW_RIGHT,
                    &pCommandLine->Buff[pCommandLine->CursorPos - 1]);
#endif
}
