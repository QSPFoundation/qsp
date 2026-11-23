/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"
#include "mathops.h"
#include "text.h"

#ifndef QSP_CODETOOLSDEFINES
    #define QSP_CODETOOLSDEFINES

    #define QSP_EOLEXT QSP_FMT("_")
    #define QSP_CACHEDCODEBUCKETS 64
    #define QSP_MAXCACHEDCODEBUCKETSIZE 8
    #define QSP_MAXCACHEDCODELEN 8192

    enum
    {
        QSP_ARG_NONE, /* no argument */
        QSP_ARG_EMPTY, /* empty text */
        QSP_ARG_EXPRESSION, /* compiled on the first evaluation */
        QSP_ARG_COMPILED, /* compiled expression */
        QSP_ARG_LITERAL /* constant value */
    };

    enum
    {
        QSP_CODE_TOPLEVEL = 1 << 0, /* code of location */
        QSP_CODE_SINGLELINE = 1 << 1 /* single-line code */
    };

    typedef struct
    {
        union
        {
            QSPString Text; /* QSP_ARG_EMPTY, QSP_ARG_EXPRESSION */
            QSPMathExp *CompiledExp; /* QSP_ARG_COMPILED */
            QSPVariant Value; /* QSP_ARG_LITERAL */
        } Data;
        QSP_TINYINT Type; /* selects the member of Data */
    } QSPCachedArg;

    typedef struct
    {
        int NameIndex;
        QSP_TINYINT VarType; /* type prefix of the name or the last field */
        QSPCachedArg Index;
        QSPString Path; /* text of the field path */
        QSPField *Fields; /* 0 until the first evaluation */
        QSPCachedArg *DynamicFields; /* computed field names */
        int FieldsCount;
        int DynamicCount;
    } QSPCachedTarget;

    typedef struct
    {
        QSPCachedTarget *Targets;
        int TargetsCount;
        QSP_CHAR Operation; /* 0 for LOCAL without a value */
        QSPCachedArg Value;
    } QSPCachedAssignment;

    typedef struct QSPCachedLoop_s QSPCachedLoop;
    typedef struct QSPCachedAct_s QSPCachedAct;

    typedef struct
    {
        QSP_TINYINT Stat; /* selects the member of Data */
        QSP_TINYINT ErrorCode;
        QSP_TINYINT ArgsCount; /* of Data.Args */
        int EndPos;
        union
        {
            QSPCachedArg *Args; /* regular statements */
            QSPCachedLoop *Loop; /* LOOP */
            QSPCachedAssignment *Assignment; /* SET, LOCAL */
            QSPCachedAct *Act; /* ACT */
        } Data; /* 0 for invalid statement, ErrorCode stores the error */
    } QSPCachedStat;

    typedef struct QSPLineOfCode_s
    {
        QSPString Str;
        int LineNum;
        int LinesToEnd; /* lines to skip to reach the end of multiline block */
        int LinesToElse; /* lines to skip to reach the next ELSE branch or the end of multiline block */
        QSPCachedStat *Stats;
        int StatsCount;
    } QSPLineOfCode;

    typedef struct QSPCachedLoop_s
    {
        QSPCachedArg Condition;
        QSPLineOfCode Initializer;
        QSPLineOfCode Iterator;
    } QSPCachedLoop;

    typedef struct
    {
        QSPString Name;
        int LineIndex;
    } QSPCodeLabel;

    typedef struct QSPCodeBlock_s
    {
        QSPLineOfCode *Lines;
        int LinesCount;
        QSP_TINYINT Flags;
        QSPCodeLabel *Labels;
        int LabelsCount;
        int RefsCount;
    } QSPCodeBlock;

    typedef struct QSPCachedAct_s
    {
        QSPCachedArg Args[2]; /* the name & the image */
        QSP_TINYINT ArgsCount;
        QSPCodeBlock *OnPressCode; /* single-line ACT only, prepared on the first execution */
    } QSPCachedAct;

    typedef struct
    {
        QSPString Text;
        QSPCodeBlock *Code;
    } QSPCachedCodeBlock;

    typedef struct
    {
        QSPCachedCodeBlock Blocks[QSP_MAXCACHEDCODEBUCKETSIZE];
        int BlocksCount;
        int BlockToEvict;
    } QSPCachedCodeBlocksBucket;

    /* External functions */
    QSP_BOOL qspInitLineOfCode(QSPLineOfCode *line, QSPString str, int lineNum, QSP_TINYINT codeFlags);
    void qspFreePrepLines(QSPLineOfCode *lines, int count);
    QSP_BOOL qspCollectLabels(QSPLineOfCode *lines, int linesCount, QSPCodeLabel **labels, int *count);
    void qspFreeLabels(QSPCodeLabel *labels, int count);
    QSP_CHAR *qspDelimPos(QSPString txt, QSP_CHAR ch);
    QSP_BOOL qspUnquoteToNewText(QSPString *s, QSPString *text);
    QSP_CHAR *qspKeywordPos(QSPString txt, QSPString str, QSP_BOOL isIsolated);
    void qspPrepareStringToExecution(QSPString *str);
    QSP_BOOL qspPreprocessData(QSPString data, QSP_TINYINT flags, QSPCodeBlock **res);
    void qspClearAllCodeBlocks(QSP_BOOL toInit);
    QSP_BOOL qspGetCachedCodeBlock(QSPString s, QSPCodeBlock **res);
    QSP_BOOL qspParseTargetFields(QSPCachedTarget *target);
    QSP_BOOL qspCalculateTargetFields(QSPCachedTarget *target, QSPField *fields, QSP_BOOL toIntern);
    QSP_BOOL qspCalculateArgValue(QSPCachedArg *arg, QSPVariant *res);

    INLINE QSP_BOOL qspNewCodeBlock(QSPLineOfCode *lines, int linesCount, QSP_TINYINT flags, QSPCodeBlock **res)
    {
        QSPCodeBlock *code = (QSPCodeBlock *)malloc(sizeof(QSPCodeBlock));
        if (!code)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        code->Lines = lines;
        code->LinesCount = linesCount;
        code->Flags = flags;
        code->RefsCount = 1;
        if (!qspCollectLabels(lines, linesCount, &code->Labels, &code->LabelsCount))
        {
            free(code);
            return QSP_FALSE;
        }
        *res = code;
        return QSP_TRUE;
    }

    INLINE QSP_BOOL qspNewCodeBlockFromLine(QSPString str, int lineNum, QSP_TINYINT flags, QSPCodeBlock **res)
    {
        QSPString lineStr;
        QSPLineOfCode *line = (QSPLineOfCode *)malloc(sizeof(QSPLineOfCode));
        if (!line)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        if (!qspCopyToNewText(str, &lineStr))
        {
            free(line);
            return QSP_FALSE;
        }
        if (!qspInitLineOfCode(line, lineStr, lineNum, flags)) /* the line takes the copy */
        {
            qspFreeString(&lineStr);
            free(line);
            return QSP_FALSE;
        }
        if (!qspNewCodeBlock(line, 1, flags, res))
        {
            qspFreePrepLines(line, 1);
            return QSP_FALSE;
        }
        return QSP_TRUE;
    }

    INLINE void qspAcquireCodeBlock(QSPCodeBlock *code)
    {
        ++code->RefsCount;
    }

    INLINE void qspReleaseCodeBlock(QSPCodeBlock *code)
    {
        if (--code->RefsCount == 0)
        {
            qspFreePrepLines(code->Lines, code->LinesCount);
            qspFreeLabels(code->Labels, code->LabelsCount);
            free(code);
        }
    }

#endif
