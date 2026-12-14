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

    if (pCommandLine->CursorPos < pCommandLine->Len &&
        pCommandLine->CursorPos < sizeof(pCommandLine->Buff) - 1) {
        WSH_SHELL_WRITE_LITERAL(WSH_SHELL_ESC_ARROW_RIGHT);
        pCommandLine->CursorPos++;
    }
}

static void WshShellEsc_ArrowLeft(WshShellHistoryIO_t* pHistIO, WshShellIO_CommandLine_t* pCommandLine) {
    (void)pHistIO;

    WSH_SHELL_ASSERT(pCommandLine);
    if (!pCommandLine)
        return;

    if (pCommandLine->CursorPos > 0) {
        WSH_SHELL_WRITE_LITERAL(WSH_SHELL_ESC_ARROW_LEFT);
        pCommandLine->CursorPos--;
    }
}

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
    /* Only plain CSI arrows and CSI 3 ~ are editable. A parameterized or
     * overlong sequence must never execute its final byte as a plain key. */
    if (!pHistIO || count >= sizeof(pEscStorage->Buff) || count < 2 || pEscStorage->Buff[1] != '[')
        return;
    if (count == 3 && symbol == '~' && pEscStorage->Buff[2] == '3') {
        WshShellIO_RemoveRightSymbol(pCommandLine);
        return;
    }
    if (count != 2)
        return;
    switch (symbol) {
        case 'A':
            WshShellEsc_ArrowUp(pHistIO, pCommandLine);
            break;
        case 'B':
            WshShellEsc_ArrowDown(pHistIO, pCommandLine);
            break;
        case 'C':
            WshShellEsc_ArrowRight(pHistIO, pCommandLine);
            break;
        case 'D':
            WshShellEsc_ArrowLeft(pHistIO, pCommandLine);
            break;
        default:
            break;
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
