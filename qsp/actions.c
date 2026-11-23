/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "actions.h"
#include "common.h"
#include "errors.h"
#include "game.h"
#include "locations.h"
#include "statements.h"
#include "text.h"

QSPCurAct qspCurActions[QSP_MAXACTIONS];
int qspCurActsCount = 0;
int qspCurSelAction = -1;

INLINE QSP_BOOL qspActIndex(QSPString name, int *res);
INLINE QSP_BOOL qspAppendActionsAsCode(QSPBufString *res);

void qspClearAllActions(QSP_BOOL toInit)
{
    if (!toInit && qspCurActsCount)
    {
        int i;
        QSPCurAct *curAct = qspCurActions;
        for (i = qspCurActsCount; i > 0; --i, ++curAct)
        {
            qspFreeString(&curAct->Image);
            qspFreeString(&curAct->Desc);
            if (curAct->OnPressCode) qspReleaseCodeBlock(curAct->OnPressCode);
            if (curAct->Location) qspReleaseLocation(curAct->Location);
        }
        qspCurWindowsChangedState |= QSP_WIN_ACTS;
    }
    qspCurActsCount = 0;
    qspCurSelAction = -1;
}

INLINE QSP_BOOL qspActIndex(QSPString name, int *res)
{
    if (qspCurActsCount)
    {
        int i;
        QSPBufString buf;
        QSPString bufName, upperName;
        if (!qspUpperText(name, &upperName)) return QSP_FALSE;
        buf = qspNewBufString(64);
        for (i = 0; i < qspCurActsCount; ++i)
        {
            if (!qspUpdateBufString(&buf, qspCurActions[i].Desc))
            {
                qspFreeNewString(&upperName, &name);
                qspFreeBufString(&buf);
                return QSP_FALSE;
            }
            bufName = qspBufStringToString(buf);
            qspUpperStr(&bufName);
            if (qspStrsEqual(bufName, upperName))
            {
                qspFreeNewString(&upperName, &name);
                qspFreeBufString(&buf);
                *res = i;
                return QSP_TRUE;
            }
        }
        qspFreeNewString(&upperName, &name);
        qspFreeBufString(&buf);
    }
    *res = -1;
    return QSP_TRUE;
}

void qspAddAction(QSPString name, QSPString imgPath, QSPCodeBlock *code, int start, int end)
{
    QSPCurAct *act;
    int actIndex;
    if (!qspActIndex(name, &actIndex))
        return;
    if (actIndex >= 0) return;
    if (qspCurActsCount == QSP_MAXACTIONS)
    {
        qspSetError(QSP_ERR_CANTADDACTION);
        return;
    }
    act = qspCurActions + qspCurActsCount;
    if (!qspCopyToNewText(imgPath, &act->Image))
        return;
    if (!qspCopyToNewText(name, &act->Desc))
    {
        qspFreeString(&act->Image);
        return;
    }
    if (end > start)
    {
        act->OnPressCode = code;
        act->OnPressStartLine = start;
        act->OnPressLinesCount = end - start;
    }
    else
    {
        act->OnPressCode = 0;
        act->OnPressStartLine = 0;
        act->OnPressLinesCount = 0;
    }
    act->Location = qspRunLoc;
    act->ActIndex = qspRunActIndex;
    act->TopLineNum = qspGetTopLineNum();
    if (act->OnPressCode) qspAcquireCodeBlock(act->OnPressCode);
    if (act->Location) qspAcquireLocation(act->Location);
    ++qspCurActsCount;
    qspCurWindowsChangedState |= QSP_WIN_ACTS;
}

void qspExecAction(int ind)
{
    if (ind >= 0 && ind < qspCurActsCount)
    {
        /* Keep the current location context here (don't reset special vars) */
        QSPCurAct *act = qspCurActions + ind;
        QSPCodeBlock *code = act->OnPressCode;
        if (code)
        {
            QSPRunState oldState;
            /* The code can release the action */
            qspAcquireCodeBlock(code);
            /* Switch the current state */
            qspSaveRunState(&oldState);
            qspUpdateLocation(&qspRunLoc, act->Location);
            qspRunActIndex = act->ActIndex;
            qspIntRunTopLineNum = act->TopLineNum;
            qspRunCode = code;
            qspExecCodeBlockWithLocals(code, act->OnPressStartLine, act->OnPressStartLine + act->OnPressLinesCount, 0);
            qspUpdateLocation(&qspRunLoc, 0);
            qspRestoreRunState(&oldState);
            qspReleaseCodeBlock(code);
        }
    }
}

INLINE QSP_BOOL qspAppendActionsAsCode(QSPBufString *res)
{
    int count, i;
    QSPCurAct *curAct;
    QSPCodeBlock *code;
    QSPLineOfCode *line;
    curAct = qspCurActions;
    for (i = qspCurActsCount; i > 0; --i, ++curAct)
    {
        if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT("ACT "))))
            return QSP_FALSE;
        if (!qspAddBufQuotedText(res, curAct->Desc, QSP_STATIC_STR(QSP_DEFQUOT)))
            return QSP_FALSE;
        if (curAct->Image.Str)
        {
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT(","))))
                return QSP_FALSE;
            if (!qspAddBufQuotedText(res, curAct->Image, QSP_STATIC_STR(QSP_DEFQUOT)))
                return QSP_FALSE;
        }
        if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT(":"))))
            return QSP_FALSE;
        code = curAct->OnPressCode;
        if (!code)
        {
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_STRSDELIM QSP_FMT("END") QSP_STRSDELIM)))
                return QSP_FALSE;
        }
        else if ((code->Flags & QSP_CODE_SINGLELINE) && qspGetExecutableStatsCount(code->Lines))
        {
            if (!qspAddBufText(res, code->Lines->Str))
                return QSP_FALSE;
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_STRSDELIM)))
                return QSP_FALSE;
        }
        else
        {
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_STRSDELIM)))
                return QSP_FALSE;
            count = curAct->OnPressLinesCount;
            line = code->Lines + curAct->OnPressStartLine;
            while (--count >= 0)
            {
                if (!qspAddBufText(res, line->Str))
                    return QSP_FALSE;
                if (!qspAddBufText(res, QSP_STATIC_STR(QSP_STRSDELIM)))
                    return QSP_FALSE;
                ++line;
            }
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT("END") QSP_STRSDELIM)))
                return QSP_FALSE;
        }
    }
    return QSP_TRUE;
}

QSP_BOOL qspGetAllActionsAsCode(QSPString *res)
{
    QSPBufString buf = qspNewBufString(256);
    if (!qspAppendActionsAsCode(&buf))
    {
        qspFreeBufString(&buf);
        return QSP_FALSE;
    }
    *res = qspBufStringToString(buf);
    return QSP_TRUE;
}

void qspStatementSinglelineAddAct(QSPLineOfCode *line, int statPos, int endPos)
{
    QSPVariant args[2];
    QSP_TINYINT argsCount;
    QSPCachedAct *act;
    int oldLocationState;
    QSPCachedStat *stat = line->Stats + statPos;
    if (statPos == endPos - 1)
    {
        qspSetError(QSP_ERR_CODENOTFOUND);
        return;
    }
    act = stat->Data.Act;
    oldLocationState = qspLocationState;
    argsCount = qspGetStatArgs(stat->Stat, act->Args, act->ArgsCount, args);
    if (qspLocationState != oldLocationState) return;
    if (!act->OnPressCode)
    {
        QSP_CHAR *firstPos, *lastPos;
        QSP_TINYINT codeFlags = (QSP_TINYINT)(qspRunCode->Flags | QSP_CODE_SINGLELINE);
        firstPos = line->Str.Str + stat->EndPos + QSP_STATIC_LEN(QSP_COLONDELIM); /* skip the colon */
        lastPos = line->Str.Str + line->Stats[endPos - 1].EndPos;
        if (qspIsCharAtPos(line->Str, lastPos, QSP_COLONDELIM_CHAR))
            lastPos += QSP_STATIC_LEN(QSP_COLONDELIM); /* include the last colon */
        if (!qspNewCodeBlockFromLine(qspStringFromPair(firstPos, lastPos), line->LineNum, codeFlags, &act->OnPressCode))
        {
            qspFreeVariants(args, argsCount);
            return;
        }
    }
    if (argsCount == 2 && qspIsAnyString(QSP_STR(args[1])))
        qspAddAction(QSP_STR(args[0]), QSP_STR(args[1]), act->OnPressCode, 0, 1);
    else
        qspAddAction(QSP_STR(args[0]), qspNullString, act->OnPressCode, 0, 1);
    qspFreeVariants(args, argsCount);
}

void qspStatementMultilineAddAct(QSPCodeBlock *code, int lineInd, int endLine)
{
    QSPVariant args[2];
    QSP_TINYINT argsCount;
    QSPCachedStat *stat = code->Lines[lineInd].Stats;
    QSPCachedAct *act = stat->Data.Act;
    int oldLocationState = qspLocationState;
    argsCount = qspGetStatArgs(stat->Stat, act->Args, act->ArgsCount, args);
    if (qspLocationState != oldLocationState) return;
    if (argsCount == 2 && qspIsAnyString(QSP_STR(args[1])))
        qspAddAction(QSP_STR(args[0]), QSP_STR(args[1]), code, lineInd + 1, endLine);
    else
        qspAddAction(QSP_STR(args[0]), qspNullString, code, lineInd + 1, endLine);
    qspFreeVariants(args, argsCount);
}

void qspStatementDelAct(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSP_TINYINT QSP_UNUSED(extArg))
{
    int actInd;
    if (!qspActIndex(QSP_STR(args[0]), &actInd))
        return;
    if (actInd < 0) return;
    if (qspCurSelAction >= actInd) qspCurSelAction = -1;
    qspFreeString(&qspCurActions[actInd].Image);
    qspFreeString(&qspCurActions[actInd].Desc);
    if (qspCurActions[actInd].OnPressCode) qspReleaseCodeBlock(qspCurActions[actInd].OnPressCode);
    if (qspCurActions[actInd].Location) qspReleaseLocation(qspCurActions[actInd].Location);
    --qspCurActsCount;
    memmove(qspCurActions + actInd, qspCurActions + actInd + 1, (qspCurActsCount - actInd) * sizeof(QSPCurAct));
    qspCurWindowsChangedState |= QSP_WIN_ACTS;
}
