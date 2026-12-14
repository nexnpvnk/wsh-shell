#include "wsh_shell.h"

static void WshShell_Stub_ExtClbk(void* pCtx) {
    (void)pCtx;
}

/* Take the shell explicitly: capturing a caller-side name called `pShell` would
 * force every function using these to name its parameter that way. */
#define WSH_SHELL_USER_IS_AUTH(_sh_)       ((_sh_)->CurrUser != NULL)
#define WSH_SHELL_TMP_LOGIN_IS_EMPTY(_sh_) ((_sh_)->TmpAuth.Login[0] == 0)
#define WSH_SHELL_INTER_CMD_EXISTS(_sh_)   ((_sh_)->Interact.Handler != NULL)

static void WshShell_InvitationPrint(const WshShell_t* pcShell) {
    if (!WSH_SHELL_USER_IS_AUTH(pcShell)) {
        if (WSH_SHELL_TMP_LOGIN_IS_EMPTY(pcShell)) {
            WSH_SHELL_PRINT_SYS("Login: ");
        } else {
            WSH_SHELL_PRINT_SYS("Password: ");
        }

        return;
    }

    WSH_SHELL_PRINT("%s", pcShell->PS1);
}

WSH_SHELL_RET_STATE_t WshShell_Init(WshShell_t* pShell, const WshShell_Char_t* pcDevName,
                                    const WshShell_Char_t* pcCustomHeader, WshShellExtCallbacks_t* pExtClbks) {
    WSH_SHELL_ASSERT(pShell && pcDevName);
    if (!pShell || !pcDevName)
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    WSH_SHELL_MEMSET((void*)pShell, 0, sizeof(WshShell_t));

    /**
     * Init
     */

    WshShell_Size_t bufSize = sizeof(pShell->DeviceName);
    WshShell_Size_t len     = WSH_SHELL_STRLEN(pcDevName);
    if (len >= bufSize)
        len = bufSize - 1;

    WSH_SHELL_MEMCPY(pShell->DeviceName, pcDevName, len);
    pShell->DeviceName[len] = '\0';

    pShell->Version = WSH_SHELL_VERSION_STR;

    if (pExtClbks)
        pShell->ExtCallbacks = *pExtClbks;
    if (!pShell->ExtCallbacks.Auth)
        pShell->ExtCallbacks.Auth = WshShell_Stub_ExtClbk;
    if (!pShell->ExtCallbacks.DeAuth)
        pShell->ExtCallbacks.DeAuth = WshShell_Stub_ExtClbk;
    if (!pShell->ExtCallbacks.SymbolIn)
        pShell->ExtCallbacks.SymbolIn = WshShell_Stub_ExtClbk;

#if defined(WSH_SHELL_DEBUG_ENABLE)
    const WshShell_Char_t* pcBuildType = "debug";
#else
    const WshShell_Char_t* pcBuildType = "release";
#endif

    WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
    WSH_SHELL_PRINT(WSH_SHELL_COLOR_PURPLE);
    WSH_SHELL_PRINT("%s", pcCustomHeader ? pcCustomHeader : WSH_SHELL_HEADER);
    WSH_SHELL_PRINT_SYS("Serial shell service started on [%s] device\r\n", pShell->DeviceName);
    WSH_SHELL_PRINT_SYS("wsh-shell-v%s (%s), built in %s, at %s, with [%s], on [%s]\r\n", pShell->Version, pcBuildType,
                        __DATE__, __TIME__, COMPILER, OS_NAME);
    (void)pcBuildType;
    WSH_SHELL_PRINT_SYS(WSH_SHELL_PRESS_ENTER_TO_LOG_IN_STR "\r\n");

    WshShellPromptWait_Attach(&(pShell->PromptWait), WshShellPromptWait_Enter, NULL);

    return WSH_SHELL_RET_STATE_SUCCESS;
}

WshShell_Bool_t WshShell_Auth(WshShell_t* pShell, const WshShell_Char_t* pcLogin, const WshShell_Char_t* pcPass) {
    WSH_SHELL_ASSERT(pShell && pcLogin && pcPass);
    if (!pShell || !pcLogin || !pcPass)
        return false;

    const WshShellUser_t* user = WshShellUser_FindByCredentials(&pShell->Users, pcLogin, pcPass);
    if (!user)
        return false;
    pShell->CurrUser        = user;
    WshShell_PS1Data_t data = {
        .UserName     = user->Login,
        .DevName      = pShell->DeviceName,
        .InterCmdName = WSH_SHELL_INTER_CMD_EXISTS(pShell) ? pShell->Interact.CmdName : NULL,
    };
    WshShell_GeneratePS1(pShell->PS1, &data);
    pShell->ExtCallbacks.Auth(NULL);
    WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
    return true;
}

WshShell_Bool_t WshShell_IsAuth(const WshShell_t* pcShell) {
    WSH_SHELL_ASSERT(pcShell);
    if (!pcShell)
        return false;

    return (bool)WSH_SHELL_USER_IS_AUTH(pcShell);
}

static void WshShell_ResetInput(WshShell_t* pShell) {
    pShell->InputOverflow  = false;
    pShell->EscStorage.Cnt = 0;
    pShell->PrevSym        = 0;
    WshShellMisc_Erase(&pShell->TmpAuth, sizeof(pShell->TmpAuth));
    WshShellIO_ClearInterBuff(&pShell->CommandLine);
}

void WshShell_DeAuth(WshShell_t* pShell, const WshShell_Char_t* pcReason) {
    WSH_SHELL_ASSERT(pShell && pcReason);
    if (!pShell || !pcReason)
        return;

    pShell->CurrUser = NULL;
    WshShell_ResetInput(pShell);
    pShell->Interact = (WshShellInteract_t){0};
    pShell->PS1[0]   = '\0';
    WshShellHistory_Flush(&pShell->HistoryIO);
#if WSH_SHELL_SESSION
    if (pShell->SessionIO.Write && !WshShell_SessionArm(pShell, 0))
        WSH_SHELL_PRINT_ERR("Session clear failed\r\n");
#endif
    pShell->ExtCallbacks.DeAuth(NULL);

    WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
    WSH_SHELL_PRINT_SYS("Shell deAuthed by `%s`!\r\n", pcReason);
    WSH_SHELL_PRINT_SYS(WSH_SHELL_PRESS_ENTER_TO_LOG_IN_STR "\r\n");

    WshShellPromptWait_Attach(&(pShell->PromptWait), WshShellPromptWait_Enter, NULL);
}

#if WSH_SHELL_SESSION

static WshShell_Bool_t WshShell_SessionFindUserIdx(WshShell_t* pShell, WshShell_U32_t* pIdx) {
    WshShell_Size_t num = WshShellUser_GetUsersNum(&(pShell->Users));
    for (WshShell_Size_t i = 0; i < num; i++) {
        if (WshShellUser_GetUserByIndex(&(pShell->Users), i) == pShell->CurrUser) {
            *pIdx = (WshShell_U32_t)i;
            return true;
        }
    }
    return false;
}

WshShell_Bool_t WshShell_SessionArm(WshShell_t* pShell, WshShell_U32_t reboots) {
    if (!pShell || !pShell->SessionIO.Read || !pShell->SessionIO.Write)
        return false;

    if (!reboots)
        return WshShellSession_TryStore(&pShell->SessionIO, (WshShellSession_t){0});

    if (!WSH_SHELL_USER_IS_AUTH(pShell))
        return false;

    WshShell_U32_t userIdx = 0;
    if (!WshShell_SessionFindUserIdx(pShell, &userIdx))
        return false;

    WshShellSession_t session = {
        .RebootsLeft = reboots,
        .UserIdx     = userIdx,
    };
    return WshShellSession_TryStore(&pShell->SessionIO, session);
}

WshShell_Bool_t WshShell_SessionRestore(WshShell_t* pShell) {
    if (!pShell || !pShell->SessionIO.Read || !pShell->SessionIO.Write)
        return false;

    WshShellSession_t session = WshShellSession_Read(&(pShell->SessionIO));
    if (!WshShellSession_IsValid(&session))
        return false;

    if (session.UserIdx >= WshShellUser_GetUsersNum(&pShell->Users)) {
        WshShellSession_Clear(&pShell->SessionIO);
        return false;
    }

    const WshShellUser_t* pcUser = WshShellUser_GetUserByIndex(&pShell->Users, session.UserIdx);
    session.RebootsLeft--;
    if (!WshShellSession_TryStore(&pShell->SessionIO, session))
        return false;

    pShell->CurrUser = pcUser;

    WshShell_PS1Data_t ps1Data = {
        .UserName     = pcUser->Login,
        .DevName      = pShell->DeviceName,
        .InterCmdName = NULL,
    };
    WshShell_GeneratePS1(pShell->PS1, &ps1Data);

    pShell->ExtCallbacks.Auth(NULL);

    return true;
}

WshShell_Bool_t WshShell_SessionIsKeepActive(WshShell_t* pShell) {
    if (!pShell || !pShell->SessionIO.Read)
        return false;

    WshShellSession_t session = WshShellSession_Read(&(pShell->SessionIO));
    return WshShellSession_IsValid(&session);
}

WshShell_U32_t WshShell_SessionRebootsLeft(WshShell_t* pShell) {
    if (!pShell || !pShell->SessionIO.Read)
        return 0;

    WshShellSession_t session = WshShellSession_Read(&(pShell->SessionIO));
    return WshShellSession_IsValid(&session) ? session.RebootsLeft : 0;
}

#else /* WSH_SHELL_SESSION */

WshShell_Bool_t WshShell_SessionArm(WshShell_t* pShell, WshShell_U32_t reboots) {
    (void)(pShell);
    (void)(reboots);
    return false;
}

WshShell_Bool_t WshShell_SessionRestore(WshShell_t* pShell) {
    (void)(pShell);
    return false;
}

WshShell_Bool_t WshShell_SessionIsKeepActive(WshShell_t* pShell) {
    (void)(pShell);
    return false;
}

WshShell_U32_t WshShell_SessionRebootsLeft(WshShell_t* pShell) {
    (void)(pShell);
    return 0;
}

#endif /* WSH_SHELL_SESSION */

static void WshShell_AuthHandler(WshShell_t* pShell) {
    WshShell_Size_t len = pShell->CommandLine.Len;

    if (WSH_SHELL_TMP_LOGIN_IS_EMPTY(pShell)) {
        if (len <= WSH_SHELL_LOGIN_LEN)
            WSH_SHELL_MEMCPY(pShell->TmpAuth.Login, pShell->CommandLine.Buff, len + 1);
        else
            WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
    } else {
        if (!WshShell_Auth(pShell, pShell->TmpAuth.Login, pShell->TmpAuth.Pass))
            WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
        WshShellMisc_Erase(&pShell->TmpAuth, sizeof(pShell->TmpAuth));
    }
    WshShellIO_ClearInterBuff(&pShell->CommandLine);
}

/* With LTO, keep the parser and completion workspaces off the stack of
 * every keypress. The callback-backed history profile has a different peak. */
#if defined(__GNUC__) && WSH_SHELL_COMPACT_STATE && WSH_SHELL_HISTORY_RAM_ONLY
__attribute__((noinline))
#endif
static void WshShell_StringHandler(WshShell_t* pShell) {
    /* Keep the display buffer intact for callbacks and asynchronous redraws. */
    WshShell_Char_t copy[WSH_SHELL_INTR_BUFF_LEN];
    WSH_SHELL_MEMCPY(copy, pShell->CommandLine.Buff, pShell->CommandLine.Len + 1);
    const WshShell_Char_t* pcArgv[WSH_SHELL_CMD_ARGS_MAX_NUM];
    WshShell_Size_t argc = 0;
    WshShellStr_ParseToArgcArgv(copy, &argc, pcArgv, WSH_SHELL_CMD_ARGS_MAX_NUM);
    if (argc == 0) {
        if (pShell->CommandLine.Len != 0)
            WshShellIO_ClearInterBuff(&(pShell->CommandLine));

        return;
    }

#if WSH_SHELL_HISTORY
    const WshShell_Char_t* line = pShell->CommandLine.Buff;
    WshShell_Size_t len         = pShell->CommandLine.Len;
    while (len && *line == ' ') {
        line++;
        len--;
    }
    while (len && line[len - 1] == ' ')
        len--;
    WshShellHistory_SaveCmd(&pShell->HistoryIO, line, len);
#endif
    const WshShellCmd_t* pcCmd      = WshShellDefCmd_GetPtr();
    WshShellCmdHandler_t cmdHandler = NULL;

    if (pcCmd && WSH_SHELL_STRCMP(pcCmd->Name, pcArgv[0]) == 0) {
        cmdHandler = pcCmd->Handler;
    } else {
        pcCmd = WshShellCmd_SearchCmd(&(pShell->Commands), pcArgv[0]);
        if (pcCmd == NULL) {
            WSH_SHELL_PRINT_WARN("Command \"%s\" not found!\r\n", pcArgv[0]);
        } else if ((pShell->CurrUser->Groups & pcCmd->Groups) != 0) {
            cmdHandler = pcCmd->Handler;
        } else {
            WSH_SHELL_PRINT_ERR("Access denied: no group intersection for command \"%s\" and user \"%s\"!\r\n",
                                pcArgv[0], pShell->CurrUser->Login);

            WshShellIO_ClearInterBuff(&(pShell->CommandLine));
            return;
        }
    }

    const WshShell_Char_t** pDispatchArgv = pcArgv;
    WshShell_Size_t dispatchArgc          = argc;

#if WSH_SHELL_SUBCOMMANDS
    /*
     * Walk the subcommand tree. Each matched level shifts argv by one so the
     * terminal handler receives its own name at argv[0], mirroring top-level
     * dispatch. An unknown non-flag token at a node that has subcommands is
     * reported as an unknown subcommand so users aren't misled into thinking
     * their typo was silently parsed as an option.
     */
    if (cmdHandler && pcCmd) {
        WshShell_Size_t depth = 0;
        while (pcCmd->SubCmdNum > 0 && pcCmd->SubCmds != NULL && dispatchArgc >= 2 &&
               depth < WSH_SHELL_SUBCOMMANDS_MAX_DEPTH) {
            const WshShell_Char_t* pcNext = pDispatchArgv[1];

            /* If the next token is a flag, scan ahead past flags to find the
             * subcommand name. Known flags consume their own arguments (ArgNum).
             * If a subcommand is found beyond the flags, rotate the argv pointer
             * array so the subcommand name lands at position 1 and the flags
             * follow it — the subcommand handler then receives all tokens. */
            if (pcNext && pcNext[0] == '-') {
                WshShell_Size_t scanPos     = 1;
                WshShell_Bool_t subcmdFound = false;
                while (scanPos < dispatchArgc) {
                    const WshShell_Char_t* token = pDispatchArgv[scanPos];
                    if (!token)
                        break;
                    if (token[0] == '-') {
                        const WshShellOption_t* pcOpt = WshShellCmd_FindOptByName(pcCmd, token);
                        scanPos += 1 + (pcOpt ? pcOpt->ArgNum : 0);
                    } else {
                        if (WshShellCmd_SearchSubCmd(pcCmd, token)) {
                            for (WshShell_Size_t i = scanPos; i > 1; i--)
                                pDispatchArgv[i] = pDispatchArgv[i - 1];
                            pDispatchArgv[1] = token;
                            subcmdFound      = true;
                        }
                        break;
                    }
                }
                if (!subcmdFound)
                    break;
                pcNext = pDispatchArgv[1];
            }

            const WshShellCmd_t* pcSub = WshShellCmd_SearchSubCmd(pcCmd, pcNext);
            if (!pcSub) {
                WSH_SHELL_PRINT_WARN("Unknown subcommand: %s %s\r\n", pcCmd->Name, pcNext);
                WshShellIO_ClearInterBuff(&(pShell->CommandLine));
                return;
            }

            if ((pShell->CurrUser->Groups & pcSub->Groups) == 0) {
                WSH_SHELL_PRINT_ERR(
                    "Access denied: no group intersection for subcommand \"%s %s\" and user \"%s\"!\r\n", pcCmd->Name,
                    pcSub->Name, pShell->CurrUser->Login);
                WshShellIO_ClearInterBuff(&(pShell->CommandLine));
                return;
            }

            pcCmd      = pcSub;
            cmdHandler = pcSub->Handler;
            pDispatchArgv++;
            dispatchArgc--;
            depth++;
        }
    }
#endif /* WSH_SHELL_SUBCOMMANDS */

    if (cmdHandler) {
        WSH_SHELL_RET_STATE_t retState = cmdHandler(pcCmd, dispatchArgc, pDispatchArgv, pShell);

        if (retState != WSH_SHELL_RET_STATE_SUCCESS) {
            /* A warning is not an error: keep the tag consistent with the state
             * it reports, otherwise "[ERR ] Command execution: WARNING". */
            WSH_SHELL_PRINT_LEVEL((retState == WSH_SHELL_RET_STATE_WARNING) ? WSH_SHELL_PRINT_WARN
                                                                            : WSH_SHELL_PRINT_ERR,
                                  "Command execution: %s\r\n", WshShell_GetRetStateStr(retState));
        } else {
            if (pShell->CurrUser && WSH_SHELL_INTER_CMD_EXISTS(pShell)) {
                WshShell_PS1Data_t data = {
                    .UserName     = pShell->CurrUser->Login,
                    .DevName      = pShell->DeviceName,
                    .InterCmdName = pShell->Interact.CmdName,
                };
                WshShell_GeneratePS1(pShell->PS1, &data);
            }
        }
    }

#if WSH_SHELL_CLEAR_USED_ONLY
    /* Ordinary command handlers receive a tokenized copy. Clear the display
     * bytes too, but do not write the unused tail on every short command. */
    WshShellIO_CommandLine_t* lineToClear = &pShell->CommandLine;
    WshShell_Size_t used = lineToClear->Len;
    WSH_SHELL_MEMSET(lineToClear->Buff, 0, used < sizeof(lineToClear->Buff) ? used + 1 : sizeof(lineToClear->Buff));
    lineToClear->Len       = 0;
    lineToClear->CursorPos = 0;
#else
    WshShellIO_ClearInterBuff(&pShell->CommandLine);
#endif
    WSH_SHELL_PRINT("\r\n");
}

static void WshShell_StringInteractHandler(WshShell_t* pShell) {
    pShell->CommandLine.Buff[pShell->CommandLine.Len] = 0;
    const WshShell_Char_t* pcCmdStr                   = pShell->CommandLine.Buff;

    WshShellHistory_SaveCmd(&pShell->HistoryIO, pcCmdStr, pShell->CommandLine.Len);
    pShell->Interact.Handler(&(pShell->CommandLine));
    WshShellIO_ClearInterBuff(&(pShell->CommandLine));
}

static void WshShell_ExitInteractive(WshShell_t* pShell) {
    WshShellInteract_Flush(&(pShell->Interact));
    WshShell_PS1Data_t data = {
        .UserName     = pShell->CurrUser->Login,
        .DevName      = pShell->DeviceName,
        .InterCmdName = NULL,
    };
    WshShell_GeneratePS1(pShell->PS1, &data);
}

static void WshShell_SymbolHandler(WshShell_t* pShell, const WshShell_Char_t symbol) {
    switch (symbol) {
        case WSH_SHELL_SYM_CANCEL:
            WSH_SHELL_PRINT("^C");
            if (WSH_SHELL_INTER_CMD_EXISTS(pShell))
                WshShell_ExitInteractive(pShell);
            WshShell_ResetInput(pShell);
            WSH_SHELL_PRINT(WSH_SHELL_END_LINE);
            WshShell_InvitationPrint(pShell);
            break;

        case WSH_SHELL_SYM_EXIT:
            if (WSH_SHELL_INTER_CMD_EXISTS(pShell)) {
                WshShell_ExitInteractive(pShell);
                pShell->InputOverflow = false;
                if (pShell->CommandLine.Len)
                    WshShellIO_ClearInterBuff(&pShell->CommandLine);
                WSH_SHELL_PRINT(WSH_SHELL_END_LINE);
                WshShell_InvitationPrint(pShell);
            } else
                WshShell_DeAuth(pShell, "^D");
            break;

        case WSH_SHELL_SYM_DELETE:
#if defined(WSH_SHELL_DEL_7F_FORWARD) && WSH_SHELL_DEL_7F_FORWARD
            WshShellIO_RemoveRightSymbol(&pShell->CommandLine);
            break;
#endif
        case WSH_SHELL_SYM_BACKSPACE:
            WshShellIO_RemoveLeftSymbol(&pShell->CommandLine);
            if (!pShell->CurrUser && !WSH_SHELL_TMP_LOGIN_IS_EMPTY(pShell) &&
                pShell->CommandLine.Len < sizeof(pShell->TmpAuth.Pass))
                pShell->TmpAuth.Pass[pShell->CommandLine.Len] = '\0';
            break;

        case WSH_SHELL_SYM_TAB:
            if (!WSH_SHELL_USER_IS_AUTH(pShell))
                break;

            if (pShell->CommandLine.CursorPos != pShell->CommandLine.Len) {
                WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
                break;
            }
            if (WshShellAutocomplete_Try(pShell->CommandLine.Buff, pShell->CommandLine.Len, &(pShell->Commands))) {
                WshShellIO_RefreshConsoleFromInterBuff(&(pShell->CommandLine));
            } else {
                WshShell_InvitationPrint(pShell);
                WshShellIO_PrintInterBuff(&(pShell->CommandLine));
            }
            break;

        case WSH_SHELL_ESC_SEQ_START_CHAR:
            WshShellEsc_StartSeq(&(pShell->EscStorage));
            break;

        default:
            if (!WshShellStr_IsPrintableAscii(symbol)) {
                WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
                return;
            }

            WshShell_Size_t len      = pShell->CommandLine.Len;
            WshShell_Bool_t password = !pShell->CurrUser && !WSH_SHELL_TMP_LOGIN_IS_EMPTY(pShell);
            if (len >= sizeof(pShell->CommandLine.Buff) - 1 || (password && len >= WSH_SHELL_PASS_LEN)) {
                pShell->InputOverflow = true;
                WSH_SHELL_PUTC(WSH_SHELL_SYM_SOUND);
                return;
            }
            /* Integrators may redraw CommandLine when asynchronous logs arrive.
             * Keep the secret out of that public display buffer entirely. */
            if (password) {
                pShell->TmpAuth.Pass[len]     = symbol;
                pShell->TmpAuth.Pass[len + 1] = '\0';
            }
            WshShellIO_InsertSymbol(&pShell->CommandLine, password ? '*' : symbol, password);
            break;
    }
}

#define SHELL_SAVE_PREV_AND_RETURN(pShell, sym) \
    do {                                        \
        (pShell)->PrevSym = (sym);              \
        return;                                 \
    } while (0)

void WshShell_InsertChar(WshShell_t* pShell, const WshShell_Char_t symbol) {
    WSH_SHELL_ASSERT(pShell);
    if (!pShell)
        return;

    pShell->ExtCallbacks.SymbolIn(NULL);

    WshShell_Bool_t isEnterPressed = false;
    if (symbol == WSH_SHELL_CHAR_CR || symbol == WSH_SHELL_CHAR_LF) {
        if (pShell->PrevSym == WSH_SHELL_CHAR_CR && symbol == WSH_SHELL_CHAR_LF) {
            SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
        }

        isEnterPressed = true;
    }

    WSH_SHELL_RET_STATE_t promptWaitRes = WshShellPromptWait_Handle(&(pShell->PromptWait), symbol);
    if (promptWaitRes == WSH_SHELL_RET_STATE_ERR_BUSY) {
        SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
    }

    if (promptWaitRes == WSH_SHELL_RET_STATE_SUCCESS && !isEnterPressed) {
        WshShell_InvitationPrint(pShell);
        SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
    }

    if (isEnterPressed) {
        pShell->EscStorage.Cnt = 0;
        WSH_SHELL_PRINT(WSH_SHELL_END_LINE);
        if (pShell->InputOverflow) {
            WshShell_ResetInput(pShell);
            WSH_SHELL_PRINT_ERR("Input too long\r\n");
            WshShell_InvitationPrint(pShell);
            SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
        }

        if (!WSH_SHELL_USER_IS_AUTH(pShell)) {
            WshShell_AuthHandler(pShell);
            WshShell_InvitationPrint(pShell);
            SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
        }

        if (WSH_SHELL_INTER_CMD_EXISTS(pShell)) {
            WshShell_StringInteractHandler(pShell);
        } else
            WshShell_StringHandler(pShell);

        if (WshShell_IsAuth(pShell))
            WshShell_InvitationPrint(pShell);

        SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
    }

    if (symbol == WSH_SHELL_SYM_CANCEL || symbol == WSH_SHELL_SYM_EXIT) {
        pShell->EscStorage.Cnt = 0;
    } else if (pShell->InputOverflow) {
        SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
    } else if (WshShellEsc_IsSeqStarted(&pShell->EscStorage)) {
        WshShellEsc_Handler(pShell->CurrUser ? &pShell->HistoryIO : NULL, &pShell->CommandLine, &pShell->EscStorage,
                            symbol);
        SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
    }

    WshShell_SymbolHandler(pShell, symbol);
    SHELL_SAVE_PREV_AND_RETURN(pShell, symbol);
}
