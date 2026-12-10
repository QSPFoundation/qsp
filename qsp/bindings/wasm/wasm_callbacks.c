/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "../../declarations.h"

#ifdef _WASM_BINDING

#include "../../callbacks.h"
#include "../../actions.h"
#include "../../common.h"
#include "../../errors.h"
#include "../../locations.h"
#include "../../objects.h"
#include "../../text.h"

/* Implemented in qsp-wasm-host.js. Strings are UTF-16 with the size in bytes,
   the answers (input, version) are written to the buffers of the engine. */
void qspWasmHostDebug(const QSP_CHAR *str, int bytes);
void qspWasmHostSetTimer(int msecs);
void qspWasmHostRefreshInt(int isForced, int isNewLoc);
void qspWasmHostSetInputStrText(const QSP_CHAR *text, int bytes);
void qspWasmHostShowMessage(const QSP_CHAR *text, int bytes);
void qspWasmHostShowPicture(const QSP_CHAR *file, int bytes);
void qspWasmHostShowWindow(int type, int toShow);
void qspWasmHostPlayFile(const QSP_CHAR *file, int bytes, int volume);
int qspWasmHostIsPlayingFile(const QSP_CHAR *file, int bytes);
void qspWasmHostCloseFile(const QSP_CHAR *file, int bytes);
void qspWasmHostSystem(const QSP_CHAR *cmd, int bytes);
void qspWasmHostSleep(int msecs);
int qspWasmHostGetMSCount(void);
void qspWasmHostOpenGame(const QSP_CHAR *file, int bytes);
void qspWasmHostIncludeGame(const QSP_CHAR *file, int bytes);
void qspWasmHostRemoveGame(const QSP_CHAR *file, int bytes);
void qspWasmHostInitGame(int isNewGame);
void qspWasmHostOpenGameStatus(const QSP_CHAR *file, int bytes);
void qspWasmHostSaveGameStatus(const QSP_CHAR *file, int bytes);
void qspWasmHostInputBox(const QSP_CHAR *text, int bytes, QSP_CHAR *buffer, int maxLen);
int qspWasmHostShowMenu(const QSPListItem *items, int count);
void qspWasmHostVersion(const QSP_CHAR *param, int bytes, QSP_CHAR *buffer, int maxLen);

#define QSP_WASM_STRBYTES(s) ((int)(((s).End - (s).Str) * sizeof(QSP_CHAR)))

static int qspOldFullRefreshCount = 0;

void qspInitCallbacks(void)
{
    qspIsInCallback = QSP_FALSE;
    qspRequestedIncFile = qspNullString;
    qspOldFullRefreshCount = 0;
}

void qspCallDebug(QSPString str)
{
    static QSP_BOOL isInDebugger = QSP_FALSE;

    if (!isInDebugger)
    {
        QSPCallState state;
        qspPrepareCallback(&state, QSP_FALSE);
        isInDebugger = QSP_TRUE;
        qspWasmHostDebug(str.Str, QSP_WASM_STRBYTES(str));
        isInDebugger = QSP_FALSE;
        qspFinalizeCallback(&state, QSP_TRUE);
    }
}

void qspCallSetTimer(int msecs)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostSetTimer(msecs);
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallRefreshInt(QSP_BOOL isForced)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    if (qspFullRefreshCount != qspOldFullRefreshCount)
    {
        qspOldFullRefreshCount = qspFullRefreshCount;
        qspWasmHostRefreshInt(isForced, QSP_TRUE);
    }
    else
        qspWasmHostRefreshInt(isForced, QSP_FALSE);
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallSetInputStrText(QSPString text)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostSetInputStrText(text.Str, QSP_WASM_STRBYTES(text));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallSystem(QSPString cmd)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostSystem(cmd.Str, QSP_WASM_STRBYTES(cmd));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallOpenGame(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostOpenGame(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallIncludeGame(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspRequestedIncFile = file;
    qspWasmHostIncludeGame(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallRemoveGame(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostRemoveGame(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallInitGame(QSP_BOOL isNewGame)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostInitGame(isNewGame);
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallOpenGameStatus(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostOpenGameStatus(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallSaveGameStatus(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostSaveGameStatus(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallShowMessage(QSPString text)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_TRUE);
    qspWasmHostShowMessage(text.Str, QSP_WASM_STRBYTES(text));
    qspFinalizeCallback(&state, QSP_FALSE);
}

int qspCallShowMenu(QSPListItem *items, int count)
{
    QSPCallState state;
    int index;
    qspPrepareCallback(&state, QSP_TRUE);
    index = qspWasmHostShowMenu(items, count);
    qspFinalizeCallback(&state, QSP_FALSE);
    return index;
}

void qspCallShowPicture(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostShowPicture(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallShowWindow(int type, QSP_BOOL toShow)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostShowWindow(type, toShow);
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallPlayFile(QSPString file, int volume)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostPlayFile(file.Str, QSP_WASM_STRBYTES(file), volume);
    qspFinalizeCallback(&state, QSP_FALSE);
}

QSP_BOOL qspCallIsPlayingFile(QSPString file)
{
    QSPCallState state;
    QSP_BOOL isPlaying;
    qspPrepareCallback(&state, QSP_FALSE);
    isPlaying = (QSP_BOOL)qspWasmHostIsPlayingFile(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
    return isPlaying;
}

void qspCallCloseFile(QSPString file)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_FALSE);
    qspWasmHostCloseFile(file.Str, QSP_WASM_STRBYTES(file));
    qspFinalizeCallback(&state, QSP_FALSE);
}

void qspCallSleep(int msecs)
{
    QSPCallState state;
    qspPrepareCallback(&state, QSP_TRUE);
    qspWasmHostSleep(msecs);
    qspFinalizeCallback(&state, QSP_FALSE);
}

int qspCallGetMSCount(void)
{
    QSPCallState state;
    int count;
    qspPrepareCallback(&state, QSP_FALSE);
    count = qspWasmHostGetMSCount();
    qspFinalizeCallback(&state, QSP_FALSE);
    return count;
}

QSPString qspCallInputBox(QSPString text)
{
    QSP_CHAR buffer[512];
    QSPString res;
    QSPCallState state;
    const int maxLen = sizeof(buffer) / sizeof(QSP_CHAR) - 1;
    qspPrepareCallback(&state, QSP_TRUE);
    *buffer = 0;
    qspWasmHostInputBox(text.Str, QSP_WASM_STRBYTES(text), buffer, maxLen);
    buffer[maxLen] = 0;
    if (!qspFinalizeCallback(&state, QSP_FALSE))
        return qspNullString;
    if (!qspCopyToNewText(qspStringFromC(buffer), &res))
        return qspNullString;
    return res;
}

QSPString qspCallVersion(QSPString param)
{
    QSP_CHAR buffer[512];
    QSPString res;
    QSPCallState state;
    const int maxLen = sizeof(buffer) / sizeof(QSP_CHAR) - 1;
    qspPrepareCallback(&state, QSP_FALSE);
    *buffer = 0;
    qspWasmHostVersion(param.Str, QSP_WASM_STRBYTES(param), buffer, maxLen);
    buffer[maxLen] = 0;
    if (!qspFinalizeCallback(&state, QSP_FALSE))
        return qspNullString;
    if (!qspCopyToNewText(qspStringFromC(buffer), &res))
        return qspNullString;
    return res;
}

#endif
