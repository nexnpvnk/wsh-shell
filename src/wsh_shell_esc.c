#include "wsh_shell_esc.h"

#if WSH_SHELL_HISTORY

static void WshShellEsc_ArrowUp(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    WSH_SHELL_ASSERT(pHistIO && pCommandLine);
    if (!pHistIO || !pCommandLine)
        return;

    WshShellHistory_GetPrevCmd(pHistIO, pCommandLine->Buff, WSH_SHELL_INTR_BUFF_LEN);
    WshShellIO_RefreshConsoleFromInterBuff(pCommandLine);

    return;
}

static void WshShellEsc_ArrowDown(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    WSH_SHELL_ASSERT(pHistIO && pCommandLine);
    if (!pHistIO || !pCommandLine)
        return;

    WshShellHistory_GetNextCmd(pHistIO, pCommandLine->Buff, WSH_SHELL_INTR_BUFF_LEN);
    WshShellIO_RefreshConsoleFromInterBuff(pCommandLine);

    return;
}

#else /* WSH_SHELL_HISTORY */

static void WshShellEsc_ArrowUp(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    return;
}

static void WshShellEsc_ArrowDown(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    return;
}

#endif /* WSH_SHELL_HISTORY */

static void WshShellEsc_ArrowRight(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    (void)pHistIO;

    WSH_SHELL_ASSERT(pCommandLine);
    if (!pCommandLine)
        return;

    if (pCommandLine->CursorPos < pCommandLine->Len) {
        WSH_SHELL_PRINT(WSH_SHELL_ESC_ARROW_RIGHT);
        WshShellStr_IncrInterCnt(&(pCommandLine->CursorPos), WSH_SHELL_INTR_BUFF_LEN);
    }
}

static void WshShellEsc_ArrowLeft(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    (void)pHistIO;

    WSH_SHELL_ASSERT(pCommandLine);
    if (!pCommandLine)
        return;

    if (pCommandLine->CursorPos > 0) {
        WSH_SHELL_PRINT(WSH_SHELL_ESC_ARROW_LEFT);
        WshShellStr_DecrInterCnt(&(pCommandLine->CursorPos));
    }
}

static void WshShellEsc_Delete(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* line) {
    if (line->CursorPos < line->Len) {
        WshShellEsc_ArrowRight(pHistIO, line);
        WshShellIO_RemoveLeftSymbol(line);
    }
}

static const WshShellEsc_Action_t WshShellEsc_SeqHandlers[] = {
    {WSH_SHELL_ESC_ARROW_UP, WshShellEsc_ArrowUp},           {WSH_SHELL_ESC_ARROW_DOWN, WshShellEsc_ArrowDown},
    {WSH_SHELL_ESC_ARROW_LEFT, WshShellEsc_ArrowLeft},       {WSH_SHELL_ESC_ARROW_RIGHT, WshShellEsc_ArrowRight},
    {WSH_SHELL_ESC_SEQ_START_STR "[3~", WshShellEsc_Delete},
};

void WshShellEsc_Handler(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine,
                         WshShellEsc_Storage_t* pEscStorage, const WshShell_Char_t symbol) {
    if (!pCommandLine || !pEscStorage || !pEscStorage->Cnt)
        return;
    if (symbol == WSH_SHELL_ESC_SEQ_START_CHAR) {
        WshShellEsc_StartSeq(pEscStorage);
        return;
    }

    /* A null history interface consumes escape sequences without editing or
     * redrawing credentials. Finish unknown CSI sequences at the final byte. */
    WshShell_Size_t count = pEscStorage->Cnt;
    if (count < sizeof(pEscStorage->Buff))
        pEscStorage->Buff[count] = symbol;
    if ((count == 1 && (symbol == '[' || symbol == 'O')) || (count > 1 && symbol >= ' ' && symbol <= '?')) {
        if (count < sizeof(pEscStorage->Buff))
            pEscStorage->Cnt++;
        return;
    }

    pEscStorage->Cnt = 0;
    if (!pHistIO || count >= sizeof(pEscStorage->Buff))
        return;
    for (WshShell_Size_t i = 0; i < WSH_SHELL_ARR_LEN(WshShellEsc_SeqHandlers); i++) {
        const WshShell_Char_t* seq = WshShellEsc_SeqHandlers[i].Sequence;
        if (WSH_SHELL_STRLEN(seq) == count + 1 && WSH_SHELL_MEMCMP(seq, pEscStorage->Buff, count + 1) == 0) {
            WshShellEsc_SeqHandlers[i].Handler(pHistIO, pCommandLine);
            return;
        }
    }
}

void WshShellEsc_StartSeq(WshShellEsc_Storage_t* pEscStorage) {
    WSH_SHELL_ASSERT(pEscStorage);
    if (!pEscStorage)
        return;

    pEscStorage->Cnt     = 1;
    pEscStorage->Buff[0] = WSH_SHELL_ESC_SEQ_START_CHAR;
}

WshShell_Bool_t WshShellEsc_IsSeqStarted(const WshShellEsc_Storage_t* pcEscStorage) {
    WSH_SHELL_ASSERT(pcEscStorage);
    if (!pcEscStorage)
        return false;

    return (WshShell_Bool_t)(pcEscStorage->Cnt > 0 && pcEscStorage->Buff[0] == WSH_SHELL_ESC_SEQ_START_CHAR);
}
