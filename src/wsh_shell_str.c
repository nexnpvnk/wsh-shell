#include "wsh_shell_str.h"
#include "wsh_shell_io.h"
#include <limits.h>

WshShell_Bool_t WshShellStr_IsPrintableAscii(WshShell_Char_t ch) {
    return (bool)(ch >= ' ' && ch <= '~');  // ASCII printable range
}

WshShell_Char_t* WshShellStr_TrimString(WshShell_Char_t* pString, WshShell_Size_t len) {
    WSH_SHELL_ASSERT(pString);
    if (!pString)
        return pString;

    WshShell_Char_t* end = pString + len;
    while (pString < end && (*pString == ' ' || *pString == '\t'))
        pString++;
    while (end > pString && (end[-1] == ' ' || end[-1] == '\t'))
        *--end = '\0';
    return pString;
}

void WshShellStr_ParseToArgcArgv(WshShell_Char_t* pStr, WshShell_Size_t* pArgNum, const WshShell_Char_t* pArgBuff[],
                                 WshShell_Size_t maxArgNum) {
    WSH_SHELL_ASSERT(pStr && pArgNum && pArgBuff && maxArgNum > 0);
    if (!pStr || !pArgNum || !pArgBuff || maxArgNum == 0)
        return;

    *pArgNum                 = 0;
    WshShell_Bool_t inQuotes = false;
    WshShell_Bool_t inToken  = false;
    for (WshShell_Char_t* p = pStr; *p; p++) {
        if (*p == '"' || (!inQuotes && (*p == ' ' || *p == '\t'))) {
            if (*p == '"')
                inQuotes = !inQuotes;
            *p      = '\0';
            inToken = false;
        } else if (!inToken) {
            if (*pArgNum == maxArgNum) {
                WSH_SHELL_PRINT_ERR("Parse error: too many arguments\r\n");
                *pArgNum = 0;
                return;
            }
            pArgBuff[(*pArgNum)++] = p;
            inToken                = true;
        }
    }
    if (inQuotes) {
        WSH_SHELL_PRINT_ERR("Parse error: unclosed quote\r\n");
        *pArgNum = 0;
    }
}

void WshShellStr_IncrInterCnt(WshShell_Size_t* pInterCnt, WshShell_Size_t buffSize) {
    WSH_SHELL_ASSERT(pInterCnt && buffSize > 0);
    if (!pInterCnt || buffSize == 0)
        return;

    if (*pInterCnt < buffSize - 1)
        (*pInterCnt)++;
}

void WshShellStr_DecrInterCnt(WshShell_Size_t* pInterCnt) {
    WSH_SHELL_ASSERT(pInterCnt);
    if (!pInterCnt)
        return;

    if (*pInterCnt > 0)
        (*pInterCnt)--;
}

void WshShellStr_AccessBitsToStr(WshShell_Size_t access, WshShell_Char_t* pOutStr) {
    WSH_SHELL_ASSERT(pOutStr);
    if (!pOutStr)
        return;

    pOutStr[0] = (access & WSH_SHELL_OPT_ACCESS_READ) ? 'r' : '-';
    pOutStr[1] = (access & WSH_SHELL_OPT_ACCESS_WRITE) ? 'w' : '-';
    pOutStr[2] = (access & WSH_SHELL_OPT_ACCESS_EXECUTE) ? 'x' : '-';
    pOutStr[3] = (access & WSH_SHELL_OPT_ACCESS_ADMIN) ? 'A' : '-';
    pOutStr[4] = '\0';
}

void WshShellStr_GroupBitsToStr(WshShell_Size_t group, WshShell_Size_t groupMaxNum, WshShell_Char_t* pOutStr) {
    WSH_SHELL_ASSERT(pOutStr);
    if (!pOutStr)
        return;

    while (groupMaxNum) {
        WshShell_Size_t bit = --groupMaxNum;
        WshShell_Bool_t set = bit < sizeof(group) * CHAR_BIT && (group & ((WshShell_Size_t)1 << bit));
        *pOutStr++          = (group == WSH_SHELL_CMD_GROUP_ALL || set) ? '*' : '-';
    }
    *pOutStr = '\0';
}
