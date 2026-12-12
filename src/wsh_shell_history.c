#include "wsh_shell_history.h"
#include "wsh_shell_io.h"

#if WSH_SHELL_HISTORY

#if WSH_SHELL_HISTORY_BUFF_SIZE < 3
#error History needs a character, a terminator and a ring boundary
#endif

static WshShell_Bool_t WshShellHistory_IndicesValid(const WshShellHistory_Data_t* data) {
    return data->HeadIdx < sizeof(data->StorageBuff) && data->TailIdx < sizeof(data->StorageBuff) &&
           data->LastSavedCmdIdx < sizeof(data->StorageBuff);
}

static void WshShellHistory_CalcHashAndWrite(WshShellHistoryIO_t* pHistIO, WshShellHistory_t* history) {
    if (!pHistIO->Write)
        return;

    history->Hash = WshShellMisc_CalcJenkinsHash((const WshShell_U8_t*)&history->Data, sizeof(history->Data));
    pHistIO->Write(*history);
}

void WshShellHistory_Init(WshShellHistoryIO_t* pHistIO, WshShellHistory_ReadHandler_t readFn,
                          WshShellHistory_WriteHandler_t writeFn) {
    WSH_SHELL_ASSERT(pHistIO && readFn && writeFn);
    if (!pHistIO || !readFn || !writeFn)
        return;

    pHistIO->Read  = readFn;
    pHistIO->Write = writeFn;

    WshShellHistory_t extHistory = pHistIO->Read();
    WshShell_U32_t extHash = WshShellMisc_CalcJenkinsHash((WshShell_U8_t*)&extHistory.Data, sizeof(extHistory.Data));

    if (extHash != extHistory.Hash || !WshShellHistory_IndicesValid(&extHistory.Data)) {
        WSH_SHELL_MEMSET(&extHistory, 0, sizeof(extHistory));
        WshShellHistory_CalcHashAndWrite(pHistIO, &extHistory);
    }
}

static void WshShellHistory_IncrIdx(WshShell_Size_t* pIdx) {
    WSH_SHELL_ASSERT(pIdx);

    if (++(*pIdx) >= WSH_SHELL_HISTORY_BUFF_SIZE)
        *pIdx = 0;
}

static void WshShellHistory_DecrIdx(WshShell_Size_t* pIdx) {
    WSH_SHELL_ASSERT(pIdx);

    *pIdx = *pIdx == 0 ? WSH_SHELL_HISTORY_BUFF_SIZE - 1 : *pIdx - 1;
}

static void WshShellHistory_GetTokenFromBuffer(WshShell_Char_t* pDst, const WshShell_Char_t* pcSrc,
                                               WshShell_Size_t tokStartIdx, WshShell_Size_t tokLen) {
    WSH_SHELL_ASSERT(pDst && pcSrc && tokLen > 0);

    WshShell_Size_t readIdx = tokStartIdx;
    for (WshShell_Size_t tokIdx = 0; tokIdx < tokLen; tokIdx++) {
        pDst[tokIdx] = pcSrc[readIdx];
        WshShellHistory_IncrIdx(&readIdx);
    }
    pDst[tokLen] = '\0';
}

void WshShellHistory_SaveCmd(WshShellHistoryIO_t* pHistIO, const WshShell_Char_t* pcCmdStr, WshShell_Size_t cmdStrLen) {
    WSH_SHELL_ASSERT(pHistIO && pcCmdStr);
    /* Leave room for both the terminator and the boundary of the oldest entry. */
    if (!pHistIO || !pHistIO->Read || !pcCmdStr || !cmdStrLen || cmdStrLen >= WSH_SHELL_HISTORY_BUFF_SIZE - 1)
        return;

    WshShellHistory_t history    = pHistIO->Read();
    WshShellHistory_Data_t* data = &history.Data;
    if (!WshShellHistory_IndicesValid(data))
        return;

    WshShell_Size_t pos     = data->LastSavedCmdIdx;
    WshShell_Size_t matched = 0;
    while (matched < cmdStrLen && pcCmdStr[matched] == data->StorageBuff[pos]) {
        WshShellHistory_IncrIdx(&pos);
        matched++;
    }

    if (matched != cmdStrLen || data->StorageBuff[pos] != '\0') {
        data->LastSavedCmdIdx = data->HeadIdx;
        for (WshShell_Size_t i = 0; i < cmdStrLen; i++) {
            data->StorageBuff[data->HeadIdx] = pcCmdStr[i];
            WshShellHistory_IncrIdx(&data->HeadIdx);
        }
        data->StorageBuff[data->HeadIdx] = '\0';
        WshShellHistory_IncrIdx(&data->HeadIdx);
    } else if (data->TailIdx == data->HeadIdx && data->PrevDir == WSH_SHELL_HIST_CMD_PREV && !data->LimitIsReached) {
        return;
    }

    data->TailIdx        = data->HeadIdx;
    data->PrevDir        = WSH_SHELL_HIST_CMD_PREV;
    data->LimitIsReached = false;
    WshShellHistory_CalcHashAndWrite(pHistIO, &history);
}

static WshShell_Size_t WshShellHistory_GetPrevToken(WshShellHistory_Data_t* pHistData, WshShell_Size_t* pTokenIdx) {
    WSH_SHELL_ASSERT(pHistData && pTokenIdx);

    const WshShell_Char_t* pBuff = pHistData->StorageBuff;
    WshShell_Size_t head         = pHistData->HeadIdx;
    WshShell_Size_t tail         = pHistData->TailIdx;

    WshShellHistory_DecrIdx(&tail);
    while (pBuff[tail] == '\0') {
        if (tail == head)
            return 0;

        WshShellHistory_DecrIdx(&tail);
    }

    WshShell_Size_t tokLen = 0;
    while (pBuff[tail] != '\0') {
        if (tail == head)
            return 0;

        WshShellHistory_DecrIdx(&tail);
        tokLen++;
    }

    WshShellHistory_IncrIdx(&tail);
    pHistData->TailIdx = tail;
    *pTokenIdx         = tail;

    return tokLen;
}

static WshShell_Size_t WshShellHistory_GetNextToken(WshShellHistory_Data_t* pHistData, WshShell_Size_t* pTokenIdx) {
    WSH_SHELL_ASSERT(pHistData && pTokenIdx);

    WshShell_Size_t tail = pHistData->TailIdx;
    if (tail == pHistData->HeadIdx)
        return 0;  // If tail reached head, no more commands

    *pTokenIdx = tail;

    WshShell_Size_t tokLen       = 0;
    const WshShell_Char_t* pBuff = pHistData->StorageBuff;
    while (pBuff[tail] != '\0') {
        if (tail == pHistData->HeadIdx)
            return 0;

        WshShellHistory_IncrIdx(&tail);
        tokLen++;
    }

    WshShellHistory_IncrIdx(&tail);
    pHistData->TailIdx = tail;
    return tokLen;
}

static WshShell_Size_t WshShellHistory_GetCmd(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                              WshShell_Size_t outBuffSize, WSH_SHELL_HIST_CMD_DIR_t dir) {
    WSH_SHELL_ASSERT(pHistIO && pOutBuff && outBuffSize > 0);
    if (!pHistIO || !pOutBuff || outBuffSize == 0)
        return 0;

    if (!pHistIO->Read)
        return 0;

    WshShellHistory_t hist = pHistIO->Read();
    if (!WshShellHistory_IndicesValid(&hist.Data))
        return 0;

    WshShell_Size_t tokIdx = 0;
    WshShell_Size_t tokLen = 0;

    if (dir == WSH_SHELL_HIST_CMD_PREV) {
        tokLen = WshShellHistory_GetPrevToken(&hist.Data, &tokIdx);
        if (hist.Data.PrevDir == WSH_SHELL_HIST_CMD_NEXT && !hist.Data.LimitIsReached)
            tokLen = WshShellHistory_GetPrevToken(&hist.Data, &tokIdx);
    } else {
        tokLen = WshShellHistory_GetNextToken(&hist.Data, &tokIdx);
        if (hist.Data.PrevDir == WSH_SHELL_HIST_CMD_PREV && !hist.Data.LimitIsReached)
            tokLen = WshShellHistory_GetNextToken(&hist.Data, &tokIdx);
    }

    if (tokLen != 0 && tokLen < outBuffSize) {
        hist.Data.LimitIsReached = false;
        WshShellHistory_GetTokenFromBuffer(pOutBuff, hist.Data.StorageBuff, tokIdx, tokLen);
    } else {
        hist.Data.LimitIsReached = true;
        pOutBuff[0]              = '\0';
        tokLen                   = 0;
    }

    hist.Data.PrevDir = dir;
    WshShellHistory_CalcHashAndWrite(pHistIO, &hist);
    return tokLen;
}

WshShell_Size_t WshShellHistory_GetPrevCmd(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                           WshShell_Size_t outBuffSize) {
    return WshShellHistory_GetCmd(pHistIO, pOutBuff, outBuffSize, WSH_SHELL_HIST_CMD_PREV);
}

WshShell_Size_t WshShellHistory_GetNextCmd(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                           WshShell_Size_t outBuffSize) {
    return WshShellHistory_GetCmd(pHistIO, pOutBuff, outBuffSize, WSH_SHELL_HIST_CMD_NEXT);
}

/* Rewind a local snapshot without changing the user's navigation position. */
static WshShell_Size_t WshShellHistory_Rewind(WshShellHistory_Data_t* data) {
    if (!WshShellHistory_IndicesValid(data))
        return 0;
    data->TailIdx = data->HeadIdx;
    WshShell_Size_t idx;
    WshShell_Size_t count = 0;
    while (WshShellHistory_GetPrevToken(data, &idx))
        count++;
    return count;
}

WshShell_Size_t WshShellHistory_GetTokenNum(WshShellHistoryIO_t* pHistIO) {
    if (!pHistIO || !pHistIO->Read)
        return 0;
    WshShellHistory_t hist = pHistIO->Read();
    return WshShellHistory_Rewind(&hist.Data);
}

#if WSH_SHELL_DEF_COMMAND
void WshShellHistory_Print(WshShellHistoryIO_t* pHistIO) {
    if (!pHistIO || !pHistIO->Read)
        return;
    WshShellHistory_t hist = pHistIO->Read();
    WshShell_Size_t count  = WshShellHistory_Rewind(&hist.Data);
#if WSH_SHELL_SUBCOMMANDS
    WSH_SHELL_PRINT("History (%d):\r\n", (int)count);
#endif
    for (WshShell_Size_t i = 0; i < count; i++) {
        WshShell_Size_t idx;
        WshShell_Size_t len = WshShellHistory_GetNextToken(&hist.Data, &idx);
        if (!len)
            break;
        /* Print both parts of a wrapped command without a line-sized copy. */
        WshShell_Size_t first = sizeof(hist.Data.StorageBuff) - idx;
        if (first > len)
            first = len;
        WSH_SHELL_PRINT("  [%2d] %.*s%.*s\r\n", (int)(i + 1), (int)first, hist.Data.StorageBuff + idx,
                        (int)(len - first), hist.Data.StorageBuff);
    }
}
#endif

WshShell_Size_t WshShellHistory_GetTokenByIndex(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                                WshShell_Size_t outBuffSize, WshShell_Size_t index) {
    WSH_SHELL_ASSERT(pHistIO && pOutBuff && outBuffSize > 0);
    if (!pHistIO || !pOutBuff || outBuffSize == 0)
        return 0;

    if (!pHistIO->Read)
        return 0;

    WshShellHistory_t hist        = pHistIO->Read();
    WshShellHistory_Data_t* pHist = &hist.Data;
    if (!WshShellHistory_IndicesValid(pHist))
        return 0;

    /* Set start position on last cmd for search */
    pHist->TailIdx = pHist->HeadIdx;

    WshShell_Size_t tokIdx = 0;
    WshShell_Size_t tokLen = 0;

    for (WshShell_Size_t idx = 0; idx <= index; idx++) {
        tokLen = WshShellHistory_GetPrevToken(pHist, &tokIdx);
        if (tokLen == 0)
            return 0;
    }

    if (tokLen >= outBuffSize)
        return 0;

    WshShellHistory_GetTokenFromBuffer(pOutBuff, pHist->StorageBuff, tokIdx, tokLen);
    return tokLen;
}

void WshShellHistory_Flush(WshShellHistoryIO_t* pHistIO) {
    WSH_SHELL_ASSERT(pHistIO);
    if (!pHistIO)
        return;

    WshShellHistory_t history = {0};
    WshShellHistory_CalcHashAndWrite(pHistIO, &history);
}

#else /* WSH_SHELL_HISTORY */

void WshShellHistory_Init(WshShellHistoryIO_t* pHistIO, WshShellHistory_ReadHandler_t readFn,
                          WshShellHistory_WriteHandler_t writeFn) {
    (void)(pHistIO);
    (void)(readFn);
    (void)(writeFn);
}

void WshShellHistory_SaveCmd(WshShellHistoryIO_t* pHistIO, const WshShell_Char_t* pcCmdStr, WshShell_Size_t cmdStrLen) {
    (void)(pHistIO);
    (void)(pcCmdStr);
    (void)(cmdStrLen);
}

WshShell_Size_t WshShellHistory_GetPrevCmd(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                           WshShell_Size_t outBuffSize) {
    (void)(pHistIO);
    (void)(pOutBuff);
    (void)(outBuffSize);

    return 0;
}

WshShell_Size_t WshShellHistory_GetNextCmd(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                           WshShell_Size_t outBuffSize) {
    (void)(pHistIO);
    (void)(pOutBuff);
    (void)(outBuffSize);

    return 0;
}

WshShell_Size_t WshShellHistory_GetTokenNum(WshShellHistoryIO_t* pHistIO) {
    (void)(pHistIO);

    return 0;
}

WshShell_Size_t WshShellHistory_GetTokenByIndex(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                                WshShell_Size_t outBuffSize, WshShell_Size_t index) {
    (void)(pHistIO);
    (void)(pOutBuff);
    (void)(outBuffSize);
    (void)(index);

    return 0;
}

void WshShellHistory_Flush(WshShellHistoryIO_t* pHistIO) {
    (void)(pHistIO);
}

#endif /* WSH_SHELL_HISTORY */
