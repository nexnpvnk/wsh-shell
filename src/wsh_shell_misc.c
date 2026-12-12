#include "wsh_shell_misc.h"
#include "wsh_shell_str.h"

/**
 * Jenkins hash function
 * https://en.wikipedia.org/wiki/Jenkins_hash_function
 */
WshShell_U32_t WshShellMisc_CalcJenkinsHash(const WshShell_U8_t* pcBuff, WshShell_Size_t len) {
    WSH_SHELL_ASSERT(pcBuff);

    WshShell_U32_t hash = 0;
    for (WshShell_Size_t idx = 0; idx < len; idx++) {
        hash += pcBuff[idx];
        hash += hash << 10;
        hash ^= hash >> 6;
    }

    hash += hash << 3;
    hash ^= hash >> 11;
    hash += hash << 15;

    return hash;
}

void WshShellMisc_HexDump(const WshShell_U8_t* pBuff, WshShell_Size_t len, WshShell_Size_t offset) {
    WSH_SHELL_ASSERT(pBuff || len == 0);
    if (!pBuff && len > 0)
        return;

#if WSH_HEXDUMP_COLS < 1
#error Hex dump requires at least one column
#endif
    static const char digits[] = "0123456789abcdef";
    /* One print/flush per row, including the optional gap after byte 8. */
    char row[4 * WSH_HEXDUMP_COLS + 16];
    while (len) {
        WshShell_Size_t count = len < WSH_HEXDUMP_COLS ? len : WSH_HEXDUMP_COLS;
        WshShellMisc_Hex32(row, (WshShell_U32_t)offset);
        row[8] = row[9] = ' ';
        char* out       = row + 10;
        for (WshShell_Size_t j = 0; j < WSH_HEXDUMP_COLS; j++) {
            *out++ = j < count ? digits[pBuff[j] >> 4] : ' ';
            *out++ = j < count ? digits[pBuff[j] & 15] : ' ';
            *out++ = ' ';
            if (j == 7)
                *out++ = ' ';
        }
        *out++ = ' ';
        *out++ = '|';
        for (WshShell_Size_t j = 0; j < count; j++)
            *out++ = WshShellStr_IsPrintableAscii((char)pBuff[j]) ? (char)pBuff[j] : '.';
        *out++ = '|';
        *out++ = '\r';
        *out   = '\0';
        WSH_SHELL_PRINT("%s\n", row);
        pBuff += count;
        offset += count;
        len -= count;
    }
}

void WshShellMisc_AsciiPrint(const WshShell_U8_t* pBuff, WshShell_Size_t len) {
    WSH_SHELL_ASSERT(pBuff || len == 0);
    if (!pBuff && len > 0)
        return;

    char chunk[32];
    while (len) {
        WshShell_Size_t count = len < sizeof(chunk) ? len : sizeof(chunk);
        for (WshShell_Size_t i = 0; i < count; i++) {
            char c   = (char)pBuff[i];
            chunk[i] = WshShellStr_IsPrintableAscii(c) || c == '\r' || c == '\n' ? c : '.';
        }
        WSH_SHELL_PRINT("%.*s", (int)count, chunk);
        pBuff += count;
        len -= count;
    }
    WSH_SHELL_PRINT("\r\n");
}
