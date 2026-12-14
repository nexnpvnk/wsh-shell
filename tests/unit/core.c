/* Invariants that are easier to inspect at the C API than through a PTY. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "wsh_shell.h"
#include "wsh_shell_cmd_def.h"
#include <assert.h>

static WshShellHistory_t storage;
static unsigned reads, writes, calls;

static void check_user_fields(void) {
    WshShellUser_Table_t table = {0};
    WshShellUser_t user        = {.Login = "admin", .Salt = "s", .Hash = "12345678"};
    assert(WshShellUser_Attach(&table, &user, 1, NULL) == WSH_SHELL_RET_STATE_SUCCESS);
    WshShellUser_DeAttach(&table);

    char login[WSH_SHELL_LOGIN_LEN + 1];
    char hash[WSH_SHELL_SALT_PASS_HASH_LEN + 1];
    char salt[WSH_SHELL_SALT_LEN + 1];
    memset(login, 'u', sizeof(login));
    memset(hash, 'a', sizeof(hash));
    memset(salt, 's', sizeof(salt));

    /* Each field must contain a terminator within its own limit. */
    user.Login = login;
    assert(WshShellUser_Attach(&table, &user, 1, NULL) == WSH_SHELL_RET_STATE_ERR_PARAM);
    login[WSH_SHELL_LOGIN_LEN] = '\0';
    user.Hash                  = hash;
    assert(WshShellUser_Attach(&table, &user, 1, NULL) == WSH_SHELL_RET_STATE_ERR_PARAM);
    hash[WSH_SHELL_SALT_PASS_HASH_LEN] = '\0';
    user.Salt                          = salt;
    assert(WshShellUser_Attach(&table, &user, 1, NULL) == WSH_SHELL_RET_STATE_ERR_PARAM);
    salt[WSH_SHELL_SALT_LEN] = '\0';
    assert(WshShellUser_Attach(&table, &user, 1, NULL) == WSH_SHELL_RET_STATE_SUCCESS);
}

static WshShellHistory_t history_read(void) {
    reads++;
    return storage;
}

static void history_write(WshShellHistory_t history) {
    writes++;
    storage = history;
}

static void check_history(void) {
#if WSH_SHELL_COMPACT_STATE && WSH_SHELL_HISTORY_RAM_ONLY && WSH_SHELL_HISTORY_BUFF_SIZE <= UINT8_MAX
    _Static_assert(sizeof(WshShellHistory_Index_t) == 1, "compact history");
#else
    _Static_assert(sizeof(WshShellHistory_Index_t) == sizeof(size_t), "native history");
#endif
    WshShellHistoryIO_t io;
    WshShellHistory_Init(&io, history_read, history_write);
    char padding[WSH_SHELL_HISTORY_BUFF_SIZE - 3];
    memset(padding, 'x', sizeof(padding));
    WshShellHistory_SaveCmd(&io, padding, sizeof(padding));
    WshShellHistory_SaveCmd(&io, "abcd", 4); /* straddles the end of the ring */
    unsigned previous = writes;
    WshShellHistory_SaveCmd(&io, "abcd", 4);
    assert(writes == previous);
    WshShellHistory_SaveCmd(&io, "ab", 2);
    assert(WshShellHistory_GetTokenNum(&io) == 2);
    char out[5];
    assert(WshShellHistory_GetTokenByIndex(&io, out, 4, 1) == 0);
    assert(WshShellHistory_GetTokenByIndex(&io, out, sizeof(out), 1) == 4);
    assert(!strcmp(out, "abcd"));
    assert(WshShellHistory_GetPrevCmd(&io, out, 3) == 2 && !strcmp(out, "ab"));
    assert(WshShellHistory_GetPrevCmd(&io, out, sizeof(out)) == 4 && !strcmp(out, "abcd"));
    assert(WshShellHistory_GetNextCmd(&io, out, sizeof(out)) == 2 && !strcmp(out, "ab"));
    reads = 0;
    WshShellHistory_Print(&io);
    assert(reads == !WSH_SHELL_HISTORY_RAM_ONLY);
    assert(WshShellHistory_GetTokenNum(&io) == 2);
    assert(WshShellHistory_GetTokenByIndex(&io, out, sizeof(out), 0) == 2);
    assert(WshShellHistory_GetPrevCmd(&io, out, sizeof(out)) == 4 && !strcmp(out, "abcd"));
    WshShellHistory_SaveCmd(&io, "next", 4);
    assert(WshShellHistory_GetPrevCmd(&io, out, sizeof(out)) == 4 && !strcmp(out, "next"));
#if WSH_SHELL_HISTORY_RAM_ONLY
    assert(!writes && !reads);
    WshShellHistoryIO_t other;
    WshShellHistory_Init(&other, NULL, NULL);
    assert(!WshShellHistory_GetTokenNum(&other));
    assert(WshShellHistory_GetTokenNum(&io) == 3);
    io.Data.HeadIdx = sizeof(io.Data.StorageBuff);
#else
    storage.Data.HeadIdx = sizeof(storage.Data.StorageBuff);
#endif
    assert(!WshShellHistory_GetTokenNum(&io));
    WshShellHistory_Flush(&io);
    assert(!WshShellHistory_GetTokenNum(&io));
}

static void check_values(void) {
#if WSH_SHELL_COMPACT_OPTIONS
    _Static_assert(offsetof(WshShellOption_t, ShortName) == _Alignof(void*), "unexpected option padding");
    WshShellOption_t last = {UINT8_MAX, WSH_SHELL_OPT_END()};
    assert(last.ID == UINT8_MAX && last.Type == WSH_SHELL_OPTION_END);
#else
    WshShellOption_t wide = {256, WSH_SHELL_OPT_END()};
    assert(wide.ID == 256);
#endif
    WshShellOption_t opt     = {1, WSH_SHELL_OPT_INT(WSH_SHELL_OPT_ACCESS_ANY, "-n", "--count", "")};
    WshShellOption_Ctx_t ctx = {.Option = &opt, .TokenPos = 1};
    const char* argv[]       = {"test", "-n", "0x2a"};
    uint32_t result[]        = {7, 0xabcdef98};
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, 4, result) == WSH_SHELL_RET_STATE_SUCCESS);
    assert(result[0] == 42 && result[1] == 0xabcdef98);
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, 2, result) != WSH_SHELL_RET_STATE_SUCCESS);
    argv[2] = "2147483648";
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, 4, result) == WSH_SHELL_RET_STATE_ERR_OVERFLOW);
    argv[2] = "2min";
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, 4, result) == WSH_SHELL_RET_STATE_ERR_PARAM);
    assert(result[0] == 42 && result[1] == 0xabcdef98);
    opt.Type     = WSH_SHELL_OPTION_STR;
    char text[5] = "old";
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, 4, text) == WSH_SHELL_RET_STATE_ERR_OVERFLOW);
    assert(!strcmp(text, "old"));
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, sizeof(text), text) == WSH_SHELL_RET_STATE_SUCCESS);
    assert(!strcmp(text, "2min"));
    opt.Type = WSH_SHELL_OPTION_FLOAT;
    float f  = 1;
    argv[2]  = "nan";
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, sizeof(f), &f) != WSH_SHELL_RET_STATE_SUCCESS);
    assert(f == 1);
#if WSH_SHELL_OPTION_FLOAT_ENABLE
    argv[2] = "2.5";
    assert(WshShellCmd_GetOptValue(&ctx, 3, argv, sizeof(f), &f) == WSH_SHELL_RET_STATE_SUCCESS);
    assert(f == 2.5f);
#endif
}

static WSH_SHELL_RET_STATE_t run(const WshShellCmd_t* cmd, size_t argc, const char* argv[], void* shell) {
    (void)cmd;
    (void)argv;
    (void)shell;
    assert(argc == 1);
    calls++;
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static void send(WshShell_t* shell, const char* input) {
    while (*input)
        WshShell_InsertChar(shell, *input++);
}

#if WSH_SHELL_SESSION
static WshShellSession_t persisted;
static WshShellSession_t read_session(void) {
    return persisted;
}
static void ignore_write(WshShellSession_t session) {
    (void)session;
}
static void save_session(WshShellSession_t session) {
    persisted = session;
}
#endif

static void check_completion(void) {
    WshShellCmd_t cmd    = {.Name = "other", .Groups = 1, .Handler = run};
    WshShellCmd_t target = {.Name = "timer", .Groups = 1, .Handler = run};
    const WshShellCmd_t* entries[WSH_SHELL_AUTOCOMPLETE_MAX_CANDIDATES + 1];
    for (size_t i = 0; i < WSH_SHELL_AUTOCOMPLETE_MAX_CANDIDATES; i++)
        entries[i] = &cmd;
    entries[WSH_SHELL_AUTOCOMPLETE_MAX_CANDIDATES] = &target;
    WshShellCmd_Table_t table                      = {.List = entries, .Num = WSH_SHELL_ARR_LEN(entries)};
    char line[WSH_SHELL_INTR_BUFF_LEN]             = "ti";
    assert(WshShellAutocomplete_Try(line, 2, &table));
    assert(!strcmp(line, "timer "));
    assert(!WshShellAutocomplete_Try(line, sizeof(line), &table));
    memset(line, ' ', sizeof(line) - 3);
    memcpy(line + sizeof(line) - 3, "ti", 3);
    assert(!WshShellAutocomplete_Try(line, sizeof(line) - 1, &table));
    assert(!strcmp(line + sizeof(line) - 3, "ti"));
}

static void check_delete(WshShell_t* shell) {
#if WSH_SHELL_COMPACT_STATE && WSH_SHELL_INTR_BUFF_LEN <= 256
    _Static_assert(sizeof(WshShellIO_Index_t) == 1, "compact input");
#else
    _Static_assert(sizeof(WshShellIO_Index_t) == sizeof(size_t), "native input");
#endif
    WshShellIO_CommandLine_t* line = &shell->CommandLine;
    send(shell, "\x1b[3~abc\x1b[3~");
    assert(line->CursorPos == 3 && line->Len == 3 && !strcmp(line->Buff, "abc"));

    /* Ignore modifiers, unknown keys and long CSI tails without eating the next key. */
    send(shell, "\x1b[1;5D\x1bOD\x1b[3;2~\x1b[1234567890123456789D");
    assert(line->CursorPos == 3 && !strcmp(line->Buff, "abc"));
    send(shell, "\x1b[3\x1b[D\x1b[C");
    assert(line->CursorPos == 3 && !strcmp(line->Buff, "abc"));

    /* A key sequence may arrive in separate UART reads. */
    send(shell, "\x1b[D\x1b[D\x1b[3");
    assert(line->CursorPos == 1 && !strcmp(line->Buff, "abc"));
    send(shell, "~");
    assert(line->CursorPos == 1 && line->Len == 2 && !strcmp(line->Buff, "ac"));
    send(shell, "b\b");
    assert(line->CursorPos == 1 && line->Len == 2 && !strcmp(line->Buff, "ac"));
    send(shell, "b\x1b[3~");
    assert(line->CursorPos == 2 && line->Len == 2 && !strcmp(line->Buff, "ab"));
    send(shell, "\x1b[D\x7f");
#if WSH_SHELL_DEL_7F_FORWARD
    assert(line->CursorPos == 1 && !strcmp(line->Buff, "a"));
#else
    assert(line->CursorPos == 0 && !strcmp(line->Buff, "b"));
#endif
    send(shell, "\x03" "abc\x1b[D\x1b[D\x1b[D\x1b[3~\x1b[3~\x1b[3~");
    assert(!line->Len && !line->CursorPos && !line->Buff[0]);

    for (size_t i = 0; i < sizeof(line->Buff) - 1; i++)
        WshShell_InsertChar(shell, 'x');
    send(shell, "\x1b[D\x1b[3~");
    assert(line->Len == sizeof(line->Buff) - 2 && line->CursorPos == line->Len && !line->Buff[line->Len]);
    send(shell, "\x03");
}

static void check_shell(void) {
    WshShell_t shell;
    assert(WshShell_Init(&shell, "test", "", NULL) == WSH_SHELL_RET_STATE_SUCCESS);
    WshShellHistory_Init(&shell.HistoryIO, history_read, history_write);
    WshShellCmd_t cmd            = {.Name = "run", .Groups = 1, .Handler = run};
    const WshShellCmd_t* table[] = {&cmd, &cmd};
    assert(WshShellCmd_Attach(&shell.Commands, table, 2) != WSH_SHELL_RET_STATE_SUCCESS);
    assert(!shell.Commands.List && !shell.Commands.Num);
#if WSH_SHELL_SUBCOMMANDS
    cmd.SubCmds   = table;
    cmd.SubCmdNum = 1;
    assert(WshShellCmd_Attach(&shell.Commands, table, 1) != WSH_SHELL_RET_STATE_SUCCESS);
    cmd.SubCmdNum = 0;
    cmd.SubCmds   = NULL;
#endif
    assert(WshShellCmd_Attach(&shell.Commands, table, 1) == WSH_SHELL_RET_STATE_SUCCESS);
    send(&shell, "\rlogin\rprivate");
    assert(!strcmp(shell.CommandLine.Buff, "*******"));
    WshShellIO_PrintInterBuff(&shell.CommandLine);
    send(&shell, "\x1b[D\x1b[A\x1b[3~");
    assert(!strcmp(shell.CommandLine.Buff, "*******") && !strcmp(shell.TmpAuth.Pass, "private"));
    send(&shell, "\x03");
    assert(!shell.TmpAuth.Pass[0]);
    assert(!shell.CommandLine.Len && !shell.TmpAuth.Login[0]);
    const WshShellUser_t user = {.Login = "reader", .Rights = WSH_SHELL_OPT_ACCESS_READ, .Groups = 1};
    shell.CurrUser            = &user;
    check_delete(&shell);
    send(&shell, "ruXn\x1b[D\x1b[D\x1b[3~\r\n");
    assert(calls == 1);
    /* Replacing a long edit with a shorter history entry must leave no tail. */
    send(&shell, "unfinished input\x1b[A");
    assert(!strcmp(shell.CommandLine.Buff, "run"));
    send(&shell, "\r");
    assert(calls == 2);
    for (size_t i = 0; i < sizeof(shell.CommandLine.Buff); i++)
        assert(shell.CommandLine.Buff[i] == 0);

    send(&shell, "run");
    for (size_t i = 3; i < sizeof(shell.CommandLine.Buff) - 1; i++)
        WshShell_InsertChar(&shell, ' ');
    assert(!shell.CommandLine.Buff[sizeof(shell.CommandLine.Buff) - 1]);
    send(&shell, "\r");
    assert(calls == 3);
    for (size_t i = 0; i < sizeof(shell.CommandLine.Buff); i++)
        WshShell_InsertChar(&shell, i < 3 ? "run"[i] : ' ');
    assert(!shell.CommandLine.Buff[sizeof(shell.CommandLine.Buff) - 1]);
    send(&shell, "\rrun a b c d e f g h i j k l m n o p\r");
    assert(calls == 3);
#if WSH_SHELL_SUBCOMMANDS
    const WshShellCmd_t* root = WshShellDefCmd_GetPtr();
    assert(root->SubCmdNum == WSH_SHELL_CMD_USER_ENABLE + WSH_SHELL_CMD_HISTORY_ENABLE + WSH_SHELL_CMD_TOKENIZE_ENABLE);
#if WSH_SHELL_CMD_HISTORY_ENABLE
    send(&shell, "wsh history clear\r");
#else
    send(&shell, "wsh --ping\r");
#endif
#if WSH_SHELL_CMD_USER_ENABLE
    send(&shell, "wsh user list --format sh\t");
    assert(!strcmp(shell.CommandLine.Buff, "wsh user list --format short "));
#else
    send(&shell, "wsh -h\r");
#endif
#else
    send(&shell, "wsh --histrst\r");
    send(&shell, "wsh -p --cl\t");
    assert(!strcmp(shell.CommandLine.Buff, "wsh -p --cls "));
#endif
    assert(WshShellHistory_GetTokenNum(&shell.HistoryIO) >= 2);
    send(&shell, "\x03run\r");
    assert(calls == 4);
#if WSH_SHELL_SESSION
    shell.Users = (WshShellUser_Table_t){.List = &user, .Num = 1};
    WshShellSession_Init(&shell.SessionIO, read_session, save_session);
    assert(WshShell_SessionArm(&shell, 2));
    shell.SessionIO.Write = ignore_write;
    assert(!WshShell_SessionArm(&shell, 1));
    shell.CurrUser = NULL;
    assert(!WshShell_SessionRestore(&shell) && !shell.CurrUser);
    shell.SessionIO.Write = save_session;
    WshShellSession_Store(&shell.SessionIO, (WshShellSession_t){.UserIdx = 2, .RebootsLeft = 1});
    assert(!WshShell_SessionRestore(&shell));
    shell.CurrUser = &user;
#endif
    send(&shell, "wsh --deauth --ping\r");
    assert(!shell.CurrUser && !shell.CommandLine.Len && !shell.Interact.Handler);
    assert(!WshShellHistory_GetTokenNum(&shell.HistoryIO));
}

int main(void) {
    check_user_fields();
    check_history();
    check_values();
    check_completion();
    check_shell();
    return 0;
}
