/**
 * @file wsh_shell_io.h
 * @brief Terminal input/output definitions and interaction buffer API for WshShell.
 *
 * This header provides:
 * - Common control characters (e.g. backspace, delete, tab).
 * - ANSI escape sequences for terminal control (cursor movement, screen clearing, text style).
 * - Colorized print macros for various log levels (system/info/warning/error).
 * - PS1 and newline formatting helpers.
 * - I/O buffer structure and utility functions for handling user input.
 *
 * These utilities support consistent terminal behavior and shell interaction flow.
 *
 * @author Whoosh Embedded Team
 * @copyright Copyright (c) 2024
 */

#ifndef __WSH_SHELL_IO_H
#define __WSH_SHELL_IO_H

#include "wsh_shell_cfg.h"
#include "wsh_shell_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Optional port hooks must use the same ordered sink as PRINT. WRITE must
 * consume exactly len bytes synchronously (the buffer can be on the stack).
 * Preserve the original output and flush policy on unmodified ports. */
#ifndef WSH_SHELL_PUTC
#ifdef WSH_SHELL_WRITE
static inline void WshShellIO_PutChar(WshShell_Char_t ch) {
    WSH_SHELL_WRITE(&ch, 1);
}
#define WSH_SHELL_PUTC(ch) WshShellIO_PutChar(ch)
#else
#define WSH_SHELL_PUTC(ch) WSH_SHELL_PRINT("%c", (ch))
#endif
#endif

#ifdef WSH_SHELL_WRITE
#define WSH_SHELL_WRITE_LITERAL(text) WSH_SHELL_WRITE((text), sizeof(text) - 1)
#else
#define WSH_SHELL_WRITE_LITERAL(text) WSH_SHELL_PRINT(text)
#endif

#ifndef WSH_SHELL_CLEAR_USED_ONLY
#define WSH_SHELL_CLEAR_USED_ONLY 0
#endif

#ifndef WSH_SHELL_COMPACT_STATE
#define WSH_SHELL_COMPACT_STATE 0
#endif

/* A line of N bytes holds at most N - 1 characters including all edits. */
#if WSH_SHELL_COMPACT_STATE && WSH_SHELL_INTR_BUFF_LEN <= 256
typedef WshShell_U8_t WshShellIO_Index_t;
#else
typedef WshShell_Size_t WshShellIO_Index_t;
#endif

/** @name Control characters */
///@{
#define WSH_SHELL_SYM_BACKSPACE '\b' /**< Backspace character */
#define WSH_SHELL_SYM_DELETE    0x7f /**< ASCII DEL, commonly sent by Backspace */
#define WSH_SHELL_SYM_TAB       '\t' /**< Tab character */
#define WSH_SHELL_SYM_CANCEL    0x03 /**< Ctrl + C (cancel / interrupt) */
#define WSH_SHELL_SYM_EXIT      0x04 /**< Ctrl + D (EOF signal) */
#define WSH_SHELL_SYM_SOUND     0x07 /**< Bell character (alert) */
///@}

/** @name Formatting and PS1 */
///@{
#define WSH_SHELL_CHAR_CR  '\r'   /**< Carriage return */
#define WSH_SHELL_CHAR_LF  '\n'   /**< Line feed */
#define WSH_SHELL_END_LINE "\r\n" /**< End-of-line string */
///@}

/**
 * @name Escape sequence start
 * Use `_CHAR` for character comparisons, `_STR` for formatting and printing.
 */
///@{
#define WSH_SHELL_ESC_SEQ_START_CHAR '\033' /**< Escape character (0x1B) */
#define WSH_SHELL_ESC_SEQ_START_STR  "\033" /**< Escape character as string */
///@}

/** @name Cursor movement and ANSI escape codes */
///@{
#define WSH_SHELL_ESC_SAVE_CURSOR           WSH_SHELL_ESC_SEQ_START_STR "7"
#define WSH_SHELL_ESC_RESTORE_CURSOR        WSH_SHELL_ESC_SEQ_START_STR "8"
#define WSH_SHELL_ESC_CLEAR_RIGHT_FROM_CURS WSH_SHELL_ESC_SEQ_START_STR "[0K"
#define WSH_SHELL_ESC_ARROW_RIGHT           WSH_SHELL_ESC_SEQ_START_STR "[C"
#define WSH_SHELL_ESC_ARROW_LEFT            WSH_SHELL_ESC_SEQ_START_STR "[D"
#define WSH_SHELL_ESC_ARROW_UP              WSH_SHELL_ESC_SEQ_START_STR "[A"
#define WSH_SHELL_ESC_ARROW_DOWN            WSH_SHELL_ESC_SEQ_START_STR "[B"
#define WSH_SHELL_ESC_DELETE_KEY            WSH_SHELL_ESC_SEQ_START_STR "[3~"
#define WSH_SHELL_ESC_INSERT_CHAR           WSH_SHELL_ESC_SEQ_START_STR "[@" /**< ANSI ICH */
#define WSH_SHELL_ESC_DELETE_CHAR           WSH_SHELL_ESC_SEQ_START_STR "[P" /**< ANSI DCH */
///@}

/** @name Style reset and screen clearing */
///@{
#define WSH_SHELL_ESC_RESET_STYLE WSH_SHELL_ESC_SEQ_START_STR "[0m"
#define WSH_SHELL_ECS_CLR_SCREEN  WSH_SHELL_ESC_SEQ_START_STR "[1;1H" WSH_SHELL_ESC_SEQ_START_STR "[2J"
///@}

/** @name Font styles */
///@{
#define WSH_SHELL_ECS_SET_MODE_BOLD     WSH_SHELL_ESC_SEQ_START_STR "[1m"
#define WSH_SHELL_ECS_RESET_MODE_BOLD   WSH_SHELL_ESC_SEQ_START_STR "[22m"
#define WSH_SHELL_ECS_SET_MODE_ITALIC   WSH_SHELL_ESC_SEQ_START_STR "[3m"
#define WSH_SHELL_ECS_RESET_MODE_ITALIC WSH_SHELL_ESC_SEQ_START_STR "[23m"
///@}

/** @name ANSI text colors */
///@{
#define WSH_SHELL_COLOR_BLACK  WSH_SHELL_ESC_SEQ_START_STR "[30m"
#define WSH_SHELL_COLOR_RED    WSH_SHELL_ESC_SEQ_START_STR "[31m"
#define WSH_SHELL_COLOR_GREEN  WSH_SHELL_ESC_SEQ_START_STR "[32m"
#define WSH_SHELL_COLOR_YELLOW WSH_SHELL_ESC_SEQ_START_STR "[33m"
#define WSH_SHELL_COLOR_BLUE   WSH_SHELL_ESC_SEQ_START_STR "[34m"
#define WSH_SHELL_COLOR_PURPLE WSH_SHELL_ESC_SEQ_START_STR "[35m"
#define WSH_SHELL_COLOR_CYAN   WSH_SHELL_ESC_SEQ_START_STR "[36m"
#define WSH_SHELL_COLOR_WHITE  WSH_SHELL_ESC_SEQ_START_STR "[37m"
///@}

/** @name some predefined colors */
///@{
#define WSH_SHELL_COLOR_INFO  WSH_SHELL_COLOR_GREEN
#define WSH_SHELL_COLOR_SYS   WSH_SHELL_COLOR_CYAN
#define WSH_SHELL_COLOR_WARN  WSH_SHELL_COLOR_YELLOW
#define WSH_SHELL_COLOR_ERROR WSH_SHELL_COLOR_RED
///@}

/** @name Print macros (log levels) */
///@{
#if WSH_SHELL_PRINT_SYS_ENABLE
#define WSH_SHELL_PRINT_SYS(_f_, ...) WSH_SHELL_PRINT(WSH_SHELL_COLOR_SYS _f_ WSH_SHELL_ESC_RESET_STYLE, ##__VA_ARGS__)
#else
#define WSH_SHELL_PRINT_SYS(_f_, ...) ((void)0)
#endif

#define WSH_SHELL_LOG_TAG(_color_, _name_) \
    WSH_SHELL_ESC_RESET_STYLE "[" _color_ _name_ WSH_SHELL_ESC_RESET_STYLE "] "
#define WSH_SHELL_LOG_TAG_INFO WSH_SHELL_LOG_TAG(WSH_SHELL_COLOR_INFO, "INFO")
#define WSH_SHELL_LOG_TAG_WARN WSH_SHELL_LOG_TAG(WSH_SHELL_COLOR_WARN, "WARN")
#define WSH_SHELL_LOG_TAG_ERR  WSH_SHELL_LOG_TAG(WSH_SHELL_COLOR_ERROR, "ERR ")

#ifdef WSH_SHELL_VPRINT_TAGGED
#define WSH_SHELL_PRINT_TAGGED(_level_, _f_, ...) WshShellIO_PrintTagged(WSH_SHELL_PRINT_##_level_, _f_, ##__VA_ARGS__)
#else
/* Existing configurations may provide only the printf-style macro. */
#define WSH_SHELL_PRINT_TAGGED(_level_, _f_, ...) WSH_SHELL_PRINT(WSH_SHELL_LOG_TAG_##_level_ _f_, ##__VA_ARGS__)
#endif

#if WSH_SHELL_PRINT_INFO_ENABLE
#define WSH_SHELL_PRINT_INFO(...) WSH_SHELL_PRINT_TAGGED(INFO, __VA_ARGS__)
#else
#define WSH_SHELL_PRINT_INFO(...) ((void)0)
#endif

#if WSH_SHELL_PRINT_WARN_ENABLE
#define WSH_SHELL_PRINT_WARN(...) WSH_SHELL_PRINT_TAGGED(WARN, __VA_ARGS__)
#else
#define WSH_SHELL_PRINT_WARN(...) ((void)0)
#endif

#if WSH_SHELL_PRINT_ERR_ENABLE
#define WSH_SHELL_PRINT_ERR(...) WSH_SHELL_PRINT_TAGGED(ERR, __VA_ARGS__)
#else
#define WSH_SHELL_PRINT_ERR(...) ((void)0)
#endif

/** @brief Print a runtime string as data, not as a printf format (safe for buffers containing '%'). */
#define WSH_SHELL_PUTS(_s_) WSH_SHELL_PRINT("%s", (_s_))

///@}

/**
 * @enum WSH_SHELL_PRINT_t
 * @brief Shell print levels.
 *
 * Defines the available message levels for shell output.
 * Used to select which type of message (system, info, warning, error, ...)
 * should be printed when calling ::WSH_SHELL_PRINT_LEVEL().
 */
typedef enum {
    WSH_SHELL_PRINT_SYS,  /**< System-level messages (e.g., initialization info). */
    WSH_SHELL_PRINT_INFO, /**< Informational messages (normal operation). */
    WSH_SHELL_PRINT_WARN, /**< Warning messages about potential issues. */
    WSH_SHELL_PRINT_ERR,  /**< Error messages indicating failures. */
} WSH_SHELL_PRINT_t;

#ifdef WSH_SHELL_VPRINT_TAGGED
/** @brief Print a formatted INFO, WARN or ERR message with its terminal tag. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
void WshShellIO_PrintTagged(WSH_SHELL_PRINT_t level, const char* format, ...);
#endif

/**
 * @def WSH_SHELL_PRINT_LEVEL(_level_, _f_, ...)
 * @brief Generic macro for printing messages with a specific level.
 *
 * Each specific print macro (e.g. ::WSH_SHELL_PRINT_ERR) can be disabled
 * at compile time using corresponding flags (`WSH_SHELL_PRINT_*_ENABLE`).
 *
 * @param _level_  Print level (one of ::WSH_SHELL_PRINT_t).
 * @param _f_      Format string (compatible with `printf`).
 * @param ...      Additional arguments for the format string.
 *
 * @code
 * // Example usage:
 * WSH_SHELL_PRINT_LEVEL(WSH_SHELL_PRINT_INFO, "Initialization complete\n");
 * WSH_SHELL_PRINT_LEVEL(WSH_SHELL_PRINT_ERR, "Failed to open file: %s\n", filename);
 * @endcode
 */
#define WSH_SHELL_PRINT_LEVEL(_level_, _f_, ...)          \
    do {                                                  \
        switch (_level_) {                                \
            case WSH_SHELL_PRINT_SYS:                     \
                WSH_SHELL_PRINT_SYS(_f_, ##__VA_ARGS__);  \
                break;                                    \
            case WSH_SHELL_PRINT_INFO:                    \
                WSH_SHELL_PRINT_INFO(_f_, ##__VA_ARGS__); \
                break;                                    \
            case WSH_SHELL_PRINT_WARN:                    \
                WSH_SHELL_PRINT_WARN(_f_, ##__VA_ARGS__); \
                break;                                    \
            case WSH_SHELL_PRINT_ERR:                     \
                WSH_SHELL_PRINT_ERR(_f_, ##__VA_ARGS__);  \
                break;                                    \
            default:                                      \
                break;                                    \
        }                                                 \
    } while (0)

/**
 * @brief Structure representing the current user input interaction state.
 */
typedef struct {
    WshShell_Char_t Buff[WSH_SHELL_INTR_BUFF_LEN]; /**< Input buffer for interactive line. */
    WshShellIO_Index_t Len;                        /**< Current length of the buffer. */
    WshShellIO_Index_t CursorPos;                  /**< Current cursor position in the buffer. */
} WshShellIO_CommandLine_t;

/**
 * @brief Clears the interaction buffer.
 *
 * Resets buffer contents, cursor position, and line length.
 *
 * @param pCommandLine Pointer to the interaction buffer.
 */
void WshShellIO_ClearInterBuff(WshShellIO_CommandLine_t* pCommandLine);

/**
 * @brief Writes a character into the interaction buffer at the cursor position.
 *
 * Shifts the suffix if needed. A full buffer remains unchanged.
 *
 * @param pCommandLine Pointer to the interaction buffer.
 * @param symbol    Character to write.
 */
void WshShellIO_WriteToInterBuff(WshShellIO_CommandLine_t* pCommandLine, WshShell_Char_t symbol);

/**
 * @brief Prints the current interaction buffer to the terminal.
 *
 * @param pcCommandLine Pointer to the interaction buffer.
 */
void WshShellIO_PrintInterBuff(const WshShellIO_CommandLine_t* pcCommandLine);

/**
 * @brief Refreshes the terminal display using the interaction buffer.
 *
 * Clears the current line and reprints buffer contents.
 *
 * @param pCommandLine Pointer to the interaction buffer.
 */
void WshShellIO_RefreshConsoleFromInterBuff(WshShellIO_CommandLine_t* pCommandLine);

/**
 * @brief Removes the symbol to the left of the cursor in the input buffer.
 *
 * This function handles backspace-like behavior:
 * - If the cursor is not at the beginning of the line,
 *   it removes the symbol to the left of the cursor,
 *   shifts the rest of the line left,
 *   and updates both the buffer and terminal display.
 * - An invalid cursor or length leaves the buffer unchanged.
 *
 * Also updates the internal buffer length and uses ANSI escape sequences
 * to visually update the terminal.
 *
 * @param pCommandLine Pointer to the interaction buffer.
 */
void WshShellIO_RemoveLeftSymbol(WshShellIO_CommandLine_t* pCommandLine);

/** Delete the character under the cursor without moving it. No-op at end of line. */
void WshShellIO_RemoveRightSymbol(WshShellIO_CommandLine_t* pCommandLine);

/**
 * @brief Inserts a symbol at the current cursor position in the input buffer.
 *
 * This function handles character insertion into the interaction buffer:
 * - If the cursor is in the middle of the line (not at the end),
 *   it shifts existing characters to the right to make space for the new symbol.
 * - The character is then written into the buffer at the cursor position
 *   using `WshShellIO_WriteToInterBuff`.
 * - The terminal is updated to reflect the insertion, printing either the actual
 *   symbol or an asterisk (`*`) if `starsOrChars` is true (used for password masking).
 *
 * Cursor position and buffer length are updated internally.
 * @param pCommandLine Pointer to the interaction buffer.
 * @param ch Character to insert.
 * @param starsOrChars If true, echo an asterisk.
 */
void WshShellIO_InsertSymbol(WshShellIO_CommandLine_t* pCommandLine, WshShell_Char_t ch, WshShell_Bool_t starsOrChars);

#ifdef __cplusplus
}
#endif

#endif /* __WSH_SHELL_IO_H */
