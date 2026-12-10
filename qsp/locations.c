/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "locations.h"
#include "actions.h"
#include "callbacks.h"
#include "codetools.h"
#include "common.h"
#include "errors.h"
#include "names.h"
#include "statements.h"
#include "text.h"
#include "tuples.h"
#include "variables.h"

QSPLocation **qspLocs = 0;
int qspLocsCount = 0;
int qspLocsCapacity = 0;
int qspMainLocsCount = 0;

QSPLocation *qspCurLoc = 0;
int qspLocationState = 0;
int qspFullRefreshCount = 0;
int qspCurCallDepth = 0;

static QSPLocation **qspLocsSlots = 0; /* hash table by names, QSP_SLOTSCOUNT(qspLocsCapacity) slots */

INLINE QSPLocation **qspGetLocSlot(int nameIndex);
INLINE QSPLocation **qspGetEmptyLocSlot(int nameIndex);
INLINE void qspRebuildLocsSlots(void);
INLINE QSP_BOOL qspResizeLocs(int newCapacity);
INLINE void qspAddBaseDescAndActions(QSPLocation *loc);
INLINE void qspExecLocation(QSPLocation *loc, QSP_BOOL toChangeDesc);

INLINE QSPLocation **qspGetLocSlot(int nameIndex)
{
    QSPLocation **slot;
    int mask = QSP_SLOTSMASK(qspLocsCapacity), ind = (int)(qspGetIndexHash(nameIndex) & mask);
    while (*(slot = qspLocsSlots + ind) && (*slot)->NameIndex != nameIndex)
        ind = (ind + 1) & mask;
    return slot;
}

INLINE QSPLocation **qspGetEmptyLocSlot(int nameIndex)
{
    int mask = QSP_SLOTSMASK(qspLocsCapacity), ind = (int)(qspGetIndexHash(nameIndex) & mask);
    while (qspLocsSlots[ind]) ind = (ind + 1) & mask;
    return qspLocsSlots + ind;
}

INLINE void qspRebuildLocsSlots(void)
{
    int i;
    QSPLocation **slot;
    memset(qspLocsSlots, 0, QSP_SLOTSCOUNT(qspLocsCapacity) * sizeof(QSPLocation *));
    for (i = 0; i < qspLocsCount; ++i)
    {
        slot = qspGetEmptyLocSlot(qspLocs[i]->NameIndex);
        *slot = qspLocs[i];
    }
}

INLINE QSP_BOOL qspResizeLocs(int newCapacity)
{
    QSPLocation **locs, **slots;
    if ((size_t)newCapacity > QSP_MAX_CAPACITY(QSPLocation *, QSPLocation *))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    slots = (QSPLocation **)malloc(QSP_SLOTSCOUNT(newCapacity) * sizeof(QSPLocation *));
    if (!slots)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    locs = (QSPLocation **)realloc(qspLocs, newCapacity * sizeof(QSPLocation *));
    if (!locs)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(slots);
        return QSP_FALSE;
    }
    free(qspLocsSlots);
    qspLocs = locs;
    qspLocsSlots = slots;
    qspLocsCapacity = newCapacity;
    qspRebuildLocsSlots();
    return QSP_TRUE;
}

QSP_BOOL qspInitWorld(void)
{
    qspLocsCount = 0;
    qspLocsCapacity = QSP_LOCSCAPACITY;
    qspMainLocsCount = 0;
    qspLocsSlots = (QSPLocation **)malloc(QSP_SLOTSCOUNT(qspLocsCapacity) * sizeof(QSPLocation *));
    if (!qspLocsSlots)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    qspLocs = (QSPLocation **)malloc(qspLocsCapacity * sizeof(QSPLocation *));
    if (!qspLocs)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(qspLocsSlots);
        return QSP_FALSE;
    }
    memset(qspLocsSlots, 0, QSP_SLOTSCOUNT(qspLocsCapacity) * sizeof(QSPLocation *));
    return QSP_TRUE;
}

void qspTerminateWorld(void)
{
    qspTruncateWorld(0);
    free(qspLocs);
    free(qspLocsSlots);
}

void qspTruncateWorld(int locsCount)
{
    int i;
    if (locsCount < 0 || locsCount >= qspLocsCount) return;
    for (i = locsCount; i < qspLocsCount; ++i)
    {
        if (qspLocs[i] == qspCurLoc)
            qspUpdateLocation(&qspCurLoc, 0); /* the current location has to be valid */
        qspReleaseLocation(qspLocs[i]);
    }
    qspLocsCount = locsCount;
    if (locsCount < qspMainLocsCount)
        qspMainLocsCount = locsCount;
    qspRebuildLocsSlots(); /* drops the slots of the removed locations */
}

void qspRemoveIncludedGames(int minFileIndex, int maxFileIndex)
{
    int i, locsCount = qspMainLocsCount;
    for (i = locsCount; i < qspLocsCount; ++i)
    {
        if (qspLocs[i]->FileIndex >= minFileIndex && qspLocs[i]->FileIndex <= maxFileIndex)
        {
            if (qspLocs[i] == qspCurLoc)
                qspUpdateLocation(&qspCurLoc, 0); /* the current location has to be valid */
            qspReleaseLocation(qspLocs[i]);
        }
        else
        {
            /* Re-insert location that doesn't belong to the specified file */
            qspLocs[locsCount++] = qspLocs[i];
        }
    }
    if (locsCount < qspLocsCount)
    {
        qspLocsCount = locsCount;
        qspRebuildLocsSlots(); /* drops the slots of the removed locations */
    }
}

void qspFreeLocation(QSPLocation *loc)
{
    qspFreeString(&loc->Name);
    qspFreeString(&loc->Desc);
    if (loc->OnVisitCode) qspReleaseCodeBlock(loc->OnVisitCode);
    if (loc->Actions)
    {
        int i;
        QSPLocAct *curAct;
        for (i = 0, curAct = loc->Actions; i < loc->ActionsCount; ++i, ++curAct)
        {
            qspFreeString(&curAct->Image);
            qspFreeString(&curAct->Desc);
            if (curAct->OnPressCode) qspReleaseCodeBlock(curAct->OnPressCode);
        }
        free(loc->Actions);
    }
}

QSP_BOOL qspAddLocation(QSPString name, QSPLocation **res)
{
    QSPLocation *loc, **slot;
    int nameIndex;
    name = qspDelSpc(name);
    if (!qspGetNameIndex(name, QSP_TRUE, &nameIndex))
        return QSP_FALSE;
    if (nameIndex <= 0) /* empty names aren't allowed */
    {
        *res = 0;
        return QSP_TRUE;
    }
    slot = qspGetLocSlot(nameIndex);
    if (*slot)
    {
        *res = 0;
        return QSP_TRUE;
    }
    if (qspLocsCount >= qspLocsCapacity)
    {
        if (!qspResizeLocs(qspLocsCapacity * 2))
            return QSP_FALSE;
        slot = qspGetEmptyLocSlot(nameIndex);
    }
    /* Create a new location */
    loc = (QSPLocation *)malloc(sizeof(QSPLocation));
    if (!loc)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    if (!qspCopyToNewText(name, &loc->Name))
    {
        free(loc);
        return QSP_FALSE;
    }
    loc->NameIndex = nameIndex;
    loc->FileIndex = -1;
    loc->Desc = qspNullString;
    loc->OnVisitCode = 0;
    loc->Actions = 0;
    loc->ActionsCount = 0;
    loc->RefsCount = 1;
    qspLocs[qspLocsCount++] = loc;
    *slot = loc;
    *res = loc;
    return QSP_TRUE;
}

QSP_BOOL qspGetLocNameIndex(QSPString name, QSP_BOOL toIntern, int *res)
{
    return qspGetNameIndex(qspDelSpc(name), toIntern, res);
}

QSP_BOOL qspGetLocNameIndexByArg(QSPVariant *arg, QSP_BOOL toIntern, int *res)
{
    switch (QSP_BASETYPE(arg->Type))
    {
    case QSP_TYPE_LOCREF:
        *res = QSP_PINDEX(arg);
        return QSP_TRUE;
    case QSP_TYPE_TUPLE:
        {
            QSPString name;
            if (!qspGetTupleAsString(QSP_PTUPLE(arg), &name))
                return QSP_FALSE;
            if (!qspGetLocNameIndex(name, toIntern, res))
            {
                qspFreeString(&name);
                return QSP_FALSE;
            }
            qspFreeString(&name);
            return QSP_TRUE;
        }
    case QSP_TYPE_NUM:
        {
            QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
            return qspGetLocNameIndex(qspNumToStr(buf, QSP_PNUM(arg)), toIntern, res);
        }
    case QSP_TYPE_STR:
        return qspGetLocNameIndex(QSP_PSTR(arg), toIntern, res);
    }
    *res = 0;
    return QSP_TRUE;
}

QSPLocation *qspGetLoc(int nameIndex)
{
    if (nameIndex > 0) /* empty names aren't allowed */
        return *qspGetLocSlot(nameIndex);
    return 0;
}

QSP_BOOL qspGetLocByName(QSPString name, QSPLocation **res)
{
    int nameIndex;
    if (!qspGetLocNameIndex(name, QSP_FALSE, &nameIndex))
        return QSP_FALSE;
    *res = qspGetLoc(nameIndex);
    return QSP_TRUE;
}

INLINE void qspAddBaseDescAndActions(QSPLocation *loc)
{
    QSPString text;
    QSPLocAct *curAct;
    int i, endLine, oldLocationState;
    /* Update base description */
    if (!qspIsEmpty(loc->Desc))
    {
        if (!qspFormatText(loc->Desc, &text))
            return;
        if (!qspAddBufText(&qspCurDesc, text))
        {
            qspFreeString(&text);
            return;
        }
        if (!qspIsEmpty(text))
            qspCurWindowsChangedState |= QSP_WIN_MAIN;
        qspFreeString(&text);
    }
    /* Update base actions */
    oldLocationState = qspLocationState;
    for (i = 0, curAct = loc->Actions; i < loc->ActionsCount; ++i, ++curAct)
    {
        if (qspIsEmpty(curAct->Desc)) break;
        qspRunActIndex = i;
        if (!qspFormatText(curAct->Desc, &text))
            return;
        endLine = (curAct->OnPressCode ? curAct->OnPressCode->LinesCount : 0);
        if (qspIsAnyString(curAct->Image))
            qspAddAction(text, curAct->Image, curAct->OnPressCode, 0, endLine);
        else
            qspAddAction(text, qspNullString, curAct->OnPressCode, 0, endLine);
        qspFreeString(&text);
        if (qspLocationState != oldLocationState) return;
    }
}

INLINE void qspExecLocation(QSPLocation *loc, QSP_BOOL toChangeDesc)
{
    QSPRunState oldState;
    int oldLocationState = qspLocationState;
    /* Switch the current state */
    qspSaveRunState(&oldState);
    qspUpdateLocation(&qspRunLoc, loc);
    if (toChangeDesc && qspCurDesc.Len > 0)
    {
        qspClearBufString(&qspCurDesc);
        qspCurWindowsChangedState |= QSP_WIN_MAIN;
    }
    if (qspIsDebug)
    {
        /* Trigger debugger only if we have base description or base actions */
        if (!qspIsEmpty(loc->Desc) || loc->ActionsCount)
        {
            qspCallDebug(qspNullString);
            if (qspLocationState != oldLocationState)
            {
                qspUpdateLocation(&qspRunLoc, 0);
                qspRestoreRunState(&oldState);
                return;
            }
        }
    }
    qspAddBaseDescAndActions(loc);
    if (qspLocationState != oldLocationState)
    {
        qspUpdateLocation(&qspRunLoc, 0);
        qspRestoreRunState(&oldState);
        return;
    }
    /* Execute the code */
    if (loc->OnVisitCode)
    {
        qspRunActIndex = -1;
        qspRunCode = loc->OnVisitCode;
        qspExecCode(loc->OnVisitCode, 0, loc->OnVisitCode->LinesCount, 0);
    }
    /* Restore the old state */
    qspUpdateLocation(&qspRunLoc, 0);
    qspRestoreRunState(&oldState);
}

void qspExecLocWithArgs(int nameIndex, QSPVariant *args, QSP_TINYINT argsCount, QSP_BOOL toMoveArgs, QSPVariant *res)
{
    int oldLocalScopeBase, oldLocationState;
    QSPLocation *loc = qspGetLoc(nameIndex);
    if (!loc)
    {
        qspSetError(QSP_ERR_LOCNOTFOUND);
        return;
    }
    if (qspCurCallDepth >= QSP_MAXCALLDEPTH)
    {
        qspSetError(QSP_ERR_CALLDEPTH);
        return;
    }
    if (!qspAllocateLocalScopeWithArgs(args, argsCount, toMoveArgs, &oldLocalScopeBase)) return;

    oldLocationState = qspLocationState;
    ++qspCurCallDepth;
    qspExecLocation(loc, QSP_FALSE);
    --qspCurCallDepth;
    if (qspLocationState != oldLocationState) return;

    if (res && !qspApplyResult(res)) return;
    qspReleaseLocalScope(oldLocalScopeBase);
}

void qspExecLocByNameWithArgs(QSPString name, QSPVariant *args, QSP_TINYINT argsCount, QSP_BOOL toMoveArgs, QSPVariant *res)
{
    int nameIndex;
    if (!qspGetLocNameIndex(name, QSP_FALSE, &nameIndex)) return;
    qspExecLocWithArgs(nameIndex, args, argsCount, toMoveArgs, res);
}

void qspExecLocByArgWithArgs(QSPVariant *arg, QSPVariant *args, QSP_TINYINT argsCount, QSP_BOOL toMoveArgs, QSPVariant *res)
{
    int nameIndex;
    if (!qspGetLocNameIndexByArg(arg, QSP_FALSE, &nameIndex))
        return;
    qspExecLocWithArgs(nameIndex, args, argsCount, toMoveArgs, res);
}

void qspExecLocByVarNameWithArgs(QSPString name, QSPVariant *args, QSP_TINYINT argsCount)
{
    QSPVarData *varData;
    QSPString locName;
    int oldLocalVarsBase, ind, oldLocationState;
    /* Hide local variables */
    oldLocalVarsBase = qspHideLocalVars();
    /* We execute all locations specified in the array */
    oldLocationState = qspLocationState;
    ind = 0;
    while (1)
    {
        /* The variable might be updated during the previous code execution */
        if (!qspFindVarDataByName(name, &varData)) return;
        if (!varData) break;
        if (ind >= varData->ValsCount) break;
        if (!QSP_ISSTR(varData->Values[ind].Type)) break;
        locName = QSP_STR(varData->Values[ind]);
        if (!qspIsAnyString(locName)) break;
        qspExecLocByNameWithArgs(locName, args, argsCount, QSP_FALSE, 0);
        if (qspLocationState != oldLocationState) return;
        ++ind;
    }
    qspRestoreHiddenLocalVars(oldLocalVarsBase);
}

void qspNavigateToLocation(QSPLocation *loc, QSP_BOOL toChangeDesc, QSPVariant *args, QSP_TINYINT argsCount)
{
    int oldLocalScopeBase, oldLocationState;
    if (qspCurCallDepth >= QSP_MAXCALLDEPTH)
    {
        qspSetError(QSP_ERR_CALLDEPTH);
        return;
    }
    /* We assign global ARGS here */
    if (!qspSetArgs(args, argsCount)) return;
    qspUpdateLocation(&qspCurLoc, loc);
    /* Restore global variables */
    qspClearLocalVars();

    qspClearAllActions(QSP_FALSE);
    ++qspLocationState;
    if (toChangeDesc) ++qspFullRefreshCount;
    oldLocalScopeBase = qspAllocateLocalScope();

    oldLocationState = qspLocationState;
    ++qspCurCallDepth;
    qspExecLocation(loc, toChangeDesc);
    --qspCurCallDepth;
    if (qspLocationState != oldLocationState) return;

    qspReleaseLocalScope(oldLocalScopeBase);
    qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_NEWLOC), args, argsCount);
}
