/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "mathops.h"
#include "actions.h"
#include "callbacks.h"
#include "codetools.h"
#include "common.h"
#include "errors.h"
#include "game.h"
#include "locations.h"
#include "memory.h"
#include "objects.h"
#include "regexp.h"
#include "statements.h"
#include "text.h"
#include "time.h"
#include "tuples.h"
#include "variables.h"
#include "variant.h"

QSPMathOperation qspOps[QSP_OP_LASTOPERATION];
QSPMathOpName qspOpsNames[QSP_MATHOPSLEVELS][QSP_MAXMATHOPSNAMES];
int qspOpsNamesCounts[QSP_MATHOPSLEVELS];
int qspOpMaxLen = 0;

QSPCachedMathExpsBucket qspCachedMathExps[QSP_CACHEDEXPRBUCKETS];

INLINE void qspAddOperation(QSP_TINYINT opCode, QSP_TINYINT priority, QSP_FUNCTION func, QSP_TINYINT resType, QSP_TINYINT minArgs, int maxArgs, ...);
INLINE void qspAddOpName(QSP_TINYINT opCode, QSP_CHAR *opName, int level, QSP_BOOL hasTypePrefix);
INLINE int qspMathOpsCompare(const void *opName1, const void *opName2);
INLINE int qspMathOpStringFullCompare(const void *name, const void *compareTo);
INLINE int qspMathOpStringCompare(const void *name, const void *compareTo);
INLINE QSP_TINYINT qspFunctionOpCode(QSPString funName, QSP_TINYINT *varType);
INLINE QSP_TINYINT qspOperatorOpCode(QSPString *expr);
INLINE QSP_BOOL qspGetCodeBlock(QSPString *expr, QSPString *res);
INLINE QSP_BOOL qspParseRecordName(QSPString *s, QSPField *field, QSPString *code);
INLINE QSPMathLevel *qspPushOperationToStack(QSPMathLevel *levels, int *opSp, QSP_TINYINT opCode, QSP_TINYINT varType);
INLINE QSP_BOOL qspStoreValue(QSPMathExp *expression, QSPVariant v, unsigned short *res);
INLINE QSPMathCompiledOp *qspAppendOperationToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, QSP_TINYINT argsCount, QSP_TINYINT varType);
INLINE QSPMathCompiledOp *qspAppendValueToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, QSPVariant v);
INLINE QSPMathCompiledOp *qspAppendVarItemToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, int nameIndex, QSP_TINYINT varType);
INLINE QSP_BOOL qspStartFormatPart(QSPMathExp *expression, QSP_TINYINT *partsCount);
INLINE QSP_BOOL qspAppendFormatText(QSPMathExp *expression, QSP_TINYINT *partsCount, QSPString text);
INLINE QSP_BOOL qspAppendFormatToCompiled(QSPMathExp *expression, QSPString text);
INLINE QSP_BOOL qspAppendRecordFieldToCompiled(QSPMathExp *expression, QSPMathLevel *level, QSPField *field, QSPString code);
INLINE QSP_BOOL qspAppendTupleToCompiled(QSPMathExp *expression, QSPMathLevel *level);
INLINE QSP_TINYINT qspPrepareFieldsOperation(QSPMathExp *expression, int groupEnd, QSP_TINYINT *varType);
INLINE QSP_BOOL qspAppendFieldsToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, QSP_TINYINT varType, QSPField *fields, QSPString *dynamicNames, int count);
INLINE QSP_BOOL qspAppendExpressionToCompiled(QSPMathExp *expression, QSPString s);
INLINE QSP_BOOL qspConvertLiteralArgs(QSPMathExp *expression);
INLINE int qspSkipMathValue(QSPMathExp *expression, int itemIndex);
INLINE QSP_BOOL qspCalculateArgumentValue(QSPMathExp *expression, int itemIndex, QSP_TINYINT type, QSPVariant *res);
INLINE QSP_BOOL qspCalculateFormatValue(QSPMathExp *expression, int *argIndices, QSP_TINYINT argsCount, QSPVariant *res);
INLINE QSP_BOOL qspCalculateDynamicNames(QSPMathExp *expression, QSPTuple names, int *argIndices, QSPField *fields);
INLINE QSP_BOOL qspCalculateDynamicFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int *argIndices, QSPVariant *res);
INLINE QSP_BOOL qspCalculateDynamicInlineFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int *argIndices, QSPVariant *res);
INLINE QSP_BOOL qspCalculateStaticFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int baseIndex, QSPVariant *res);
INLINE QSP_BOOL qspCalculateStaticInlineFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int baseIndex, QSPVariant *res);
INLINE QSP_BOOL qspConvertRecordValues(QSPVariant *values, QSPField *fields, int count);
INLINE QSP_BOOL qspMoveValuesToRecord(QSPVariant *values, int count, QSPTuple names, QSPTuple *res);
INLINE QSP_BOOL qspCompileMathExpFromText(QSPString s, QSPMathExp **res);
INLINE QSP_BOOL qspGetCachedMathExp(QSPString s, QSPMathExp **res);
INLINE void qspFunctionLen(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionIsNum(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionStrComp(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionStrFind(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionStrPos(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionInstr(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionMid(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionReplace(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionArrType(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionArrKey(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionArrItem(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionArrPos(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionArrComp(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionArrPack(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionMin(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionMax(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionRand(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionRGB(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionDesc(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionGetObj(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionIsPlay(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionQspVer(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionFunc(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);
INLINE void qspFunctionDynEval(QSPVariant *args, QSP_TINYINT count, QSPVariant *res);

INLINE void qspAddOperation(QSP_TINYINT opCode, QSP_TINYINT priority, QSP_FUNCTION func, QSP_TINYINT resType, QSP_TINYINT minArgs, int maxArgs, ...)
{
    qspOps[opCode].Priority = priority;
    qspOps[opCode].Func = func;
    qspOps[opCode].ResType = resType;
    qspOps[opCode].MinArgsCount = minArgs;
    qspOps[opCode].MaxArgsCount = (QSP_TINYINT)maxArgs;
    qspOps[opCode].HasTypedArgs = QSP_FALSE;
    if (maxArgs > 0)
    {
        int i;
        va_list marker;
        QSP_BOOL hasTypedArgs = QSP_FALSE, isFinished = QSP_FALSE;
        QSP_TINYINT curType, lastType = QSP_TYPE_UNDEF;
        va_start(marker, maxArgs);
        for (i = 0; i < maxArgs; ++i)
        {
            if (!isFinished)
            {
                curType = (QSP_TINYINT)va_arg(marker, int);
                if (curType == QSP_TYPE_TERM)
                    isFinished = QSP_TRUE; /* use lastType for the rest of arguments */
                else
                    lastType = curType;
            }
            qspOps[opCode].ArgsTypes[i] = lastType;
            hasTypedArgs = hasTypedArgs || QSP_ISDEF(lastType);
        }
        va_end(marker);
        qspOps[opCode].HasTypedArgs = hasTypedArgs;
    }
}

INLINE void qspAddOpName(QSP_TINYINT opCode, QSP_CHAR *opName, int level, QSP_BOOL hasTypePrefix)
{
    int itemInd, nameLen;
    QSPString name = qspStringFromC(opName);
    nameLen = qspStrLen(name);
    if (nameLen > qspOpMaxLen) qspOpMaxLen = nameLen;

    itemInd = qspOpsNamesCounts[level]++;
    qspOpsNames[level][itemInd].Name = name;
    qspOpsNames[level][itemInd].Code = opCode;
    qspOpsNames[level][itemInd].HasTypePrefix = hasTypePrefix;
}

INLINE int qspMathOpsCompare(const void *opName1, const void *opName2)
{
    return qspStrsCompare(((QSPMathOpName *)opName1)->Name, ((QSPMathOpName *)opName2)->Name);
}

INLINE int qspMathOpStringFullCompare(const void *name, const void *compareTo)
{
    return qspStrsCompare(*(QSPString *)name, ((QSPMathOpName *)compareTo)->Name);
}

INLINE int qspMathOpStringCompare(const void *name, const void *compareTo)
{
    QSPMathOpName *opName = (QSPMathOpName *)compareTo;
    return qspStrsPartCompare(*(QSPString *)name, opName->Name);
}

void qspInitMath(void)
{
    /*
    Format:
        qspAddOperation(
            Operation,
            Priority,
            Handler,
            Result type,
            Minimum arguments' count,
            Maximum arguments' count,
            Arguments' types [optional, QSP_TYPE_TERM to use the last known type for the rest of arguments]
        );
    */
    int i;
    for (i = 0; i < QSP_MATHOPSLEVELS; ++i) qspOpsNamesCounts[i] = 0;
    qspOpMaxLen = 0;
    qspAddOperation(QSP_OP_START, 127, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_END, 0, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_OPENROUNDBRACKET, 127, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_CLOSEROUNDBRACKET, 0, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_OPENSQUAREBRACKET, 127, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_CLOSESQUAREBRACKET, 0, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_TUPLE, 127, 0, QSP_TYPE_TUPLE, 0, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_RECORD, 127, 0, QSP_TYPE_TUPLE, 0, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_FIELD, 127, 0, QSP_TYPE_UNDEF, 1, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_INLINEFIELD, 127, 0, QSP_TYPE_UNDEF, 1, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_VALUE, 0, 0, QSP_TYPE_UNDEF, 0, 0);

    qspAddOperation(QSP_OP_NEGATION, 18, 0, QSP_TYPE_UNDEF, 1, 1, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_AFFIRMATION, 18, 0, QSP_TYPE_UNDEF, 1, 1, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_APPEND, 12, 0, QSP_TYPE_UNDEF, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_ADD, 14, 0, QSP_TYPE_UNDEF, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_SUB, 14, 0, QSP_TYPE_UNDEF, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_MUL, 17, 0, QSP_TYPE_UNDEF, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_DIV, 17, 0, QSP_TYPE_UNDEF, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_MOD, 16, 0, QSP_TYPE_NUM, 2, 2, QSP_TYPE_NUM, QSP_TYPE_NUM);

    qspAddOperation(QSP_OP_AND, 7, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_BOOL, QSP_TYPE_BOOL);
    qspAddOperation(QSP_OP_OR, 6, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_BOOL, QSP_TYPE_BOOL);
    qspAddOperation(QSP_OP_NOT, 8, 0, QSP_TYPE_BOOL, 1, 1, QSP_TYPE_BOOL);
    qspAddOperation(QSP_OP_NE, 10, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_LEQ, 10, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_GEQ, 10, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_EQ, 10, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_LT, 10, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_GT, 10, 0, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_IIF, 30, 0, QSP_TYPE_UNDEF, 3, 3, QSP_TYPE_BOOL, QSP_TYPE_UNDEF, QSP_TYPE_UNDEF);

    qspAddOperation(QSP_OP_MIN, 30, qspFunctionMin, QSP_TYPE_UNDEF, 1, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_MAX, 30, qspFunctionMax, QSP_TYPE_UNDEF, 1, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_RAND, 30, qspFunctionRand, QSP_TYPE_NUM, 1, 3, QSP_TYPE_NUM, QSP_TYPE_NUM, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_RND, 30, 0, QSP_TYPE_NUM, 0, 0);

    qspAddOperation(QSP_OP_ARRSIZE, 30, 0, QSP_TYPE_NUM, 1, 1, QSP_TYPE_VARREF);
    qspAddOperation(QSP_OP_ARRTYPE, 30, qspFunctionArrType, QSP_TYPE_STR, 1, 3, QSP_TYPE_VARREF, QSP_TYPE_UNDEF, QSP_TYPE_TUPLE);
    qspAddOperation(QSP_OP_ARRKEY, 30, qspFunctionArrKey, QSP_TYPE_UNDEF, 1, 2, QSP_TYPE_VARREF, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_ARRITEM, 30, qspFunctionArrItem, QSP_TYPE_UNDEF, 1, 3, QSP_TYPE_VARREF, QSP_TYPE_UNDEF, QSP_TYPE_TUPLE);
    qspAddOperation(QSP_OP_INLINEFIRSTARRITEM, 30, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_INLINELASTARRITEM, 30, 0, QSP_TYPE_UNDEF, 0, 0);
    qspAddOperation(QSP_OP_INLINEINDEXEDARRITEM, 30, 0, QSP_TYPE_UNDEF, 1, 1, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_ARRPACK, 30, qspFunctionArrPack, QSP_TYPE_TUPLE, 1, 3, QSP_TYPE_VARREF, QSP_TYPE_NUM, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_ARRPOS, 30, qspFunctionArrPos, QSP_TYPE_NUM, 2, 3, QSP_TYPE_VARREF, QSP_TYPE_UNDEF, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_ARRCOMP, 30, qspFunctionArrComp, QSP_TYPE_NUM, 2, 3, QSP_TYPE_VARREF, QSP_TYPE_STR, QSP_TYPE_NUM);

    qspAddOperation(QSP_OP_STR, 30, 0, QSP_TYPE_STR, 1, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_FORMAT, 30, 0, QSP_TYPE_STR, 1, QSP_MAXMATHOPARGS, QSP_TYPE_STR, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_VAL, 30, 0, QSP_TYPE_NUM, 1, 1, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_ISNUM, 30, qspFunctionIsNum, QSP_TYPE_BOOL, 1, 1, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_LEN, 30, qspFunctionLen, QSP_TYPE_NUM, 1, 1, QSP_TYPE_UNDEF);
    qspAddOperation(QSP_OP_LCASE, 30, 0, QSP_TYPE_STR, 1, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_UCASE, 30, 0, QSP_TYPE_STR, 1, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_TRIM, 30, 0, QSP_TYPE_STR, 1, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_MID, 30, qspFunctionMid, QSP_TYPE_STR, 2, 3, QSP_TYPE_STR, QSP_TYPE_NUM, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_INSTR, 30, qspFunctionInstr, QSP_TYPE_NUM, 2, 3, QSP_TYPE_STR, QSP_TYPE_STR, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_REPLACE, 30, qspFunctionReplace, QSP_TYPE_STR, 2, 4, QSP_TYPE_STR, QSP_TYPE_STR, QSP_TYPE_STR, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_STRCOMP, 30, qspFunctionStrComp, QSP_TYPE_BOOL, 2, 2, QSP_TYPE_STR, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_STRFIND, 30, qspFunctionStrFind, QSP_TYPE_STR, 2, 3, QSP_TYPE_STR, QSP_TYPE_STR, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_STRPOS, 30, qspFunctionStrPos, QSP_TYPE_NUM, 2, 3, QSP_TYPE_STR, QSP_TYPE_STR, QSP_TYPE_NUM);

    qspAddOperation(QSP_OP_FUNC, 30, qspFunctionFunc, QSP_TYPE_UNDEF, 1, QSP_MAXMATHOPARGS, QSP_TYPE_LOCREF, QSP_TYPE_UNDEF, QSP_TYPE_TERM);
    qspAddOperation(QSP_OP_DYNEVAL, 30, qspFunctionDynEval, QSP_TYPE_UNDEF, 1, QSP_MAXMATHOPARGS, QSP_TYPE_CODE, QSP_TYPE_UNDEF, QSP_TYPE_TERM);

    qspAddOperation(QSP_OP_LOC, 11, 0, QSP_TYPE_BOOL, 1, 1, QSP_TYPE_LOCREF);
    qspAddOperation(QSP_OP_CURLOC, 30, 0, QSP_TYPE_STR, 0, 0);
    qspAddOperation(QSP_OP_DESC, 30, qspFunctionDesc, QSP_TYPE_STR, 1, 1, QSP_TYPE_LOCREF);

    qspAddOperation(QSP_OP_MAINTEXT, 30, 0, QSP_TYPE_STR, 0, 0);
    qspAddOperation(QSP_OP_STATTEXT, 30, 0, QSP_TYPE_STR, 0, 0);
    qspAddOperation(QSP_OP_USERTEXT, 30, 0, QSP_TYPE_STR, 0, 0);
    qspAddOperation(QSP_OP_INPUT, 30, 0, QSP_TYPE_STR, 1, 1, QSP_TYPE_STR);

    qspAddOperation(QSP_OP_OBJ, 11, 0, QSP_TYPE_BOOL, 1, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_SELOBJ, 30, 0, QSP_TYPE_STR, 0, 0);
    qspAddOperation(QSP_OP_GETOBJ, 30, qspFunctionGetObj, QSP_TYPE_STR, 1, 1, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_COUNTOBJ, 30, 0, QSP_TYPE_NUM, 0, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_CUROBJS, 30, 0, QSP_TYPE_CODE, 0, 0);

    qspAddOperation(QSP_OP_SELACT, 30, 0, QSP_TYPE_STR, 0, 0);
    qspAddOperation(QSP_OP_CURACTS, 30, 0, QSP_TYPE_CODE, 0, 0);

    qspAddOperation(QSP_OP_RGB, 30, qspFunctionRGB, QSP_TYPE_NUM, 3, 4, QSP_TYPE_NUM, QSP_TYPE_NUM, QSP_TYPE_NUM, QSP_TYPE_NUM);
    qspAddOperation(QSP_OP_ISPLAY, 30, qspFunctionIsPlay, QSP_TYPE_BOOL, 1, 1, QSP_TYPE_STR);
    qspAddOperation(QSP_OP_MSECSCOUNT, 30, 0, QSP_TYPE_NUM, 0, 0);
    qspAddOperation(QSP_OP_QSPVER, 30, qspFunctionQspVer, QSP_TYPE_STR, 0, 1, QSP_TYPE_STR);

    /* Names */
    qspAddOpName(QSP_OP_CLOSEROUNDBRACKET, QSP_RRBRACK, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_CLOSESQUAREBRACKET, QSP_RSBRACK, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_COMMA, QSP_COMMA, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_FIELD, QSP_FIELDDELIM, 1, QSP_FALSE);

    qspAddOpName(QSP_OP_APPEND, QSP_APPEND, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_ADD, QSP_ADD, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_SUB, QSP_SUB, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_MUL, QSP_MUL, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_DIV, QSP_DIV, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_MOD, QSP_FMT("MOD"), 1, QSP_FALSE);

    qspAddOpName(QSP_OP_AND, QSP_FMT("AND"), 1, QSP_FALSE);
    qspAddOpName(QSP_OP_OR, QSP_FMT("OR"), 1, QSP_FALSE);
    qspAddOpName(QSP_OP_NOT, QSP_FMT("NO"), 1, QSP_FALSE);
    qspAddOpName(QSP_OP_NE, QSP_NOTEQUAL1, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_NE, QSP_NOTEQUAL2, 0, QSP_FALSE);
    qspAddOpName(QSP_OP_LEQ, QSP_LESSEQ1, 0, QSP_FALSE);
    qspAddOpName(QSP_OP_LEQ, QSP_LESSEQ2, 0, QSP_FALSE);
    qspAddOpName(QSP_OP_GEQ, QSP_GREATEQ1, 0, QSP_FALSE);
    qspAddOpName(QSP_OP_GEQ, QSP_GREATEQ2, 0, QSP_FALSE);
    qspAddOpName(QSP_OP_EQ, QSP_EQUAL, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_LT, QSP_LESS, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_GT, QSP_GREAT, 1, QSP_FALSE);
    qspAddOpName(QSP_OP_IIF, QSP_FMT("IIF"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_MIN, QSP_FMT("MIN"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_MAX, QSP_FMT("MAX"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_RAND, QSP_FMT("RAND"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_RND, QSP_FMT("RND"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_ARRSIZE, QSP_FMT("ARRSIZE"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ARRTYPE, QSP_FMT("ARRTYPE"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ARRKEY, QSP_FMT("ARRKEY"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ARRITEM, QSP_FMT("ARRITEM"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ARRPACK, QSP_FMT("ARRPACK"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ARRPOS, QSP_FMT("ARRPOS"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ARRCOMP, QSP_FMT("ARRCOMP"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_STR, QSP_FMT("STR"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_VAL, QSP_FMT("VAL"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ISNUM, QSP_FMT("ISNUM"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_LEN, QSP_FMT("LEN"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_LCASE, QSP_FMT("LCASE"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_UCASE, QSP_FMT("UCASE"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_TRIM, QSP_FMT("TRIM"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_MID, QSP_FMT("MID"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_INSTR, QSP_FMT("INSTR"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_REPLACE, QSP_FMT("REPLACE"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_STRCOMP, QSP_FMT("STRCOMP"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_STRFIND, QSP_FMT("STRFIND"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_STRPOS, QSP_FMT("STRPOS"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_FUNC, QSP_FMT("FUNC"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_DYNEVAL, QSP_FMT("DYNEVAL"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_LOC, QSP_FMT("LOC"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_CURLOC, QSP_FMT("CURLOC"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_DESC, QSP_FMT("DESC"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_MAINTEXT, QSP_FMT("MAINTXT"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_STATTEXT, QSP_FMT("STATTXT"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_USERTEXT, QSP_FMT("USER_TEXT"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_USERTEXT, QSP_FMT("USRTXT"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_INPUT, QSP_FMT("INPUT"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_OBJ, QSP_FMT("OBJ"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_SELOBJ, QSP_FMT("SELOBJ"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_GETOBJ, QSP_FMT("GETOBJ"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_COUNTOBJ, QSP_FMT("COUNTOBJ"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_CUROBJS, QSP_FMT("CUROBJS"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_SELACT, QSP_FMT("SELACT"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_CURACTS, QSP_FMT("CURACTS"), 1, QSP_TRUE);

    qspAddOpName(QSP_OP_RGB, QSP_FMT("RGB"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_ISPLAY, QSP_FMT("ISPLAY"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_MSECSCOUNT, QSP_FMT("MSECSCOUNT"), 1, QSP_TRUE);
    qspAddOpName(QSP_OP_QSPVER, QSP_FMT("QSPVER"), 1, QSP_TRUE);

    for (i = 0; i < QSP_MATHOPSLEVELS; ++i)
        qsort(qspOpsNames[i], qspOpsNamesCounts[i], sizeof(QSPMathOpName), qspMathOpsCompare);
}

INLINE QSP_TINYINT qspFunctionOpCode(QSPString funName, QSP_TINYINT *varType)
{
    QSPMathOpName *name;
    QSPString plainName = funName;
    if (qspIsEmpty(plainName)) return QSP_OP_UNKNOWN;
    if (qspIsInClass(*plainName.Str, QSP_CHAR_TYPEPREFIX)) ++plainName.Str; /* skip the type prefix */
    if (qspIsEmpty(plainName)) return QSP_OP_UNKNOWN;

    /* All functions are in one group because we compare full names */
    name = (QSPMathOpName *)bsearch(
        &plainName,
        qspOpsNames[QSP_MATHOPSLEVELS - 1],
        qspOpsNamesCounts[QSP_MATHOPSLEVELS - 1],
        sizeof(QSPMathOpName),
        qspMathOpStringFullCompare);

    if (name)
    {
        QSP_TINYINT resType, type = qspGetVarType(funName);
        if (QSP_ISDEF(type))
        {
            if (!name->HasTypePrefix) return QSP_OP_UNKNOWN;
            resType = QSP_BASETYPE(qspOps[name->Code].ResType);
            if (QSP_ISDEF(resType) && type != resType) return QSP_OP_UNKNOWN;
        }
        *varType = type;
        return name->Code;
    }
    return QSP_OP_UNKNOWN;
}

INLINE QSP_TINYINT qspOperatorOpCode(QSPString *expr)
{
    int i;
    QSPMathOpName *name;
    if (qspIsEmpty(*expr)) return QSP_OP_END;
    for (i = 0; i < QSP_MATHOPSLEVELS; ++i)
    {
        name = (QSPMathOpName *)bsearch(expr, qspOpsNames[i], qspOpsNamesCounts[i], sizeof(QSPMathOpName), qspMathOpStringCompare);
        if (name)
        {
            expr->Str += qspStrLen(name->Name);
            return name->Code;
        }
    }
    return QSP_OP_UNKNOWN;
}

INLINE QSP_BOOL qspGetCodeBlock(QSPString *expr, QSPString *res)
{
    QSP_CHAR *endPos, *startPos = expr->Str;
    endPos = qspDelimPos(*expr, QSP_RCODE_CHAR);
    if (!endPos)
    {
        qspSetError(QSP_ERR_QUOTNOTFOUND);
        return QSP_FALSE;
    }
    expr->Str = endPos + QSP_STATIC_LEN(QSP_RCODE);
    *res = qspStringFromPair(startPos + QSP_STATIC_LEN(QSP_LCODE), endPos);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspParseRecordName(QSPString *s, QSPField *field, QSPString *code)
{
    if (!qspParseFieldName(s, field, code)) return QSP_FALSE;
    qspSkipSpaces(s);
    if (!qspParseChar(s, QSP_FIELDVALUEDELIM_CHAR))
    {
        qspSetError(QSP_ERR_SYNTAX);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

INLINE QSPMathLevel *qspPushOperationToStack(QSPMathLevel *levels, int *opSp, QSP_TINYINT opCode, QSP_TINYINT varType)
{
    QSPMathLevel *level;
    if (*opSp >= QSP_MATHSTACKSIZE - 1)
    {
        qspSetError(QSP_ERR_COMPLEXEXPRESSION);
        return 0;
    }
    ++(*opSp);
    level = levels + *opSp;
    level->OpCode = opCode;
    level->ArgsCount = (opCode < QSP_OP_FIRSTFUNCTION ? qspOps[opCode].MinArgsCount : 0);
    level->VarType = varType;
    return level;
}

INLINE QSP_BOOL qspStoreValue(QSPMathExp *expression, QSPVariant v, unsigned short *res)
{
    int valueIndex = expression->ValsCount;
    if (valueIndex >= expression->ValsCapacity)
    {
        QSPVariant *newValues;
        int newCapacity = valueIndex + 8;
        newValues = (QSPVariant *)realloc(expression->Values, newCapacity * sizeof(QSPVariant));
        if (!newValues)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        expression->Values = newValues;
        expression->ValsCapacity = newCapacity;
    }
    expression->Values[valueIndex] = v;
    ++expression->ValsCount;
    *res = (unsigned short)valueIndex;
    return QSP_TRUE;
}

/* N.B. We can safely add operations with the highest priority directly to the output w/o intermediate stack */
INLINE QSPMathCompiledOp *qspAppendOperationToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, QSP_TINYINT argsCount, QSP_TINYINT varType)
{
    QSPMathCompiledOp *compiledOp;
    int opIndex = expression->ItemsCount;
    if (opIndex >= QSP_MAXMATHITEMS)
    {
        qspSetError(QSP_ERR_COMPLEXEXPRESSION);
        return 0;
    }
    if (opIndex >= expression->ItemsCapacity)
    {
        QSPMathCompiledOp *newItems;
        int newCapacity = opIndex + 16;
        newItems = (QSPMathCompiledOp *)realloc(expression->CompItems, newCapacity * sizeof(QSPMathCompiledOp));
        if (!newItems)
        {
            qspSetError(QSP_ERR_MEMORY);
            return 0;
        }
        expression->CompItems = newItems;
        expression->ItemsCapacity = newCapacity;
    }
    compiledOp = expression->CompItems + opIndex;
    compiledOp->OpCode = opCode;
    compiledOp->ArgsCount = argsCount;
    compiledOp->VarType = varType;
    ++expression->ItemsCount;
    return compiledOp;
}

INLINE QSPMathCompiledOp *qspAppendValueToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, QSPVariant v)
{
    QSPMathCompiledOp *compiledOp = qspAppendOperationToCompiled(expression, opCode, 0, QSP_TYPE_UNDEF);
    if (!compiledOp) return 0;
    if (!qspStoreValue(expression, v, &compiledOp->ValueIndex))
        return 0;
    return compiledOp;
}

INLINE QSPMathCompiledOp *qspAppendVarItemToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, int nameIndex, QSP_TINYINT varType)
{
    QSPMathCompiledOp *compiledOp = qspAppendOperationToCompiled(expression, opCode, qspOps[opCode].MinArgsCount, varType);
    if (!compiledOp) return 0;
    compiledOp->NameIndex = nameIndex;
    return compiledOp;
}

INLINE QSP_BOOL qspStartFormatPart(QSPMathExp *expression, QSP_TINYINT *partsCount)
{
    /* A full list of parts becomes the first part of the next list */
    if (*partsCount == QSP_MAXMATHOPARGS)
    {
        if (!qspAppendOperationToCompiled(expression, QSP_OP_FORMAT, QSP_MAXMATHOPARGS, QSP_TYPE_UNDEF))
            return QSP_FALSE;
        *partsCount = 1;
    }
    ++(*partsCount);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendFormatText(QSPMathExp *expression, QSP_TINYINT *partsCount, QSPString text)
{
    if (!qspIsEmpty(text))
    {
        QSPVariant v;
        if (!qspStartFormatPart(expression, partsCount))
            return QSP_FALSE;
        if (!qspCopyToNewText(text, &QSP_STR(v)))
            return QSP_FALSE;
        v.Type = QSP_TYPE_STR;
        if (!qspAppendValueToCompiled(expression, QSP_OP_VALUE, v))
        {
            qspFreeVariant(&v);
            return QSP_FALSE;
        }
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendFormatToCompiled(QSPMathExp *expression, QSPString text)
{
    /* 'a<<x>>b' joins 'a', x & 'b' */
    QSPString part;
    QSP_TINYINT partsCount = 0;
    QSP_CHAR *pos = qspStrStr(text, QSP_STATIC_STR(QSP_LSUBEX));
    while (pos)
    {
        if (!qspAppendFormatText(expression, &partsCount, qspStringFromPair(text.Str, pos)))
            return QSP_FALSE;
        text.Str = pos + QSP_STATIC_LEN(QSP_LSUBEX);
        pos = qspKeywordPos(text, QSP_STATIC_STR(QSP_RSUBEX), QSP_FALSE);
        if (!pos)
        {
            qspSetError(QSP_ERR_BRACKETNOTFOUND);
            return QSP_FALSE;
        }
        if (!qspStartFormatPart(expression, &partsCount)) return QSP_FALSE;
        part = qspStringFromPair(text.Str, pos);
        qspPrepareStringToExecution(&part);
        if (!qspAppendExpressionToCompiled(expression, part)) return QSP_FALSE;
        text.Str = pos + QSP_STATIC_LEN(QSP_RSUBEX);
        pos = qspStrStr(text, QSP_STATIC_STR(QSP_LSUBEX));
    }
    if (!qspAppendFormatText(expression, &partsCount, text)) return QSP_FALSE;
    if (!qspAppendOperationToCompiled(expression, QSP_OP_FORMAT, partsCount, QSP_TYPE_UNDEF))
        return QSP_FALSE;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendRecordFieldToCompiled(QSPMathExp *expression, QSPMathLevel *level, QSPField *field, QSPString code)
{
    QSPField *fieldItem;
    QSPTuple *fieldNames = &level->Fields;
    if (fieldNames->FieldsCount > level->ArgsCount)
    {
        qspSetError(QSP_ERR_SYNTAX); /* some names don't have values */
        return QSP_FALSE;
    }
    if (qspGetTupleFieldIndex(*fieldNames, field->NameIndex) >= 0)
    {
        qspSetError(QSP_ERR_DUPLICATEFIELD);
        return QSP_FALSE;
    }
    if (field->NameIndex > 0)
    {
        if (!qspReserveTupleItems(fieldNames, level->ArgsCount + 1)) /* values before the name have no names */
            return QSP_FALSE;
        fieldItem = fieldNames->Fields + level->ArgsCount;
        fieldItem->NameIndex = field->NameIndex;
    }
    else
    {
        /* Code of the dynamic field name gets stored before its value (type prefix) */
        if (!qspAppendExpressionToCompiled(expression, code))
            return QSP_FALSE;
        if (!qspReserveTupleItems(fieldNames, level->ArgsCount + 2))
            return QSP_FALSE;
        fieldItem = fieldNames->Fields + level->ArgsCount;
        fieldItem->NameIndex = field->NameIndex;
        qspInitVariant(&fieldItem->Value, QSP_TYPE_STR); /* the name is a string */
        ++level->ArgsCount;
        ++fieldItem;
    }
    /* Store the specified value (type prefix) */
    qspMoveToNewVariant(&field->Value, &fieldItem->Value);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendTupleToCompiled(QSPMathExp *expression, QSPMathLevel *level)
{
    if (++level->ArgsCount > qspOps[level->OpCode].MaxArgsCount)
    {
        qspSetError(QSP_ERR_ARGSCOUNT);
        return QSP_FALSE;
    }
    if (level->OpCode == QSP_OP_RECORD && level->Fields.FieldsCount) /* a record without names is a tuple */
    {
        QSPMathCompiledOp *compiledOp = qspAppendOperationToCompiled(expression, QSP_OP_RECORD, level->ArgsCount, QSP_TYPE_UNDEF);
        if (!compiledOp) return QSP_FALSE;
        /* Transfer field names to the expression */
        if (!qspStoreValue(expression, qspTupleVariant(level->Fields), &compiledOp->ValueIndex))
            return QSP_FALSE;
        level->Fields = qspNullTuple;
        return QSP_TRUE;
    }
    return (qspAppendOperationToCompiled(expression, QSP_OP_TUPLE, level->ArgsCount, QSP_TYPE_UNDEF) != 0);
}

INLINE QSP_TINYINT qspPrepareFieldsOperation(QSPMathExp *expression, int groupEnd, QSP_TINYINT *varType)
{
    *varType = QSP_TYPE_UNDEF;
    if (expression->ItemsCount != groupEnd) /* parenthesized value is read as a whole */
    {
        /* Get the operation the fields are applied to */
        QSPMathCompiledOp *lastOp = expression->CompItems + expression->ItemsCount - 1;
        *varType = lastOp->VarType;
        lastOp->VarType = QSP_TYPE_UNDEF; /* the type prefix gets moved to the fields operation */
        switch (lastOp->OpCode)
        {
        case QSP_OP_INLINEFIRSTARRITEM:
        case QSP_OP_INLINELASTARRITEM:
        case QSP_OP_INLINEINDEXEDARRITEM:
            /* Fields of array item are read in place */
            return QSP_OP_INLINEFIELD;
        }
    }
    return QSP_OP_FIELD;
}

INLINE QSP_BOOL qspAppendFieldsToCompiled(QSPMathExp *expression, QSP_TINYINT opCode, QSP_TINYINT varType, QSPField *fields, QSPString *dynamicNames, int count)
{
    int i;
    QSPTuple names;
    QSPMathCompiledOp *lastOp;
    QSP_TINYINT argsCount = 1; /* the value before the fields is the first argument */
    if (!QSP_ISDEF(varType)) varType = fields[count - 1].Value.Type;
    for (i = 0; i < count; ++i)
    {
        if (fields[i].NameIndex < 0)
        {
            if (argsCount == QSP_MAXMATHOPARGS)
            {
                qspSetError(QSP_ERR_COMPLEXEXPRESSION);
                return QSP_FALSE;
            }
            if (!qspAppendExpressionToCompiled(expression, dynamicNames[i])) return QSP_FALSE;
            ++argsCount;
        }
    }
    lastOp = qspAppendOperationToCompiled(expression, opCode, argsCount, varType);
    if (!lastOp) return QSP_FALSE;
    if (!qspMoveFieldsToTuple(fields, count, &names))
        return QSP_FALSE;
    if (!qspStoreValue(expression, qspTupleVariant(names), &lastOp->ValueIndex))
    {
        qspFreeTuple(&names);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendExpressionToCompiled(QSPMathExp *expression, QSPString s)
{
    QSPVariant v;
    QSPMathLevel *level, levels[QSP_MATHSTACKSIZE]; /* pending operations */
    QSPField field, fields[QSP_MAXMATHOPARGS];
    QSPString name, code, dynamicNames[QSP_MAXMATHOPARGS];
    QSP_TINYINT opCode, varType, fieldsOp;
    int nameIndex, fieldsCount, opSp = -1, groupEnd = -1; /* specifies where the last parenthesized value ends */
    QSP_BOOL waitForOperator = QSP_FALSE;
    if (!qspPushOperationToStack(levels, &opSp, QSP_OP_START, QSP_TYPE_UNDEF)) return QSP_FALSE;
    while (1)
    {
        qspSkipSpaces(&s);
        if (waitForOperator)
        {
            opCode = qspOperatorOpCode(&s);
            if (opCode == QSP_OP_UNKNOWN || opCode >= QSP_OP_FIRSTFUNCTION)
            {
                qspSetError(QSP_ERR_UNKNOWNACTION);
                break;
            }
            /* We want to separate keywords */
            switch (opCode)
            {
            case QSP_OP_AND:
            case QSP_OP_OR:
            case QSP_OP_MOD:
                if (qspIsEmpty(s) || !qspIsInClass(*s.Str, QSP_CHAR_DELIM))
                    qspSetError(QSP_ERR_SYNTAX);
                break;
            }
            if (qspErrorNum) break;
            while (qspOps[opCode].Priority <= qspOps[levels[opSp].OpCode].Priority && qspOps[levels[opSp].OpCode].Priority != 127)
            {
                if (!qspAppendOperationToCompiled(expression, levels[opSp].OpCode, levels[opSp].ArgsCount, levels[opSp].VarType)) break;
                --opSp; /* it's always positive */
            }
            if (qspErrorNum) break;
            switch (opCode)
            {
            case QSP_OP_END:
            case QSP_OP_CLOSEROUNDBRACKET:
            case QSP_OP_CLOSESQUAREBRACKET:
                if (levels[opSp].OpCode == QSP_OP_TUPLE || levels[opSp].OpCode == QSP_OP_RECORD)
                {
                    if (!qspAppendTupleToCompiled(expression, levels + opSp)) break;
                    --opSp; /* it's always positive */
                }
                break;
            }
            if (qspErrorNum) break;
            switch (opCode)
            {
            case QSP_OP_END:
                if (opSp)
                {
                    qspSetError(QSP_ERR_BRACKETNOTFOUND);
                    break;
                }
                return QSP_TRUE;
            case QSP_OP_CLOSEROUNDBRACKET:
                if (levels[opSp].OpCode != QSP_OP_OPENROUNDBRACKET)
                {
                    qspSetError(QSP_ERR_BRACKETNOTFOUND);
                    break;
                }
                opCode = levels[--opSp].OpCode;
                if (opCode >= QSP_OP_FIRSTFUNCTION)
                {
                    ++levels[opSp].ArgsCount;
                    if (levels[opSp].ArgsCount < qspOps[opCode].MinArgsCount || levels[opSp].ArgsCount > qspOps[opCode].MaxArgsCount)
                    {
                        qspSetError(QSP_ERR_ARGSCOUNT);
                        break;
                    }
                    /* Brackets complete the call, a field after them reads its result */
                    if (!qspAppendOperationToCompiled(expression, opCode, levels[opSp].ArgsCount, levels[opSp].VarType)) break;
                    --opSp;
                }
                else
                    groupEnd = expression->ItemsCount;
                break;
            case QSP_OP_CLOSESQUAREBRACKET:
                if (levels[opSp].OpCode != QSP_OP_OPENSQUAREBRACKET)
                {
                    qspSetError(QSP_ERR_BRACKETNOTFOUND);
                    break;
                }
                --opSp; /* it's always positive */
                if (levels[opSp].OpCode == QSP_OP_INLINEINDEXEDARRITEM)
                {
                    /* The index is complete, the name waited on the stack */
                    if (!qspAppendVarItemToCompiled(expression, QSP_OP_INLINEINDEXEDARRITEM, levels[opSp].NameIndex, levels[opSp].VarType)) break;
                    --opSp;
                }
                break;
            case QSP_OP_COMMA:
                if (levels[opSp].OpCode == QSP_OP_OPENROUNDBRACKET && levels[opSp - 1].OpCode >= QSP_OP_FIRSTFUNCTION)
                {
                    if (++levels[opSp - 1].ArgsCount > qspOps[levels[opSp - 1].OpCode].MaxArgsCount)
                    {
                        qspSetError(QSP_ERR_ARGSCOUNT);
                        break;
                    }
                }
                else
                {
                    if (levels[opSp].OpCode != QSP_OP_TUPLE && levels[opSp].OpCode != QSP_OP_RECORD)
                    {
                        if (!qspPushOperationToStack(levels, &opSp, QSP_OP_TUPLE, QSP_TYPE_UNDEF)) break;
                    }
                    if (++levels[opSp].ArgsCount > qspOps[levels[opSp].OpCode].MaxArgsCount)
                    {
                        qspSetError(QSP_ERR_ARGSCOUNT);
                        break;
                    }
                }
                waitForOperator = QSP_FALSE;
                break;
            case QSP_OP_FIELD:
                fieldsOp = qspPrepareFieldsOperation(expression, groupEnd, &varType);
                fieldsCount = qspParseFieldsPath(&s, varType, fields, dynamicNames);
                if (fieldsCount >= 0) qspAppendFieldsToCompiled(expression, fieldsOp, varType, fields, dynamicNames, fieldsCount);
                break;
            default:
                if (!qspPushOperationToStack(levels, &opSp, opCode, QSP_TYPE_UNDEF)) break;
                waitForOperator = QSP_FALSE;
                break;
            }
            if (qspErrorNum) break;
        }
        else
        {
            if (qspIsEmpty(s))
            {
                if (levels[opSp].OpCode >= QSP_OP_FIRSTFUNCTION)
                    qspSetError(QSP_ERR_ARGSCOUNT);
                else
                    qspSetError(QSP_ERR_SYNTAX);
                break;
            }
            else if (qspIsInClass(*s.Str, QSP_CHAR_DIGIT))
            {
                switch (levels[opSp].OpCode)
                {
                case QSP_OP_NEGATION:
                    v = qspNumVariant(qspParseNumber(&s, QSP_TRUE));
                    --opSp;
                    break;
                case QSP_OP_AFFIRMATION:
                    v = qspNumVariant(qspParseNumber(&s, QSP_FALSE));
                    --opSp;
                    break;
                default:
                    v = qspNumVariant(qspParseNumber(&s, QSP_FALSE));
                    break;
                }
                if (!qspAppendValueToCompiled(expression, QSP_OP_VALUE, v)) break;
                waitForOperator = QSP_TRUE;
            }
            else if (*s.Str == QSP_LCODE_CHAR)
            {
                if (!qspGetCodeBlock(&s, &name)) break;
                if (!qspCopyToNewText(name, &QSP_STR(v))) break;
                v.Type = QSP_TYPE_CODE;
                if (!qspAppendValueToCompiled(expression, QSP_OP_VALUE, v))
                {
                    qspFreeVariant(&v);
                    break;
                }
                waitForOperator = QSP_TRUE;
            }
            else if (qspParseChar(&s, QSP_UNDEFTYPE_CHAR))
            {
                qspInitVariant(&v, QSP_TYPE_UNDEF);
                if (!qspAppendValueToCompiled(expression, QSP_OP_VALUE, v)) break;
                waitForOperator = QSP_TRUE;
            }
            else if (qspParseChar(&s, QSP_NEGATION_CHAR))
            {
                if (!qspPushOperationToStack(levels, &opSp, QSP_OP_NEGATION, QSP_TYPE_UNDEF)) break;
            }
            else if (qspParseChar(&s, QSP_AFFIRMATION_CHAR))
            {
                if (!qspPushOperationToStack(levels, &opSp, QSP_OP_AFFIRMATION, QSP_TYPE_UNDEF)) break;
            }
            else if (qspParseChar(&s, QSP_LRBRACK_CHAR)) /* a subexpression OR a tuple */
            {
                if (!qspPushOperationToStack(levels, &opSp, QSP_OP_OPENROUNDBRACKET, QSP_TYPE_UNDEF)) break;
            }
            else if (qspParseChar(&s, QSP_RRBRACK_CHAR)) /* happens when "(" gets closed with ")" without any values */
            {
                opCode = levels[opSp].OpCode;
                if (opCode != QSP_OP_OPENROUNDBRACKET)
                {
                    if (opCode >= QSP_OP_FIRSTFUNCTION)
                        qspSetError(QSP_ERR_ARGSCOUNT);
                    else
                        qspSetError(QSP_ERR_SYNTAX);
                    break;
                }
                opCode = levels[--opSp].OpCode;
                if (opCode >= QSP_OP_FIRSTFUNCTION)
                {
                    if (levels[opSp].ArgsCount < qspOps[opCode].MinArgsCount)
                    {
                        qspSetError(QSP_ERR_ARGSCOUNT);
                        break;
                    }
                    /* Brackets complete the call */
                    if (!qspAppendOperationToCompiled(expression, opCode, levels[opSp].ArgsCount, levels[opSp].VarType)) break;
                    --opSp;
                }
                else
                {
                    if (!qspAppendOperationToCompiled(expression, QSP_OP_TUPLE, 0, QSP_TYPE_UNDEF)) break;
                }
                waitForOperator = QSP_TRUE;
            }
            else if (qspParseChar(&s, QSP_LSBRACK_CHAR)) /* a tuple */
            {
                qspSkipSpaces(&s);
                if (qspParseChar(&s, QSP_RSBRACK_CHAR))
                {
                    if (!qspAppendOperationToCompiled(expression, QSP_OP_TUPLE, 0, QSP_TYPE_UNDEF)) break;
                    waitForOperator = QSP_TRUE;
                }
                else
                {
                    if (!qspPushOperationToStack(levels, &opSp, QSP_OP_OPENSQUAREBRACKET, QSP_TYPE_UNDEF)) break;
                    level = qspPushOperationToStack(levels, &opSp, QSP_OP_RECORD, QSP_TYPE_UNDEF); /* brackets might hold field names */
                    if (!level) break;
                    level->Fields = qspNullTuple;
                }
            }
            else if (qspParseChar(&s, QSP_USERFUNC_CHAR)) /* a user function call */
            {
                qspSkipSpaces(&s);
                name = qspParseToDelim(&s, QSP_CHAR_DELIM);
                if (qspIsEmpty(name))
                {
                    qspSetError(QSP_ERR_SYNTAX);
                    break;
                }
                qspSkipSpaces(&s);
                /* Add the loc name */
                if (!qspGetLocNameIndex(name, QSP_TRUE, &nameIndex)) break;
                v = qspLocRefVariant(nameIndex);
                if (!qspAppendValueToCompiled(expression, QSP_OP_VALUE, v))
                {
                    qspFreeVariant(&v);
                    break;
                }
                /* Add a function call */
                if (qspParseChar(&s, QSP_LRBRACK_CHAR))
                {
                    level = qspPushOperationToStack(levels, &opSp, QSP_OP_FUNC, QSP_TYPE_UNDEF);
                    if (!level) break;
                    ++level->ArgsCount; /* added the function name already */
                    if (!qspPushOperationToStack(levels, &opSp, QSP_OP_OPENROUNDBRACKET, QSP_TYPE_UNDEF)) break;
                }
                else
                {
                    /* The call without arguments is complete */
                    if (!qspAppendOperationToCompiled(expression, QSP_OP_FUNC, 1, QSP_TYPE_UNDEF)) break;
                    waitForOperator = QSP_TRUE;
                }
            }
            else if (qspIsInClass(*s.Str, QSP_CHAR_QUOT))
            {
                code = s;
                if (!qspUnquoteToNewText(&s, &name)) break;
                code.End = s.Str; /* code of a computed name */
                qspSkipSpaces(&s);
                if (levels[opSp].OpCode == QSP_OP_RECORD && qspParseChar(&s, QSP_FIELDVALUEDELIM_CHAR)) /* field name in quotes */
                {
                    if (!qspInitQuotedField(&field, name, QSP_TYPE_UNDEF))
                    {
                        qspFreeString(&name);
                        break;
                    }
                    qspFreeString(&name);
                    if (!qspAppendRecordFieldToCompiled(expression, levels + opSp, &field, code)) break;
                }
                else
                {
                    if (qspStrStr(name, QSP_STATIC_STR(QSP_LSUBEX)))
                    {
                        if (!qspAppendFormatToCompiled(expression, name))
                        {
                            qspFreeString(&name);
                            break;
                        }
                        qspFreeString(&name);
                    }
                    else
                    {
                        v = qspStrVariant(name, QSP_TYPE_STR);
                        if (!qspAppendValueToCompiled(expression, QSP_OP_VALUE, v))
                        {
                            qspFreeVariant(&v);
                            break;
                        }
                    }
                    waitForOperator = QSP_TRUE;
                }
            }
            else if (!qspIsInClass(*s.Str, QSP_CHAR_DELIM))
            {
                name = qspParseToDelim(&s, QSP_CHAR_DELIM | QSP_CHAR_FIELDREF);
                if (qspIsEmpty(name))
                {
                    qspSetError(QSP_ERR_SYNTAX);
                    break;
                }
                qspSkipSpaces(&s);
                if (levels[opSp].OpCode == QSP_OP_RECORD && !qspIsEmpty(s) &&
                    (qspIsInClass(*s.Str, QSP_CHAR_QUOT) || *s.Str == QSP_FIELDVALUEDELIM_CHAR)) /* a field name */
                {
                    s.Str = name.Str; /* field parser reads the name with prefix/quotes */
                    if (!qspParseRecordName(&s, &field, &code)) break;
                    if (!qspAppendRecordFieldToCompiled(expression, levels + opSp, &field, code)) break;
                }
                else
                {
                    opCode = qspFunctionOpCode(name, &varType);
                    if (opCode >= QSP_OP_FIRSTFUNCTION)
                    {
                        if (qspParseChar(&s, QSP_LRBRACK_CHAR))
                        {
                            if (!qspPushOperationToStack(levels, &opSp, opCode, varType)) break;
                            if (!qspPushOperationToStack(levels, &opSp, QSP_OP_OPENROUNDBRACKET, QSP_TYPE_UNDEF)) break;
                        }
                        else if (qspOps[opCode].MinArgsCount < 2)
                        {
                            if (qspOps[opCode].MinArgsCount)
                            {
                                /* The function has single argument */
                                level = qspPushOperationToStack(levels, &opSp, opCode, varType);
                                if (!level) break;
                                ++level->ArgsCount;
                            }
                            else
                            {
                                /* The function has no arguments */
                                if (!qspAppendOperationToCompiled(expression, opCode, 0, varType)) break;
                                waitForOperator = QSP_TRUE;
                            }
                        }
                        else
                        {
                            qspSetError(QSP_ERR_BRACKETNOTFOUND);
                            break;
                        }
                    }
                    else
                    {
                        if (!qspGetExactVarNameIndex(name, QSP_TRUE, &varType, &nameIndex)) break;
                        if (nameIndex <= 0)
                        {
                            qspSetError(QSP_ERR_INCORRECTVARNAME);
                            break;
                        }
                        if (qspParseChar(&s, QSP_LSBRACK_CHAR))
                        {
                            qspSkipSpaces(&s);
                            if (qspParseChar(&s, QSP_RSBRACK_CHAR))
                            {
                                if (!qspAppendVarItemToCompiled(expression, QSP_OP_INLINELASTARRITEM, nameIndex, varType)) break;
                                waitForOperator = QSP_TRUE;
                            }
                            else
                            {
                                /* The operation gets appended after its index, so the variable waits on the stack */
                                level = qspPushOperationToStack(levels, &opSp, QSP_OP_INLINEINDEXEDARRITEM, varType);
                                if (!level) break;
                                level->NameIndex = nameIndex;
                                if (!qspPushOperationToStack(levels, &opSp, QSP_OP_OPENSQUAREBRACKET, QSP_TYPE_UNDEF)) break;
                            }
                        }
                        else
                        {
                            if (!qspAppendVarItemToCompiled(expression, QSP_OP_INLINEFIRSTARRITEM, nameIndex, varType)) break;
                            waitForOperator = QSP_TRUE;
                        }
                    }
                }
            }
            else
            {
                qspSetError(QSP_ERR_SYNTAX);
                break;
            }
        }
    }
    /* Release field names of open records */
    while (opSp >= 0)
    {
        if (levels[opSp].OpCode == QSP_OP_RECORD)
            qspFreeTuple(&levels[opSp].Fields);
        --opSp;
    }
    return QSP_FALSE;
}

INLINE QSP_BOOL qspConvertLiteralArgs(QSPMathExp *expression)
{
    /* Convert literal arguments to the required types in advance */
    int i, itemIndex, argIndex;
    QSP_TINYINT itemOpCode, *argsTypes;
    QSPMathCompiledOp *arg, *item = expression->CompItems;
    for (itemIndex = 0; itemIndex < expression->ItemsCount; ++itemIndex, ++item)
    {
        itemOpCode = item->OpCode;
        if (qspOps[itemOpCode].HasTypedArgs)
        {
            argsTypes = qspOps[itemOpCode].ArgsTypes;
            argIndex = itemIndex - 1; /* the last argument */
            for (i = item->ArgsCount - 1; i >= 0; --i)
            {
                arg = expression->CompItems + argIndex;
                if (arg->OpCode == QSP_OP_VALUE)
                {
                    if (!qspConvertLiteralTo(expression->Values + arg->ValueIndex, argsTypes[i]))
                        return QSP_FALSE;
                }
                if (!i) break;
                argIndex = qspSkipMathValue(expression, argIndex);
            }
        }
    }
    return QSP_TRUE;
}

QSPMathExp *qspCompileMathExp(QSPString s)
{
    QSPMathExp *expression = (QSPMathExp *)malloc(sizeof(QSPMathExp));
    if (!expression)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    expression->CompItems = 0;
    expression->ItemsCount = 0;
    expression->ItemsCapacity = 0;
    expression->Values = 0;
    expression->ValsCount = 0;
    expression->ValsCapacity = 0;
    expression->RefsCount = 1;
    if (!qspAppendExpressionToCompiled(expression, s))
    {
        qspFreeMathExp(expression);
        return 0;
    }
    if (!qspConvertLiteralArgs(expression))
    {
        qspFreeMathExp(expression);
        return 0;
    }
    /* Release the spare capacity */
    if (expression->ItemsCount < expression->ItemsCapacity)
    {
        QSPMathCompiledOp *newItems = (QSPMathCompiledOp *)realloc(expression->CompItems, expression->ItemsCount * sizeof(QSPMathCompiledOp));
        if (newItems) /* keep old block on failure */
        {
            expression->CompItems = newItems;
            expression->ItemsCapacity = expression->ItemsCount;
        }
    }
    if (expression->ValsCount < expression->ValsCapacity)
    {
        QSPVariant *newValues = (QSPVariant *)realloc(expression->Values, expression->ValsCount * sizeof(QSPVariant));
        if (newValues) /* keep old block on failure */
        {
            expression->Values = newValues;
            expression->ValsCapacity = expression->ValsCount;
        }
    }
    return expression;
}

INLINE int qspSkipMathValue(QSPMathExp *expression, int itemIndex)
{
    int skipItems = 1;
    QSPMathCompiledOp *expItems = expression->CompItems;
    do
    {
        skipItems += expItems[itemIndex].ArgsCount - 1; /* reduces the number of items to skip */
        --itemIndex;
    } while (skipItems > 0);
    return itemIndex;
}

void qspFreeMathExp(QSPMathExp *expression)
{
    if (expression->Values)
    {
        qspFreeVariants(expression->Values, expression->ValsCount);
        free(expression->Values);
    }
    if (expression->CompItems) free(expression->CompItems);
    free(expression);
}

INLINE QSP_BOOL qspCalculateArgumentValue(QSPMathExp *expression, int itemIndex, QSP_TINYINT type, QSPVariant *res)
{
    QSPMathCompiledOp *item = expression->CompItems + itemIndex;
    if (item->OpCode == QSP_OP_VALUE) /* fast track */
    {
        if (!qspCopyToNewVariant(expression->Values + item->ValueIndex, res))
            return QSP_FALSE;
    }
    else if (item->OpCode == QSP_OP_INLINEFIRSTARRITEM) /* fast track */
    {
        if (!qspGetFirstVarValue(item->NameIndex, item->VarType, res))
            return QSP_FALSE;
    }
    else if (!qspCalculateValue(expression, itemIndex, res))
        return QSP_FALSE;
    if (QSP_ISDEF(type) && !qspConvertVariantTo(res, type))
    {
        qspFreeVariant(res);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCalculateFormatValue(QSPMathExp *expression, int *argIndices, QSP_TINYINT argsCount, QSPVariant *res)
{
    int i;
    QSPVariant part;
    QSPMathCompiledOp *item;
    QSPBufString buf = qspNewBufString(128);
    for (i = 0; i < argsCount; ++i)
    {
        item = expression->CompItems + argIndices[i];
        if (item->OpCode == QSP_OP_VALUE)
        {
            /* Fast track */
            if (!qspAppendVariantToString(expression->Values + item->ValueIndex, &buf))
            {
                qspFreeBufString(&buf);
                return QSP_FALSE;
            }
        }
        else
        {
            if (!qspCalculateArgumentValue(expression, argIndices[i], QSP_TYPE_UNDEF, &part))
            {
                qspFreeBufString(&buf);
                return QSP_FALSE;
            }
            if (!qspAppendVariantToString(&part, &buf))
            {
                qspFreeVariant(&part);
                qspFreeBufString(&buf);
                return QSP_FALSE;
            }
            qspFreeVariant(&part);
        }
    }
    *res = qspStrVariant(qspBufStringToString(buf), QSP_TYPE_STR);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCalculateDynamicNames(QSPMathExp *expression, QSPTuple names, int *argIndices, QSPField *fields)
{
    /* Read dynamic field names from arguments */
    QSPVariant name;
    QSPField *fieldsEnd = fields + names.FieldsCount;
    memcpy(fields, names.Fields, names.FieldsCount * sizeof(QSPField));
    while (fields < fieldsEnd)
    {
        if (fields->NameIndex < 0)
        {
            if (!qspCalculateArgumentValue(expression, *argIndices, QSP_TYPE_STR, &name))
                return QSP_FALSE;
            if (!qspGetFieldNameIndex(QSP_STR(name), QSP_FALSE, &fields->NameIndex))
            {
                qspFreeVariant(&name);
                return QSP_FALSE;
            }
            qspFreeVariant(&name);
            ++argIndices;
        }
        ++fields;
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCalculateDynamicFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int *argIndices, QSPVariant *res)
{
    QSPTuple names;
    QSPVariant base, *value;
    QSPField *fields;
    if (!qspCalculateArgumentValue(expression, argIndices[0], QSP_TYPE_UNDEF, &base))
        return QSP_FALSE;
    names = QSP_TUPLE(expression->Values[item->ValueIndex]);
    fields = (QSPField *)qspAllocateMemory(names.FieldsCount * sizeof(QSPField));
    if (!fields)
    {
        qspFreeVariant(&base);
        return QSP_FALSE;
    }
    if (!qspCalculateDynamicNames(expression, names, argIndices + 1, fields))
    {
        qspReleaseMemory(fields);
        qspFreeVariant(&base);
        return QSP_FALSE;
    }
    value = qspGetTupleFieldValueByPath(&base, fields, names.FieldsCount);
    if (!qspInitVariantFrom(res, value, item->VarType))
    {
        qspReleaseMemory(fields);
        qspFreeVariant(&base);
        return QSP_FALSE;
    }
    qspReleaseMemory(fields);
    qspFreeVariant(&base);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCalculateDynamicInlineFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int *argIndices, QSPVariant *res)
{
    QSPField *fields;
    QSPMathCompiledOp *baseItem;
    QSPTuple names = QSP_TUPLE(expression->Values[item->ValueIndex]);
    fields = (QSPField *)qspAllocateMemory(names.FieldsCount * sizeof(QSPField));
    if (!fields) return QSP_FALSE;
    baseItem = expression->CompItems + argIndices[0];
    switch (baseItem->OpCode)
    {
    case QSP_OP_INLINEFIRSTARRITEM:
        if (!qspCalculateDynamicNames(expression, names, argIndices + 1, fields)) break;
        if (!qspGetFirstVarFieldValue(baseItem->NameIndex, item->VarType, fields, names.FieldsCount, res)) break;
        qspReleaseMemory(fields);
        return QSP_TRUE;
    case QSP_OP_INLINELASTARRITEM:
        if (!qspCalculateDynamicNames(expression, names, argIndices + 1, fields)) break;
        if (!qspGetLastVarFieldValue(baseItem->NameIndex, item->VarType, fields, names.FieldsCount, res)) break;
        qspReleaseMemory(fields);
        return QSP_TRUE;
    default: /* QSP_OP_INLINEINDEXEDARRITEM */
        {
            QSPVariant index;
            if (!qspCalculateArgumentValue(expression, argIndices[0] - 1, QSP_TYPE_UNDEF, &index)) break;
            if (!qspCalculateDynamicNames(expression, names, argIndices + 1, fields))
            {
                qspFreeVariant(&index);
                break;
            }
            if (!qspGetVarFieldValueByIndex(baseItem->NameIndex, item->VarType, index, fields, names.FieldsCount, res))
            {
                qspFreeVariant(&index);
                break;
            }
            qspFreeVariant(&index);
            qspReleaseMemory(fields);
            return QSP_TRUE;
        }
    }
    qspReleaseMemory(fields);
    return QSP_FALSE;
}

INLINE QSP_BOOL qspCalculateStaticFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int baseIndex, QSPVariant *res)
{
    QSPTuple names;
    QSPVariant base, *value;
    if (!qspCalculateArgumentValue(expression, baseIndex, QSP_TYPE_UNDEF, &base))
        return QSP_FALSE;
    names = QSP_TUPLE(expression->Values[item->ValueIndex]);
    value = qspGetTupleFieldValueByPath(&base, names.Fields, names.FieldsCount);
    if (!qspInitVariantFrom(res, value, item->VarType))
    {
        qspFreeVariant(&base);
        return QSP_FALSE;
    }
    qspFreeVariant(&base);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCalculateStaticInlineFieldValue(QSPMathExp *expression, QSPMathCompiledOp *item, int baseIndex, QSPVariant *res)
{
    /* Fields of the array item get read in place */
    QSPMathCompiledOp *baseItem = expression->CompItems + baseIndex;
    QSPTuple names = QSP_TUPLE(expression->Values[item->ValueIndex]);
    switch (baseItem->OpCode)
    {
    case QSP_OP_INLINEFIRSTARRITEM:
        if (!qspGetFirstVarFieldValue(baseItem->NameIndex, item->VarType, names.Fields, names.FieldsCount, res))
            return QSP_FALSE;
        break;
    case QSP_OP_INLINELASTARRITEM:
        if (!qspGetLastVarFieldValue(baseItem->NameIndex, item->VarType, names.Fields, names.FieldsCount, res))
            return QSP_FALSE;
        break;
    default: /* QSP_OP_INLINEINDEXEDARRITEM */
        {
            QSPVariant index;
            if (!qspCalculateArgumentValue(expression, baseIndex - 1, QSP_TYPE_UNDEF, &index))
                return QSP_FALSE;
            if (!qspGetVarFieldValueByIndex(baseItem->NameIndex, item->VarType, index, names.Fields, names.FieldsCount, res))
            {
                qspFreeVariant(&index);
                return QSP_FALSE;
            }
            qspFreeVariant(&index);
            break;
        }
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspConvertRecordValues(QSPVariant *values, QSPField *fields, int count)
{
    QSP_TINYINT type;
    while (--count >= 0)
    {
        type = fields->Value.Type;
        if (QSP_ISDEF(type) && !qspConvertVariantTo(values, type))
            return QSP_FALSE;
        ++values, ++fields;
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspMoveValuesToRecord(QSPVariant *values, int count, QSPTuple names, QSPTuple *res)
{
    /* Passed values contain both dynamic field names and field values */
    QSPTuple tuple;
    QSPVariant *valuesEnd = values + count;
    QSPField *item, *name, *namesEnd = names.Fields + names.FieldsCount;
    /* Calculate the actual number of fields, exclude unknown names */
    for (name = names.Fields; name < namesEnd; ++name)
        if (name->NameIndex < 0) --count;
    /* Compose result with field names and values */
    if (!qspNewTuple(count, &tuple))
        return QSP_FALSE;
    tuple.FieldsCount = 0;
    for (item = tuple.Fields, name = names.Fields; name < namesEnd; ++item, ++name, ++values)
    {
        if (name->NameIndex < 0)
        {
            /* The value is the name of the field */
            if (!qspGetFieldNameIndex(QSP_PSTR(values), QSP_TRUE, &item->NameIndex))
            {
                qspFreeTuple(&tuple);
                return QSP_FALSE;
            }
            ++name;
            ++values;
        }
        else
            item->NameIndex = name->NameIndex;
        if (qspGetTupleFieldIndex(tuple, item->NameIndex) >= 0)
        {
            qspSetError(QSP_ERR_DUPLICATEFIELD);
            qspFreeTuple(&tuple);
            return QSP_FALSE;
        }
        qspMoveToNewVariant(values, &item->Value);
        ++tuple.FieldsCount;
    }
    tuple.FieldsCount = count;
    /* Move the rest of the unnamed values */
    while (values < valuesEnd)
    {
        item->NameIndex = 0;
        qspMoveToNewVariant(values, &item->Value);
        ++item;
        ++values;
    }
    *res = tuple;
    return QSP_TRUE;
}

QSP_BOOL qspCalculateValue(QSPMathExp *expression, int itemIndex, QSPVariant *res) /* the last item represents the whole expression */
{
    QSPVariant *args;
    QSPMathCompiledOp *item;
    QSP_TINYINT opCode, argsCount, type;
    int oldLocationState;
    if (itemIndex < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    oldLocationState = qspLocationState;
    item = expression->CompItems + itemIndex;
    opCode = item->OpCode;
    argsCount = item->ArgsCount;
    type = qspOps[opCode].ResType;
    if (QSP_ISDEF(type)) res->Type = type;
    if (argsCount)
    {
        int i, argIndices[QSP_MAXMATHOPARGS];
        /* Find positions of the arguments */
        --itemIndex; /* move to the last argument */
        for (i = argsCount - 1; i > 0; --i)
        {
            argIndices[i] = itemIndex;
            itemIndex = qspSkipMathValue(expression, itemIndex);
        }
        argIndices[0] = itemIndex;
        switch (opCode)
        {
        case QSP_OP_AND: /* logical AND operator, we don't pre-evaluate arguments */
            {
                QSPVariant arg;
                if (!qspCalculateArgumentValue(expression, argIndices[0], QSP_TYPE_BOOL, &arg)) return QSP_FALSE;
                if (QSP_ISTRUE(QSP_NUM(arg)))
                {
                    if (!qspCalculateArgumentValue(expression, argIndices[1], QSP_TYPE_BOOL, &arg)) return QSP_FALSE;
                    QSP_PNUM(res) = QSP_TOBOOL(QSP_NUM(arg));
                }
                else
                    QSP_PNUM(res) = QSP_TOBOOL(QSP_FALSE);
                return QSP_TRUE;
            }
        case QSP_OP_OR: /* logical OR operator, we don't pre-evaluate arguments */
            {
                QSPVariant arg;
                if (!qspCalculateArgumentValue(expression, argIndices[0], QSP_TYPE_BOOL, &arg)) return QSP_FALSE;
                if (QSP_ISTRUE(QSP_NUM(arg)))
                    QSP_PNUM(res) = QSP_TOBOOL(QSP_TRUE);
                else
                {
                    if (!qspCalculateArgumentValue(expression, argIndices[1], QSP_TYPE_BOOL, &arg)) return QSP_FALSE;
                    QSP_PNUM(res) = QSP_TOBOOL(QSP_NUM(arg));
                }
                return QSP_TRUE;
            }
        case QSP_OP_NOT: /* logical NOT operator, we don't pre-evaluate arguments */
            {
                QSPVariant arg;
                if (!qspCalculateArgumentValue(expression, argIndices[0], QSP_TYPE_BOOL, &arg)) return QSP_FALSE;
                QSP_PNUM(res) = QSP_TOBOOL(!QSP_NUM(arg));
                return QSP_TRUE;
            }
        case QSP_OP_IIF: /* inline IF operator, we don't pre-evaluate arguments */
            {
                QSPVariant arg;
                int branchIndex;
                if (!qspCalculateArgumentValue(expression, argIndices[0], QSP_TYPE_BOOL, &arg)) return QSP_FALSE;
                branchIndex = (QSP_ISTRUE(QSP_NUM(arg)) ? argIndices[1] : argIndices[2]);
                if (!qspCalculateArgumentValue(expression, branchIndex, QSP_TYPE_UNDEF, res)) return QSP_FALSE;
                qspApplyTypePrefix(res, item->VarType);
                return QSP_TRUE;
            }
        case QSP_OP_INLINEINDEXEDARRITEM: /* array item by index, we don't pre-evaluate arguments */
            {
                QSPVariant index;
                if (!qspCalculateArgumentValue(expression, argIndices[0], QSP_TYPE_UNDEF, &index)) return QSP_FALSE;
                if (!qspGetVarValueByIndex(item->NameIndex, item->VarType, index, res))
                {
                    qspFreeVariant(&index);
                    return QSP_FALSE;
                }
                qspFreeVariant(&index);
                return QSP_TRUE;
            }
        case QSP_OP_FORMAT: /* string with subexpressions, we don't pre-evaluate arguments */
            return qspCalculateFormatValue(expression, argIndices, argsCount, res);
        case QSP_OP_FIELD: /* field of a value */
            if (argsCount > 1)
                return qspCalculateDynamicFieldValue(expression, item, argIndices, res);
            return qspCalculateStaticFieldValue(expression, item, argIndices[0], res);
        case QSP_OP_INLINEFIELD: /* field of array item, we don't pre-evaluate arguments */
            if (argsCount > 1)
                return qspCalculateDynamicInlineFieldValue(expression, item, argIndices, res);
            return qspCalculateStaticInlineFieldValue(expression, item, argIndices[0], res);
        default:
            args = (QSPVariant *)qspAllocateMemory(argsCount * sizeof(QSPVariant));
            if (!args) return QSP_FALSE;
            for (i = 0; i < argsCount; ++i)
            {
                if (!qspCalculateArgumentValue(expression, argIndices[i], qspOps[opCode].ArgsTypes[i], args + i))
                {
                    /* We have to clean up collected arguments */
                    qspFreeVariants(args, i);
                    qspReleaseMemory(args);
                    return QSP_FALSE;
                }
            }
            break;
        }
    }
    switch (opCode)
    {
    case QSP_OP_VALUE:
        /* Copy the value instead of moving it because it has to be possible to reuse the compiled expression */
        qspCopyToNewVariant(expression->Values + item->ValueIndex, res);
        break;
    case QSP_OP_INLINEFIRSTARRITEM:
        qspGetFirstVarValue(item->NameIndex, item->VarType, res);
        break;
    case QSP_OP_INLINELASTARRITEM:
        qspGetLastVarValue(item->NameIndex, item->VarType, res);
        break;
    case QSP_OP_ADD:
        qspAutoConvertCombine(args, args + 1, QSP_ADD_CHAR, res);
        break;
    case QSP_OP_SUB:
        qspAutoConvertCombine(args, args + 1, QSP_SUB_CHAR, res);
        break;
    case QSP_OP_MUL:
        qspAutoConvertCombine(args, args + 1, QSP_MUL_CHAR, res);
        break;
    case QSP_OP_DIV:
        qspAutoConvertCombine(args, args + 1, QSP_DIV_CHAR, res);
        break;
    case QSP_OP_MOD:
        if (QSP_NUM(args[1]) == 0)
        {
            qspSetError(QSP_ERR_DIVBYZERO);
            break;
        }
        QSP_PNUM(res) = qspModNums(QSP_NUM(args[0]), QSP_NUM(args[1]));
        break;
    case QSP_OP_NEGATION:
        qspMultiplyVariantByNum(args, -1, res);
        break;
    case QSP_OP_AFFIRMATION:
        qspMultiplyVariantByNum(args, 1, res);
        break;
    case QSP_OP_TUPLE:
        qspMoveValuesToTuple(args, argsCount, &QSP_PTUPLE(res));
        break;
    case QSP_OP_RECORD:
        {
            QSPTuple names = QSP_TUPLE(expression->Values[item->ValueIndex]);
            if (!qspConvertRecordValues(args, names.Fields, names.FieldsCount)) break;
            qspMoveValuesToRecord(args, argsCount, names, &QSP_PTUPLE(res));
            break;
        }
    case QSP_OP_APPEND:
        qspAutoConvertAppend(args, args + 1, res);
        break;
    case QSP_OP_EQ:
        QSP_PNUM(res) = QSP_TOBOOL(qspVariantsCompare(args, args + 1) == 0);
        break;
    case QSP_OP_NE:
        QSP_PNUM(res) = QSP_TOBOOL(qspVariantsCompare(args, args + 1) != 0);
        break;
    case QSP_OP_LT:
        QSP_PNUM(res) = QSP_TOBOOL(qspVariantsCompare(args, args + 1) < 0);
        break;
    case QSP_OP_GT:
        QSP_PNUM(res) = QSP_TOBOOL(qspVariantsCompare(args, args + 1) > 0);
        break;
    case QSP_OP_LEQ:
        QSP_PNUM(res) = QSP_TOBOOL(qspVariantsCompare(args, args + 1) <= 0);
        break;
    case QSP_OP_GEQ:
        QSP_PNUM(res) = QSP_TOBOOL(qspVariantsCompare(args, args + 1) >= 0);
        break;
    /* Embedded functions -------------------------------------------------------------- */
    case QSP_OP_LOC:
        {
            int nameIndex;
            if (!qspGetLocNameIndexByArg(args, QSP_FALSE, &nameIndex)) break;
            QSP_PNUM(res) = QSP_TOBOOL(qspGetLoc(nameIndex) != 0);
            break;
        }
    case QSP_OP_OBJ:
        {
            int objsCount;
            if (!qspObjsCountByName(QSP_STR(args[0]), &objsCount)) break;
            QSP_PNUM(res) = QSP_TOBOOL(objsCount > 0);
            break;
        }
    case QSP_OP_LCASE:
        qspMoveToNewVariant(args, res);
        qspLowerStr(&QSP_PSTR(res));
        break;
    case QSP_OP_UCASE:
        qspMoveToNewVariant(args, res);
        qspUpperStr(&QSP_PSTR(res));
        break;
    case QSP_OP_STR:
        qspMoveToNewVariant(args, res);
        break;
    case QSP_OP_VAL:
        QSP_PNUM(res) = qspGetVariantAsNum(args, 0);
        break;
    case QSP_OP_ARRSIZE:
        QSP_PNUM(res) = qspArraySizeByArg(args);
        break;
    case QSP_OP_TRIM:
        qspCopyToNewText(qspDelSpc(QSP_STR(args[0])), &QSP_PSTR(res));
        break;
    case QSP_OP_INPUT:
        QSP_PSTR(res) = qspCallInputBox(QSP_STR(args[0]));
        break;
    case QSP_OP_RND:
        QSP_PNUM(res) = qspUniformRand(1, 1000);
        break;
    case QSP_OP_COUNTOBJ:
        if (argsCount)
        {
            int objsCount;
            if (!qspObjsCountByName(QSP_STR(args[0]), &objsCount)) break;
            QSP_PNUM(res) = objsCount;
        }
        else
            QSP_PNUM(res) = qspCurObjsCount;
        break;
    case QSP_OP_MSECSCOUNT:
        QSP_PNUM(res) = qspGetTime();
        break;
    case QSP_OP_USERTEXT:
        qspCopyToNewText(qspCurInput, &QSP_PSTR(res));
        break;
    case QSP_OP_CURLOC:
        if (qspCurLoc)
            qspCopyToNewText(qspCurLoc->Name, &QSP_PSTR(res));
        else
            QSP_PSTR(res) = qspNullString;
        break;
    case QSP_OP_SELOBJ:
        if (qspCurSelObject >= 0)
            qspCopyToNewText(qspCurObjects[qspCurSelObject].Name, &QSP_PSTR(res));
        else
            QSP_PSTR(res) = qspNullString;
        break;
    case QSP_OP_SELACT:
        if (qspCurSelAction >= 0)
            qspCopyToNewText(qspCurActions[qspCurSelAction].Desc, &QSP_PSTR(res));
        else
            QSP_PSTR(res) = qspNullString;
        break;
    case QSP_OP_MAINTEXT:
        qspCopyToNewText(qspBufStringToString(qspCurDesc), &QSP_PSTR(res));
        break;
    case QSP_OP_STATTEXT:
        qspCopyToNewText(qspBufStringToString(qspCurVars), &QSP_PSTR(res));
        break;
    case QSP_OP_CURACTS:
        qspGetAllActionsAsCode(&QSP_PSTR(res));
        break;
    case QSP_OP_CUROBJS:
        qspGetAllObjectsAsCode(&QSP_PSTR(res));
        break;
    /* External functions -------------------------------------------------------------- */
    default:
        qspOps[opCode].Func(args, argsCount, res);
        if (qspLocationState != oldLocationState) break;
        qspApplyTypePrefix(res, item->VarType);
        break;
    }
    if (argsCount)
    {
        qspFreeVariants(args, argsCount);
        qspReleaseMemory(args);
    }
    return (qspLocationState == oldLocationState);
}

void qspClearAllMathExps(QSP_BOOL toInit)
{
    int i, j;
    QSPCachedMathExp *exp;
    QSPCachedMathExpsBucket *bucket = qspCachedMathExps;
    for (i = 0; i < QSP_CACHEDEXPRBUCKETS; ++i, ++bucket)
    {
        if (!toInit && bucket->ExpsCount)
        {
            for (j = bucket->ExpsCount, exp = bucket->Exps; j > 0; --j, ++exp)
            {
                qspFreeString(&exp->Text);
                qspReleaseMathExp(exp->CompiledExp);
            }
        }
        bucket->ExpsCount = 0;
        bucket->ExpToEvict = 0;
    }
}

INLINE QSP_BOOL qspCompileMathExpFromText(QSPString s, QSPMathExp **res)
{
    QSPString code;
    QSPMathExp *expression;
    if (!qspCopyToNewText(s, &code)) return QSP_FALSE;
    qspPrepareStringToExecution(&code);
    expression = qspCompileMathExp(code);
    qspFreeString(&code);
    if (!expression) return QSP_FALSE;
    *res = expression;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspGetCachedMathExp(QSPString s, QSPMathExp **res)
{
    int i, expsCount;
    QSPString text;
    QSPMathExp *expression;
    QSPCachedMathExp *exp;
    QSPCachedMathExpsBucket *bucket;
    if (qspStrLen(s) > QSP_MAXCACHEDEXPRLEN) /* too long to cache */
        return qspCompileMathExpFromText(s, res);
    bucket = qspCachedMathExps + qspGetTextHash(s) % QSP_CACHEDEXPRBUCKETS;
    expsCount = bucket->ExpsCount;
    for (i = expsCount, exp = bucket->Exps; i > 0; --i, ++exp)
    {
        if (qspStrsEqual(exp->Text, s))
        {
            qspAcquireMathExp(exp->CompiledExp);
            *res = exp->CompiledExp;
            return QSP_TRUE;
        }
    }
    if (!qspCompileMathExpFromText(s, &expression))
        return QSP_FALSE;
    if (!qspCopyToNewText(s, &text))
    {
        qspReleaseMathExp(expression);
        return QSP_FALSE;
    }
    if (expsCount < QSP_MAXCACHEDEXPRBUCKETSIZE)
    {
        exp = bucket->Exps + expsCount;
        bucket->ExpsCount++;
    }
    else
    {
        exp = bucket->Exps + bucket->ExpToEvict;
        qspFreeString(&exp->Text);
        qspReleaseMathExp(exp->CompiledExp);
        bucket->ExpToEvict = (bucket->ExpToEvict + 1) % QSP_MAXCACHEDEXPRBUCKETSIZE;
    }
    exp->CompiledExp = expression;
    exp->Text = text;
    qspAcquireMathExp(exp->CompiledExp);
    *res = exp->CompiledExp;
    return QSP_TRUE;
}

QSP_BOOL qspCalculateExprValue(QSPString expr, QSPVariant *res)
{
    QSPMathExp *expression;
    if (!qspGetCachedMathExp(expr, &expression)) return QSP_FALSE;
    if (!qspCalculateValue(expression, expression->ItemsCount - 1, res))
    {
        qspReleaseMathExp(expression);
        return QSP_FALSE;
    }
    qspReleaseMathExp(expression);
    return QSP_TRUE;
}

INLINE void qspFunctionLen(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSPVariant *res)
{
    switch (QSP_BASETYPE(args[0].Type))
    {
    case QSP_TYPE_UNDEF:
        QSP_PNUM(res) = 0;
        break;
    case QSP_TYPE_TUPLE:
        QSP_PNUM(res) = QSP_TUPLE(args[0]).FieldsCount;
        break;
    case QSP_TYPE_NUM:
        {
            QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
            QSP_PNUM(res) = qspStrLen(qspNumToStr(buf, QSP_NUM(args[0])));
            break;
        }
    case QSP_TYPE_STR:
        QSP_PNUM(res) = qspStrLen(QSP_STR(args[0]));
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
}

INLINE void qspFunctionIsNum(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSPVariant *res)
{
    switch (QSP_BASETYPE(args[0].Type))
    {
    case QSP_TYPE_UNDEF:
        QSP_PNUM(res) = QSP_TOBOOL(QSP_FALSE);
        break;
    case QSP_TYPE_TUPLE:
        QSP_PNUM(res) = QSP_TOBOOL(qspIsTupleNumber(QSP_TUPLE(args[0])));
        break;
    case QSP_TYPE_NUM:
        QSP_PNUM(res) = QSP_TOBOOL(QSP_TRUE);
        break;
    case QSP_TYPE_STR:
        QSP_PNUM(res) = QSP_TOBOOL(qspIsStrNumber(QSP_STR(args[0])));
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
}

INLINE void qspFunctionStrComp(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSPVariant *res)
{
    QSP_BOOL isMatched;
    QSPRegExp *regExp = qspRegExpGetCompiled(QSP_STR(args[1]));
    if (!regExp) return;
    if (!qspRegExpStrMatch(regExp, QSP_STR(args[0]), &isMatched))
        return;
    QSP_PNUM(res) = QSP_TOBOOL(isMatched);
}

INLINE void qspFunctionStrFind(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int foundLen;
    QSP_CHAR *foundPos;
    QSPRegExp *regExp = qspRegExpGetCompiled(QSP_STR(args[1]));
    if (!regExp) return;
    if (count == 3)
    {
        int groupInd = QSP_TOINT(QSP_NUM(args[2]));
        if (groupInd < 0) groupInd = 0;
        if (!qspRegExpStrSearch(regExp, QSP_STR(args[0]), 0, groupInd, &foundPos, &foundLen))
            return;
    }
    else
    {
        if (!qspRegExpStrSearch(regExp, QSP_STR(args[0]), 0, 0, &foundPos, &foundLen))
            return;
    }
    if (foundPos && foundLen)
        qspCopyToNewText(qspStringFromLen(foundPos, foundLen), &QSP_PSTR(res));
    else
        QSP_PSTR(res) = qspNullString;
}

INLINE void qspFunctionStrPos(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    QSP_CHAR *foundPos;
    QSPRegExp *regExp = qspRegExpGetCompiled(QSP_STR(args[1]));
    if (!regExp) return;
    if (count == 3)
    {
        int groupInd = QSP_TOINT(QSP_NUM(args[2]));
        if (groupInd < 0) groupInd = 0;
        if (!qspRegExpStrSearch(regExp, QSP_STR(args[0]), 0, groupInd, &foundPos, 0))
            return;
    }
    else
    {
        if (!qspRegExpStrSearch(regExp, QSP_STR(args[0]), 0, 0, &foundPos, 0))
            return;
    }
    QSP_PNUM(res) = (foundPos ? (int)(foundPos - QSP_STR(args[0]).Str) + 1 : 0);
}

INLINE void qspFunctionInstr(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int len = qspStrLen(QSP_STR(args[0]));
    QSP_BIGINT start = (count == 3 ? QSP_NUM(args[2]) : 1);
    if (start < 1) start = 1;
    if (start <= len)
    {
        QSP_CHAR *foundPos;
        QSPString subString = QSP_STR(args[0]);
        subString.Str += start - 1;
        foundPos = qspStrStr(subString, QSP_STR(args[1]));
        QSP_PNUM(res) = (foundPos ? (int)(foundPos - QSP_STR(args[0]).Str) + 1 : 0);
    }
    else
        QSP_PNUM(res) = 0;
}

INLINE void qspFunctionMid(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int len = qspStrLen(QSP_STR(args[0]));
    QSP_BIGINT start = QSP_NUM(args[1]);
    if (start < 1) start = 1;
    if (start <= len)
    {
        int beg = start - 1;
        len -= beg;
        if (count == 3) len = qspClampNum(QSP_NUM(args[2]), 0, len);
        qspCopyToNewText(qspStringFromLen(QSP_STR(args[0]).Str + beg, len), &QSP_PSTR(res));
    }
    else
        QSP_PSTR(res) = qspNullString;
}

INLINE void qspFunctionReplace(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    if (count >= 3)
    {
        int maxReplacements = (count == 4 ? QSP_TOINT(QSP_NUM(args[3])) : INT_MAX);
        qspReplaceText(QSP_STR(args[0]), QSP_STR(args[1]), QSP_STR(args[2]), maxReplacements, QSP_FALSE, &QSP_PSTR(res));
    }
    else
        qspReplaceText(QSP_STR(args[0]), QSP_STR(args[1]), qspNullString, INT_MAX, QSP_FALSE, &QSP_PSTR(res));
}

INLINE void qspFunctionArrType(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int arrIndex;
    QSPVariant *value;
    QSPString typePrefix;
    QSPVarData *varData = qspVarDataByArg(args, QSP_FALSE, 0);
    if (!varData) return;
    arrIndex = (count >= 2 ? qspGetVarItemIndex(varData, args[1]) : 0);
    value = ((arrIndex >= 0 && arrIndex < varData->ValsCount) ? varData->Values + arrIndex : 0);
    if (count == 3)
    {
        /* Extract the specified fields anyway to raise an error if they are wrong */
        QSPField fields[QSP_MAXMATHOPARGS];
        int fieldsCount = qspGetFieldsFromPath(QSP_TUPLE(args[2]), QSP_FALSE, fields);
        if (fieldsCount < 0) return;
        value = qspGetTupleFieldValueByPath(value, fields, fieldsCount);
    }
    if (!value)
    {
        QSP_PSTR(res) = qspNullString; /* no such item or field */
        return;
    }
    switch (QSP_BASETYPE(value->Type))
    {
    case QSP_TYPE_UNDEF:
        typePrefix = qspNullString;
        break;
    case QSP_TYPE_TUPLE:
        typePrefix = QSP_STATIC_STR(QSP_TUPLETYPE);
        break;
    case QSP_TYPE_NUM:
        typePrefix = QSP_STATIC_STR(QSP_NUMTYPE);
        break;
    case QSP_TYPE_STR:
        typePrefix = QSP_STATIC_STR(QSP_STRTYPE);
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
    qspCopyToNewText(typePrefix, &QSP_PSTR(res));
}

INLINE void qspFunctionArrKey(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int arrIndex;
    QSPVarData *varData = qspVarDataByArg(args, QSP_FALSE, 0);
    if (!varData) return;
    arrIndex = (count == 2 ? QSP_TOINT(QSP_NUM(args[1])) : 0);
    if (arrIndex >= 0 && arrIndex < varData->ValsCount)
    {
        int keyIndex = qspGetVarKeyIndex(varData, arrIndex);
        if (keyIndex >= 0)
        {
            qspCopyToNewVariant(&varData->Keys[keyIndex].Key, res);
            return;
        }
    }
    qspInitVariant(res, QSP_TYPE_UNDEF);
}

INLINE void qspFunctionArrItem(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    switch (count)
    {
    case 1:
        qspGetVarValueByArg(args, qspNumVariant(0), res);
        break;
    case 2:
        qspGetVarValueByArg(args, args[1], res);
        break;
    default:
        qspGetVarFieldValueByArg(args, args[1], QSP_TUPLE(args[2]), res);
        break;
    }
}

INLINE void qspFunctionArrPos(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    if (count == 2)
        QSP_PNUM(res) = qspArrayPosByArg(args, args + 1, 0);
    else
    {
        int startInd = QSP_TOINT(QSP_NUM(args[2]));
        if (startInd < 0) startInd = 0;
        QSP_PNUM(res) = qspArrayPosByArg(args, args + 1, startInd);
    }
}

INLINE void qspFunctionArrComp(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    if (count == 2)
        QSP_PNUM(res) = qspArrayPosRegExpByArg(args, QSP_STR(args[1]), 0);
    else
    {
        int startInd = QSP_TOINT(QSP_NUM(args[2]));
        if (startInd < 0) startInd = 0;
        QSP_PNUM(res) = qspArrayPosRegExpByArg(args, QSP_STR(args[1]), startInd);
    }
}

INLINE void qspFunctionArrPack(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int startInd, itemsCount;
    QSPVarData *varData = qspVarDataByArg(args, QSP_FALSE, 0);
    if (!varData) return;
    if (count >= 2)
        startInd = qspClampNum(QSP_NUM(args[1]), 0, varData->ValsCount);
    else
        startInd = 0;
    if (count == 3)
        itemsCount = qspClampNum(QSP_NUM(args[2]), 0, varData->ValsCount - startInd);
    else
        itemsCount = varData->ValsCount - startInd;
    qspCopyArrayToTuple(varData, startInd, itemsCount, &QSP_PTUPLE(res));
}

INLINE void qspFunctionMin(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    if (count == 1)
    {
        qspArrayMinMaxItemByArg(args, QSP_TRUE, res);
    }
    else
    {
        int i, minInd = 0;
        for (i = 1; i < count; ++i)
        {
            if (qspVariantsCompare(args + i, args + minInd) < 0)
                minInd = i;
        }
        qspMoveToNewVariant(args + minInd, res);
    }
}

INLINE void qspFunctionMax(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    if (count == 1)
    {
        qspArrayMinMaxItemByArg(args, QSP_FALSE, res);
    }
    else
    {
        int i, maxInd = 0;
        for (i = 1; i < count; ++i)
        {
            if (qspVariantsCompare(args + i, args + maxInd) > 0)
                maxInd = i;
        }
        qspMoveToNewVariant(args + maxInd, res);
    }
}

INLINE void qspFunctionRand(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    QSP_BIGINT min, max;
    min = QSP_NUM(args[0]);
    max = (count >= 2 ? QSP_NUM(args[1]) : 1);
    if (min > max)
    {
        QSP_BIGINT temp = min;
        min = max;
        max = temp;
    }
    if (count == 3)
    {
        QSP_BIGINT mean = QSP_NUM(args[2]);
        QSP_PNUM(res) = qspNormalRand(min, max, mean);
    }
    else
        QSP_PNUM(res) = qspUniformRand(min, max);
}

INLINE void qspFunctionRGB(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    unsigned int r, g, b, a = 0xFF;
    r = qspClampNum(QSP_NUM(args[0]), 0x00, 0xFF);
    g = qspClampNum(QSP_NUM(args[1]), 0x00, 0xFF);
    b = qspClampNum(QSP_NUM(args[2]), 0x00, 0xFF);
    if (count == 4) a = qspClampNum(QSP_NUM(args[3]), 0x00, 0xFF);
    QSP_PNUM(res) = (a << 24) | (b << 16) | (g << 8) | r;
}

INLINE void qspFunctionDesc(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSPVariant *res)
{
    int nameIndex;
    QSPLocation *loc;
    if (!qspGetLocNameIndexByArg(args, QSP_FALSE, &nameIndex)) return;
    loc = qspGetLoc(nameIndex);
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
    ++qspCurCallDepth;
    qspFormatText(loc->Desc, &QSP_PSTR(res));
    --qspCurCallDepth;
}

INLINE void qspFunctionGetObj(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSPVariant *res)
{
    QSP_BIGINT objPos = QSP_NUM(args[0]);
    if (objPos >= 1 && objPos <= qspCurObjsCount)
        qspCopyToNewText(qspCurObjects[objPos - 1].Name, &QSP_PSTR(res));
    else
        QSP_PSTR(res) = qspNullString;
}

INLINE void qspFunctionIsPlay(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSPVariant *res)
{
    if (qspIsAnyString(QSP_STR(args[0])))
        QSP_PNUM(res) = QSP_TOBOOL(qspCallIsPlayingFile(QSP_STR(args[0])));
    else
        QSP_PNUM(res) = QSP_TOBOOL(QSP_FALSE);
}

INLINE void qspFunctionQspVer(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    int oldLocationState = qspLocationState;
    QSPString param = (count ? QSP_STR(args[0]) : qspNullString);
    QSP_PSTR(res) = qspCallVersion(param);
    if (qspLocationState != oldLocationState) return;
    if (qspIsEmpty(param) && qspIsEmpty(QSP_PSTR(res)))
    {
        qspClearText(&QSP_PSTR(res)); /* make sure the buffer is deallocated */
        qspCopyToNewText(QSP_STATIC_STR(QSP_VER), &QSP_PSTR(res));
    }
}

INLINE void qspFunctionFunc(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    qspExecLocByArgWithArgs(args, args + 1, count - 1, QSP_TRUE, res);
}

INLINE void qspFunctionDynEval(QSPVariant *args, QSP_TINYINT count, QSPVariant *res)
{
    qspExecStringAsCodeWithArgs(QSP_STR(args[0]), args + 1, count - 1, res);
}
