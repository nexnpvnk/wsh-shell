#include "wsh_shell_cmd_def.h"
#include "wsh_shell.h"

#if WSH_SHELL_DEF_COMMAND

/* Older ports have no per-command settings. Preserve their complete menu. */
#ifndef WSH_SHELL_CMD_USER_ENABLE
#define WSH_SHELL_CMD_USER_ENABLE 1
#endif
#ifndef WSH_SHELL_CMD_HISTORY_ENABLE
#define WSH_SHELL_CMD_HISTORY_ENABLE 1
#endif
#ifndef WSH_SHELL_CMD_TOKENIZE_ENABLE
#define WSH_SHELL_CMD_TOKENIZE_ENABLE 1
#endif
#define WSH_SHELL_HAS_HISTORY_CMD (WSH_SHELL_HISTORY && WSH_SHELL_CMD_HISTORY_ENABLE)
#define WSH_SHELL_HAS_TOKENIZE_CMD (WSH_SHELL_INTERACTIVE_MODE && WSH_SHELL_CMD_TOKENIZE_ENABLE)
#define WSH_SHELL_HAS_SUBCMDS \
    (WSH_SHELL_SUBCOMMANDS && (WSH_SHELL_CMD_USER_ENABLE || WSH_SHELL_HAS_HISTORY_CMD || WSH_SHELL_HAS_TOKENIZE_CMD))

#define X_ENTRY(name, value) value,
static const WSH_SHELL_CMD_GROUP_t WshShell_CmdGroups[] = {WSH_SHELL_CMD_GROUP_LIST};
#undef X_ENTRY

#define WSH_SHELL_CMD_GROUP_COUNT (WSH_SHELL_ARR_LEN(WshShell_CmdGroups))

/**
 * @def WSH_SHELL_CMD_DEF_OPT_TABLE
 * @brief Macro defining the default shell command options using X-Macros.
 * 
 * This macro expands into a list of `X_CMD_ENTRY()` calls, each representing 
 * an available option for the default shell command. Used for both option 
 * structure definitions and enumeration.
 */
/*
 * Flat fallback flags injected when WSH_SHELL_SUBCOMMANDS=0.
 * With subcommands on, these are superseded by the subcommand tree.
 */
#if !WSH_SHELL_SUBCOMMANDS && WSH_SHELL_CMD_USER_ENABLE
#define WSH_SHELL_CMD_DEF_OPT_USER_SLOT() \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_USER,   \
                WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_READ, "-u", "--user", "Get info about users"))
#else
#define WSH_SHELL_CMD_DEF_OPT_USER_SLOT()
#endif
#if !WSH_SHELL_SUBCOMMANDS && WSH_SHELL_HAS_HISTORY_CMD
#define WSH_SHELL_CMD_DEF_OPT_HIST_SLOT()                                                                        \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_HISTPRINT,                                                                     \
                WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_READ, "-g", "--histprint", "Print command history")) \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_HISTRST,                                                                       \
                WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_WRITE, "-r", "--histrst", "Clear command history"))
#else
#define WSH_SHELL_CMD_DEF_OPT_HIST_SLOT()
#endif

/*
 * Cross-reboot login persistence flag. Independent of the subcommand tree, so
 * it is provided as a flat option whenever the feature is enabled.
 */
#if WSH_SHELL_SESSION
#define WSH_SHELL_CMD_DEF_OPT_SESSION_SLOT()                                  \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_KEEP,                                       \
                WSH_SHELL_OPT_INT(WSH_SHELL_OPT_ACCESS_WRITE, "-k", "--keep", \
                                  "Keep login across N reboots & block auto-logout (0 clears)"))
#else
#define WSH_SHELL_CMD_DEF_OPT_SESSION_SLOT()
#endif

/* clang-format off */
#define WSH_SHELL_CMD_DEF_OPT_TABLE() \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "Print shell status (version, device, user)")) \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_EXEC,   WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_READ,    "-x", "--exec",   "List accessible commands")) \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_CLS,    WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_EXECUTE, "-c", "--cls",    "Clear screen")) \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_PING,   WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY,     "-p", "--ping",   "Ping shell")) \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_DEAUTH, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY,     "-d", "--deauth", "Logout and clear history")) \
    WSH_SHELL_CMD_DEF_OPT_USER_SLOT() \
    WSH_SHELL_CMD_DEF_OPT_HIST_SLOT() \
    WSH_SHELL_CMD_DEF_OPT_SESSION_SLOT() \
    X_CMD_ENTRY(WSH_SHELL_DEF_OPT_END,    WSH_SHELL_OPT_END())
/* clang-format on */

/**
 * @enum WSH_SHELL_DEF_OPT_t
 * @brief Enumeration of supported options for the default shell command.
 *
 * Each value corresponds to an entry from the WSH_SHELL_CMD_DEF_OPT_TABLE.
 */
typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_DEF_OPT_TABLE() WSH_SHELL_CMD_DEF_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} WSH_SHELL_DEF_OPT_t;

#define X_CMD_ENTRY(enum, opt) {enum, opt},
static const WshShellOption_t WshShell_OptArr[] = {WSH_SHELL_CMD_DEF_OPT_TABLE()};
#undef X_CMD_ENTRY

#if WSH_SHELL_CMD_USER_ENABLE
/* Shared by the flat -u flag and the user subcommands. */
static void WshShellDef_PrintUserRow(const WshShellUser_t* pcUser) {
    WshShell_Char_t groupRow[WSH_SHELL_CMD_GROUP_COUNT + 1];
    WshShellStr_GroupBitsToStr(pcUser->Groups, WSH_SHELL_CMD_GROUP_COUNT, groupRow);

    WshShell_Char_t rightsRow[5];
    WshShellStr_AccessBitsToStr(pcUser->Rights, rightsRow);

    WSH_SHELL_PRINT("  %-*s %-*s %-6s\r\n", (int)WSH_SHELL_LOGIN_LEN, pcUser->Login, (int)WSH_SHELL_CMD_GROUP_COUNT + 3,
                    groupRow, rightsRow);
}

static void WshShellDef_PrintUserHead(void) {
    WSH_SHELL_PRINT(WSH_SHELL_COLOR_SYS "  %-*s %-*s %-6s\r\n" WSH_SHELL_ESC_RESET_STYLE, (int)WSH_SHELL_LOGIN_LEN,
                    "Login", (int)WSH_SHELL_CMD_GROUP_COUNT + 3, "Groups", "Rights");
}

#endif

#if WSH_SHELL_HAS_SUBCMDS
#if WSH_SHELL_CMD_USER_ENABLE
static const WshShell_Char_t* const WshShellDefUserListFmtVals[] = {"table", "short"};
static const WshShellOptionEnum_t WshShellDefUserListFmt         = {
    WshShellDefUserListFmtVals,
    WSH_SHELL_ARR_LEN(WshShellDefUserListFmtVals),
};

/* clang-format off */
#define WSH_SHELL_CMD_USER_LIST_OPT_TABLE() \
    X_CMD_ENTRY(USER_LIST_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "Print registered users")) \
    X_CMD_ENTRY(USER_LIST_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(USER_LIST_OPT_FORMAT, WSH_SHELL_OPT_ENUM(WSH_SHELL_OPT_ACCESS_READ, "-f", "--format", &WshShellDefUserListFmt, "Output format (table, short)")) \
    X_CMD_ENTRY(USER_LIST_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_USER_LIST_OPT_TABLE() USER_LIST_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} USER_LIST_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefUserListOptArr[] = {WSH_SHELL_CMD_USER_LIST_OPT_TABLE()};
#undef X_CMD_ENTRY

static WSH_SHELL_RET_STATE_t WshShellCmdDef_UserList(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                     const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    WshShell_t* pParentShell  = (WshShell_t*)pShellCtx;
    WshShell_Bool_t shortForm = false;
    WshShell_Bool_t helpOnly  = false;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }

        switch (optCtx.Option->ID) {
            case USER_LIST_OPT_HELP:
                helpOnly = true;
                break;
            case USER_LIST_OPT_FORMAT: {
                const WshShell_Char_t* format = pArgv[optCtx.TokenPos + 1];
                if (!WshShellCmd_EnumContains(optCtx.Option, format))
                    return WSH_SHELL_RET_STATE_ERR_PARAM;
                shortForm = WSH_SHELL_STRCMP(format, "short") == 0;
            } break;
            case USER_LIST_OPT_DEF:
            default:
                break;
        }
    }

    if (helpOnly) {
        WshShellCmd_PrintOptionsOverview(pcCmd);
        return WSH_SHELL_RET_STATE_SUCCESS;
    }

    const WshShell_Size_t usersNum = WshShellUser_GetUsersNum(&(pParentShell->Users));

    if (shortForm) {
        for (WshShell_Size_t user = 0; user < usersNum; user++) {
            const WshShellUser_t* pcUser = WshShellUser_GetUserByIndex(&(pParentShell->Users), user);
            if (pcUser)
                WSH_SHELL_PRINT("%s\r\n", pcUser->Login);
        }
        return WSH_SHELL_RET_STATE_SUCCESS;
    }

    WSH_SHELL_PRINT("Registered users:\r\n");

    WshShellDef_PrintUserHead();

    for (WshShell_Size_t user = 0; user < usersNum; user++) {
        const WshShellUser_t* pcUser = WshShellUser_GetUserByIndex(&(pParentShell->Users), user);
        if (pcUser)
            WshShellDef_PrintUserRow(pcUser);
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefUserListCmd = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "list",
    .Descr   = "List all registered users",
    .Options = WshShellDefUserListOptArr,
    .OptNum  = WSH_SHELL_ARR_LEN(WshShellDefUserListOptArr),
    .Handler = WshShellCmdDef_UserList,
};

/* clang-format off */
#define WSH_SHELL_CMD_USER_WHOAMI_OPT_TABLE() \
    X_CMD_ENTRY(USER_WHOAMI_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "Print full current session row")) \
    X_CMD_ENTRY(USER_WHOAMI_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(USER_WHOAMI_OPT_NAME,   WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_READ, "-n", "--name",   "Print only the session login")) \
    X_CMD_ENTRY(USER_WHOAMI_OPT_GROUPS, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_READ, "-g", "--groups", "Print only the session groups")) \
    X_CMD_ENTRY(USER_WHOAMI_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_USER_WHOAMI_OPT_TABLE() USER_WHOAMI_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} USER_WHOAMI_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefUserWhoamiOptArr[] = {WSH_SHELL_CMD_USER_WHOAMI_OPT_TABLE()};
#undef X_CMD_ENTRY

#define USER_WHOAMI_FIELD_NAME   (1u << 0)
#define USER_WHOAMI_FIELD_GROUPS (1u << 1)

static WSH_SHELL_RET_STATE_t WshShellCmdDef_UserWhoami(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                       const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    const WshShell_t* pcParentShell = (const WshShell_t*)pShellCtx;
    WshShell_Size_t fieldMask       = 0;
    WshShell_Bool_t helpOnly        = false;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pcParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }

        switch (optCtx.Option->ID) {
            case USER_WHOAMI_OPT_HELP:
                helpOnly = true;
                break;
            case USER_WHOAMI_OPT_NAME:
                fieldMask |= USER_WHOAMI_FIELD_NAME;
                break;
            case USER_WHOAMI_OPT_GROUPS:
                fieldMask |= USER_WHOAMI_FIELD_GROUPS;
                break;
            case USER_WHOAMI_OPT_DEF:
            default:
                break;
        }
    }

    if (helpOnly) {
        WshShellCmd_PrintOptionsOverview(pcCmd);
        return WSH_SHELL_RET_STATE_SUCCESS;
    }

    if (pcParentShell->CurrUser == NULL) {
        WSH_SHELL_PRINT_ERR("Not authenticated\r\n");
        return WSH_SHELL_RET_STATE_ERROR;
    }

    if (fieldMask == 0) {
        WSH_SHELL_PRINT("Current session:\r\n");
        WshShellDef_PrintUserHead();
        WshShellDef_PrintUserRow(pcParentShell->CurrUser);
        return WSH_SHELL_RET_STATE_SUCCESS;
    }

    if (fieldMask & USER_WHOAMI_FIELD_NAME)
        WSH_SHELL_PRINT("login: %s\r\n", pcParentShell->CurrUser->Login);

    if (fieldMask & USER_WHOAMI_FIELD_GROUPS) {
        WshShell_Char_t groupRow[WSH_SHELL_CMD_GROUP_COUNT + 1];
        WshShellStr_GroupBitsToStr(pcParentShell->CurrUser->Groups, WSH_SHELL_CMD_GROUP_COUNT, groupRow);
        WSH_SHELL_PRINT("groups: %s\r\n", groupRow);
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefUserWhoamiCmd = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "whoami",
    .Descr   = "Print current session user info",
    .Options = WshShellDefUserWhoamiOptArr,
    .OptNum  = WSH_SHELL_ARR_LEN(WshShellDefUserWhoamiOptArr),
    .Handler = WshShellCmdDef_UserWhoami,
};

static const WshShellCmd_t* const WshShellDefUserSubCmds[] = {
    &WshShellDefUserListCmd,
    &WshShellDefUserWhoamiCmd,
};

/* clang-format off */
#define WSH_SHELL_CMD_USER_OPT_TABLE() \
    X_CMD_ENTRY(USER_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "User management subcommands")) \
    X_CMD_ENTRY(USER_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(USER_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_USER_OPT_TABLE() USER_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} USER_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefUserOptArr[] = {WSH_SHELL_CMD_USER_OPT_TABLE()};
#undef X_CMD_ENTRY

static WSH_SHELL_RET_STATE_t WshShellCmdDef_User(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                 const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    const WshShell_t* pcParentShell = (const WshShell_t*)pShellCtx;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pcParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }
        WshShellCmd_PrintOptionsOverview(pcCmd);
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefUserCmd = {
    .Groups    = WSH_SHELL_CMD_GROUP_ALL,
    .Name      = "user",
    .Descr     = "User table and session queries",
    .Options   = WshShellDefUserOptArr,
    .OptNum    = WSH_SHELL_ARR_LEN(WshShellDefUserOptArr),
    .Handler   = WshShellCmdDef_User,
    .SubCmds   = WshShellDefUserSubCmds,
    .SubCmdNum = WSH_SHELL_ARR_LEN(WshShellDefUserSubCmds),
};

#endif /* WSH_SHELL_CMD_USER_ENABLE */

#if WSH_SHELL_HAS_HISTORY_CMD
/* clang-format off */
#define WSH_SHELL_CMD_HIST_LIST_OPT_TABLE() \
    X_CMD_ENTRY(HIST_LIST_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "Print command history")) \
    X_CMD_ENTRY(HIST_LIST_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(HIST_LIST_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_HIST_LIST_OPT_TABLE() HIST_LIST_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} HIST_LIST_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefHistListOptArr[] = {WSH_SHELL_CMD_HIST_LIST_OPT_TABLE()};
#undef X_CMD_ENTRY

static WSH_SHELL_RET_STATE_t WshShellCmdDef_HistList(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                     const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    WshShell_t* pParentShell = (WshShell_t*)pShellCtx;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }
        if (optCtx.Option->ID == HIST_LIST_OPT_HELP) {
            WshShellCmd_PrintOptionsOverview(pcCmd);
            return WSH_SHELL_RET_STATE_SUCCESS;
        }
    }

    WshShellHistory_Print(&pParentShell->HistoryIO);
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefHistListCmd = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "list",
    .Descr   = "Print command history",
    .Options = WshShellDefHistListOptArr,
    .OptNum  = WSH_SHELL_ARR_LEN(WshShellDefHistListOptArr),
    .Handler = WshShellCmdDef_HistList,
};

/* clang-format off */
#define WSH_SHELL_CMD_HIST_CLEAR_OPT_TABLE() \
    X_CMD_ENTRY(HIST_CLEAR_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_WRITE, "Clear command history")) \
    X_CMD_ENTRY(HIST_CLEAR_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(HIST_CLEAR_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_HIST_CLEAR_OPT_TABLE() HIST_CLEAR_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} HIST_CLEAR_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefHistClearOptArr[] = {WSH_SHELL_CMD_HIST_CLEAR_OPT_TABLE()};
#undef X_CMD_ENTRY

static WSH_SHELL_RET_STATE_t WshShellCmdDef_HistClear(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                      const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    WshShell_t* pParentShell = (WshShell_t*)pShellCtx;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }
        if (optCtx.Option->ID == HIST_CLEAR_OPT_HELP) {
            WshShellCmd_PrintOptionsOverview(pcCmd);
            return WSH_SHELL_RET_STATE_SUCCESS;
        }
    }

    WshShellHistory_Flush(&(pParentShell->HistoryIO));
    WSH_SHELL_PRINT_INFO("History cleared\r\n");
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefHistClearCmd = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "clear",
    .Descr   = "Clear command history",
    .Options = WshShellDefHistClearOptArr,
    .OptNum  = WSH_SHELL_ARR_LEN(WshShellDefHistClearOptArr),
    .Handler = WshShellCmdDef_HistClear,
};

static const WshShellCmd_t* const WshShellDefHistSubCmds[] = {
    &WshShellDefHistListCmd,
    &WshShellDefHistClearCmd,
};

/* clang-format off */
#define WSH_SHELL_CMD_HIST_OPT_TABLE() \
    X_CMD_ENTRY(HIST_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "History subcommands")) \
    X_CMD_ENTRY(HIST_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(HIST_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_HIST_OPT_TABLE() HIST_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} HIST_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefHistOptArr[] = {WSH_SHELL_CMD_HIST_OPT_TABLE()};
#undef X_CMD_ENTRY

static WSH_SHELL_RET_STATE_t WshShellCmdDef_History(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                    const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    const WshShell_t* pcParentShell = (const WshShell_t*)pShellCtx;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pcParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }
        WshShellCmd_PrintOptionsOverview(pcCmd);
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefHistCmd = {
    .Groups    = WSH_SHELL_CMD_GROUP_ALL,
    .Name      = "history",
    .Descr     = "Command history management",
    .Options   = WshShellDefHistOptArr,
    .OptNum    = WSH_SHELL_ARR_LEN(WshShellDefHistOptArr),
    .Handler   = WshShellCmdDef_History,
    .SubCmds   = WshShellDefHistSubCmds,
    .SubCmdNum = WSH_SHELL_ARR_LEN(WshShellDefHistSubCmds),
};

#endif /* WSH_SHELL_HAS_HISTORY_CMD */

#if WSH_SHELL_HAS_TOKENIZE_CMD

static void WshShellCmdDef_TokenizeCallback(WshShellIO_CommandLine_t* pInter) {
    /* The shell has saved history and clears the line when this callback returns. */
    const WshShell_Char_t* argv[WSH_SHELL_CMD_ARGS_MAX_NUM];
    WshShell_Size_t argc = 0;
    WshShellStr_ParseToArgcArgv(pInter->Buff, &argc, argv, WSH_SHELL_CMD_ARGS_MAX_NUM);

    if (argc == 0) {
        WSH_SHELL_PRINT("  (empty)\r\n");
        return;
    }

    for (WshShell_Size_t i = 0; i < argc; i++)
        WSH_SHELL_PRINT("  [%d] \"%s\"\r\n", (int)i, argv[i]);
}

/* clang-format off */
#define WSH_SHELL_CMD_TOKENIZE_OPT_TABLE() \
    X_CMD_ENTRY(TOKENIZE_OPT_DEF,    WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "Split input into tokens (interactive)")) \
    X_CMD_ENTRY(TOKENIZE_OPT_HELP,   WSH_SHELL_OPT_HELP()) \
    X_CMD_ENTRY(TOKENIZE_OPT_END_ID, WSH_SHELL_OPT_END())
/* clang-format on */

typedef enum {
#define X_CMD_ENTRY(en, m) en,
    WSH_SHELL_CMD_TOKENIZE_OPT_TABLE() TOKENIZE_OPT_ENUM_SIZE
#undef X_CMD_ENTRY
} TOKENIZE_OPT_t;

#define X_CMD_ENTRY(en, m) {en, m},
static const WshShellOption_t WshShellDefTokenizeOptArr[] = {WSH_SHELL_CMD_TOKENIZE_OPT_TABLE()};
#undef X_CMD_ENTRY

static WSH_SHELL_RET_STATE_t WshShellCmdDef_Tokenize(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                                     const WshShell_Char_t* pArgv[], void* pShellCtx) {
    if (!pcCmd || !pShellCtx || (argc > 0 && !pArgv))
        return WSH_SHELL_RET_STATE_ERR_PARAM;

    WshShell_t* pParentShell = (WshShell_t*)pShellCtx;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }
        if (optCtx.Option->ID == TOKENIZE_OPT_HELP) {
            WshShellCmd_PrintOptionsOverview(pcCmd);
            return WSH_SHELL_RET_STATE_SUCCESS;
        }
        WshShellInteract_Attach(&(pParentShell->Interact), pcCmd->Name, WshShellCmdDef_TokenizeCallback);
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefTokenizeCmd = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "tokenize",
    .Descr   = "Split each input line into tokens (interactive mode)",
    .Options = WshShellDefTokenizeOptArr,
    .OptNum  = WSH_SHELL_ARR_LEN(WshShellDefTokenizeOptArr),
    .Handler = WshShellCmdDef_Tokenize,
};

#endif /* WSH_SHELL_HAS_TOKENIZE_CMD */

static const WshShellCmd_t* const WshShellDefSubCmds[] = {
#if WSH_SHELL_CMD_USER_ENABLE
    &WshShellDefUserCmd,
#endif
#if WSH_SHELL_HAS_HISTORY_CMD
    &WshShellDefHistCmd,
#endif
#if WSH_SHELL_HAS_TOKENIZE_CMD
    &WshShellDefTokenizeCmd,
#endif
};

#endif /* WSH_SHELL_HAS_SUBCMDS */

static WSH_SHELL_RET_STATE_t WshShellCmdDef(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                            const WshShell_Char_t* pArgv[], void* pShellCtx) {
    WshShell_t* pParentShell = (WshShell_t*)pShellCtx;
    if (!pParentShell || !pParentShell->CurrUser || !argc || !pArgv || !pcCmd)
        return WSH_SHELL_RET_STATE_ERR_PARAM;

#if WSH_SHELL_SESSION
    WshShell_Bool_t keepRequested = false;
    WshShell_U32_t reboots        = 0;
#endif
#if WSH_SHELL_HAS_HISTORY_CMD && !WSH_SHELL_SUBCOMMANDS
    WshShell_Bool_t clearRequested = false;
#endif

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pParentShell->CurrUser->Rights, &tokenPos);
        if (!optCtx.Option) {
            if (optCtx.ParseError)
                return WSH_SHELL_RET_STATE_ERR_PARAM;
            break;
        }

        switch (optCtx.Option->ID) {
            case WSH_SHELL_DEF_OPT_DEF: {
                WSH_SHELL_PRINT("Ver: %s\r\n", pParentShell->Version);
                WSH_SHELL_PRINT("Device name: %s\r\n", pParentShell->DeviceName);
                WSH_SHELL_PRINT("User: %s\r\n", pParentShell->CurrUser->Login);
#if WSH_SHELL_SESSION
                WshShell_U32_t rebootsLeft = WshShell_SessionRebootsLeft(pParentShell);
                if (rebootsLeft > 0)
                    WSH_SHELL_PRINT("Session keep: %lu reboot(s) left\r\n", (unsigned long)rebootsLeft);
#endif
            } break;

            case WSH_SHELL_DEF_OPT_HELP: {
                WshShellCmd_PrintOptionsOverview(pcCmd);
            } break;

            case WSH_SHELL_DEF_OPT_EXEC: {
                WSH_SHELL_PRINT("Available commands:\r\n");
                const int width  = WSH_SHELL_CMD_NAME_LEN;
                const int groups = WSH_SHELL_CMD_GROUP_COUNT + 3;
                WSH_SHELL_PRINT(WSH_SHELL_COLOR_SYS "  %-*s %-5s %-*s %s\r\n" WSH_SHELL_ESC_RESET_STYLE, width,
                                "Command", "Opts", groups, "Groups", "Descr");
                WshShell_Size_t count = WshShellCmd_GetCmdNum(&pParentShell->Commands);
                for (WshShell_Size_t i = 0; i <= count; i++) {
                    const WshShellCmd_t* cmd = i ? WshShellCmd_GetCmdByIndex(&pParentShell->Commands, i - 1) : pcCmd;
                    if (!cmd || (i && !(cmd->Groups & pParentShell->CurrUser->Groups)))
                        continue;
                    WshShell_Char_t groupRow[WSH_SHELL_CMD_GROUP_COUNT + 1];
                    WshShellStr_GroupBitsToStr(cmd->Groups, WSH_SHELL_CMD_GROUP_COUNT, groupRow);
                    WSH_SHELL_PRINT("  %-*s %-5d %-*s %s\r\n", width, cmd->Name, cmd->OptNum ? (int)cmd->OptNum - 1 : 0,
                                    groups, groupRow, cmd->Descr ? cmd->Descr : "");
                }
            } break;

#if !WSH_SHELL_SUBCOMMANDS
#if WSH_SHELL_CMD_USER_ENABLE
            case WSH_SHELL_DEF_OPT_USER: {
                WSH_SHELL_PRINT("Registered users:\r\n");
                WshShellDef_PrintUserHead();
                const WshShell_Size_t usersNum = WshShellUser_GetUsersNum(&(pParentShell->Users));
                for (WshShell_Size_t user = 0; user < usersNum; user++) {
                    const WshShellUser_t* pcUser = WshShellUser_GetUserByIndex(&(pParentShell->Users), user);
                    if (pcUser)
                        WshShellDef_PrintUserRow(pcUser);
                }
            } break;

#endif
#if WSH_SHELL_HAS_HISTORY_CMD
            case WSH_SHELL_DEF_OPT_HISTPRINT:
                WshShellHistory_Print(&pParentShell->HistoryIO);
                break;

            case WSH_SHELL_DEF_OPT_HISTRST:
                clearRequested = true;
                break;
#endif /* WSH_SHELL_HAS_HISTORY_CMD */
#endif /* !WSH_SHELL_SUBCOMMANDS */

            case WSH_SHELL_DEF_OPT_CLS: {
                WSH_SHELL_PRINT(WSH_SHELL_ECS_CLR_SCREEN);
            } break;

            case WSH_SHELL_DEF_OPT_PING: {
                WSH_SHELL_PRINT("pong\r\n");
            } break;

            case WSH_SHELL_DEF_OPT_DEAUTH: {
                WshShell_DeAuth(pParentShell, "command");
                return WSH_SHELL_RET_STATE_SUCCESS;
            }

#if WSH_SHELL_SESSION
            case WSH_SHELL_DEF_OPT_KEEP: {
                keepRequested                = true;
                reboots                      = 0;
                const WshShell_Char_t* value = pArgv[optCtx.TokenPos + 1];
                if (!value || !*value)
                    return WSH_SHELL_RET_STATE_ERR_PARAM;
                for (; *value; value++) {
                    unsigned digit = (unsigned)(*value - '0');
                    if (digit > 9 || reboots > UINT32_MAX / 10 ||
                        (reboots == UINT32_MAX / 10 && digit > UINT32_MAX % 10))
                        return WSH_SHELL_RET_STATE_ERR_PARAM;
                    reboots = reboots * 10 + digit;
                }
            } break;
#endif /* WSH_SHELL_SESSION */

            default:
                return WSH_SHELL_RET_STATE_ERROR;
        }
    }

    /* Apply persistent changes only after the entire option list was accepted. */
#if WSH_SHELL_SESSION
    if (keepRequested) {
        if (!WshShell_SessionArm(pParentShell, reboots)) {
            WSH_SHELL_PRINT("Session keep failed\r\n");
            return WSH_SHELL_RET_STATE_ERROR;
        }
        if (reboots)
            WSH_SHELL_PRINT("Login kept across %lu reboot(s); auto-logout blocked\r\n", (unsigned long)reboots);
        else
            WSH_SHELL_PRINT("Session keep cleared\r\n");
    }
#endif
#if WSH_SHELL_HAS_HISTORY_CMD && !WSH_SHELL_SUBCOMMANDS
    if (clearRequested) {
        WshShellHistory_Flush(&pParentShell->HistoryIO);
        WSH_SHELL_PRINT_SYS("History cleared\r\n");
    }
#endif
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static const WshShellCmd_t WshShellDefCmd = {
    .Groups  = WSH_SHELL_CMD_GROUP_ALL,
    .Name    = "wsh",
    .Descr   = "Default command for configuring and querying the shell interface",
    .Options = WshShell_OptArr,
    .OptNum  = WSH_SHELL_ARR_LEN(WshShell_OptArr),
    .Handler = WshShellCmdDef,
#if WSH_SHELL_HAS_SUBCMDS
    .SubCmds   = WshShellDefSubCmds,
    .SubCmdNum = WSH_SHELL_ARR_LEN(WshShellDefSubCmds),
#endif
};

#endif /* WSH_SHELL_DEF_COMMAND */

const WshShellCmd_t* WshShellDefCmd_GetPtr(void) {
#if WSH_SHELL_DEF_COMMAND
    return &WshShellDefCmd;
#else
    return NULL;
#endif
}
