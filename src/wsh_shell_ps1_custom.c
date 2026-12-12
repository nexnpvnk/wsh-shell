#include "wsh_shell_ps1_custom.h"

#if WSH_SHELL_PS1_MAX_LEN < 3
#error Prompt needs room for a marker, a space and a terminator
#endif

static const WshShell_Char_t* const WshShellStr_ColorMap[] = {
    WSH_SHELL_COLOR_BLACK,   // %c0
    WSH_SHELL_COLOR_RED,     // %c1
    WSH_SHELL_COLOR_GREEN,   // %c2
    WSH_SHELL_COLOR_YELLOW,  // %c3
    WSH_SHELL_COLOR_BLUE,    // %c4
    WSH_SHELL_COLOR_PURPLE,  // %c5
    WSH_SHELL_COLOR_CYAN,    // %c6
    WSH_SHELL_COLOR_WHITE    // %c7
};

static WshShell_Bool_t WshShellPS1_Append(char** cursor, const char* end, const char* text) {
    while (*text) {
        if (*cursor == end)
            return false;
        *(*cursor)++ = *text++;
    }
    return true;
}

void WshShell_GeneratePS1(WshShell_Char_t* pPS1, const WshShell_PS1Data_t* pcPS1Data) {
    WSH_SHELL_ASSERT(pPS1 && pcPS1Data && pcPS1Data->UserName && pcPS1Data->DevName);
    if (!pPS1 || !pcPS1Data || !pcPS1Data->UserName || !pcPS1Data->DevName)
        return;

#if WSH_SHELL_PS1_CUSTOM
    const char* input = WSH_SHELL_PS1_TEMPLATE;
#else
    const char* input = "%r%b%c6%u%c7@%c5%d%c2%i%c7 > %r";
#endif
    const char* color = "";
    const char* inter = pcPS1Data->InterCmdName;
    char* out         = pPS1;
    char* end         = pPS1 + WSH_SHELL_PS1_MAX_LEN - 1;
    while (*input) {
        const char* text;
        if (*input != '%' || !input[1]) {
            if (out == end)
                break;
            *out++ = *input++;
            continue;
        }
        input++;
        switch (*input++) {
            case 'u':
                text = pcPS1Data->UserName;
                break;
            case 'd':
                text = pcPS1Data->DevName;
                break;
            case 'r':
                text = WSH_SHELL_ESC_RESET_STYLE;
                break;
            case 'b':
                text = WSH_SHELL_ECS_SET_MODE_BOLD;
                break;
            case 'c':
                if (*input < '0' || *input > '9') {
                    text = "%c";
                    break;
                }
                {
                    unsigned idx = (unsigned)(*input++ - '0');
                    color        = idx < WSH_SHELL_ARR_LEN(WshShellStr_ColorMap) ? WshShellStr_ColorMap[idx] : "";
                    text         = color;
                }
                break;
            case 'i':
                if (!inter || !*inter)
                    continue;
                if (!WshShellPS1_Append(&out, end, " " WSH_SHELL_COLOR_WHITE "(") ||
                    !WshShellPS1_Append(&out, end, color) || !WshShellPS1_Append(&out, end, inter))
                    goto compact;
                text = WSH_SHELL_COLOR_WHITE ")";
                break;
            default:
                if (end - out < 2)
                    goto compact;
                *out++ = '%';
                *out++ = input[-1];
                continue;
        }
        if (!WshShellPS1_Append(&out, end, text))
            goto compact;
    }
    if (!*input) {
        *out = '\0';
        return;
    }

compact:
    /* A truncated ANSI sequence can hide the prompt. Drop styling first. */
    out = pPS1;
    end -= 2;
    WshShellPS1_Append(&out, end, pcPS1Data->DevName);
    WshShellPS1_Append(&out, end, "@");
    WshShellPS1_Append(&out, end, pcPS1Data->UserName);
    if (inter && *inter) {
        WshShellPS1_Append(&out, end, " (");
        WshShellPS1_Append(&out, end, inter);
        WshShellPS1_Append(&out, end, ")");
    }
    WshShellPS1_Append(&out, end, " ");
    *out++ = '>';
    *out++ = ' ';
    *out   = '\0';
}
