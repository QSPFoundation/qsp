/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "../../declarations.h"

#ifdef _DEFAULT_BINDING

#include "../../actions.h"
#include "../../callbacks.h"
#include "../../common.h"
#include "../../errors.h"
#include "../../game.h"
#include "../../locations.h"
#include "../../mathops.h"
#include "../../menu.h"
#include "../../names.h"
#include "../../objects.h"
#include "../../statements.h"
#include "../../text.h"
#include "../../time.h"
#include "../../tuples.h"
#include "../../variables.h"
#include "../../variant.h"

QSPString QSPStringFromPair(QSP_CHAR *start, QSP_CHAR *end)
{
    return qspStringFromPair(start, end);
}

QSPString QSPStringFromLen(QSP_CHAR *start, int length)
{
    return qspStringFromLen(start, length);
}

QSPString QSPStringFromC(QSP_CHAR *s)
{
    return qspStringFromC(s);
}

INLINE int qspGetLinesInfo(QSPLineOfCode *line, int linesCount, QSPLineInfo *lines, int linesBufSize)
{
    int i;
    for (i = 0; i < linesCount && i < linesBufSize; ++i, ++line)
    {
        lines[i].Line = line->Str;
        lines[i].LineNum = line->LineNum;
    }
    return linesCount;
}
/* ------------------------------------------------------------ */
/* Debugger */

/* Enable the debugger */
void QSPEnableDebugMode(QSP_BOOL isDebug)
{
    qspIsDebug = isDebug;
}
/* Get current execution state */
void QSPGetCurStateData(QSPString *loc, int *actIndex, int *lineNum, int *intLineNum)
{
    *loc = (qspRunLoc ? qspRunLoc->Name : qspNullString);
    *actIndex = qspRunActIndex;
    *lineNum = qspGetTopLineNum();
    *intLineNum = qspGetIntLineNum();
}
/* Get currently executed code */
int QSPGetCurStateCode(QSPLineInfo *lines, int linesBufSize)
{
    QSPCodeBlock *code = qspRunCode;
    if (code) return qspGetLinesInfo(code->Lines, code->LinesCount, lines, linesBufSize);
    return -1;
}
/* Get names of all locations */
int QSPGetLocationNames(QSPString *locNames, int namesBufSize)
{
    int i;
    for (i = 0; i < qspLocsCount && i < namesBufSize; ++i)
        locNames[i] = qspLocs[i]->Name;
    return qspLocsCount;
}
/* Get base description of the specified location */
QSPString QSPGetLocationDesc(QSPString locName)
{
    QSPLocation *loc;
    if (!qspGetLocByName(locName, &loc)) return qspNullString;
    if (loc) return loc->Desc;
    return qspNullString;
}
/* Get base actions of the specified location */
int QSPGetLocationActions(QSPString locName, QSPListItem *actions, int actionsBufSize)
{
    QSPLocation *loc;
    if (!qspGetLocByName(locName, &loc)) return -1;
    if (loc)
    {
        int i;
        for (i = 0; i < loc->ActionsCount && i < actionsBufSize; ++i)
        {
            actions[i].Name = loc->Actions[i].Desc;
            actions[i].Image = loc->Actions[i].Image;
        }
        return loc->ActionsCount;
    }
    return -1;
}
/* Get code of the base action of the specified location */
int QSPGetLocationActionCode(QSPString locName, int actionIndex, QSPLineInfo *lines, int linesBufSize)
{
    QSPLocation *loc;
    if (!qspGetLocByName(locName, &loc)) return -1;
    if (loc && actionIndex >= 0 && actionIndex < loc->ActionsCount)
    {
        QSPCodeBlock *code = loc->Actions[actionIndex].OnPressCode;
        if (code) return qspGetLinesInfo(code->Lines, code->LinesCount, lines, linesBufSize);
    }
    return -1;
}
/* Get code of the specified location */
int QSPGetLocationCode(QSPString locName, QSPLineInfo *lines, int linesBufSize)
{
    QSPLocation *loc;
    if (!qspGetLocByName(locName, &loc)) return -1;
    if (loc)
    {
        QSPCodeBlock *code = loc->OnVisitCode;
        if (code) return qspGetLinesInfo(code->Lines, code->LinesCount, lines, linesBufSize);
    }
    return -1;
}
/* Get code of the current action */
int QSPGetActionCode(int actionIndex, QSPLineInfo *lines, int linesBufSize)
{
    if (actionIndex >= 0 && actionIndex < qspCurActsCount)
    {
        QSPCurAct *action = qspCurActions + actionIndex;
        QSPCodeBlock *code = action->OnPressCode;
        if (code) return qspGetLinesInfo(code->Lines + action->OnPressStartLine, action->OnPressLinesCount, lines, linesBufSize);
    }
    return -1;
}
/* ------------------------------------------------------------ */
/* Version details */

/* Get version of the libqsp */
QSPString QSPGetVersion(void)
{
    return QSP_STATIC_STR(QSP_VER);
}
/* Get build datetime of the libqsp */
QSPString QSPGetCompiledDateTime(void)
{
    return QSP_STATIC_STR(QSP_FMT(__DATE__) QSP_FMT(", ") QSP_FMT(__TIME__));
}
/* ------------------------------------------------------------ */
/* Get name of the current location */
QSPString QSPGetCurLocation(void)
{
    return (qspCurLoc ? qspCurLoc->Name : qspNullString);
}
/* ------------------------------------------------------------ */
/* Main description */

/* Get text of the main description */
QSPString QSPGetMainDesc(void)
{
    return qspBufStringToString(qspCurDesc);
}
/* ------------------------------------------------------------ */
/* Additional description */

/* Get text of the additional description */
QSPString QSPGetVarsDesc(void)
{
    return qspBufStringToString(qspCurVars);
}
/* ------------------------------------------------------------ */
/* Synchronize the value of the text input control */
QSP_BOOL QSPSetInputStrText(QSPString val)
{
    return qspUpdateText(&qspCurInput, val);
}
/* ------------------------------------------------------------ */
/* Actions */

/* Get current actions */
int QSPGetActions(QSPListItem *items, int itemsBufSize)
{
    int i;
    for (i = 0; i < qspCurActsCount && i < itemsBufSize; ++i)
    {
        items[i].Name = qspCurActions[i].Desc;
        items[i].Image = qspCurActions[i].Image;
    }
    return qspCurActsCount;
}
/* Set index of the selected action */
QSP_BOOL QSPSetSelActionIndex(int ind, QSP_BOOL toRefreshUI)
{
    if (ind >= 0 && ind < qspCurActsCount && ind != qspCurSelAction)
    {
        qspPrepareExecution(QSP_FALSE);
        qspCurSelAction = ind;
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_ACTSELECTED), 0, 0);
        if (qspErrorNum) return QSP_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return QSP_TRUE;
}
/* Execute the selected action */
QSP_BOOL QSPExecuteSelActionCode(QSP_BOOL toRefreshUI)
{
    if (qspCurSelAction >= 0)
    {
        qspPrepareExecution(QSP_FALSE);
        qspExecAction(qspCurSelAction);
        if (qspErrorNum) return QSP_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return QSP_TRUE;
}
/* Get index of the selected action */
int QSPGetSelActionIndex(void)
{
    return qspCurSelAction;
}
/* ------------------------------------------------------------ */
/* Objects */

/* Get current objects */
int QSPGetObjects(QSPObjectItem *items, int itemsBufSize)
{
    int i;
    for (i = 0; i < qspCurObjsCount && i < itemsBufSize; ++i)
    {
        if (!qspGetObjectInfoByIndex(i, items + i))
            return 0;
    }
    return qspCurObjsCount;
}
/* Set index of the selected object */
QSP_BOOL QSPSetSelObjectIndex(int ind, QSP_BOOL toRefreshUI)
{
    if (ind >= 0 && ind < qspCurObjsCount && ind != qspCurSelObject)
    {
        qspPrepareExecution(QSP_FALSE);
        qspCurSelObject = ind;
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_OBJSELECTED), 0, 0);
        if (qspErrorNum) return QSP_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return QSP_TRUE;
}
/* Get index of the selected object */
int QSPGetSelObjectIndex(void)
{
    return qspCurSelObject;
}
/* ------------------------------------------------------------ */
/* Get the state of changes per window */
int QSPGetWindowsChangedState(void)
{
    return qspCurWindowsChangedState;
}
/* Synchronize visibility of a region of the UI */
void QSPShowWindow(int type, QSP_BOOL toShow)
{
    qspSetWindowState(type, toShow);
}
/* ------------------------------------------------------------ */
/* Variables */

/* Get the number of items in an array */
QSP_BOOL QSPGetVarValuesCount(QSPString name, int *count)
{
    QSPVarData *varData;
    if (!qspFindVarDataByName(name, &varData)) return QSP_FALSE;
    if (varData)
    {
        *count = varData->ValsCount;
        return QSP_TRUE;
    }
    *count = 0;
    return QSP_FALSE;
}
/* Get index of an item by key */
QSP_BOOL QSPGetVarIndexByKey(QSPString name, QSPVariant key, int *ind)
{
    QSPVarData *varData;
    if (!qspFindVarDataByName(name, &varData)) return QSP_FALSE;
    if (varData)
    {
        int arrIndex = qspGetVarItemIndex(varData, key);
        if (arrIndex >= 0 && arrIndex < varData->ValsCount)
        {
            *ind = arrIndex;
            return QSP_TRUE;
        }
    }
    *ind = -1;
    return QSP_FALSE;
}
/* Get value & key of the specified array item, both are optional */
QSP_BOOL QSPGetVarValue(QSPString name, int ind, QSPVariant *value, QSPVariant *key)
{
    QSPVarData *varData;
    if (!qspFindVarDataByName(name, &varData)) return QSP_FALSE;
    if (varData && ind >= 0 && ind < varData->ValsCount)
    {
        if (value) *value = varData->Values[ind];
        if (key)
        {
            int keyIndex = qspGetVarKeyIndex(varData, ind);
            *key = (keyIndex >= 0 ? varData->Keys[keyIndex].Key : qspGetEmptyVariant(QSP_TYPE_UNDEF));
        }
        return QSP_TRUE;
    }

    if (value) *value = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    if (key) *key = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    return QSP_FALSE;
}
/* Get index of a name */
int QSPGetNameIndex(QSPString name, QSP_BOOL toIntern)
{
    int nameIndex;
    if (!qspGetNameIndex(name, toIntern, &nameIndex))
        return 0;
    return nameIndex;
}
/* Get name by index */
QSPString QSPGetName(int nameIndex)
{
    return qspGetNameText(nameIndex);
}
/* Get display string of the specified value */
QSP_BOOL QSPConvertValueToString(QSPVariant value, QSP_CHAR *buf, int bufSize)
{
    int resLen;
    QSPString res;
    if (!qspGetVariantAsString(&value, &res)) return QSP_FALSE;
    resLen = qspStrLen(res);
    if (resLen >= bufSize) resLen = bufSize - 1;
    if (resLen) memcpy(buf, res.Str, resLen * sizeof(QSP_CHAR));
    buf[resLen] = 0;
    qspFreeString(&res);
    return QSP_TRUE;
}
/* Get numeric value of the specified array item */
QSP_BOOL QSPGetNumVarValue(QSPString name, int ind, QSP_BIGINT *res)
{
    return qspGetVarNumValue(name, ind, res);
}
/* Get string value of the specified array item */
QSP_BOOL QSPGetStrVarValue(QSPString name, int ind, QSP_CHAR *buf, int bufSize)
{
    int resLen;
    QSPString res;
    if (!qspGetVarStrValue(name, ind, &res)) return QSP_FALSE;
    resLen = qspStrLen(res);
    if (resLen >= bufSize) resLen = bufSize - 1;
    if (resLen) memcpy(buf, res.Str, resLen * sizeof(QSP_CHAR));
    buf[resLen] = 0;
    qspFreeString(&res);
    return QSP_TRUE;
}
/* ------------------------------------------------------------ */
/* Code execution */

/* Execute a line of code */
QSP_BOOL QSPExecString(QSPString s, QSP_BOOL toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    qspExecStringAsCode(s);
    if (qspErrorNum) return QSP_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* Calculate string value of an expression (causes execution of code) */
QSP_BOOL QSPCalculateStrExpression(QSPString s, QSP_CHAR *buf, int bufSize, QSP_BOOL toRefreshUI)
{
    int resLen;
    QSPVariant value;
    qspPrepareExecution(QSP_FALSE);
    if (!qspCalculateExprValue(s, &value))
        value = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    if (qspErrorNum) return QSP_FALSE;
    if (!qspConvertVariantTo(&value, QSP_TYPE_STR))
    {
        qspFreeVariant(&value);
        return QSP_FALSE;
    }
    resLen = qspStrLen(QSP_STR(value));
    if (resLen >= bufSize) resLen = bufSize - 1;
    if (resLen) memcpy(buf, QSP_STR(value).Str, resLen * sizeof(QSP_CHAR));
    buf[resLen] = 0;
    qspFreeVariant(&value);
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* Calculate numeric value of an expression (causes execution of code) */
QSP_BOOL QSPCalculateNumExpression(QSPString s, QSP_BIGINT *res, QSP_BOOL toRefreshUI)
{
    QSPVariant value;
    qspPrepareExecution(QSP_FALSE);
    if (!qspCalculateExprValue(s, &value))
        value = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    if (qspErrorNum) return QSP_FALSE;
    if (!qspConvertVariantTo(&value, QSP_TYPE_NUM))
    {
        qspFreeVariant(&value);
        return QSP_FALSE;
    }
    *res = QSP_NUM(value);
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* Execute code of the specified location */
QSP_BOOL QSPExecLocationCode(QSPString name, QSP_BOOL toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    qspExecLocByNameWithArgs(name, 0, 0, QSP_TRUE, 0);
    if (qspErrorNum) return QSP_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* Execute code of the special "COUNTER" location */
QSP_BOOL QSPExecCounter(QSP_BOOL toRefreshUI)
{
    if (!qspIsInCallback)
    {
        qspPrepareExecution(QSP_FALSE);
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_COUNTER), 0, 0);
        if (qspErrorNum) return QSP_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return QSP_TRUE;
}
/* Execute code of the special "USERCOM" location */
QSP_BOOL QSPExecUserInput(QSP_BOOL toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_USERCOMMAND), 0, 0);
    if (qspErrorNum) return QSP_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* ------------------------------------------------------------ */
/* Errors */

/* Get details of the last error */
QSPErrorInfo QSPGetLastErrorData(void)
{
    return qspLastError;
}
/* Get error description by numeric code */
QSPString QSPGetErrorDesc(int errorNum)
{
    return qspGetErrorDesc(errorNum);
}
/* ------------------------------------------------------------ */
/* Game controls */

/* Load a new game from data */
QSP_BOOL QSPLoadGameWorldFromData(const void *data, int dataSize)
{
    qspPrepareExecution(QSP_FALSE);
    return qspOpenGame((void *)data, dataSize);
}
/* Include a game file from data */
QSP_BOOL QSPIncludeGameWorldFromData(const void *data, int dataSize)
{
    qspPrepareExecution(QSP_FALSE);
    return qspIncludeGame((void *)data, dataSize);
}
/* Remove the game data included by the host */
void QSPRemoveIncludedGameWorld(void)
{
    qspPrepareExecution(QSP_FALSE);
    qspRemoveIncludedGames(-1, -1);
}
/* Save game state to a buffer */
QSP_BOOL QSPSaveGameAsData(void *buf, int *bufSize, QSP_BOOL toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    if (!qspSaveGameStatus(buf, bufSize, QSP_TRUE))
    {
        if (*bufSize)
        {
            /* Happens when we passed insufficient buffer, the new value contains required buffer size */
            /* We have to reserve some extra space to account for game updates during subsequent calls */
            size_t newBufSize = (size_t)*bufSize + QSP_SAVEDGAMEDATAEXTRASPACE;
            if (newBufSize > QSP_MAX_ITEMS(unsigned char))
            {
                qspSetError(QSP_ERR_MEMORY);
                *bufSize = 0;
                return QSP_FALSE;
            }
            *bufSize = (int)newBufSize;
        }
        return QSP_FALSE;
    }
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* Load game state from data */
QSP_BOOL QSPOpenSavedGameFromData(const void *data, int dataSize, QSP_BOOL toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    if (!qspOpenGameStatus((void *)data, dataSize)) return QSP_FALSE;
    if (qspErrorNum) return QSP_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* Restart current game */
QSP_BOOL QSPRestartGame(QSP_BOOL toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    if (!qspRestartGame(QSP_TRUE)) return QSP_FALSE;
    if (qspErrorNum) return QSP_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return QSP_TRUE;
}
/* ------------------------------------------------------------ */
/* Configure callbacks */
void QSPSetCallback(int type, QSP_CALLBACK func)
{
    qspSetCallback(type, func);
}
/* ------------------------------------------------------------ */
/* Initialization of the engine */
QSP_BOOL QSPInit(unsigned int seed)
{
#ifdef MEMWATCH
    mwInit();
#endif
    if (!qspInitRuntime(seed))
    {
#ifdef MEMWATCH
        mwTerm();
#endif
        return QSP_FALSE;
    }
    return QSP_TRUE;
}
/* Deallocate all resources */
void QSPTerminate(void)
{
    qspTerminateRuntime();
#ifdef MEMWATCH
    mwTerm();
#endif
}

#endif
