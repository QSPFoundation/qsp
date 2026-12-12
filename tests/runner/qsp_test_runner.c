/* Copyright (C) 2026 QSP Foundation */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/*
 * Test runner for qsp.
 *
 * Runs scenario files (*.qspt) against the public API of the library:
 * builds a game from qsps-like text, executes commands, records the
 * callbacks of the engine as events and checks the state of the engine.
 * See tests/README.md for the description of the format.
 */

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qsp_default.h"

#define SAVE_BUF_SIZE (64 * 1024)
#define CALC_BUF_SIZE (32 * 1024)
#define RESULT_VAR "QSPT_EXPECT_RESULT"
#define RAND_SEED 0

/* ------------------------------------------------------------ */
/* Small helpers */

static void *xmalloc(size_t size)
{
    void *ptr = malloc(size ? size : 1);
    if (!ptr)
    {
        fputs("out of memory\n", stderr);
        exit(2);
    }
    return ptr;
}

static void *xrealloc(void *ptr, size_t size)
{
    ptr = realloc(ptr, size ? size : 1);
    if (!ptr)
    {
        fputs("out of memory\n", stderr);
        exit(2);
    }
    return ptr;
}

static char *xstrdup(const char *s)
{
    size_t len = strlen(s);
    char *ret = xmalloc(len + 1);
    memcpy(ret, s, len + 1);
    return ret;
}

typedef struct
{
    char *Data;
    size_t Len;
    size_t Size;
    int Lines; /* lines added with addTextLine() */
} StrBuf;

static void sbAddN(StrBuf *sb, const char *s, size_t len)
{
    if (sb->Len + len + 1 > sb->Size)
    {
        sb->Size = (sb->Len + len + 1) * 2;
        sb->Data = xrealloc(sb->Data, sb->Size);
    }
    memcpy(sb->Data + sb->Len, s, len);
    sb->Len += len;
    sb->Data[sb->Len] = 0;
}

static void sbAdd(StrBuf *sb, const char *s)
{
    sbAddN(sb, s, strlen(s));
}

static void sbAddf(StrBuf *sb, const char *fmt, ...)
{
    int len;
    va_list args;
    va_start(args, fmt);
    len = vsnprintf(0, 0, fmt, args);
    va_end(args);
    if (len <= 0) return;
    if (sb->Len + len + 1 > sb->Size)
    {
        sb->Size = (sb->Len + len + 1) * 2;
        sb->Data = xrealloc(sb->Data, sb->Size);
    }
    va_start(args, fmt);
    vsnprintf(sb->Data + sb->Len, len + 1, fmt, args);
    va_end(args);
    sb->Len += len;
}

static void sbClear(StrBuf *sb)
{
    sb->Len = 0;
    sb->Lines = 0;
    if (sb->Data) sb->Data[0] = 0;
}

static const char *sbStr(StrBuf *sb)
{
    return sb->Data ? sb->Data : "";
}

/* Takes the buffer of the StrBuf as a string, never NULL */
static char *sbTake(StrBuf *sb)
{
    char *ret = sb->Data ? sb->Data : xstrdup("");
    memset(sb, 0, sizeof(StrBuf));
    return ret;
}

/* ------------------------------------------------------------ */
/* UTF-8 <-> QSP_CHAR (wchar_t: UTF-16 or UTF-32 depending on the platform) */

static QSP_CHAR *toQsp(const char *s)
{
    size_t len = strlen(s), i = 0, n = 0;
    QSP_CHAR *ret = xmalloc((len + 1) * 2 * sizeof(QSP_CHAR));
    while (i < len)
    {
        unsigned long cp;
        unsigned char c = (unsigned char)s[i];
        int extra;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
        else { cp = c & 0x07; extra = 3; }
        ++i;
        while (extra-- > 0 && i < len)
            cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
        if (cp >= 0x10000 && sizeof(QSP_CHAR) == 2)
        {
            cp -= 0x10000;
            ret[n++] = (QSP_CHAR)(0xD800 + (cp >> 10));
            ret[n++] = (QSP_CHAR)(0xDC00 + (cp & 0x3FF));
        }
        else
            ret[n++] = (QSP_CHAR)cp;
    }
    ret[n] = 0;
    return ret;
}

static void addUtf8(StrBuf *sb, unsigned long cp)
{
    char buf[4];
    if (cp < 0x80)
    {
        buf[0] = (char)cp;
        sbAddN(sb, buf, 1);
    }
    else if (cp < 0x800)
    {
        buf[0] = (char)(0xC0 | (cp >> 6));
        buf[1] = (char)(0x80 | (cp & 0x3F));
        sbAddN(sb, buf, 2);
    }
    else if (cp < 0x10000)
    {
        buf[0] = (char)(0xE0 | (cp >> 12));
        buf[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        buf[2] = (char)(0x80 | (cp & 0x3F));
        sbAddN(sb, buf, 3);
    }
    else
    {
        buf[0] = (char)(0xF0 | (cp >> 18));
        buf[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        buf[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        buf[3] = (char)(0x80 | (cp & 0x3F));
        sbAddN(sb, buf, 4);
    }
}

/* Appends a QSP string escaping \r, \n and \ so that every event fits into a line */
static void addEscaped(StrBuf *sb, QSPString s)
{
    const QSP_CHAR *pos = s.Str, *end = s.End;
    if (!pos) return;
    while (pos < end)
    {
        unsigned long cp = (unsigned long)*pos++;
        if (sizeof(QSP_CHAR) == 2 && cp >= 0xD800 && cp < 0xDC00 && pos < end &&
            (unsigned long)*pos >= 0xDC00 && (unsigned long)*pos < 0xE000)
            cp = 0x10000 + ((cp - 0xD800) << 10) + ((unsigned long)*pos++ - 0xDC00);
        if (cp == '\r') sbAdd(sb, "\\r");
        else if (cp == '\n') sbAdd(sb, "\\n");
        else if (cp == '\\') sbAdd(sb, "\\\\");
        else addUtf8(sb, cp);
    }
}

static int isEmptyStr(QSPString s)
{
    return !s.Str || s.Str == s.End;
}

static char *toUtf8(QSPString s)
{
    StrBuf sb = {0};
    const QSP_CHAR *pos;
    for (pos = s.Str; pos && pos < s.End; ++pos) addUtf8(&sb, (unsigned long)*pos);
    return sbTake(&sb);
}

/* Converts \r, \n, \\ escapes in expectations to the real characters */
static char *unescape(const char *s)
{
    char *ret = xmalloc(strlen(s) + 1), *dst = ret;
    while (*s)
    {
        if (*s == '\\' && s[1])
        {
            ++s;
            if (*s == 'r') *dst++ = '\r';
            else if (*s == 'n') *dst++ = '\n';
            else *dst++ = *s;
            ++s;
        }
        else
            *dst++ = *s++;
    }
    *dst = 0;
    return ret;
}

/* ------------------------------------------------------------ */
/* Game description and the game file writer */

typedef struct
{
    char *Name;
    char *Image;
    StrBuf Code;
} Action;

typedef struct
{
    char *Name;
    StrBuf Desc;
    StrBuf Code;
    Action *Actions;
    int ActionsCount;
} Location;

typedef struct
{
    char *Name; /* module name for INCLIB/OPENQST, NULL for the main game */
    Location *Locs;
    int LocsCount;
} Game;

static Location *gameLoc(Game *game, const char *name)
{
    int i;
    Location *loc;
    for (i = 0; i < game->LocsCount; ++i)
        if (!strcmp(game->Locs[i].Name, name)) return game->Locs + i;
    game->Locs = xrealloc(game->Locs, (game->LocsCount + 1) * sizeof(Location));
    loc = game->Locs + game->LocsCount++;
    memset(loc, 0, sizeof(Location));
    loc->Name = xstrdup(name);
    return loc;
}

static void freeGame(Game *game)
{
    int i, j;
    for (i = 0; i < game->LocsCount; ++i)
    {
        Location *loc = game->Locs + i;
        free(loc->Name);
        free(loc->Desc.Data);
        free(loc->Code.Data);
        for (j = 0; j < loc->ActionsCount; ++j)
        {
            free(loc->Actions[j].Name);
            free(loc->Actions[j].Image);
            free(loc->Actions[j].Code.Data);
        }
        free(loc->Actions);
    }
    free(game->Locs);
    free(game->Name);
    memset(game, 0, sizeof(Game));
}

/* Adds a line of the text joining lines with \r\n like the editors do, empty lines count too */
static void addTextLine(StrBuf *sb, const char *line)
{
    if (sb->Lines++) sbAdd(sb, "\r\n");
    sbAdd(sb, line);
}

/* Parses locations in the qsps format: "# name", code lines, a line starting with "--" */
static void parseQsps(Game *game, char **lines, int count)
{
    int i;
    Location *loc = 0;
    for (i = 0; i < count; ++i)
    {
        const char *line = lines[i];
        if (!loc)
        {
            if (line[0] == '#')
            {
                const char *name = line + 1;
                while (*name == ' ') ++name;
                loc = gameLoc(game, name);
                sbClear(&loc->Code);
            }
        }
        else if (line[0] == '-' && line[1] == '-')
            loc = 0;
        else
            addTextLine(&loc->Code, line);
    }
}

typedef struct
{
    unsigned char *Data;
    size_t Len;
    size_t Size;
} ByteBuf;

static void bbAddUnit(ByteBuf *bb, unsigned int unit)
{
    if (bb->Len + 2 > bb->Size)
    {
        bb->Size = (bb->Len + 2) * 2;
        bb->Data = xrealloc(bb->Data, bb->Size);
    }
    bb->Data[bb->Len++] = (unsigned char)(unit & 0xFF);
    bb->Data[bb->Len++] = (unsigned char)((unit >> 8) & 0xFF);
}

/* Writes a field of the game file in UCS-2LE, coded fields are shifted by 5 like the engine expects */
static void writeField(ByteBuf *bb, const char *text, int isCoded, int isFirst)
{
    QSP_CHAR *str = toQsp(text), *ptr;
    if (!isFirst)
    {
        bbAddUnit(bb, '\r');
        bbAddUnit(bb, '\n');
    }
    for (ptr = str; *ptr; ++ptr)
    {
        unsigned long cp = (unsigned long)*ptr;
        unsigned int units[2];
        int i, count = 1;
        if (cp >= 0x10000)
        {
            cp -= 0x10000;
            units[0] = (unsigned int)(0xD800 + (cp >> 10));
            units[1] = (unsigned int)(0xDC00 + (cp & 0x3FF));
            count = 2;
        }
        else
            units[0] = (unsigned int)cp;
        for (i = 0; i < count; ++i)
        {
            unsigned int ch = units[i];
            if (isCoded) ch = (ch == 5 ? (unsigned int)(0x10000 - 5) : (ch - 5) & 0xFFFF);
            bbAddUnit(bb, ch);
        }
    }
    free(str);
}

static void writeCodedInt(ByteBuf *bb, int value)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", value);
    writeField(bb, buf, 1, 0);
}

static ByteBuf buildGameFile(Game *game)
{
    int i, j;
    ByteBuf bb = {0};
    writeField(&bb, "QSPGAME", 0, 1);
    writeField(&bb, "qsp-tests", 0, 0);
    writeField(&bb, "", 1, 0);
    writeCodedInt(&bb, game->LocsCount);
    for (i = 0; i < game->LocsCount; ++i)
    {
        Location *loc = game->Locs + i;
        writeField(&bb, loc->Name, 1, 0);
        writeField(&bb, sbStr(&loc->Desc), 1, 0);
        writeField(&bb, sbStr(&loc->Code), 1, 0);
        writeCodedInt(&bb, loc->ActionsCount);
        for (j = 0; j < loc->ActionsCount; ++j)
        {
            writeField(&bb, loc->Actions[j].Image ? loc->Actions[j].Image : "", 1, 0);
            writeField(&bb, loc->Actions[j].Name, 1, 0);
            writeField(&bb, sbStr(&loc->Actions[j].Code), 1, 0);
        }
    }
    /* Every field ends with a line break like in the files of the editors, the engine expects the last one */
    bbAddUnit(&bb, '\r');
    bbAddUnit(&bb, '\n');
    return bb;
}

/* ------------------------------------------------------------ */
/* State of the running test */

typedef struct
{
    char *Name;
    void *Data;
    int Size;
} SaveSlot;

static struct
{
    const char *FileName;
    int Line; /* line of the current command, for messages */
    char *TestName;
    int IsSkipped;
    int IsFailed;
    int Passed, Failed, Skipped;

    Game Main;
    Game *Modules;
    int ModulesCount;
    int IsGameDirty;
    int IsGameLoaded;

    char **Events;
    int EventsCount;

    char *PendingError; /* error that hasn't been checked by the test yet */

    char **InputReplies;
    int InputRepliesCount;
    char **VersionReplies;
    int VersionRepliesCount;
    int MenuReplies[64];
    int MenuRepliesCount;
    int IsPlayReplies[64];
    int IsPlayRepliesCount;
    int Clock; /* the time of the host in milliseconds, set by @clock */
    int ClockReported; /* the time at the previous call of the callback */
    char **MsgWatches; /* variables read while the MSG callback runs */
    int MsgWatchesCount;
    int IsMsgStateWatched; /* the MSG callback records the current location & the execution state */
    int IsMsgCodeWatched; /* the MSG callback records the executing code */
    int CalcBufferSize; /* the buffer of QSPCalculateStrExpression, set by @calc-buffer */
    char *InitGameCode; /* code executed by the INITGAME callback */
    char *DebugCode; /* code executed by the DEBUG callback */
    char **RememberedNames; /* numbers kept by @remember, they outlive the engine */
    char **RememberedValues;
    int RememberedCount;

    SaveSlot *Saves;
    int SavesCount;
} T;

static void fail(const char *fmt, ...)
{
    va_list args;
    if (T.IsFailed) return; /* report only the first problem of a test */
    T.IsFailed = 1;
    fprintf(stderr, "FAIL %s:%d [%s]\n  ", T.FileName, T.Line, T.TestName ? T.TestName : "");
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
}

static void addEvent(const char *event)
{
    T.Events = xrealloc(T.Events, (T.EventsCount + 1) * sizeof(char *));
    T.Events[T.EventsCount++] = xstrdup(event);
}

static void clearEvents(void)
{
    int i;
    for (i = 0; i < T.EventsCount; ++i) free(T.Events[i]);
    free(T.Events);
    T.Events = 0;
    T.EventsCount = 0;
}

static void dumpEvents(void)
{
    int i;
    fprintf(stderr, "  events so far:\n");
    for (i = 0; i < T.EventsCount; ++i) fprintf(stderr, "    %s\n", T.Events[i]);
    if (!T.EventsCount) fprintf(stderr, "    (none)\n");
}

/* Removes the first item of a queue of replies */
static void shiftStrings(char **items, int *count)
{
    int i;
    free(items[0]);
    for (i = 1; i < *count; ++i) items[i - 1] = items[i];
    --*count;
}

static int shiftInt(int *items, int *count, int defValue)
{
    int i, ret;
    if (!*count) return defValue;
    ret = items[0];
    for (i = 1; i < *count; ++i) items[i - 1] = items[i];
    --*count;
    return ret;
}

/* ------------------------------------------------------------ */
/* Callbacks: every call becomes an event named like in qsp-wasm-engine */

static int isSameStr(QSPString s1, QSPString s2)
{
    size_t len = (size_t)(s1.End - s1.Str);
    return len == (size_t)(s2.End - s2.Str) && (!len || !memcmp(s1.Str, s2.Str, len * sizeof(QSP_CHAR)));
}

static void addListItem(StrBuf *sb, QSPString name, QSPString image)
{
    addEscaped(sb, name);
    if (!isEmptyStr(image))
    {
        sbAdd(sb, "|");
        addEscaped(sb, image);
    }
}

enum
{
    LIST_ACTS, /* QSPGetActions */
    LIST_OBJS, /* QSPGetObjects */
    LIST_LOCS, /* QSPGetLocationNames */
    LIST_LOC_ACTS /* QSPGetLocationActions */
};

/* The engine returns the number of the items & fills at most the size of the buffer,
   so the first call gets the number and the second one gets the items.
   A missing location (-1) is shown as "none" */
static void listState(StrBuf *sb, int kind, const char *locName)
{
    int i, count;
    QSP_CHAR *qLoc = toQsp(locName ? locName : "");
    QSPString loc = QSPStringFromC(qLoc);
    switch (kind)
    {
    case LIST_ACTS: count = QSPGetActions(0, 0); break;
    case LIST_OBJS: count = QSPGetObjects(0, 0); break;
    case LIST_LOCS: count = QSPGetLocationNames(0, 0); break;
    default: count = QSPGetLocationActions(loc, 0, 0); break;
    }
    if (count < 0)
        sbAdd(sb, "none");
    else if (kind == LIST_OBJS)
    {
        QSPObjectItem *items = xmalloc((count + 1) * sizeof(*items));
        QSPGetObjects(items, count);
        sbAdd(sb, "[");
        for (i = 0; i < count; ++i)
        {
            if (i) sbAdd(sb, "; ");
            addListItem(sb, items[i].Name, items[i].Image);
            /* The title is shown only when its text differs from the name (MODOBJ) */
            if (!isSameStr(items[i].Title, items[i].Name))
            {
                sbAdd(sb, " => ");
                addEscaped(sb, items[i].Title);
            }
        }
        sbAdd(sb, "]");
        free(items);
    }
    else if (kind == LIST_LOCS)
    {
        QSPString *names = xmalloc((count + 1) * sizeof(*names));
        QSPGetLocationNames(names, count);
        sbAdd(sb, "[");
        for (i = 0; i < count; ++i)
        {
            if (i) sbAdd(sb, "; ");
            addEscaped(sb, names[i]);
        }
        sbAdd(sb, "]");
        free(names);
    }
    else
    {
        QSPListItem *items = xmalloc((count + 1) * sizeof(*items));
        if (kind == LIST_ACTS)
            QSPGetActions(items, count);
        else
            QSPGetLocationActions(loc, items, count);
        sbAdd(sb, "[");
        for (i = 0; i < count; ++i)
        {
            if (i) sbAdd(sb, "; ");
            addListItem(sb, items[i].Name, items[i].Image);
        }
        sbAdd(sb, "]");
        free(items);
    }
    free(qLoc);
}

static void eventWithText(const char *name, QSPString text, int isNullable)
{
    StrBuf sb = {0};
    sbAdd(&sb, name);
    /* An empty text is logged without the text, so the event has no trailing space */
    if (!isNullable || !isEmptyStr(text))
    {
        sbAdd(&sb, " ");
        addEscaped(&sb, text);
    }
    addEvent(sbStr(&sb));
    free(sb.Data);
}

static void eventWithList(const char *name, int kind)
{
    StrBuf sb = {0};
    sbAdd(&sb, name);
    sbAdd(&sb, " ");
    listState(&sb, kind, 0);
    addEvent(sbStr(&sb));
    free(sb.Data);
}

/* Like onRefresh() of qsp-wasm-engine: isForced updates every window */
static void refreshState(QSP_BOOL isForced)
{
    int changed = QSPGetWindowsChangedState();
    if (isForced || (changed & QSP_WIN_MAIN)) eventWithText("main_changed", QSPGetMainDesc(), 1);
    if (isForced || (changed & QSP_WIN_VARS)) eventWithText("stats_changed", QSPGetVarsDesc(), 1);
    if (isForced || (changed & QSP_WIN_ACTS)) eventWithList("actions_changed", LIST_ACTS);
    if (isForced || (changed & QSP_WIN_OBJS)) eventWithList("objects_changed", LIST_OBJS);
}

static void cbRefresh(QSP_BOOL isForced, QSP_BOOL QSP_UNUSED_isNewDesc)
{
    (void)QSP_UNUSED_isNewDesc;
    refreshState(isForced);
}

/* QSPGetCurStateData: LOCATION:LINE:LOCAL:ACTION, where the engine executes code;
   LOCAL is the line within the dynamic code, 0 for top-level code */
static void addCurState(StrBuf *sb)
{
    QSPString loc = {0, 0};
    int actIndex = 0, line = 0, intLine = 0;
    QSPGetCurStateData(&loc, &actIndex, &line, &intLine);
    addEscaped(sb, loc);
    sbAddf(sb, ":%d:%d:%d", line, intLine, actIndex);
}

/* QSPGetCurStateCode: the executing code as the events "code LINE: CODE", "code none" for -1 */
static void addCurCodeEvents(void)
{
    int i, count = QSPGetCurStateCode(0, 0);
    QSPLineInfo *lines;
    if (count < 0)
    {
        addEvent("code none");
        return;
    }
    lines = xmalloc((count + 1) * sizeof(*lines));
    QSPGetCurStateCode(lines, count);
    for (i = 0; i < count; ++i)
    {
        StrBuf sb = {0};
        sbAddf(&sb, "code %d:", lines[i].LineNum);
        if (!isEmptyStr(lines[i].Line))
        {
            sbAdd(&sb, " ");
            addEscaped(&sb, lines[i].Line);
        }
        addEvent(sbStr(&sb));
        free(sb.Data);
    }
    free(lines);
}

static void cbDebug(QSPString str)
{
    /* debug LOCATION:LINE:LOCAL:ACTION CODE */
    StrBuf sb = {0};
    sbAdd(&sb, "debug ");
    addCurState(&sb);
    sbAdd(&sb, " ");
    addEscaped(&sb, str);
    addEvent(sbStr(&sb));
    free(sb.Data);
    if (T.DebugCode)
    {
        QSP_CHAR *qStr = toQsp(T.DebugCode);
        QSPExecString(QSPStringFromC(qStr), QSP_FALSE);
        free(qStr);
    }
}

static void formatVariant(StrBuf *sb, const QSPVariant *v);

/* Reads an item with QSPGetVarValue; with withKey set, the key of the item is added as " key KEY" */
static void readItem(StrBuf *sb, const char *name, int index, int withKey)
{
    QSPVariant value, key;
    QSP_CHAR *qName = toQsp(name);
    QSPGetVarValue(QSPStringFromC(qName), index, &value, &key);
    formatVariant(sb, &value);
    if (withKey && QSP_ISDEF(key.Type))
    {
        sbAdd(sb, " key ");
        formatVariant(sb, &key);
    }
    free(qName);
}

static void readVariable(StrBuf *sb, const char *name)
{
    readItem(sb, name, 0, 0);
}

static void cbMsg(QSPString str)
{
    int i;
    eventWithText("msg", str, 0);
    for (i = 0; i < T.MsgWatchesCount; ++i)
    {
        StrBuf sb = {0};
        sbAddf(&sb, "read %s => ", T.MsgWatches[i]);
        readVariable(&sb, T.MsgWatches[i]);
        addEvent(sbStr(&sb));
        free(sb.Data);
    }
    if (T.IsMsgStateWatched)
    {
        StrBuf sb = {0};
        sbAdd(&sb, "state curloc=");
        addEscaped(&sb, QSPGetCurLocation());
        sbAdd(&sb, " exec=");
        addCurState(&sb);
        addEvent(sbStr(&sb));
        free(sb.Data);
    }
    if (T.IsMsgCodeWatched) addCurCodeEvents();
}
static void cbView(QSPString file) { eventWithText("view", file, 1); }
static void cbSetInput(QSPString text) { eventWithText("user_input", text, 1); }
static void cbCloseFile(QSPString file) { eventWithText("close_file", file, 1); }

static void cbSystem(QSPString str)
{
    /* qsp-wasm-engine updates the UI before it reports the command */
    refreshState(QSP_FALSE);
    eventWithText("system_cmd", str, 0);
}

static void cbPlayFile(QSPString file, int volume)
{
    StrBuf sb = {0};
    sbAdd(&sb, "play_file ");
    addEscaped(&sb, file);
    sbAddf(&sb, " %d", volume);
    addEvent(sbStr(&sb));
    free(sb.Data);
}

static QSP_BOOL cbIsPlay(QSPString file)
{
    eventWithText("is_play", file, 0);
    return (QSP_BOOL)(shiftInt(T.IsPlayReplies, &T.IsPlayRepliesCount, 0) != 0);
}

static void cbShowWindow(int type, QSP_BOOL isShow)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "panel_visibility %d %d", type, isShow ? 1 : 0);
    addEvent(buf);
}

static int cbMenu(QSPListItem *items, int count)
{
    StrBuf sb = {0};
    int i;
    sbAdd(&sb, "menu [");
    for (i = 0; i < count; ++i)
    {
        if (i) sbAdd(&sb, "; ");
        addListItem(&sb, items[i].Name, items[i].Image);
    }
    sbAdd(&sb, "]");
    addEvent(sbStr(&sb));
    free(sb.Data);
    return shiftInt(T.MenuReplies, &T.MenuRepliesCount, -1);
}

/* Copies the first queued reply to the buffer of the engine */
static void replyText(char **replies, int *count, QSP_CHAR *buffer, int maxLen)
{
    buffer[0] = 0;
    if (*count)
    {
        QSP_CHAR *reply = toQsp(replies[0]);
        int len = 0;
        while (reply[len] && len < maxLen) ++len;
        memcpy(buffer, reply, len * sizeof(QSP_CHAR));
        buffer[len] = 0;
        free(reply);
        shiftStrings(replies, count);
    }
}

static void cbInput(QSPString text, QSP_CHAR *buffer, int maxLen)
{
    eventWithText("input", text, 0);
    replyText(T.InputReplies, &T.InputRepliesCount, buffer, maxLen);
}

static void cbVersion(QSPString param, QSP_CHAR *buffer, int maxLen)
{
    eventWithText("version", param, 1);
    replyText(T.VersionReplies, &T.VersionRepliesCount, buffer, maxLen);
}

static void cbSleep(int msecs)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "wait %d", msecs);
    addEvent(buf);
}

static void cbSetTimer(int msecs)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "timer %d", msecs);
    addEvent(buf);
}

static int cbGetMsCount(void)
{
    /* Not logged: the engine asks for the time all the time.
       The engine sums the results, so the callback returns the time passed since its previous call */
    int passed = T.Clock - T.ClockReported;
    T.ClockReported = T.Clock;
    return passed;
}

static void cbInitGame(QSP_BOOL isNewGame)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "init_game %d", isNewGame ? 1 : 0);
    addEvent(buf);
    if (T.InitGameCode)
    {
        /* An error stops the call that started the game, that call reports it */
        QSP_CHAR *qStr = toQsp(T.InitGameCode);
        QSPExecString(QSPStringFromC(qStr), QSP_FALSE);
        free(qStr);
    }
}

static void loadGame(Game *game);
static void includeGame(Game *game);
static void afterCall(QSP_BOOL isOk);

/* The module defined by @module with the name of the file */
static Game *findModule(QSPString file)
{
    char *name = toUtf8(file);
    Game *game = 0;
    int i;
    for (i = 0; i < T.ModulesCount && !game; ++i)
        if (!strcmp(T.Modules[i].Name, name)) game = T.Modules + i;
    free(name);
    return game;
}

/* OPENQST: the host loads the file as a new game */
static void cbOpenGame(QSPString file)
{
    Game *game = findModule(file);
    eventWithText("open_game", file, 0);
    if (game) loadGame(game);
}

/* INCLIB, also after a save is opened: the host includes the file, the engine binds the data to it */
static void cbIncludeGame(QSPString file)
{
    Game *game = findModule(file);
    eventWithText("include_game", file, 0);
    if (game) includeGame(game);
}

/* FREELIB, a restart & a save: the engine removed the file, every file for an empty name */
static void cbRemoveGame(QSPString file)
{
    eventWithText("remove_game", file, 1);
}

static SaveSlot *findSave(const char *name, int toCreate)
{
    int i;
    for (i = 0; i < T.SavesCount; ++i)
        if (!strcmp(T.Saves[i].Name, name)) return T.Saves + i;
    if (!toCreate) return 0;
    T.Saves = xrealloc(T.Saves, (T.SavesCount + 1) * sizeof(SaveSlot));
    T.Saves[T.SavesCount].Name = xstrdup(name);
    T.Saves[T.SavesCount].Data = 0;
    T.Saves[T.SavesCount].Size = 0;
    return T.Saves + T.SavesCount++;
}

/* Saves the state like saveGameData() of qsp-wasm-engine, returns the data or NULL */
static void *saveState(int *size)
{
    int bufSize = SAVE_BUF_SIZE;
    void *buf = xmalloc(bufSize);
    if (!QSPSaveGameAsData(buf, &bufSize, QSP_FALSE))
    {
        /* The required size comes back when the buffer is too small */
        while (bufSize)
        {
            buf = xrealloc(buf, bufSize);
            if (QSPSaveGameAsData(buf, &bufSize, QSP_FALSE)) break;
        }
        if (!bufSize)
        {
            free(buf);
            /* $ONGSAVE that moves to another location cancels the save without an error */
            if (QSPGetLastErrorData().ErrorNum)
                afterCall(QSP_FALSE);
            else
                addEvent("save_cancelled");
            return 0;
        }
    }
    *size = bufSize;
    return buf;
}

static void saveToSlot(const char *name)
{
    int size = 0;
    void *data = saveState(&size);
    if (data)
    {
        SaveSlot *slot = findSave(name, 1);
        free(slot->Data);
        slot->Data = data;
        slot->Size = size;
    }
}

static void loadFromSlot(const char *name)
{
    SaveSlot *slot = findSave(name, 0);
    if (slot && slot->Data) afterCall(QSPOpenSavedGameFromData(slot->Data, slot->Size, QSP_FALSE));
}

/* The 5.9 API has no file functions, the runner writes and reads the files itself */
static void saveToFile(const char *fileName)
{
    int size = 0;
    void *data = saveState(&size);
    if (data)
    {
        FILE *f = fopen(fileName, "wb");
        if (!f || fwrite(data, 1, (size_t)size, f) != (size_t)size)
            fail("can't write %s", fileName);
        if (f) fclose(f);
        free(data);
    }
}

static void loadFromFile(const char *fileName)
{
    FILE *f = fopen(fileName, "rb");
    long size;
    void *data;
    if (!f)
    {
        fail("can't read %s", fileName);
        return;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = xmalloc(size > 0 ? (size_t)size : 1);
    if (size > 0 && fread(data, 1, (size_t)size, f) != (size_t)size)
        fail("can't read %s", fileName);
    else
        afterCall(QSPOpenSavedGameFromData(data, (int)size, QSP_FALSE));
    fclose(f);
    free(data);
}

static void cbSaveGame(QSPString file)
{
    char *name = toUtf8(file);
    eventWithText("save_game", file, 1);
    saveToSlot(name);
    free(name);
}

static void cbOpenSave(QSPString file)
{
    char *name = toUtf8(file);
    eventWithText("load_save", file, 1);
    loadFromSlot(name);
    free(name);
}

static void setCallbacks(void)
{
    QSPSetCallback(QSP_CALL_DEBUG, (QSP_CALLBACK)cbDebug);
    QSPSetCallback(QSP_CALL_ISPLAYINGFILE, (QSP_CALLBACK)cbIsPlay);
    QSPSetCallback(QSP_CALL_PLAYFILE, (QSP_CALLBACK)cbPlayFile);
    QSPSetCallback(QSP_CALL_CLOSEFILE, (QSP_CALLBACK)cbCloseFile);
    QSPSetCallback(QSP_CALL_SHOWIMAGE, (QSP_CALLBACK)cbView);
    QSPSetCallback(QSP_CALL_SHOWWINDOW, (QSP_CALLBACK)cbShowWindow);
    QSPSetCallback(QSP_CALL_SHOWMENU, (QSP_CALLBACK)cbMenu);
    QSPSetCallback(QSP_CALL_SHOWMSGSTR, (QSP_CALLBACK)cbMsg);
    QSPSetCallback(QSP_CALL_REFRESHINT, (QSP_CALLBACK)cbRefresh);
    QSPSetCallback(QSP_CALL_SETTIMER, (QSP_CALLBACK)cbSetTimer);
    QSPSetCallback(QSP_CALL_SETINPUTSTRTEXT, (QSP_CALLBACK)cbSetInput);
    QSPSetCallback(QSP_CALL_SYSTEM, (QSP_CALLBACK)cbSystem);
    QSPSetCallback(QSP_CALL_OPENGAME, (QSP_CALLBACK)cbOpenGame);
    QSPSetCallback(QSP_CALL_INCLUDEGAME, (QSP_CALLBACK)cbIncludeGame);
    QSPSetCallback(QSP_CALL_REMOVEGAME, (QSP_CALLBACK)cbRemoveGame);
    QSPSetCallback(QSP_CALL_INITGAME, (QSP_CALLBACK)cbInitGame);
    QSPSetCallback(QSP_CALL_OPENGAMESTATUS, (QSP_CALLBACK)cbOpenSave);
    QSPSetCallback(QSP_CALL_SAVEGAMESTATUS, (QSP_CALLBACK)cbSaveGame);
    QSPSetCallback(QSP_CALL_SLEEP, (QSP_CALLBACK)cbSleep);
    QSPSetCallback(QSP_CALL_GETMSCOUNT, (QSP_CALLBACK)cbGetMsCount);
    QSPSetCallback(QSP_CALL_INPUTBOX, (QSP_CALLBACK)cbInput);
    QSPSetCallback(QSP_CALL_VERSION, (QSP_CALLBACK)cbVersion);
}

/* ------------------------------------------------------------ */
/* Errors */

#define ERROR_NAME(name) [QSP_ERR_##name] = #name

static const char *errorName(int num)
{
    static const char *names[] = {
        ERROR_NAME(INTERNAL), ERROR_NAME(MEMORY), ERROR_NAME(DIVBYZERO), ERROR_NAME(TYPEMISMATCH), ERROR_NAME(CALLDEPTH),
        ERROR_NAME(COMPLEXEXPRESSION), ERROR_NAME(CANTLOADFILE), ERROR_NAME(GAMENOTLOADED),
        ERROR_NAME(COLONNOTFOUND), ERROR_NAME(ENDNOTFOUND), ERROR_NAME(CANTINCFILE), ERROR_NAME(CANTADDACTION),
        ERROR_NAME(CANTADDOBJECT), ERROR_NAME(CANTADDMENUITEM), ERROR_NAME(CANTPLAYFILE), ERROR_NAME(LOCNOTFOUND), ERROR_NAME(LABELNOTFOUND),
        ERROR_NAME(INCORRECTVARNAME), ERROR_NAME(INCORRECTFIELDNAME), ERROR_NAME(DUPLICATEFIELD),
        ERROR_NAME(QUOTNOTFOUND), ERROR_NAME(BRACKETNOTFOUND), ERROR_NAME(SYNTAX), ERROR_NAME(UNKNOWNACTION),
        ERROR_NAME(ARGSCOUNT), ERROR_NAME(TOOMANYVARS), ERROR_NAME(INCORRECTREGEXP), ERROR_NAME(CODENOTFOUND),
        ERROR_NAME(LOOPWHILENOTFOUND)
    };
    static char buf[32];
    if (num >= 0 && num < (int)(sizeof(names) / sizeof(names[0])) && names[num]) return names[num];
    snprintf(buf, sizeof(buf), "%d", num);
    return buf;
}

static void checkNoPendingError(void)
{
    if (T.PendingError)
    {
        fail("unexpected error %s", T.PendingError);
        free(T.PendingError);
        T.PendingError = 0;
    }
}

/* Records the result of an API call that executes code */
static void afterCall(QSP_BOOL isOk)
{
    if (!isOk)
    {
        QSPErrorInfo info = QSPGetLastErrorData();
        StrBuf sb = {0};
        sbAddf(&sb, "error %s", errorName(info.ErrorNum));
        addEvent(sbStr(&sb));
        free(T.PendingError);
        sbClear(&sb);
        /* NAME (location 'LOC', line TOP, local INT, action ACT) LINE */
        sbAddf(&sb, "%s (location '", errorName(info.ErrorNum));
        addEscaped(&sb, info.LocName);
        sbAddf(&sb, "', line %d, local %d, action %d) ", info.TopLineNum, info.IntLineNum, info.ActIndex);
        addEscaped(&sb, info.IntLine);
        T.PendingError = sbTake(&sb);
    }
}

/* ------------------------------------------------------------ */
/* Loading games */

static void loadGame(Game *game)
{
    ByteBuf bb = buildGameFile(game);
    if (!QSPLoadGameWorldFromData(bb.Data, (int)bb.Len))
        afterCall(QSP_FALSE);
    free(bb.Data);
}

static void includeGame(Game *game)
{
    ByteBuf bb = buildGameFile(game);
    if (!QSPIncludeGameWorldFromData(bb.Data, (int)bb.Len))
        afterCall(QSP_FALSE);
    free(bb.Data);
}

static void ensureGameLoaded(void)
{
    if (T.IsGameDirty || !T.IsGameLoaded)
    {
        if (!T.Main.LocsCount) gameLoc(&T.Main, "start");
        loadGame(&T.Main);
        T.IsGameDirty = 0;
        T.IsGameLoaded = 1;
    }
}

/* ------------------------------------------------------------ */
/* Values: both sides of "@expect EXPR => VALUE" are formatted as QSP literals */

static void formatString(StrBuf *sb, QSPString s)
{
    const char *c;
    StrBuf text = {0};
    addEscaped(&text, s);
    sbAdd(sb, "'");
    for (c = sbStr(&text); *c; ++c)
    {
        if (*c == '\'') sbAdd(sb, "''");
        else sbAddN(sb, c, 1);
    }
    sbAdd(sb, "'");
    free(text.Data);
}

static const char FIELD_NAME_DELIMS[] = " \t&'\"()[]{}=!<>+-/*\\,:;^@?.";

static int isPlainFieldName(QSPString name)
{
    const QSP_CHAR *c;
    if (name.Str == name.End) return 0;
    if ((*name.Str >= '0' && *name.Str <= '9') || *name.Str == '$' || *name.Str == '#' || *name.Str == '%') return 0;
    for (c = name.Str; c < name.End; ++c)
        if (*c < 128 && strchr(FIELD_NAME_DELIMS, (char)*c)) return 0;
    return 1;
}

static void formatFieldName(StrBuf *sb, QSPString name)
{
    if (isPlainFieldName(name))
        addEscaped(sb, name);
    else
        formatString(sb, name);
    sbAdd(sb, ": ");
}

static void formatVariant(StrBuf *sb, const QSPVariant *v)
{
    int i;
    switch (QSP_BASETYPE(v->Type))
    {
    case QSP_TYPE_UNDEF:
        sbAdd(sb, "?");
        break;
    case QSP_TYPE_TUPLE:
        sbAdd(sb, "[");
        for (i = 0; i < v->Val.Tuple.FieldsCount; ++i)
        {
            const QSPField *field = v->Val.Tuple.Fields + i;
            if (i) sbAdd(sb, ", ");
            if (field->NameIndex > 0) formatFieldName(sb, QSPGetName(field->NameIndex));
            formatVariant(sb, &field->Value);
        }
        sbAdd(sb, "]");
        break;
    case QSP_TYPE_NUM:
        sbAddf(sb, "%lld", (long long)v->Val.Num);
        break;
    case QSP_TYPE_STR:
        formatString(sb, v->Val.Str);
        break;
    }
}

static int parseFieldName(const char **str, StrBuf *out)
{
    const char *s = *str, *start;
    char *unescaped;
    QSP_CHAR *qName;
    StrBuf name = {0};
    while (*s == ' ') ++s;
    if (*s == '\'')
    {
        for (++s; *s; ++s)
        {
            if (*s == '\'')
            {
                if (s[1] != '\'') break;
                ++s;
            }
            sbAddN(&name, s, 1);
        }
        if (!*s++)
        {
            free(name.Data);
            return 0;
        }
    }
    else
    {
        for (start = s; *s && !strchr(FIELD_NAME_DELIMS, *s) && *s != ']'; ++s);
        sbAddN(&name, start, s - start);
    }
    while (*s == ' ') ++s;
    if (*s != ':')
    {
        free(name.Data);
        return 1; /* no name, the item is the value */
    }
    unescaped = unescape(sbStr(&name));
    qName = toQsp(unescaped);
    formatFieldName(out, QSPStringFromC(qName));
    free(qName);
    free(unescaped);
    free(name.Data);
    *str = s + 1;
    return 1;
}

static int parseLiteral(const char **str, StrBuf *out)
{
    const char *s = *str;
    while (*s == ' ') ++s;
    if (*s == '\'')
    {
        StrBuf text = {0};
        char *unescaped;
        QSP_CHAR *qText;
        QSPString qStr;
        ++s;
        while (1)
        {
            if (!*s)
            {
                free(text.Data);
                return 0;
            }
            if (*s == '\'')
            {
                if (s[1] != '\'') break;
                ++s;
            }
            sbAddN(&text, s++, 1);
        }
        ++s;
        /* Normalize the escapes */
        unescaped = unescape(sbStr(&text));
        qText = toQsp(unescaped);
        qStr = QSPStringFromC(qText);
        formatString(out, qStr);
        free(qText);
        free(unescaped);
        free(text.Data);
    }
    else if (*s == '[')
    {
        int isFirst = 1;
        ++s;
        sbAdd(out, "[");
        while (*s == ' ') ++s;
        if (*s != ']')
        {
            while (1)
            {
                if (!isFirst) sbAdd(out, ", ");
                isFirst = 0;
                if (!parseFieldName(&s, out) || !parseLiteral(&s, out)) return 0;
                while (*s == ' ') ++s;
                if (*s == ',')
                {
                    ++s;
                    continue;
                }
                if (*s == ']') break;
                return 0;
            }
        }
        ++s;
        sbAdd(out, "]");
    }
    else if (*s == '?')
    {
        ++s;
        sbAdd(out, "?");
    }
    else
    {
        char *end;
        long long num = strtoll(s, &end, 10);
        if (end == s) return 0;
        s = end;
        sbAddf(out, "%lld", num);
    }
    *str = s;
    return 1;
}

static void execSilently(const char *code)
{
    QSP_CHAR *qCode = toQsp(code);
    QSPExecString(QSPStringFromC(qCode), QSP_FALSE);
    free(qCode);
}

/* Evaluates the expression through a temporary variable to keep the type of the value.
   The value stays valid till the variable is removed with killResult; on an error, the name of the error is given */
static int evalValue(const char *expr, QSPVariant *value, char **errorText)
{
    StrBuf sb = {0};
    QSP_CHAR *qCode, *qName;
    int isOk;
    sbAddf(&sb, "%s = (%s)", RESULT_VAR, expr);
    qCode = toQsp(sbStr(&sb));
    isOk = QSPExecString(QSPStringFromC(qCode), QSP_FALSE);
    free(qCode);
    free(sb.Data);
    if (!isOk)
    {
        QSPErrorInfo info = QSPGetLastErrorData();
        *errorText = xstrdup(errorName(info.ErrorNum));
        return 0;
    }
    qName = toQsp(RESULT_VAR);
    QSPGetVarValue(QSPStringFromC(qName), 0, value, 0);
    free(qName);
    return 1;
}

static void killResult(void)
{
    execSilently("killvar '" RESULT_VAR "'");
}

static int evalExpr(const char *expr, char **res)
{
    StrBuf sb = {0};
    QSPVariant value;
    if (!evalValue(expr, &value, res)) return 0;
    formatVariant(&sb, &value);
    *res = sbTake(&sb);
    killResult();
    return 1;
}

/* ------------------------------------------------------------ */
/* Test lifecycle */

static void freeStrings(char ***items, int *count)
{
    int i;
    for (i = 0; i < *count; ++i) free((*items)[i]);
    free(*items);
    *items = 0;
    *count = 0;
}

/* Nothing can run without the engine, so a failed QSPInit stops the runner */
static void startEngine(unsigned int seed)
{
    if (!QSPInit(seed))
    {
        fprintf(stderr, "QSPInit failed\n");
        exit(2);
    }
}

static void initEngine(unsigned int seed)
{
    QSPTerminate();
    startEngine(seed);
    setCallbacks();
}

static void resetEngine(void)
{
    int i;
    initEngine(RAND_SEED);
    freeGame(&T.Main);
    for (i = 0; i < T.ModulesCount; ++i) freeGame(T.Modules + i);
    free(T.Modules);
    T.Modules = 0;
    T.ModulesCount = 0;
    T.IsGameDirty = 0;
    T.IsGameLoaded = 0;
    clearEvents();
    free(T.PendingError);
    T.PendingError = 0;
    freeStrings(&T.InputReplies, &T.InputRepliesCount);
    freeStrings(&T.VersionReplies, &T.VersionRepliesCount);
    freeStrings(&T.MsgWatches, &T.MsgWatchesCount);
    T.IsMsgStateWatched = 0;
    T.IsMsgCodeWatched = 0;
    T.CalcBufferSize = 0;
    free(T.InitGameCode);
    T.InitGameCode = 0;
    free(T.DebugCode);
    T.DebugCode = 0;
    i = T.RememberedCount;
    freeStrings(&T.RememberedNames, &i);
    freeStrings(&T.RememberedValues, &T.RememberedCount);
    T.MenuRepliesCount = 0;
    T.IsPlayRepliesCount = 0;
    T.Clock = T.ClockReported = 0;
    for (i = 0; i < T.SavesCount; ++i)
    {
        free(T.Saves[i].Name);
        free(T.Saves[i].Data);
    }
    free(T.Saves);
    T.Saves = 0;
    T.SavesCount = 0;
}

static void finishTest(void)
{
    if (!T.TestName) return;
    if (T.IsSkipped)
        ++T.Skipped;
    else
    {
        checkNoPendingError();
        if (T.IsGameDirty) fail("the game is defined but never loaded");
        if (T.IsFailed)
        {
            dumpEvents();
            ++T.Failed;
        }
        else
            ++T.Passed;
    }
    free(T.TestName);
    T.TestName = 0;
}

static void startTest(const char *name)
{
    finishTest();
    resetEngine();
    T.TestName = xstrdup(name);
    T.IsSkipped = 0;
    T.IsFailed = 0;
}

/* ------------------------------------------------------------ */
/* Commands */

static const char *skipSpaces(const char *s)
{
    while (*s == ' ' || *s == '\t') ++s;
    return s;
}

/* Trims spaces in place */
static char *trim(char *s)
{
    size_t len;
    while (*s == ' ' || *s == '\t') ++s;
    len = strlen(s);
    while (len && (s[len - 1] == ' ' || s[len - 1] == '\t')) s[--len] = 0;
    return s;
}

static int startsWith(const char *s, const char *prefix)
{
    return !strncmp(s, prefix, strlen(prefix));
}

/* Returns the argument after the command word, or NULL if the line has another command */
static const char *command(const char *line, const char *name)
{
    size_t len = strlen(name);
    if (strncmp(line, name, len)) return 0;
    if (line[len] && line[len] != ' ' && line[len] != '\t') return 0;
    return skipSpaces(line + len);
}

/* Parses a whole number: the rest of the text has to be empty, or separated with spaces if REST is given */
static int parseInteger(const char *s, int *n, const char **rest)
{
    char *end;
    long long num;
    if (!((*s >= '0' && *s <= '9') || ((*s == '-' || *s == '+') && s[1] >= '0' && s[1] <= '9'))) return 0;
    num = strtoll(s, &end, 10);
    if (num < INT_MIN || num > INT_MAX) return 0;
    *n = (int)num;
    if (rest)
    {
        if (*end && *end != ' ' && *end != '\t') return 0;
        *rest = skipSpaces(end);
        return 1;
    }
    return !*skipSpaces(end);
}

static void expectText(const char *what, QSPString actual, const char *expected)
{
    StrBuf sb = {0};
    addEscaped(&sb, actual);
    if (strcmp(sbStr(&sb), expected))
        fail("%s: expected '%s', got '%s'", what, expected, sbStr(&sb));
    free(sb.Data);
}

static void expectList(const char *what, int kind, const char *locName, const char *expected)
{
    StrBuf sb = {0};
    size_t len = strlen(expected);
    if ((len < 2 || expected[0] != '[' || expected[len - 1] != ']') &&
        !(kind == LIST_LOC_ACTS && !strcmp(expected, "none")))
    {
        fail("%s: expected a list '[...]', got '%s'", what, expected);
        return;
    }
    listState(&sb, kind, locName);
    if (strcmp(sbStr(&sb), expected))
        fail("%s: expected %s, got %s", what, expected, sbStr(&sb));
    free(sb.Data);
}

enum
{
    CODE_LOC, /* QSPGetLocationCode */
    CODE_LOC_ACT, /* QSPGetLocationActionCode */
    CODE_ACT /* QSPGetActionCode */
};

static int getCode(int kind, QSPString loc, int index, QSPLineInfo *lines, int size)
{
    switch (kind)
    {
    case CODE_LOC: return QSPGetLocationCode(loc, lines, size);
    case CODE_LOC_ACT: return QSPGetLocationActionCode(loc, index, lines, size);
    default: return QSPGetActionCode(index, lines, size);
    }
}

/* The lines of code are compared with the block: "N: CODE" (escaped), or "none" when the engine returns -1 */
static void expectCode(const char *what, int kind, const char *locName, int index, char **block, int blockCount)
{
    QSP_CHAR *qLoc = toQsp(locName ? locName : "");
    QSPString loc = QSPStringFromC(qLoc);
    int i, count = getCode(kind, loc, index, 0, 0);
    char **actual;
    int actualCount = (count < 0 ? 1 : count);
    actual = xmalloc((actualCount + 1) * sizeof(char *));
    if (count < 0)
        actual[0] = xstrdup("none");
    else
    {
        QSPLineInfo *lines = xmalloc((count + 1) * sizeof(*lines));
        getCode(kind, loc, index, lines, count);
        for (i = 0; i < count; ++i)
        {
            StrBuf sb = {0};
            sbAddf(&sb, "%d:", lines[i].LineNum);
            if (!isEmptyStr(lines[i].Line))
            {
                sbAdd(&sb, " ");
                addEscaped(&sb, lines[i].Line);
            }
            actual[i] = sbTake(&sb);
        }
        free(lines);
    }
    for (i = 0; i < actualCount && i < blockCount && !strcmp(actual[i], block[i]); ++i);
    if (i < actualCount || i < blockCount)
    {
        if (actualCount != blockCount)
            fail("%s: expected %d lines, got %d", what, blockCount, actualCount);
        else
            fail("%s: line #%d: expected '%s', got '%s'", what, i + 1, block[i], actual[i]);
        fprintf(stderr, "  got:\n");
        for (i = 0; i < actualCount; ++i) fprintf(stderr, "    %s\n", actual[i]);
    }
    for (i = 0; i < actualCount; ++i) free(actual[i]);
    free(actual);
    free(qLoc);
}

/* Splits "LOC REST": the name of the location is the first word */
static char *takeWord(const char *arg, const char **rest)
{
    const char *end = arg;
    char *word;
    while (*end && *end != ' ' && *end != '\t') ++end;
    word = xmalloc(end - arg + 1);
    memcpy(word, arg, end - arg);
    word[end - arg] = 0;
    *rest = skipSpaces(end);
    return word;
}

static void expectValue(const char *arg)
{
    const char *sep = strstr(arg, " => "), *literal;
    char *expr, *actual;
    StrBuf expected = {0};
    if (!sep)
    {
        fail("expected '@expect EXPR => VALUE' (the other checks are '@expect-...' commands)");
        return;
    }
    literal = sep + 4;
    if (!parseLiteral(&literal, &expected) || *skipSpaces(literal))
    {
        fail("incorrect value '%s'", sep + 4);
        free(expected.Data);
        return;
    }
    expr = xmalloc(sep - arg + 1);
    memcpy(expr, arg, sep - arg);
    expr[sep - arg] = 0;
    if (!evalExpr(expr, &actual))
        fail("%s: evaluation failed with %s", expr, actual);
    else if (strcmp(actual, sbStr(&expected)))
        fail("%s: expected %s, got %s", expr, sbStr(&expected), actual);
    free(actual);
    free(expected.Data);
    free(expr);
}

/* @expect-size NAME N: QSPGetVarValuesCount */
static void expectSize(const char *arg)
{
    const char *rest;
    char *name = takeWord(arg, &rest);
    int n;
    if (!*name || !parseInteger(rest, &n, 0))
        fail("expected '@expect-size NAME N'");
    else
    {
        QSP_CHAR *qName = toQsp(name);
        int count;
        QSPGetVarValuesCount(QSPStringFromC(qName), &count);
        if (count != n) fail("%s: expected %d items, got %d", name, n, count);
        free(qName);
    }
    free(name);
}

/* @expect-index NAME KEY => N: QSPGetVarIndexByKey, KEY is a QSP expression */
static void expectIndex(const char *arg)
{
    const char *rest, *sep = 0, *s;
    char *name = takeWord(arg, &rest), *key = 0, *errorText;
    int n;
    QSPVariant value;
    for (s = rest; (s = strstr(s, " => ")); ++s) sep = s;
    if (!*name || !sep || sep == rest || !parseInteger(sep + 4, &n, 0))
        fail("expected '@expect-index NAME KEY => N'");
    else
    {
        key = xmalloc(sep - rest + 1);
        memcpy(key, rest, sep - rest);
        key[sep - rest] = 0;
        ensureGameLoaded();
        if (!evalValue(key, &value, &errorText))
        {
            fail("%s: evaluation failed with %s", key, errorText);
            free(errorText);
        }
        else
        {
            QSP_CHAR *qName = toQsp(name);
            int index;
            QSPGetVarIndexByKey(QSPStringFromC(qName), value, &index);
            killResult();
            if (index != n) fail("%s[%s]: expected the index %d, got %d", name, key, n, index);
            free(qName);
        }
    }
    free(key);
    free(name);
}

/* @expect-item NAME INDEX => VALUE [key KEY]: QSPGetVarValue with the key of the item */
static void expectItem(const char *arg)
{
    const char *rest, *literal;
    char *name = takeWord(arg, &rest);
    int n;
    StrBuf expected = {0}, actual = {0};
    if (!*name || !parseInteger(rest, &n, &literal) || strncmp(literal, "=> ", 3))
        fail("expected '@expect-item NAME INDEX => VALUE [key KEY]'");
    else
    {
        int isOk;
        literal += 3;
        isOk = parseLiteral(&literal, &expected);
        literal = skipSpaces(literal);
        if (isOk && !strncmp(literal, "key ", 4))
        {
            literal += 4;
            sbAdd(&expected, " key ");
            isOk = parseLiteral(&literal, &expected);
        }
        if (!isOk || *skipSpaces(literal))
            fail("incorrect value '%s'", rest);
        else
        {
            readItem(&actual, name, n, 1);
            if (strcmp(sbStr(&actual), sbStr(&expected)))
                fail("%s[%d]: expected %s, got %s", name, n, sbStr(&expected), sbStr(&actual));
        }
    }
    free(actual.Data);
    free(expected.Data);
    free(name);
}

/* @expect-name NAME [TEXT]: QSPGetName of QSPGetNameIndex without creating the name, empty for an unknown name */
static void expectName(const char *arg)
{
    const char *rest;
    char *name = takeWord(arg, &rest);
    if (!*name)
        fail("expected '@expect-name NAME [TEXT]'");
    else
    {
        QSP_CHAR *qName = toQsp(name);
        ensureGameLoaded();
        expectText(name, QSPGetName(QSPGetNameIndex(QSPStringFromC(qName), QSP_FALSE)), rest);
        free(qName);
    }
    free(name);
}

/* @expect-calc-str EXPR => VALUE / @expect-calc-num EXPR => VALUE: QSPCalculateStrExpression /
   QSPCalculateNumExpression, VALUE is "?" when the call fails; an error of the engine is left pending */
static void expectCalc(const char *arg, int isNumeric)
{
    const char *sep = 0, *s, *literal;
    StrBuf expected = {0}, actual = {0};
    for (s = arg; (s = strstr(s, " => ")); ++s) sep = s;
    literal = (sep ? sep + 4 : 0);
    if (!sep || sep == arg || !parseLiteral(&literal, &expected) || *skipSpaces(literal))
        fail(isNumeric ? "expected '@expect-calc-num EXPR => VALUE'" : "expected '@expect-calc-str EXPR => VALUE'");
    else
    {
        char *expr = xmalloc(sep - arg + 1);
        QSP_CHAR *qExpr;
        QSP_BOOL isOk;
        memcpy(expr, arg, sep - arg);
        expr[sep - arg] = 0;
        qExpr = toQsp(expr);
        checkNoPendingError();
        ensureGameLoaded();
        if (isNumeric)
        {
            QSP_BIGINT res = 0;
            isOk = QSPCalculateNumExpression(QSPStringFromC(qExpr), &res, QSP_TRUE);
            if (isOk) sbAddf(&actual, "%lld", (long long)res);
        }
        else
        {
            int size = (T.CalcBufferSize > 0 ? T.CalcBufferSize : CALC_BUF_SIZE);
            QSP_CHAR *buf = xmalloc(size * sizeof(QSP_CHAR));
            isOk = QSPCalculateStrExpression(QSPStringFromC(qExpr), buf, size, QSP_TRUE);
            if (isOk) formatString(&actual, QSPStringFromC(buf));
            free(buf);
        }
        if (!isOk)
        {
            sbAdd(&actual, "?");
            /* A value that isn't a number fails the numeric call without an error */
            if (QSPGetLastErrorData().ErrorNum) afterCall(QSP_FALSE);
        }
        if (strcmp(sbStr(&actual), sbStr(&expected)))
            fail("%s: expected %s, got %s", expr, sbStr(&expected), sbStr(&actual));
        free(qExpr);
        free(expr);
    }
    free(actual.Data);
    free(expected.Data);
}

/* @expect-version EXPR: QSPGetVersion */
static void expectVersion(const char *arg)
{
    char *expected;
    StrBuf actual = {0};
    if (!*arg)
    {
        fail("expected '@expect-version EXPR'");
        return;
    }
    formatString(&actual, QSPGetVersion());
    if (!evalExpr(arg, &expected))
        fail("%s: evaluation failed with %s", arg, expected);
    else if (strcmp(sbStr(&actual), expected))
        fail("version: expected %s, got %s", expected, sbStr(&actual));
    free(expected);
    free(actual.Data);
}

/* @expect-error-desc NAME TEXT: QSPGetErrorDesc */
static void expectErrorDesc(const char *arg)
{
    const char *rest;
    char *name = takeWord(arg, &rest);
    int code;
    for (code = 0; code < 1000 && strcmp(errorName(code), name); ++code);
    if (!*name || code == 1000)
        fail("expected '@expect-error-desc NAME TEXT' with the name of an error");
    else
        expectText(name, QSPGetErrorDesc(code), rest);
    free(name);
}

static int findRemembered(const char *name)
{
    int i;
    for (i = 0; i < T.RememberedCount; ++i)
        if (!strcmp(T.RememberedNames[i], name)) return i;
    return -1;
}

/* @remember NAME EXPR */
static void rememberValue(const char *arg)
{
    const char *expr = arg;
    char *name, *value;
    int ind;
    while (*expr && *expr != ' ' && *expr != '\t') ++expr;
    if (expr == arg || !*skipSpaces(expr))
    {
        fail("expected '@remember NAME EXPR'");
        return;
    }
    name = xmalloc(expr - arg + 1);
    memcpy(name, arg, expr - arg);
    name[expr - arg] = 0;
    ensureGameLoaded();
    if (!evalExpr(skipSpaces(expr), &value))
        fail("%s: evaluation failed with %s", skipSpaces(expr), value);
    else if (*value != '-' && (*value < '0' || *value > '9'))
        fail("%s: expected a number, got %s", skipSpaces(expr), value);
    else if ((ind = findRemembered(name)) >= 0)
    {
        free(T.RememberedValues[ind]);
        T.RememberedValues[ind] = value;
        value = 0;
    }
    else
    {
        T.RememberedNames = xrealloc(T.RememberedNames, (T.RememberedCount + 1) * sizeof(char *));
        T.RememberedValues = xrealloc(T.RememberedValues, (T.RememberedCount + 1) * sizeof(char *));
        T.RememberedNames[T.RememberedCount] = name;
        T.RememberedValues[T.RememberedCount++] = value;
        return;
    }
    free(value);
    free(name);
}

/* @recall NAME: assigns the remembered number to the variable NAME of the engine */
static void recallValue(const char *name)
{
    int ind = findRemembered(name);
    StrBuf sb = {0};
    QSP_CHAR *qCode;
    if (ind < 0)
    {
        fail("'%s' isn't remembered", name);
        return;
    }
    checkNoPendingError();
    ensureGameLoaded();
    sbAddf(&sb, "%s = %s", name, T.RememberedValues[ind]);
    qCode = toQsp(sbStr(&sb));
    afterCall(QSPExecString(QSPStringFromC(qCode), QSP_FALSE));
    free(qCode);
    free(sb.Data);
}

static int countEvents(const char *prefix, int isExact)
{
    int i, count = 0;
    for (i = 0; i < T.EventsCount; ++i)
    {
        if (isExact ? !strcmp(T.Events[i], prefix) : startsWith(T.Events[i], prefix))
            ++count;
    }
    return count;
}

static void expectEvents(char **lines, int count)
{
    int i;
    if (count != T.EventsCount)
    {
        fail("expected %d events, got %d", count, T.EventsCount);
        fprintf(stderr, "  expected:\n");
        for (i = 0; i < count; ++i) fprintf(stderr, "    %s\n", lines[i]);
        return;
    }
    for (i = 0; i < count; ++i)
    {
        if (strcmp(lines[i], T.Events[i]))
        {
            fail("event #%d: expected '%s', got '%s'", i + 1, lines[i], T.Events[i]);
            return;
        }
    }
}

static void expectError(const char *value)
{
    size_t len = strlen(value);
    if (!T.PendingError)
        fail("expected error %s, got no error", value);
    else if (!startsWith(T.PendingError, value) || (T.PendingError[len] && T.PendingError[len] != ' '))
        fail("expected error %s, got %s", value, T.PendingError);
    free(T.PendingError);
    T.PendingError = 0;
}

static void addReply(char ***replies, int *count, const char *value)
{
    *replies = xrealloc(*replies, (*count + 1) * sizeof(char *));
    (*replies)[(*count)++] = unescape(value);
}

/* Runs an API call that executes code */
static void runCall(const char *name, const char *arg)
{
    QSP_CHAR *qStr = toQsp(*arg || strcmp(name, "@run") ? arg : "test");
    QSPString str = QSPStringFromC(qStr);
    checkNoPendingError();
    ensureGameLoaded();
    if (!strcmp(name, "@run"))
        afterCall(QSPExecLocationCode(str, QSP_TRUE));
    else if (!strcmp(name, "@exec"))
        afterCall(QSPExecString(str, QSP_TRUE));
    else if (!strcmp(name, "@counter"))
        afterCall(QSPExecCounter(QSP_TRUE));
    else if (!strcmp(name, "@user-input"))
        afterCall(QSPExecUserInput(QSP_TRUE));
    else if (!strcmp(name, "@select-act"))
    {
        int n;
        if (!parseInteger(arg, &n, 0))
            fail("expected '@select-act N'");
        else
            afterCall(QSPSetSelActionIndex(n, QSP_TRUE));
    }
    else if (!strcmp(name, "@exec-act"))
        afterCall(QSPExecuteSelActionCode(QSP_TRUE));
    else if (!strcmp(name, "@select-obj"))
    {
        int n;
        if (!parseInteger(arg, &n, 0))
            fail("expected '@select-obj N'");
        else
            afterCall(QSPSetSelObjectIndex(n, QSP_TRUE));
    }
    else if (!strcmp(name, "@restart"))
        afterCall(QSPRestartGame(QSP_TRUE));
    free(qStr);
}

/* Executes a command, block lines are passed for the commands that take a block */
static void runCommand(const char *line, char **block, int blockCount)
{
    static const char *calls[] = {
        "@run", "@exec", "@counter", "@user-input", "@select-act", "@exec-act", "@select-obj", "@restart"
    };
    const char *arg;
    size_t i;
    if (T.IsSkipped || T.IsFailed) return;

    for (i = 0; i < sizeof(calls) / sizeof(calls[0]); ++i)
    {
        if ((arg = command(line, calls[i])))
        {
            runCall(calls[i], arg);
            return;
        }
    }

    /* Game definition */
    if ((arg = command(line, "@src")))
    {
        /* The same wrapper as runTestFile() in qsp-wasm-engine */
        char **lines = xmalloc((blockCount + 5) * sizeof(char *));
        int j, n = 0;
        lines[n++] = "# start";
        lines[n++] = "---";
        lines[n++] = "# test";
        for (j = 0; j < blockCount; ++j) lines[n++] = block[j];
        lines[n++] = "---";
        parseQsps(&T.Main, lines, n);
        free(lines);
        T.IsGameDirty = 1;
    }
    else if ((arg = command(line, "@game")))
    {
        parseQsps(&T.Main, block, blockCount);
        T.IsGameDirty = 1;
    }
    else if ((arg = command(line, "@module")))
    {
        Game *mod;
        T.Modules = xrealloc(T.Modules, (T.ModulesCount + 1) * sizeof(Game));
        mod = T.Modules + T.ModulesCount++;
        memset(mod, 0, sizeof(Game));
        mod->Name = xstrdup(arg);
        parseQsps(mod, block, blockCount);
    }
    else if ((arg = command(line, "@desc")))
    {
        Location *loc = gameLoc(&T.Main, arg);
        int j;
        sbClear(&loc->Desc);
        for (j = 0; j < blockCount; ++j) addTextLine(&loc->Desc, block[j]);
        T.IsGameDirty = 1;
    }
    else if ((arg = command(line, "@action")))
    {
        /* @action LOCATION | NAME [| IMAGE] */
        char *copy = xstrdup(arg), *name, *image;
        Location *loc;
        Action *act;
        int j;
        name = strchr(copy, '|');
        if (!name)
        {
            fail("expected '@action LOCATION | NAME [| IMAGE]'");
            free(copy);
            return;
        }
        *name++ = 0;
        image = strchr(name, '|');
        if (image) *image++ = 0;
        loc = gameLoc(&T.Main, trim(copy));
        loc->Actions = xrealloc(loc->Actions, (loc->ActionsCount + 1) * sizeof(Action));
        act = loc->Actions + loc->ActionsCount++;
        memset(act, 0, sizeof(Action));
        act->Name = xstrdup(trim(name));
        act->Image = image ? xstrdup(trim(image)) : 0;
        for (j = 0; j < blockCount; ++j) addTextLine(&act->Code, block[j]);
        free(copy);
        T.IsGameDirty = 1;
    }
    /* Replies of the "user" */
    else if ((arg = command(line, "@reply")))
    {
        const char *value;
        if ((value = command(arg, "input")))
            addReply(&T.InputReplies, &T.InputRepliesCount, value);
        else if ((value = command(arg, "version")))
            addReply(&T.VersionReplies, &T.VersionRepliesCount, value);
        else if ((value = command(arg, "menu")))
        {
            int n;
            if (!parseInteger(value, &n, 0))
                fail("expected '@reply menu N'");
            else if (T.MenuRepliesCount == (int)(sizeof(T.MenuReplies) / sizeof(T.MenuReplies[0])))
                fail("too many menu replies");
            else
                T.MenuReplies[T.MenuRepliesCount++] = n;
        }
        else if ((value = command(arg, "isplay")))
        {
            int n;
            if (!parseInteger(value, &n, 0))
                fail("expected '@reply isplay 0/1'");
            else if (T.IsPlayRepliesCount == (int)(sizeof(T.IsPlayReplies) / sizeof(T.IsPlayReplies[0])))
                fail("too many isplay replies");
            else
                T.IsPlayReplies[T.IsPlayRepliesCount++] = n;
        }
        else
            fail("unknown reply '%s'", arg);
    }
    else if ((arg = command(line, "@clock")))
    {
        int now;
        if (!parseInteger(arg, &now, 0) || now < T.ClockReported)
            fail("expected '@clock N': the time in milliseconds, not before %d", T.ClockReported);
        else
            T.Clock = now;
    }
    else if ((arg = command(line, "@seed")))
    {
        int seed;
        if (!parseInteger(arg, &seed, 0) || seed < 0)
            fail("expected '@seed N' with N >= 0");
        else
        {
            checkNoPendingError();
            initEngine((unsigned int)seed);
            T.IsGameLoaded = 0; /* the new engine loads the game again, the state of the old one is lost */
        }
    }
    else if ((arg = command(line, "@remember")))
        rememberValue(arg);
    else if ((arg = command(line, "@recall")))
        recallValue(arg);
    else if ((arg = command(line, "@init-game")))
    {
        if (!*arg)
            fail("expected '@init-game CODE'");
        else
        {
            free(T.InitGameCode);
            T.InitGameCode = xstrdup(arg);
        }
    }
    /* Other actions */
    else if ((arg = command(line, "@set-input")))
    {
        char *text = unescape(arg);
        QSP_CHAR *qStr = toQsp(text);
        QSPSetInputStrText(QSPStringFromC(qStr));
        free(qStr);
        free(text);
    }
    else if ((arg = command(line, "@save")))
    {
        ensureGameLoaded();
        saveToSlot(arg);
    }
    else if ((arg = command(line, "@load-save")))
    {
        checkNoPendingError();
        ensureGameLoaded();
        loadFromSlot(arg);
    }
    else if ((arg = command(line, "@save-file")))
    {
        ensureGameLoaded();
        saveToFile(arg);
    }
    else if ((arg = command(line, "@load-file")))
    {
        checkNoPendingError();
        /* A save opens only with its game loaded, the file may come from another test */
        ensureGameLoaded();
        loadFromFile(arg);
    }
    else if ((arg = command(line, "@include-module")))
    {
        /* The host includes a module on its own: the data belongs to no file of the game */
        QSP_CHAR *qName = toQsp(arg);
        Game *game = findModule(QSPStringFromC(qName));
        free(qName);
        if (!game)
            fail("'@include-module %s': no such @module", arg);
        else
        {
            checkNoPendingError();
            ensureGameLoaded();
            includeGame(game);
        }
    }
    else if ((arg = command(line, "@remove-included")))
    {
        if (*arg)
            fail("'@remove-included' takes no argument");
        else
        {
            checkNoPendingError();
            ensureGameLoaded();
            QSPRemoveIncludedGameWorld();
        }
    }
    else if ((arg = command(line, "@watch-msg")))
    {
        T.MsgWatches = xrealloc(T.MsgWatches, (T.MsgWatchesCount + 1) * sizeof(char *));
        T.MsgWatches[T.MsgWatchesCount++] = xstrdup(arg);
    }
    else if ((arg = command(line, "@calc-buffer")))
    {
        int size;
        if (!parseInteger(arg, &size, 0) || size < 1 || size > INT_MAX / (int)sizeof(QSP_CHAR))
            fail("expected '@calc-buffer N' with N > 0");
        else
            T.CalcBufferSize = size;
    }
    else if ((arg = command(line, "@watch-msg-state")))
    {
        if (*arg)
            fail("'@watch-msg-state' takes no argument");
        else
            T.IsMsgStateWatched = 1;
    }
    else if ((arg = command(line, "@watch-msg-code")))
    {
        if (*arg)
            fail("'@watch-msg-code' takes no argument");
        else
            T.IsMsgCodeWatched = 1;
    }
    else if ((arg = command(line, "@debug-exec")))
    {
        if (!*arg)
            fail("expected '@debug-exec CODE'");
        else
        {
            free(T.DebugCode);
            T.DebugCode = xstrdup(arg);
        }
    }
    else if ((arg = command(line, "@debug")))
    {
        int isOn;
        if (!parseInteger(arg, &isOn, 0))
            fail("expected '@debug 0/1'");
        else
            QSPEnableDebugMode(isOn != 0);
    }
    else if ((arg = command(line, "@clear-events")))
        clearEvents();
    /* Expectations: "@expect" checks a value, the other checks have their own commands,
       so a variable named like a check (count, main...) is just a variable */
    else if ((arg = command(line, "@expect")))
        expectValue(arg);
    else if ((arg = command(line, "@expect-main")))
        expectText("main", QSPGetMainDesc(), arg);
    else if ((arg = command(line, "@expect-stat")))
        expectText("stat", QSPGetVarsDesc(), arg);
    else if ((arg = command(line, "@expect-acts")))
        expectList("actions", LIST_ACTS, 0, arg);
    else if ((arg = command(line, "@expect-objs")))
        expectList("objects", LIST_OBJS, 0, arg);
    else if ((arg = command(line, "@expect-locs")))
    {
        ensureGameLoaded();
        expectList("locations", LIST_LOCS, 0, arg);
    }
    else if ((arg = command(line, "@expect-loc-acts")) || (arg = command(line, "@expect-loc-desc")))
    {
        int isActions = !strncmp(line, "@expect-loc-acts", 16);
        const char *rest;
        char *loc = takeWord(arg, &rest);
        ensureGameLoaded();
        if (!*loc)
            fail(isActions ? "expected '@expect-loc-acts LOC [...]'" : "expected '@expect-loc-desc LOC TEXT'");
        else if (isActions)
            expectList("location actions", LIST_LOC_ACTS, loc, rest);
        else
        {
            QSP_CHAR *qLoc = toQsp(loc);
            expectText("location description", QSPGetLocationDesc(QSPStringFromC(qLoc)), rest);
            free(qLoc);
        }
        free(loc);
    }
    else if ((arg = command(line, "@expect-loc-code")))
    {
        ensureGameLoaded();
        if (!*arg)
            fail("expected '@expect-loc-code LOC'");
        else
            expectCode("location code", CODE_LOC, arg, 0, block, blockCount);
    }
    else if ((arg = command(line, "@expect-loc-act-code")))
    {
        const char *rest;
        char *loc = takeWord(arg, &rest);
        int n;
        ensureGameLoaded();
        if (!*loc || !parseInteger(rest, &n, 0))
            fail("expected '@expect-loc-act-code LOC N'");
        else
            expectCode("location action code", CODE_LOC_ACT, loc, n, block, blockCount);
        free(loc);
    }
    else if ((arg = command(line, "@expect-act-code")))
    {
        int n;
        if (!parseInteger(arg, &n, 0))
            fail("expected '@expect-act-code N'");
        else
            expectCode("action code", CODE_ACT, 0, n, block, blockCount);
    }
    else if ((arg = command(line, "@expect-selact")) || (arg = command(line, "@expect-selobj")))
    {
        int isAction = !strncmp(line, "@expect-selact", 14);
        int n;
        if (!parseInteger(arg, &n, 0))
            fail("expected '%s N'", isAction ? "@expect-selact" : "@expect-selobj");
        else
        {
            int actual = (isAction ? QSPGetSelActionIndex() : QSPGetSelObjectIndex());
            if (actual != n) fail("selected %s: expected %d, got %d", isAction ? "action" : "object", n, actual);
        }
    }
    else if ((arg = command(line, "@expect-calc-str")))
        expectCalc(arg, 0);
    else if ((arg = command(line, "@expect-calc-num")))
        expectCalc(arg, 1);
    else if ((arg = command(line, "@expect-version")))
        expectVersion(arg);
    else if ((arg = command(line, "@expect-error-desc")))
        expectErrorDesc(arg);
    else if ((arg = command(line, "@expect-size")))
        expectSize(arg);
    else if ((arg = command(line, "@expect-index")))
        expectIndex(arg);
    else if ((arg = command(line, "@expect-item")))
        expectItem(arg);
    else if ((arg = command(line, "@expect-name")))
        expectName(arg);
    else if ((arg = command(line, "@expect-curloc")))
        expectText("current location", QSPGetCurLocation(), arg);
    else if ((arg = command(line, "@expect-state")))
    {
        StrBuf sb = {0};
        addCurState(&sb);
        if (!*arg)
            fail("expected '@expect-state LOCATION:LINE:LOCAL:ACTION'");
        else if (strcmp(sbStr(&sb), arg))
            fail("execution state: expected '%s', got '%s'", arg, sbStr(&sb));
        free(sb.Data);
    }
    else if ((arg = command(line, "@expect-error")))
    {
        if (!*arg)
            fail("expected '@expect-error NAME'");
        else
            expectError(arg);
    }
    else if ((arg = command(line, "@expect-event")))
    {
        if (!*arg)
            fail("expected '@expect-event TEXT'");
        else if (!countEvents(arg, 1))
            fail("expected event '%s'", arg);
    }
    else if ((arg = command(line, "@expect-no-event")))
    {
        if (!*arg)
            fail("expected '@expect-no-event PREFIX'");
        else if (countEvents(arg, 0))
            fail("unexpected event '%s...'", arg);
    }
    else if ((arg = command(line, "@expect-count")))
    {
        int n;
        const char *prefix;
        if (!parseInteger(arg, &n, &prefix) || !*prefix)
            fail("expected '@expect-count N PREFIX'");
        else
        {
            int actual = countEvents(prefix, 0);
            if (actual != n) fail("expected %d events '%s...', got %d", n, prefix, actual);
        }
    }
    else if ((arg = command(line, "@expect-events")))
    {
        if (*arg)
            fail("'@expect-events' takes the events as a block");
        else
            expectEvents(block, blockCount);
    }
    else if ((arg = command(line, "@skip")))
        T.IsSkipped = 1;
    else
        fail("unknown command '%s'", line);
}

/* Commands that take the following lines (till the next @-line) as a block */
static int isBlockCommand(const char *line)
{
    return command(line, "@src") || command(line, "@game") || command(line, "@module") ||
        command(line, "@desc") || command(line, "@action") || command(line, "@expect-events") ||
        command(line, "@expect-loc-code") || command(line, "@expect-loc-act-code") || command(line, "@expect-act-code");
}

/* ------------------------------------------------------------ */
/* Reading scenario files */

/* Reads the lines of any length without the line breaks, returns 0 if the file can't be read */
static int readLines(const char *fileName, char ***lines, int *count)
{
    FILE *f = fopen(fileName, "rb");
    StrBuf line = {0};
    int ch, n = 0;
    if (!f) return 0;
    *lines = 0;
    do
    {
        ch = getc(f);
        if (ch == '\n' || (ch == EOF && line.Len))
        {
            while (line.Len && line.Data[line.Len - 1] == '\r') line.Data[--line.Len] = 0;
            *lines = xrealloc(*lines, (n + 1) * sizeof(char *));
            (*lines)[n++] = sbTake(&line);
        }
        else if (ch != EOF)
        {
            char c = (char)ch;
            sbAddN(&line, &c, 1);
        }
    } while (ch != EOF);
    free(line.Data);
    fclose(f);
    *count = n;
    return 1;
}

static void formatError(const char *fileName, int lineNum, const char *message, const char *line)
{
    if (T.TestName && !T.IsSkipped && !T.IsFailed)
        fail("%s: %s", message, line);
    else
    {
        fprintf(stderr, "%s:%d: %s: %s\n", fileName, lineNum, message, line);
        if (T.TestName) T.IsFailed = 1;
    }
}

static int runFile(const char *fileName)
{
    int count, i, j, isOk = 1;
    char **lines;
    if (!readLines(fileName, &lines, &count))
    {
        fprintf(stderr, "can't read %s\n", fileName);
        return 0;
    }
    T.FileName = fileName;
    for (i = 0; i < count; ++i)
    {
        const char *line = lines[i], *arg;
        T.Line = i + 1;
        if (!line[0] || (line[0] == '/' && line[1] == '/')) continue;
        if (line[0] != '@')
        {
            formatError(fileName, i + 1, "unexpected line outside of a block", line);
            isOk = 0;
            break;
        }
        if ((arg = command(line, "@test")))
        {
            startTest(arg);
            continue;
        }
        if (!T.TestName)
        {
            formatError(fileName, i + 1, "command before @test", line);
            isOk = 0;
            break;
        }
        if (isBlockCommand(line))
        {
            /* The block lasts till the next @-line; "@@" at the start of a line stands for "@" */
            int start = i + 1, n;
            char **block;
            j = start;
            while (j < count && !(lines[j][0] == '@' && lines[j][1] != '@')) ++j;
            n = j - start;
            block = xmalloc((n + 1) * sizeof(char *));
            for (n = 0; start + n < j; ++n)
                block[n] = lines[start + n][0] == '@' ? lines[start + n] + 1 : lines[start + n];
            /* Trailing empty lines and // comments belong to the formatting of the file, not to the block */
            while (n > 0 && (!block[n - 1][0] || (block[n - 1][0] == '/' && block[n - 1][1] == '/'))) --n;
            runCommand(line, block, n);
            free(block);
            i = j - 1;
        }
        else
            runCommand(line, 0, 0);
    }
    finishTest();
    for (i = 0; i < count; ++i) free(lines[i]);
    free(lines);
    return isOk;
}

int main(int argc, char **argv)
{
    int i, isOk = 1;
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s FILE.qspt...\n", argv[0]);
        return 2;
    }
    startEngine(RAND_SEED);
    for (i = 1; i < argc; ++i)
        if (!runFile(argv[i])) isOk = 0;
    resetEngine();
    QSPTerminate();
    printf("%d passed, %d failed, %d skipped\n", T.Passed, T.Failed, T.Skipped);
    return (isOk && !T.Failed) ? 0 : 1;
}
