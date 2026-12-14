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

#if !WSH_SHELL_HISTORY_RAM_ONLY
static void WshShellHistory_CalcHashAndWrite(WshShellHistoryIO_t* pHistIO, WshShellHistory_t* history) {
    if (!pHistIO->Write)
        return;

    history->Hash = WshShellMisc_CalcJenkinsHash((const WshShell_U8_t*)&history->Data, sizeof(history->Data));
    pHistIO->Write(*history);
}
#endif

void WshShellHistory_Init(WshShellHistoryIO_t* pHistIO, WshShellHistory_ReadHandler_t readFn,
                          WshShellHistory_WriteHandler_t writeFn) {
#if WSH_SHELL_HISTORY_RAM_ONLY
    (void)readFn;
    (void)writeFn;
    WshShellHistory_Flush(pHistIO);
#else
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
#endif
}

/* Initialize a snapshot directly from Read in the caller's frame. Assigning
 * through a helper's output pointer can cost a second ring-sized temporary. */
#if WSH_SHELL_HISTORY_RAM_ONLY
#define WSH_SHELL_HISTORY_LOAD(io, data) WshShellHistory_Data_t* data = &(io)->Data
#else
#define WSH_SHELL_HISTORY_LOAD(io, data)         \
    WshShellHistory_t snapshot   = (io)->Read(); \
    WshShellHistory_Data_t* data = &snapshot.Data
#endif

static WshShell_Bool_t WshShellHistory_CanRead(const WshShellHistoryIO_t* io) {
#if WSH_SHELL_HISTORY_RAM_ONLY
    return io != NULL;
#else
    return io && io->Read;
#endif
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
    if (!pcCmdStr || !cmdStrLen || cmdStrLen >= WSH_SHELL_HISTORY_BUFF_SIZE - 1)
        return;

    if (!WshShellHistory_CanRead(pHistIO))
        return;
    WSH_SHELL_HISTORY_LOAD(pHistIO, data);
    if (!WshShellHistory_IndicesValid(data))
        return;

    WshShell_Size_t pos     = data->LastSavedCmdIdx;
    WshShell_Size_t matched = 0;
    while (matched < cmdStrLen && pcCmdStr[matched] == data->StorageBuff[pos]) {
        WshShellHistory_IncrIdx(&pos);
        matched++;
    }

    if (matched != cmdStrLen || data->StorageBuff[pos] != '\0') {
        WshShell_Size_t head  = data->HeadIdx;
        data->LastSavedCmdIdx = head;
        for (WshShell_Size_t i = 0; i < cmdStrLen; i++) {
            data->StorageBuff[head] = pcCmdStr[i];
            WshShellHistory_IncrIdx(&head);
        }
        data->StorageBuff[head] = '\0';
        WshShellHistory_IncrIdx(&head);
        data->HeadIdx = head;
    } else if (data->TailIdx == data->HeadIdx && data->PrevDir == WSH_SHELL_HIST_CMD_PREV && !data->LimitIsReached) {
        return;
    }

    data->TailIdx        = data->HeadIdx;
    data->PrevDir        = WSH_SHELL_HIST_CMD_PREV;
    data->LimitIsReached = false;
#if !WSH_SHELL_HISTORY_RAM_ONLY
    WshShellHistory_CalcHashAndWrite(pHistIO, &snapshot);
#endif
}

static WshShell_Size_t WshShellHistory_GetPrevToken(const WshShellHistory_Data_t* pHistData,
                                                    WshShellHistory_Index_t* position, WshShell_Size_t* pTokenIdx) {
    WSH_SHELL_ASSERT(pHistData && pTokenIdx);

    const WshShell_Char_t* pBuff = pHistData->StorageBuff;
    WshShell_Size_t head         = pHistData->HeadIdx;
    WshShell_Size_t tail         = *position;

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
    *position  = tail;
    *pTokenIdx = tail;

    return tokLen;
}

static WshShell_Size_t WshShellHistory_GetNextToken(const WshShellHistory_Data_t* pHistData,
                                                    WshShellHistory_Index_t* position, WshShell_Size_t* pTokenIdx) {
    WSH_SHELL_ASSERT(pHistData && pTokenIdx);

    WshShell_Size_t tail = *position;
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
    *position = tail;
    return tokLen;
}

static WshShell_Size_t WshShellHistory_GetCmd(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                              WshShell_Size_t outBuffSize, WSH_SHELL_HIST_CMD_DIR_t dir) {
    WSH_SHELL_ASSERT(pHistIO && pOutBuff && outBuffSize > 0);
    if (!pHistIO || !pOutBuff || outBuffSize == 0)
        return 0;

    if (!WshShellHistory_CanRead(pHistIO))
        return 0;
    WSH_SHELL_HISTORY_LOAD(pHistIO, data);
    if (!WshShellHistory_IndicesValid(data))
        return 0;
    WshShell_Size_t tokIdx = 0;
    WshShell_Size_t tokLen = 0;

    if (dir == WSH_SHELL_HIST_CMD_PREV) {
        tokLen = WshShellHistory_GetPrevToken(data, &data->TailIdx, &tokIdx);
        if (data->PrevDir == WSH_SHELL_HIST_CMD_NEXT && !data->LimitIsReached)
            tokLen = WshShellHistory_GetPrevToken(data, &data->TailIdx, &tokIdx);
    } else {
        tokLen = WshShellHistory_GetNextToken(data, &data->TailIdx, &tokIdx);
        if (data->PrevDir == WSH_SHELL_HIST_CMD_PREV && !data->LimitIsReached)
            tokLen = WshShellHistory_GetNextToken(data, &data->TailIdx, &tokIdx);
    }

    if (tokLen != 0 && tokLen < outBuffSize) {
        data->LimitIsReached = false;
        WshShellHistory_GetTokenFromBuffer(pOutBuff, data->StorageBuff, tokIdx, tokLen);
    } else {
        data->LimitIsReached = true;
        pOutBuff[0]          = '\0';
        tokLen               = 0;
    }

    data->PrevDir = dir;
#if !WSH_SHELL_HISTORY_RAM_ONLY
    WshShellHistory_CalcHashAndWrite(pHistIO, &snapshot);
#endif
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

/* Read-only operations walk a private cursor, never the navigation cursor. */
static WshShell_Size_t WshShellHistory_Rewind(const WshShellHistory_Data_t* data, WshShellHistory_Index_t* position) {
    *position = data->HeadIdx;
    WshShell_Size_t idx;
    WshShell_Size_t count = 0;
    while (WshShellHistory_GetPrevToken(data, position, &idx))
        count++;
    return count;
}

WshShell_Size_t WshShellHistory_GetTokenNum(WshShellHistoryIO_t* pHistIO) {
    WshShellHistory_Index_t position;
    if (!WshShellHistory_CanRead(pHistIO))
        return 0;
    WSH_SHELL_HISTORY_LOAD(pHistIO, data);
    return WshShellHistory_IndicesValid(data) ? WshShellHistory_Rewind(data, &position) : 0;
}

#if WSH_SHELL_DEF_COMMAND
void WshShellHistory_Print(WshShellHistoryIO_t* pHistIO) {
    WshShellHistory_Index_t position;
    if (!WshShellHistory_CanRead(pHistIO))
        return;
    WSH_SHELL_HISTORY_LOAD(pHistIO, data);
    if (!WshShellHistory_IndicesValid(data))
        return;
    WshShell_Size_t count = WshShellHistory_Rewind(data, &position);
#if WSH_SHELL_SUBCOMMANDS
    WSH_SHELL_PRINT("History (%d):\r\n", (int)count);
#endif
    for (WshShell_Size_t i = 0; i < count; i++) {
        WshShell_Size_t idx;
        WshShell_Size_t len = WshShellHistory_GetNextToken(data, &position, &idx);
        if (!len)
            break;
        /* Print both parts of a wrapped command without a line-sized copy. */
        WshShell_Size_t first = sizeof(data->StorageBuff) - idx;
        if (first > len)
            first = len;
        WSH_SHELL_PRINT("  [%2d] %.*s%.*s\r\n", (int)(i + 1), (int)first, data->StorageBuff + idx, (int)(len - first),
                        data->StorageBuff);
    }
}
#endif

WshShell_Size_t WshShellHistory_GetTokenByIndex(WshShellHistoryIO_t* pHistIO, WshShell_Char_t* pOutBuff,
                                                WshShell_Size_t outBuffSize, WshShell_Size_t index) {
    WSH_SHELL_ASSERT(pHistIO && pOutBuff && outBuffSize > 0);
    if (!pHistIO || !pOutBuff || outBuffSize == 0)
        return 0;

    if (!WshShellHistory_CanRead(pHistIO))
        return 0;
    WSH_SHELL_HISTORY_LOAD(pHistIO, pHist);
    if (!WshShellHistory_IndicesValid(pHist))
        return 0;
    WshShellHistory_Index_t position = pHist->HeadIdx;
    WshShell_Size_t tokIdx           = 0;
    WshShell_Size_t tokLen           = 0;

    for (WshShell_Size_t idx = 0; idx <= index; idx++) {
        tokLen = WshShellHistory_GetPrevToken(pHist, &position, &tokIdx);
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

#if WSH_SHELL_HISTORY_RAM_ONLY
    WSH_SHELL_MEMSET(&pHistIO->Data, 0, sizeof(pHistIO->Data));
#else
    if (pHistIO->Write) {
        WshShellHistory_t history = {0};
        WshShellHistory_CalcHashAndWrite(pHistIO, &history);
    }
#endif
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
