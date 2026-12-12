#include "wsh_shell_cmd.h"

#include <errno.h>
#include <math.h>

static WshShell_Bool_t WshShellCmd_NameMatches(const WshShellOption_t* opt, const WshShell_Char_t* name) {
    return name && *name &&
           ((opt->ShortName && WSH_SHELL_STRCMP(opt->ShortName, name) == 0) ||
            (opt->LongName && WSH_SHELL_STRCMP(opt->LongName, name) == 0));
}

static WshShell_Bool_t WshShellCmd_ValidateOptions(const WshShellCmd_t* cmd) {
    if (!cmd->Options)
        return cmd->OptNum == 0;
    if (!cmd->OptNum || cmd->OptNum - 1 > WSH_SHELL_CMD_OPTIONS_MAX_NUM ||
        cmd->Options[cmd->OptNum - 1].Type != WSH_SHELL_OPTION_END)
        return false;

    for (WshShell_Size_t i = 0; i < cmd->OptNum - 1; i++) {
        const WshShellOption_t* opt = &cmd->Options[i];
        if ((unsigned)opt->Type >= WSH_SHELL_OPTION_END || opt->ArgNum >= WSH_SHELL_CMD_ARGS_MAX_NUM)
            return false;
        if (opt->Type == WSH_SHELL_OPTION_ENUM && (!opt->Enum || !opt->Enum->Values || !opt->Enum->Count))
            return false;
        for (WshShell_Size_t j = 0; j < i; j++) {
            const WshShellOption_t* prev = &cmd->Options[j];
            if (WshShellCmd_NameMatches(prev, opt->ShortName) || WshShellCmd_NameMatches(prev, opt->LongName) ||
                (opt->Type == WSH_SHELL_OPTION_WAITS_INPUT && prev->Type == opt->Type))
                return false;
        }
    }
    return true;
}

static WshShell_Bool_t WshShellCmd_ValidateTable(const WshShellCmd_t* const* table, WshShell_Size_t count,
                                                 WshShell_Size_t depth) {
    for (WshShell_Size_t i = 0; i < count; i++) {
        const WshShellCmd_t* cmd = table[i];
        if (!cmd || !cmd->Name || !*cmd->Name || !cmd->Handler || !WshShellCmd_ValidateOptions(cmd))
            return false;
#if WSH_SHELL_DEF_COMMAND
        if (!depth && WSH_SHELL_STRCMP(cmd->Name, "wsh") == 0)
            return false;
#endif
        for (WshShell_Size_t j = 0; j < i; j++) {
            if (WSH_SHELL_STRCMP(table[j]->Name, cmd->Name) == 0)
                return false;
        }
#if WSH_SHELL_SUBCOMMANDS
        if (cmd->SubCmdNum && (!cmd->SubCmds || depth >= WSH_SHELL_SUBCOMMANDS_MAX_DEPTH ||
                               !WshShellCmd_ValidateTable(cmd->SubCmds, cmd->SubCmdNum, depth + 1)))
            return false;
#endif
    }
    return true;
}

WSH_SHELL_RET_STATE_t WshShellCmd_Attach(WshShellCmd_Table_t* pShellCommands, const WshShellCmd_t* pcCmdTable[],
                                         WshShell_Size_t cmdNum) {
    WSH_SHELL_ASSERT(pShellCommands && pcCmdTable && cmdNum > 0);
    if (!pShellCommands || !pcCmdTable || cmdNum == 0)
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    if (pShellCommands->List != NULL)
        return WSH_SHELL_RET_STATE_ERR_BUSY;  // Already inited

    if (!WshShellCmd_ValidateTable(pcCmdTable, cmdNum, 0)) {
        WSH_SHELL_PRINT_ERR("Invalid or duplicate command or option\r\n");
        return WSH_SHELL_RET_STATE_ERROR;
    }
    pShellCommands->List = pcCmdTable;
    pShellCommands->Num  = cmdNum;
    return WSH_SHELL_RET_STATE_SUCCESS;
}

void WshShellCmd_DeAttach(WshShellCmd_Table_t* pShellCommands) {
    WSH_SHELL_ASSERT(pShellCommands);

    if (pShellCommands)
        *pShellCommands = (WshShellCmd_Table_t){0};
}

WshShell_Size_t WshShellCmd_GetCmdNum(const WshShellCmd_Table_t* pcShellCommands) {
    WSH_SHELL_ASSERT(pcShellCommands);

    if (!pcShellCommands || !pcShellCommands->List)
        return 0;

    return pcShellCommands->Num;
}

const WshShellCmd_t* WshShellCmd_GetCmdByIndex(const WshShellCmd_Table_t* pcShellCommands, WshShell_Size_t idx) {
    WSH_SHELL_ASSERT(pcShellCommands);
    if (!pcShellCommands || !pcShellCommands->List)
        return NULL;

    WSH_SHELL_ASSERT(idx < pcShellCommands->Num);

    return idx < pcShellCommands->Num ? pcShellCommands->List[idx] : NULL;
}

const WshShellCmd_t* WshShellCmd_SearchCmd(const WshShellCmd_Table_t* pcShellCommands,
                                           const WshShell_Char_t* pcCmdName) {
    WSH_SHELL_ASSERT(pcCmdName);
    if (!pcCmdName)
        return NULL;

    for (WshShell_Size_t cmd = 0; cmd < WshShellCmd_GetCmdNum(pcShellCommands); cmd++) {
        const WshShellCmd_t* pcCmd = WshShellCmd_GetCmdByIndex(pcShellCommands, cmd);
        if (WSH_SHELL_STRCMP(pcCmd->Name, pcCmdName) == 0)
            return pcCmd;
    }

    return NULL;
}

#if WSH_SHELL_SUBCOMMANDS
WshShell_Size_t WshShellCmd_GetSubCmdNum(const WshShellCmd_t* pcCmd) {
    if (!pcCmd || !pcCmd->SubCmds)
        return 0;

    return pcCmd->SubCmdNum;
}

const WshShellCmd_t* WshShellCmd_GetSubCmdByIndex(const WshShellCmd_t* pcCmd, WshShell_Size_t idx) {
    if (!pcCmd || !pcCmd->SubCmds || idx >= pcCmd->SubCmdNum)
        return NULL;

    return pcCmd->SubCmds[idx];
}

const WshShellCmd_t* WshShellCmd_SearchSubCmd(const WshShellCmd_t* pcCmd, const WshShell_Char_t* pcSubName) {
    if (!pcCmd || !pcSubName || !pcCmd->SubCmds)
        return NULL;

    for (WshShell_Size_t i = 0; i < pcCmd->SubCmdNum; i++) {
        const WshShellCmd_t* pcSub = pcCmd->SubCmds[i];
        if (!pcSub || !pcSub->Name)
            continue;

        if (WSH_SHELL_STRCMP(pcSub->Name, pcSubName) == 0)
            return pcSub;
    }

    return NULL;
}
#endif /* WSH_SHELL_SUBCOMMANDS */

static const WshShellOption_t* WshShellCmd_FindOpt(const WshShellCmd_t* cmd, const WshShell_Char_t* name,
                                                   WshShell_Bool_t allowInput) {
    if (!cmd || !cmd->Options)
        return NULL;
    const WshShellOption_t* fallback = NULL;
    for (const WshShellOption_t* opt = cmd->Options; opt->Type != WSH_SHELL_OPTION_END; opt++) {
        if (opt->Type == WSH_SHELL_OPTION_NO) {
            if (!name)
                return opt;
        } else if (opt->Type == WSH_SHELL_OPTION_WAITS_INPUT) {
            if (name && allowInput)
                fallback = opt;
        } else if (WshShellCmd_NameMatches(opt, name)) {
            return opt;
        }
    }
    return fallback;
}

const WshShellOption_t* WshShellCmd_FindOptByName(const WshShellCmd_t* pcCmd, const WshShell_Char_t* pcName) {
    return pcName ? WshShellCmd_FindOpt(pcCmd, pcName, false) : NULL;
}

WshShellOption_Ctx_t WshShellCmd_ParseOpt(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                          const WshShell_Char_t* pArgv[], WshShell_Size_t rights,
                                          WshShell_Size_t* pTokenPos) {
    WSH_SHELL_ASSERT(pcCmd && pArgv && argc > 0 && pTokenPos);
    WshShellOption_Ctx_t ctx = {0};
    if (!pcCmd || !pArgv || !argc || !pTokenPos) {
        ctx.ParseError = true;
        return ctx;
    }
    if (*pTokenPos >= argc)
        return ctx;

    WshShell_Size_t pos         = *pTokenPos ? *pTokenPos : 1;
    const WshShell_Char_t* name = pos < argc ? pArgv[pos] : NULL;
    const WshShellOption_t* opt = WshShellCmd_FindOpt(pcCmd, name, true);
    *pTokenPos                  = argc;
    if (pos < argc && !name) {
        ctx.ParseError = true;
    } else if (!opt) {
        if (name) {
            WSH_SHELL_PRINT_WARN("Unknown option: %s\r\n", name);
            ctx.ParseError = true;
        }
    } else if (!(opt->Access & rights) && !(rights & WSH_SHELL_OPT_ACCESS_ADMIN)) {
        WshShell_Char_t optRights[5], userRights[5];
        WshShellStr_AccessBitsToStr(opt->Access, optRights);
        WshShellStr_AccessBitsToStr(rights, userRights);
        WSH_SHELL_PRINT_ERR("No access rights for option (%s), user (%s)\r\n", optRights, userRights);
        ctx.ParseError = true;
    } else if (pos < argc && opt->ArgNum >= argc - pos) {
        WSH_SHELL_PRINT_WARN("Option %s requires %d argument(s)\r\n", name, (int)opt->ArgNum);
        ctx.ParseError = true;
    } else {
        ctx.Option   = opt;
        ctx.TokenPos = pos;
        if (pos < argc && opt->Type != WSH_SHELL_OPTION_WAITS_INPUT)
            *pTokenPos = pos + 1 + opt->ArgNum;
    }
    return ctx;
}

WshShell_Bool_t WshShellCmd_EnumContains(const WshShellOption_t* opt, const WshShell_Char_t* value) {
    if (!opt || !value || !opt->Enum || !opt->Enum->Values)
        return false;
    for (WshShell_Size_t i = 0; i < opt->Enum->Count; i++) {
        const WshShell_Char_t* item = opt->Enum->Values[i];
        if (item && WSH_SHELL_STRCMP(value, item) == 0)
            return true;
    }
    WSH_SHELL_PRINT_WARN("Invalid value \"%s\" for %s\r\n", value, opt->LongName ? opt->LongName : "option");
    return false;
}

WSH_SHELL_RET_STATE_t WshShellCmd_GetOptValue(WshShellOption_Ctx_t* pOptCtx, WshShell_Size_t argc,
                                              const WshShell_Char_t* pArgv[], WshShell_Size_t valueSize, void* pValue) {
    if (!pOptCtx || !pOptCtx->Option || pOptCtx->ParseError || !pArgv || !pValue || !valueSize)
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    if (argc < 2 || !pOptCtx->TokenPos || pOptCtx->TokenPos >= argc - 1)
        return WSH_SHELL_RET_STATE_ERR_EMPTY;

    const WshShell_Char_t* value = pArgv[pOptCtx->TokenPos + 1];
    if (!value)
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    WshShell_Char_t* end = NULL;
    switch (pOptCtx->Option->Type) {
        case WSH_SHELL_OPTION_ENUM:
        case WSH_SHELL_OPTION_STR: {
            if (pOptCtx->Option->Type == WSH_SHELL_OPTION_ENUM && !WshShellCmd_EnumContains(pOptCtx->Option, value))
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            WshShell_Size_t len = WSH_SHELL_STRNLEN(value, valueSize);
            if (len == valueSize)
                return WSH_SHELL_RET_STATE_ERR_OVERFLOW;
            WSH_SHELL_MEMCPY(pValue, value, len + 1);
            break;
        }
        case WSH_SHELL_OPTION_INT: {
            errno       = 0;
            long parsed = WSH_SHELL_STRTOL(value, &end, 0);
            if (!end || end == value || *end)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            if (errno == ERANGE || parsed < INT32_MIN || parsed > INT32_MAX)
                return WSH_SHELL_RET_STATE_ERR_OVERFLOW;
            if (valueSize == sizeof(WshShell_S32_t)) {
                WshShell_S32_t number = (WshShell_S32_t)parsed;
                WSH_SHELL_MEMCPY(pValue, &number, sizeof(number));
            } else if (valueSize == sizeof(WshShell_Size_t)) {
                WshShell_Size_t number = (WshShell_Size_t)parsed;
                WSH_SHELL_MEMCPY(pValue, &number, sizeof(number));
            } else {
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            }
            break;
        }
#if !defined(WSH_SHELL_OPTION_FLOAT_ENABLE) || WSH_SHELL_OPTION_FLOAT_ENABLE
        case WSH_SHELL_OPTION_FLOAT: {
            if (valueSize != sizeof(float))
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            errno        = 0;
            float number = WSH_SHELL_STRTOF(value, &end);
            if (!end || end == value || *end || !isfinite(number) || errno == ERANGE)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            WSH_SHELL_MEMCPY(pValue, &number, sizeof(number));
            break;
        }
#endif
        default:
            return WSH_SHELL_RET_STATE_ERR_EMPTY;
    }
    return WSH_SHELL_RET_STATE_SUCCESS;
}

void WshShellCmd_PrintOptionsOverview(const WshShellCmd_t* pcCmd) {
    WSH_SHELL_ASSERT(pcCmd);
    if (!pcCmd)
        return;

    WSH_SHELL_PRINT_SYS("%s\r\n", pcCmd->Descr ? pcCmd->Descr : "");

#if WSH_SHELL_CMD_PRINT_OPT_OVERVIEW
    if (pcCmd->Options) {
        const int shortWidth = WSH_SHELL_OPTION_SHORT_NAME_LEN + 5;
        const int longWidth  = WSH_SHELL_OPTION_LONG_NAME_LEN;
        WSH_SHELL_PRINT_SYS("\r\nOptions overview:\r\n");
        WSH_SHELL_PRINT(WSH_SHELL_COLOR_SYS "  %-*s %-*s %-10s %-6s %s\r\n" WSH_SHELL_ESC_RESET_STYLE, shortWidth,
                        "Short", longWidth, "Long", "Type", "Access", "Descr");
        for (const WshShellOption_t* opt = pcCmd->Options; opt->Type != WSH_SHELL_OPTION_END; opt++) {
            if (opt->Type == WSH_SHELL_OPTION_WAITS_INPUT)
                continue;
            WshShell_Char_t access[5];
            WshShellStr_AccessBitsToStr(opt->Access, access);
            WSH_SHELL_PRINT("  %-*s %-*s %-10s %-6s %s\r\n", shortWidth, opt->ShortName ? opt->ShortName : "",
                            longWidth, opt->LongName ? opt->LongName : "", WshShell_OptTypeStr_Get(opt->Type), access,
                            opt->Descr ? opt->Descr : "");
        }
    }

#if WSH_SHELL_SUBCOMMANDS
    if (pcCmd->SubCmdNum && pcCmd->SubCmds) {
        WSH_SHELL_PRINT(WSH_SHELL_COLOR_SYS "\r\nSubcommands:\r\n  %-*s %s\r\n" WSH_SHELL_ESC_RESET_STYLE,
                        (int)WSH_SHELL_CMD_NAME_LEN, "Name", "Descr");
        for (WshShell_Size_t i = 0; i < pcCmd->SubCmdNum; i++) {
            const WshShellCmd_t* sub = pcCmd->SubCmds[i];
            if (sub && sub->Name)
                WSH_SHELL_PRINT("  %-*s %s\r\n", (int)WSH_SHELL_CMD_NAME_LEN, sub->Name, sub->Descr ? sub->Descr : "");
        }
    }
#endif /* WSH_SHELL_SUBCOMMANDS */

#else /* WSH_SHELL_CMD_PRINT_OPT_OVERVIEW */

    return;

#endif /* WSH_SHELL_CMD_PRINT_OPT_OVERVIEW */
}
