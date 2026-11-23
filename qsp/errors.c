/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "errors.h"
#include "locations.h"
#include "text.h"

int qspErrorNum = 0;
QSPErrorInfo qspLastError;

QSPLocation *qspRunLoc = 0;
int qspRunActIndex = -1;
int qspIntRunTopLineNum = 0;
QSPCodeBlock *qspRunCode = 0;
QSPLineOfCode *qspRunLine = 0;

int qspGetTopLineNum(void)
{
    if (!qspRunLine) return 0;
    return ((qspRunCode->Flags & QSP_CODE_TOPLEVEL) ? qspRunLine->LineNum : qspIntRunTopLineNum);
}

int qspGetIntLineNum(void)
{
    if (!qspRunLine) return 0;
    return ((qspRunCode->Flags & QSP_CODE_TOPLEVEL) ? 0 : qspRunLine->LineNum);
}

void qspSetError(int num)
{
    if (!qspErrorNum)
    {
        ++qspLocationState; /* terminate execution of the code */

        qspErrorNum = num;
        qspLastError.ErrorNum = num;
        qspLastError.ErrorDesc = qspGetErrorDesc(num);
        qspLastError.ActIndex = qspRunActIndex;
        qspLastError.TopLineNum = qspGetTopLineNum();
        qspLastError.IntLineNum = qspGetIntLineNum();

        if (qspRunLoc)
        {
            if (!qspUpdateText(&qspLastError.LocName, qspRunLoc->Name))
                return;
        }
        else
            qspClearText(&qspLastError.LocName);

        if (qspRunLine)
        {
            if (!qspUpdateText(&qspLastError.IntLine, qspRunLine->Str))
                return;
        }
        else
            qspClearText(&qspLastError.IntLine);
    }
}

void qspResetError(QSP_BOOL toInit)
{
    qspErrorNum = 0;
    qspLastError.ErrorNum = 0;
    qspLastError.ErrorDesc = qspNullString;
    qspLastError.ActIndex = -1;
    qspLastError.TopLineNum = 0;
    qspLastError.IntLineNum = 0;
    if (!toInit)
    {
        qspFreeString(&qspLastError.LocName);
        qspFreeString(&qspLastError.IntLine);
    }
    qspLastError.LocName = qspNullString;
    qspLastError.IntLine = qspNullString;
}

QSPString qspGetErrorDesc(int errorNum)
{
    QSPString str;
    switch (errorNum)
    {
    case QSP_ERR_INTERNAL: str = QSP_STATIC_STR(QSP_FMT("Internal error!")); break;
    case QSP_ERR_MEMORY: str = QSP_STATIC_STR(QSP_FMT("Out of memory!")); break;
    case QSP_ERR_DIVBYZERO: str = QSP_STATIC_STR(QSP_FMT("Division by zero!")); break;
    case QSP_ERR_TYPEMISMATCH: str = QSP_STATIC_STR(QSP_FMT("Type mismatch!")); break;
    case QSP_ERR_CALLDEPTH: str = QSP_STATIC_STR(QSP_FMT("Maximum call depth exceeded!")); break;
    case QSP_ERR_COMPLEXEXPRESSION: str = QSP_STATIC_STR(QSP_FMT("Expression too complex!")); break;
    case QSP_ERR_CANTLOADFILE: str = QSP_STATIC_STR(QSP_FMT("Can't load file!")); break;
    case QSP_ERR_GAMENOTLOADED: str = QSP_STATIC_STR(QSP_FMT("Game not loaded!")); break;
    case QSP_ERR_COLONNOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Token [:] not found!")); break;
    case QSP_ERR_ENDNOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Token [end] not found!")); break;
    case QSP_ERR_CANTINCFILE: str = QSP_STATIC_STR(QSP_FMT("Can't include file!")); break;
    case QSP_ERR_CANTADDACTION: str = QSP_STATIC_STR(QSP_FMT("Can't add action!")); break;
    case QSP_ERR_CANTADDOBJECT: str = QSP_STATIC_STR(QSP_FMT("Can't add object!")); break;
    case QSP_ERR_CANTADDMENUITEM: str = QSP_STATIC_STR(QSP_FMT("Can't add menu item!")); break;
    case QSP_ERR_CANTPLAYFILE: str = QSP_STATIC_STR(QSP_FMT("Can't play file!")); break;
    case QSP_ERR_LOCNOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Location not found!")); break;
    case QSP_ERR_LABELNOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Label not found!")); break;
    case QSP_ERR_INCORRECTVARNAME: str = QSP_STATIC_STR(QSP_FMT("Incorrect variable name!")); break;
    case QSP_ERR_INCORRECTFIELDNAME: str = QSP_STATIC_STR(QSP_FMT("Incorrect field name!")); break;
    case QSP_ERR_DUPLICATEFIELD: str = QSP_STATIC_STR(QSP_FMT("Duplicate field name!")); break;
    case QSP_ERR_QUOTNOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Quote not found!")); break;
    case QSP_ERR_BRACKETNOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Bracket not found!")); break;
    case QSP_ERR_SYNTAX: str = QSP_STATIC_STR(QSP_FMT("Syntax error!")); break;
    case QSP_ERR_UNKNOWNACTION: str = QSP_STATIC_STR(QSP_FMT("Unknown action!")); break;
    case QSP_ERR_ARGSCOUNT: str = QSP_STATIC_STR(QSP_FMT("Incorrect arguments count!")); break;
    case QSP_ERR_TOOMANYVARS: str = QSP_STATIC_STR(QSP_FMT("Too many variables!")); break;
    case QSP_ERR_INCORRECTREGEXP: str = QSP_STATIC_STR(QSP_FMT("Regular expression error!")); break;
    case QSP_ERR_CODENOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Code not found!")); break;
    case QSP_ERR_LOOPWHILENOTFOUND: str = QSP_STATIC_STR(QSP_FMT("Loop condition not found!")); break;
    default: str = QSP_STATIC_STR(QSP_FMT("Unknown error!")); break;
    }
    return str;
}
