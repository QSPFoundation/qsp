/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "codetools.h"
#include "errors.h"
#include "locations.h"
#include "statements.h"
#include "text.h"
#include "variables.h"
#include "variant.h"

QSPCachedCodeBlocksBucket qspCachedCodeBlocks[QSP_CACHEDCODEBUCKETS];

INLINE int qspStatStringCompare(const void *name, const void *compareTo);
INLINE QSP_TINYINT qspGetStatCode(QSPString s, QSP_CHAR **pos);
INLINE QSP_BOOL qspInitLiteralArg(QSPCachedArg *arg, QSPVariant value, QSP_TINYINT type);
INLINE QSP_BOOL qspInitArg(QSPCachedArg *arg, QSPString s, QSP_TINYINT type);
INLINE QSP_BOOL qspInitStatData(QSPCachedStat *stat, QSPString s, QSPString lineStr);
INLINE QSP_BOOL qspNewAssignment(QSP_TINYINT statCode, QSPString s, QSP_TINYINT *errorCode, QSPCachedAssignment **res);
INLINE QSP_BOOL qspNewLoop(QSPString s, QSP_TINYINT *errorCode, QSPCachedLoop **res);
INLINE QSP_BOOL qspNewUserCallArgs(QSPString s, QSP_TINYINT *argsCount, QSP_TINYINT *errorCode, QSPCachedArg **res);
INLINE QSP_BOOL qspNewAct(QSPString s, QSP_TINYINT *errorCode, QSPCachedAct **res);
INLINE QSP_BOOL qspNewSingleArg(QSPString s, QSP_TINYINT *argsCount, QSP_TINYINT *errorCode, QSPCachedArg **res);
INLINE QSP_BOOL qspNewRegularArgs(QSP_TINYINT statCode, QSPString s, QSP_TINYINT *argsCount, QSP_TINYINT *errorCode, QSPCachedArg **res);
INLINE QSP_BOOL qspInitAssignmentTargets(QSPCachedTarget *targets, QSPString names, QSP_TINYINT *errorCode, int *res);
INLINE QSP_BOOL qspInitAssignmentTarget(QSPCachedTarget *target, QSPString s, QSP_TINYINT *errorCode);
INLINE QSP_BOOL qspAppendRegularArgs(QSPCachedArg *foundArgs, QSP_TINYINT argsCount, QSP_TINYINT statCode, QSPString s, QSP_TINYINT *errorCode, QSP_TINYINT *res);
INLINE QSP_BOOL qspCopyToNewArgs(QSPCachedArg *foundArgs, QSP_TINYINT argsCount, QSPCachedArg **res);
INLINE void qspFreeArg(QSPCachedArg *arg);
INLINE void qspFreeArgs(QSPCachedArg *args, int count);
INLINE void qspFreeCachedStats(QSPCachedStat *stats, int count);
INLINE QSP_CHAR *qspSkipQuotedString(QSPString s);
INLINE QSP_BOOL qspIsContinuedLine(QSPString str);
INLINE QSP_BOOL qspAppendLineToResult(int lineNum, QSPBufString *strBuf, QSPLineOfCode *line, QSP_TINYINT codeFlags);

INLINE int qspStatStringCompare(const void *name, const void *compareTo)
{
    QSPStatName *statName = (QSPStatName *)compareTo;
    return qspStrsPartCompare(*(QSPString *)name, statName->Name);
}

INLINE QSP_TINYINT qspGetStatCode(QSPString s, QSP_CHAR **pos)
{
    int i, strLen, nameLen;
    QSPStatName *name;
    if (qspIsEmpty(s)) return QSP_STAT_UNKNOWN;
    strLen = qspStrLen(s);
    for (i = 0; i < QSP_STATSLEVELS; ++i)
    {
        name = (QSPStatName *)bsearch(&s, qspStatsNames[i], qspStatsNamesCounts[i], sizeof(QSPStatName), qspStatStringCompare);
        if (name)
        {
            nameLen = qspStrLen(name->Name);
            if (name->IsIsolated)
            {
                if (nameLen == strLen || (nameLen < strLen && qspIsInClass(s.Str[nameLen], QSP_CHAR_DELIM)))
                {
                    *pos = s.Str + nameLen;
                    return name->Code;
                }
            }
            else
            {
                *pos = s.Str + nameLen;
                return name->Code;
            }
        }
    }
    return QSP_STAT_UNKNOWN;
}

INLINE QSP_BOOL qspInitLiteralArg(QSPCachedArg *arg, QSPVariant value, QSP_TINYINT type)
{
    switch (type)
    {
    case QSP_TYPE_VARREF:
        {
            int nameIndex;
            QSP_TINYINT varType;
            if (!qspGetVarNameIndexByArg(&value, QSP_TRUE, &varType, &nameIndex))
                return QSP_FALSE;
            if (nameIndex <= 0) break; /* raise error at runtime */
            value = qspVarRefVariant(nameIndex, varType);
            break;
        }
    case QSP_TYPE_LOCREF:
        {
            int nameIndex;
            if (!qspGetLocNameIndexByArg(&value, QSP_TRUE, &nameIndex))
                return QSP_FALSE;
            value = qspLocRefVariant(nameIndex);
            break;
        }
    }
    arg->Data.Value = value;
    arg->Type = QSP_ARG_LITERAL;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspInitArg(QSPCachedArg *arg, QSPString s, QSP_TINYINT type)
{
    s = qspDelSpc(s);
    if (qspIsEmpty(s))
    {
        arg->Data.Text = s;
        arg->Type = QSP_ARG_EMPTY;
        return QSP_TRUE;
    }
    if (qspIsStrNumber(s)) /* signed literals don't need compiling */
        return qspInitLiteralArg(arg, qspNumVariant(qspStrToNum(s, 0)), type);
    if (qspStrLen(s) >= 2) /* literals keep the text between the delimiters */
    {
        QSP_CHAR first = *s.Str, *lastPos = s.End - 1;
        QSPString text = qspStringFromPair(s.Str + 1, lastPos);
        if (qspIsInClass(first, QSP_CHAR_QUOT))
        {
            /* Simple strings only: without doubled quotes & subexpressions */
            if (*lastPos == first && !qspStrChar(text, first) && !qspStrStr(text, QSP_STATIC_STR(QSP_LSUBEX)))
                return qspInitLiteralArg(arg, qspStrVariant(text, QSP_TYPE_STR), type);
        }
        else if (first == QSP_LCODE_CHAR)
        {
            if (qspDelimPos(s, QSP_RCODE_CHAR) == lastPos)
                return qspInitLiteralArg(arg, qspStrVariant(text, QSP_TYPE_CODE), type);
        }
    }
    arg->Data.Text = s;
    arg->Type = QSP_ARG_EXPRESSION;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspInitStatData(QSPCachedStat *stat, QSPString s, QSPString lineStr)
{
    memset(&stat->Data, 0, sizeof(stat->Data));
    stat->ErrorCode = 0;
    stat->ArgsCount = 0;
    if (qspStats[stat->Stat].Flags & QSP_STATPROP_COLONREQUIRED)
    {
        if (!qspIsCharAtPos(lineStr, s.End, QSP_COLONDELIM_CHAR))
        {
            stat->ErrorCode = QSP_ERR_COLONNOTFOUND;
            return QSP_TRUE;
        }
    }
    switch (stat->Stat)
    {
    case QSP_STAT_MULTILINEACT:
    case QSP_STAT_MULTILINELOOP:
    case QSP_STAT_MULTILINEIF:
    case QSP_STAT_MULTILINEELSEIF:
    case QSP_STAT_MULTILINEELSE: /* multiline statements appear after the line is parsed */
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    case QSP_STAT_UNKNOWN:
    case QSP_STAT_LABEL:
    case QSP_STAT_ELSE:
    case QSP_STAT_END:
    case QSP_STAT_COMMENT:
        return QSP_TRUE;
    case QSP_STAT_SET:
    case QSP_STAT_LOCAL:
    case QSP_STAT_ALIAS:
        return qspNewAssignment(stat->Stat, s, &stat->ErrorCode, &stat->Data.Assignment);
    case QSP_STAT_LOOP:
        return qspNewLoop(s, &stat->ErrorCode, &stat->Data.Loop);
    case QSP_STAT_USERCALL:
        return qspNewUserCallArgs(s, &stat->ArgsCount, &stat->ErrorCode, &stat->Data.Args);
    case QSP_STAT_ACT:
        return qspNewAct(s, &stat->ErrorCode, &stat->Data.Act);
    case QSP_STAT_IMPLICITSTATEMENT:
    case QSP_STAT_IF:
    case QSP_STAT_ELSEIF:
        return qspNewSingleArg(s, &stat->ArgsCount, &stat->ErrorCode, &stat->Data.Args);
    default:
        return qspNewRegularArgs(stat->Stat, s, &stat->ArgsCount, &stat->ErrorCode, &stat->Data.Args);
    }
}

INLINE QSP_BOOL qspNewAssignment(QSP_TINYINT statCode, QSPString s, QSP_TINYINT *errorCode, QSPCachedAssignment **res)
{
    int targetsCount;
    QSPCachedTarget targets[QSP_MAXSTATARGS];
    QSPCachedAssignment *assignment;
    QSPString names = s, value;
    QSP_CHAR operation = 0, *equalPos = qspDelimPos(s, QSP_EQUAL_CHAR);
    if (equalPos)
    {
        /* A compound operation like += starts before the equal sign */
        QSP_CHAR *opPos = equalPos;
        if (opPos > s.Str && qspIsInList(*(opPos - 1), QSP_ADD QSP_SUB QSP_DIV QSP_MUL))
            --opPos;
        names.End = opPos;
        operation = *opPos;
        value = qspStringFromPair(equalPos + QSP_STATIC_LEN(QSP_EQUAL), s.End);
        if (statCode != QSP_STAT_SET && operation != QSP_EQUAL_CHAR)
        {
            *errorCode = QSP_ERR_SYNTAX; /* LOCAL & ALIAS don't support compound operations */
            return QSP_TRUE;
        }
        if (!qspIsAnyString(value))
        {
            *errorCode = QSP_ERR_SYNTAX; /* missing value */
            return QSP_TRUE;
        }
    }
    else if (statCode != QSP_STAT_LOCAL)
    {
        *errorCode = QSP_ERR_SYNTAX; /* SET & ALIAS require a value */
        return QSP_TRUE;
    }
    if (!qspInitAssignmentTargets(targets, names, errorCode, &targetsCount))
        return QSP_FALSE;
    if (*errorCode) return QSP_TRUE;
    if (statCode == QSP_STAT_ALIAS)
    {
        int i;
        for (i = 0; i < targetsCount; ++i)
        {
            if (targets[i].Index.Type != QSP_ARG_NONE || targets[i].Path.Str)
            {
                *errorCode = QSP_ERR_SYNTAX; /* ALIAS doesn't support indices or fields */
                return QSP_TRUE;
            }
        }
    }
    assignment = (QSPCachedAssignment *)malloc(sizeof(QSPCachedAssignment));
    if (!assignment)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    assignment->Targets = (QSPCachedTarget *)malloc(targetsCount * sizeof(QSPCachedTarget));
    if (!assignment->Targets)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(assignment);
        return QSP_FALSE;
    }
    memcpy(assignment->Targets, targets, targetsCount * sizeof(QSPCachedTarget));
    assignment->TargetsCount = targetsCount;
    assignment->Operation = operation;
    if (equalPos)
    {
        if (!qspInitArg(&assignment->Value, value, QSP_TYPE_UNDEF))
        {
            free(assignment->Targets);
            free(assignment);
            return QSP_FALSE;
        }
    }
    else
        assignment->Value.Type = QSP_ARG_NONE; /* no value */
    *res = assignment;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspNewLoop(QSPString s, QSP_TINYINT *errorCode, QSPCachedLoop **res)
{
    QSPCachedLoop *loop;
    QSPString condition, iterator;
    QSP_CHAR *whilePos, *stepPos;
    whilePos = qspKeywordPos(s, QSP_STATIC_STR(QSP_KEYWORD_WHILE), QSP_TRUE);
    if (!whilePos)
    {
        *errorCode = QSP_ERR_LOOPWHILENOTFOUND;
        return QSP_TRUE;
    }
    condition = qspStringFromPair(whilePos + QSP_STATIC_LEN(QSP_KEYWORD_WHILE), s.End);
    iterator = qspNullString;
    stepPos = qspKeywordPos(condition, QSP_STATIC_STR(QSP_KEYWORD_STEP), QSP_TRUE);
    if (stepPos)
    {
        condition.End = stepPos;
        iterator = qspStringFromPair(stepPos + QSP_STATIC_LEN(QSP_KEYWORD_STEP), s.End);
        if (!qspIsAnyString(iterator))
        {
            *errorCode = QSP_ERR_CODENOTFOUND; /* STEP without code */
            return QSP_TRUE;
        }
    }
    if (!qspIsAnyString(condition))
    {
        *errorCode = QSP_ERR_SYNTAX; /* WHILE without condition */
        return QSP_TRUE;
    }
    loop = (QSPCachedLoop *)malloc(sizeof(QSPCachedLoop));
    if (!loop)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    if (!qspInitLineOfCode(&loop->Initializer, qspStringFromPair(s.Str, whilePos), 0, QSP_CODE_SINGLELINE))
    {
        free(loop);
        return QSP_FALSE;
    }
    if (!qspInitLineOfCode(&loop->Iterator, iterator, 0, QSP_CODE_SINGLELINE))
    {
        qspFreeCachedStats(loop->Initializer.Stats, loop->Initializer.StatsCount);
        free(loop);
        return QSP_FALSE;
    }
    if (!qspInitArg(&loop->Condition, condition, QSP_TYPE_UNDEF))
    {
        qspFreeCachedStats(loop->Initializer.Stats, loop->Initializer.StatsCount);
        qspFreeCachedStats(loop->Iterator.Stats, loop->Iterator.StatsCount);
        free(loop);
        return QSP_FALSE;
    }
    *res = loop;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspNewUserCallArgs(QSPString s, QSP_TINYINT *argsCount, QSP_TINYINT *errorCode, QSPCachedArg **res)
{
    QSP_TINYINT count;
    QSPString name;
    int nameIndex;
    QSPCachedArg foundArgs[QSP_MAXSTATARGS];
    qspSkipSpaces(&s);
    name = qspParseToDelim(&s, QSP_CHAR_DELIM);
    if (qspIsEmpty(name))
    {
        *errorCode = QSP_ERR_SYNTAX;
        return QSP_TRUE;
    }
    if (!qspGetLocNameIndex(name, QSP_TRUE, &nameIndex)) return QSP_FALSE;
    foundArgs[0].Data.Value = qspLocRefVariant(nameIndex); /* the name goes first */
    foundArgs[0].Type = QSP_ARG_LITERAL;
    if (!qspAppendRegularArgs(foundArgs, 1, QSP_STAT_USERCALL, s, errorCode, &count))
        return QSP_FALSE;
    if (*errorCode) return QSP_TRUE;
    if (!qspCopyToNewArgs(foundArgs, count, res))
        return QSP_FALSE;
    *argsCount = count;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspNewAct(QSPString s, QSP_TINYINT *errorCode, QSPCachedAct **res)
{
    QSP_TINYINT count;
    QSPCachedAct *act;
    QSPCachedArg foundArgs[2];
    if (!qspAppendRegularArgs(foundArgs, 0, QSP_STAT_ACT, s, errorCode, &count))
        return QSP_FALSE;
    if (*errorCode) return QSP_TRUE;
    act = (QSPCachedAct *)malloc(sizeof(QSPCachedAct));
    if (!act)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    memcpy(act->Args, foundArgs, count * sizeof(QSPCachedArg));
    act->ArgsCount = count;
    act->OnPressCode = 0;
    *res = act;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspNewSingleArg(QSPString s, QSP_TINYINT *argsCount, QSP_TINYINT *errorCode, QSPCachedArg **res)
{
    QSPCachedArg *args;
    if (!qspIsAnyString(s))
    {
        *errorCode = QSP_ERR_SYNTAX; /* missing value */
        return QSP_TRUE;
    }
    args = (QSPCachedArg *)malloc(sizeof(QSPCachedArg));
    if (!args)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    if (!qspInitArg(args, s, QSP_TYPE_UNDEF)) /* the whole text is the argument */
    {
        free(args);
        return QSP_FALSE;
    }
    *argsCount = 1;
    *res = args;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspNewRegularArgs(QSP_TINYINT statCode, QSPString s, QSP_TINYINT *argsCount, QSP_TINYINT *errorCode, QSPCachedArg **res)
{
    QSP_TINYINT count;
    QSPCachedArg foundArgs[QSP_MAXSTATARGS];
    if (!qspAppendRegularArgs(foundArgs, 0, statCode, s, errorCode, &count))
        return QSP_FALSE;
    if (*errorCode) return QSP_TRUE;
    if (!qspCopyToNewArgs(foundArgs, count, res))
        return QSP_FALSE;
    *argsCount = count;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspInitAssignmentTargets(QSPCachedTarget *targets, QSPString names, QSP_TINYINT *errorCode, int *res)
{
    QSP_CHAR *comma;
    QSPString items[QSP_MAXSTATARGS];
    int i, itemsCount = 0;
    /* Split the list first, its errors take precedence over the target errors */
    while (1)
    {
        if (!qspIsAnyString(names))
        {
            *errorCode = QSP_ERR_SYNTAX;
            return QSP_TRUE;
        }
        if (itemsCount == QSP_MAXSTATARGS)
        {
            *errorCode = QSP_ERR_ARGSCOUNT;
            return QSP_TRUE;
        }
        comma = qspDelimPos(names, QSP_COMMA_CHAR);
        if (!comma) break;
        items[itemsCount] = qspStringFromPair(names.Str, comma);
        ++itemsCount;
        names.Str = comma + QSP_STATIC_LEN(QSP_COMMA);
    }
    items[itemsCount] = names;
    ++itemsCount;
    for (i = 0; i < itemsCount; ++i)
    {
        if (!qspInitAssignmentTarget(targets + i, items[i], errorCode))
            return QSP_FALSE;
        if (*errorCode) return QSP_TRUE;
    }
    *res = itemsCount;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspInitAssignmentTarget(QSPCachedTarget *target, QSPString s, QSP_TINYINT *errorCode)
{
    QSPString name;
    s = qspDelSpc(s);
    target->Index.Type = QSP_ARG_NONE;
    target->Path = qspNullString;
    target->Fields = 0;
    target->FieldsCount = 0;
    target->DynamicFields = 0;
    target->DynamicCount = 0;
    name = qspParseToDelim(&s, QSP_CHAR_DELIM | QSP_CHAR_FIELDREF);
    if (!qspGetExactVarNameIndex(name, QSP_TRUE, &target->VarType, &target->NameIndex)) /* validates the name */
        return QSP_FALSE;
    if (target->NameIndex <= 0)
    {
        *errorCode = QSP_ERR_INCORRECTVARNAME;
        return QSP_TRUE;
    }
    qspSkipSpaces(&s);
    if (qspIsCharAtPos(s, s.Str, QSP_LSBRACK_CHAR))
    {
        QSP_CHAR *indexEnd = qspDelimPos(s, QSP_RSBRACK_CHAR);
        if (!indexEnd)
        {
            *errorCode = QSP_ERR_BRACKETNOTFOUND;
            return QSP_TRUE;
        }
        if (!qspInitArg(&target->Index, qspStringFromPair(s.Str + QSP_STATIC_LEN(QSP_LSBRACK), indexEnd), QSP_TYPE_UNDEF))
            return QSP_FALSE;
        s.Str = indexEnd + QSP_STATIC_LEN(QSP_RSBRACK);
        qspSkipSpaces(&s);
    }
    if (qspParseChar(&s, QSP_FIELDDELIM_CHAR))
    {
        if (qspIsEmpty(s))
        {
            *errorCode = QSP_ERR_INCORRECTFIELDNAME;
            return QSP_TRUE;
        }
        target->Path = s; /* parsed on the first evaluation */
    }
    else if (!qspIsEmpty(s))
        *errorCode = QSP_ERR_INCORRECTVARNAME;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendRegularArgs(QSPCachedArg *foundArgs, QSP_TINYINT argsCount, QSP_TINYINT statCode, QSPString s, QSP_TINYINT *errorCode, QSP_TINYINT *res)
{
    if (qspSkipSpaces(&s))
    {
        if (*s.Str == QSP_LRBRACK_CHAR) /* arguments might be specified using parentheses */
        {
            QSP_CHAR *bracket = qspDelimPos(s, QSP_RRBRACK_CHAR);
            if (!bracket)
            {
                *errorCode = QSP_ERR_BRACKETNOTFOUND;
                return QSP_TRUE;
            }
            if (!qspIsAnyString(qspStringFromPair(bracket + QSP_STATIC_LEN(QSP_RRBRACK), s.End)))
            {
                /* We'll parse arguments between parentheses */
                s = qspStringFromPair(s.Str + QSP_STATIC_LEN(QSP_LRBRACK), bracket);
                qspSkipSpaces(&s);
            }
        }
        if (!qspIsEmpty(s))
        {
            QSP_TINYINT *argsTypes, maxArgsCount;
            QSP_CHAR *pos;
            QSPString arg;
            maxArgsCount = qspStats[statCode].MaxArgsCount;
            argsTypes = qspStats[statCode].ArgsTypes;
            while (1)
            {
                if (argsCount >= maxArgsCount)
                {
                    *errorCode = QSP_ERR_ARGSCOUNT;
                    break;
                }
                pos = qspDelimPos(s, QSP_COMMA_CHAR);
                if (pos)
                {
                    arg = qspStringFromPair(s.Str, pos);
                    if (!qspIsAnyString(arg))
                    {
                        *errorCode = QSP_ERR_SYNTAX; /* missing argument */
                        break;
                    }
                    if (!qspInitArg(foundArgs + argsCount, arg, argsTypes[argsCount]))
                        return QSP_FALSE;
                    ++argsCount;
                }
                else
                {
                    if (!qspInitArg(foundArgs + argsCount, s, argsTypes[argsCount]))
                        return QSP_FALSE;
                    ++argsCount;
                    break;
                }
                s.Str = pos + QSP_STATIC_LEN(QSP_COMMA);
                if (!qspSkipSpaces(&s))
                {
                    *errorCode = QSP_ERR_SYNTAX;
                    break;
                }
            }
        }
    }
    if (argsCount < qspStats[statCode].MinArgsCount)
        *errorCode = QSP_ERR_ARGSCOUNT;
    *res = argsCount;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCopyToNewArgs(QSPCachedArg *foundArgs, QSP_TINYINT argsCount, QSPCachedArg **res)
{
    if (argsCount)
    {
        QSPCachedArg *args = (QSPCachedArg *)malloc(argsCount * sizeof(QSPCachedArg));
        if (!args)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        memcpy(args, foundArgs, argsCount * sizeof(QSPCachedArg));
        *res = args;
        return QSP_TRUE;
    }
    *res = 0;
    return QSP_TRUE;
}

QSP_BOOL qspInitLineOfCode(QSPLineOfCode *line, QSPString str, int lineNum, QSP_TINYINT codeFlags)
{
    int statInd;
    size_t newCount;
    QSP_TINYINT statCode;
    QSPCachedStat *newStats;
    QSP_CHAR *statDelimPos, *paramPos;
    /* 'nextPos' points to the next position to search for a statement */
    /* 'statDelimPos' points to the statement separator (':' or '&') */
    line->Str = str;
    line->LineNum = lineNum;
    /* Always search next ELSE/END starting next line since we don't have all the lines ready to find the right ones yet */
    line->LinesToElse = line->LinesToEnd = 1;
    line->StatsCount = 0;
    line->Stats = 0;
    str = qspDelSpc(str);
    if (qspIsEmpty(str)) return QSP_TRUE;
    statInd = 0;
    statDelimPos = paramPos = 0;
    statCode = qspGetStatCode(str, &paramPos);
    if (statCode != QSP_STAT_COMMENT)
    {
        QSP_CHAR *temp, *elsePos = 0, *nextPos = 0;
        QSP_BOOL toSearchElse = QSP_TRUE;
        if (qspStats[statCode].Flags & QSP_STATPROP_COLONREQUIRED)
        {
            statDelimPos = qspDelimPos(str, QSP_COLONDELIM_CHAR);
            if (statDelimPos)
            {
                nextPos = statDelimPos + QSP_STATIC_LEN(QSP_COLONDELIM);
                if (nextPos == str.End) nextPos = 0;
            }
        }
        else if (statCode == QSP_STAT_ELSE)
        {
            str.Str = paramPos;
            qspSkipSpaces(&str);
            nextPos = str.Str;
            if (nextPos < str.End)
            {
                statDelimPos = nextPos;
                if (*nextPos == QSP_COLONDELIM_CHAR)
                {
                    nextPos += QSP_STATIC_LEN(QSP_COLONDELIM);
                    if (nextPos == str.End) nextPos = 0;
                }
            }
        }
        else
        {
            statDelimPos = qspDelimPos(str, QSP_STATDELIM_CHAR);
            if (statDelimPos) nextPos = statDelimPos + QSP_STATIC_LEN(QSP_STATDELIM);
            elsePos = qspKeywordPos(str, QSP_STATIC_STR(QSP_KEYWORD_ELSE), QSP_TRUE);
            temp = qspKeywordPos(str, QSP_STATIC_STR(QSP_KEYWORD_ELSEIF), QSP_TRUE);
            if (temp && !(elsePos && elsePos < temp)) elsePos = temp; /* keep ELSE if it goes before ELSEIF */
            if (elsePos)
            {
                if (!statDelimPos || elsePos < statDelimPos)
                {
                    nextPos = statDelimPos = elsePos;
                    elsePos = 0;
                }
            }
            else
                toSearchElse = QSP_FALSE;
            if (statCode == QSP_STAT_UNKNOWN && str.Str != statDelimPos)
            {
                if (statDelimPos)
                    temp = qspDelimPos(qspStringFromPair(str.Str, statDelimPos), QSP_EQUAL_CHAR);
                else
                    temp = qspDelimPos(str, QSP_EQUAL_CHAR);
                statCode = (temp ? QSP_STAT_SET : QSP_STAT_IMPLICITSTATEMENT);
            }
        }
        while (statDelimPos && nextPos)
        {
            newCount = (size_t)line->StatsCount + 1;
            if (newCount > QSP_MAX_ITEMS(QSPCachedStat))
            {
                qspSetError(QSP_ERR_MEMORY);
                qspFreeCachedStats(line->Stats, line->StatsCount);
                return QSP_FALSE;
            }
            newStats = (QSPCachedStat *)realloc(line->Stats, newCount * sizeof(QSPCachedStat));
            if (!newStats)
            {
                qspSetError(QSP_ERR_MEMORY);
                qspFreeCachedStats(line->Stats, line->StatsCount);
                return QSP_FALSE;
            }
            line->Stats = newStats;
            line->StatsCount++;
            line->Stats[statInd].Stat = statCode;
            if (paramPos)
            {
                str.Str = paramPos;
                qspSkipSpaces(&str);
            }
            line->Stats[statInd].EndPos = (int)(statDelimPos - line->Str.Str);
            if (!qspInitStatData(line->Stats + statInd, qspStringFromPair(str.Str, statDelimPos), line->Str))
            {
                qspFreeCachedStats(line->Stats, line->StatsCount);
                return QSP_FALSE;
            }
            ++statInd;
            str.Str = nextPos;
            qspSkipSpaces(&str);
            paramPos = 0;
            statCode = qspGetStatCode(str, &paramPos);
            if (!qspIsEmpty(str) && statCode != QSP_STAT_COMMENT)
            {
                if (qspStats[statCode].Flags & QSP_STATPROP_COLONREQUIRED)
                {
                    statDelimPos = qspDelimPos(str, QSP_COLONDELIM_CHAR);
                    if (statDelimPos)
                    {
                        nextPos = statDelimPos + QSP_STATIC_LEN(QSP_COLONDELIM);
                        if (nextPos == str.End) nextPos = 0;
                    }
                }
                else if (statCode == QSP_STAT_ELSE)
                {
                    str.Str = paramPos;
                    qspSkipSpaces(&str);
                    nextPos = str.Str;
                    if (nextPos < str.End)
                    {
                        statDelimPos = nextPos;
                        if (*nextPos == QSP_COLONDELIM_CHAR)
                        {
                            nextPos += QSP_STATIC_LEN(QSP_COLONDELIM);
                            if (nextPos == str.End) nextPos = 0;
                        }
                    }
                    else
                        statDelimPos = 0;
                }
                else
                {
                    statDelimPos = qspDelimPos(str, QSP_STATDELIM_CHAR);
                    if (statDelimPos) nextPos = statDelimPos + QSP_STATIC_LEN(QSP_STATDELIM);
                    if (elsePos && str.Str >= elsePos) elsePos = 0;
                    if (!elsePos && toSearchElse)
                    {
                        elsePos = qspKeywordPos(str, QSP_STATIC_STR(QSP_KEYWORD_ELSE), QSP_TRUE);
                        temp = qspKeywordPos(str, QSP_STATIC_STR(QSP_KEYWORD_ELSEIF), QSP_TRUE);
                        if (temp && !(elsePos && elsePos < temp)) elsePos = temp; /* keep ELSE if it goes before ELSEIF */
                        if (!elsePos) toSearchElse = QSP_FALSE;
                    }
                    if (elsePos && (!statDelimPos || elsePos < statDelimPos))
                    {
                        nextPos = statDelimPos = elsePos;
                        elsePos = 0;
                    }
                    if (statCode == QSP_STAT_UNKNOWN && str.Str != statDelimPos)
                    {
                        if (statDelimPos)
                            temp = qspDelimPos(qspStringFromPair(str.Str, statDelimPos), QSP_EQUAL_CHAR);
                        else
                            temp = qspDelimPos(str, QSP_EQUAL_CHAR);
                        statCode = (temp ? QSP_STAT_SET : QSP_STAT_IMPLICITSTATEMENT);
                    }
                }
            }
            else
                statDelimPos = 0;
        }
    }
    /* Check for ELSE IF */
    if (statInd == 1
        && line->Stats[0].Stat == QSP_STAT_ELSE && statCode == QSP_STAT_IF
        && !qspIsCharAtPos(line->Str, line->Str.Str + line->Stats[0].EndPos, QSP_COLONDELIM_CHAR))
    {
        /* Convert multiline ELSE IF to ELSEIF */
        statCode = QSP_STAT_ELSEIF; /* move current IF as ELSEIF to index 0, it's safe to overwrite ELSE */
        statInd = 0;
    }
    else if (statInd == 2
        && line->Stats[0].Stat == QSP_STAT_ELSE && line->Stats[1].Stat == QSP_STAT_IF && statCode == QSP_STAT_COMMENT
        && !qspIsCharAtPos(line->Str, line->Str.Str + line->Stats[0].EndPos, QSP_COLONDELIM_CHAR))
    {
        /* Convert multiline ELSE IF with a comment to ELSEIF with the comment */
        line->Stats[0].Stat = QSP_STAT_ELSEIF; /* move IF as ELSEIF to index 0, it's safe to overwrite ELSE */
        line->Stats[0].EndPos = line->Stats[1].EndPos;
        line->Stats[0].ArgsCount = line->Stats[1].ArgsCount;
        line->Stats[0].Data.Args = line->Stats[1].Data.Args;
        line->Stats[0].ErrorCode = line->Stats[1].ErrorCode;
        statInd = 1; /* move current comment to index 1 */
    }
    else
    {
        newCount = (size_t)line->StatsCount + 1;
        if (newCount > QSP_MAX_ITEMS(QSPCachedStat))
        {
            qspSetError(QSP_ERR_MEMORY);
            qspFreeCachedStats(line->Stats, line->StatsCount);
            return QSP_FALSE;
        }
        newStats = (QSPCachedStat *)realloc(line->Stats, newCount * sizeof(QSPCachedStat));
        if (!newStats)
        {
            qspSetError(QSP_ERR_MEMORY);
            qspFreeCachedStats(line->Stats, line->StatsCount);
            return QSP_FALSE;
        }
        line->Stats = newStats;
        line->StatsCount++;
    }
    /* Add the last statement */
    line->Stats[statInd].Stat = statCode;
    if (paramPos)
    {
        str.Str = paramPos;
        qspSkipSpaces(&str);
    }
    if (statDelimPos)
    {
        line->Stats[statInd].EndPos = (int)(statDelimPos - line->Str.Str);
        if (!qspInitStatData(line->Stats + statInd, qspStringFromPair(str.Str, statDelimPos), line->Str))
        {
            qspFreeCachedStats(line->Stats, line->StatsCount);
            return QSP_FALSE;
        }
    }
    else
    {
        line->Stats[statInd].EndPos = (int)(str.End - line->Str.Str);
        if (!qspInitStatData(line->Stats + statInd, str, line->Str))
        {
            qspFreeCachedStats(line->Stats, line->StatsCount);
            return QSP_FALSE;
        }
    }
    if (!(codeFlags & QSP_CODE_SINGLELINE) && qspGetExecutableStatsCount(line) == 1)
    {
        QSPCachedStat *stat = line->Stats;
        QSP_TINYINT multilineStat = qspStats[stat->Stat].MultilineStat;
        if (multilineStat)
        {
            if (qspStats[stat->Stat].Flags & QSP_STATPROP_COLONREQUIRED)
            {
                if (qspIsCharAtPos(line->Str, line->Str.Str + stat->EndPos, QSP_COLONDELIM_CHAR))
                    stat->Stat = multilineStat;
            }
            else
                stat->Stat = multilineStat;
        }
    }
    return QSP_TRUE;
}

INLINE void qspFreeArg(QSPCachedArg *arg)
{
    if (arg->Type == QSP_ARG_COMPILED)
        qspReleaseMathExp(arg->Data.CompiledExp);
}

INLINE void qspFreeArgs(QSPCachedArg *args, int count)
{
    while (--count >= 0)
    {
        qspFreeArg(args);
        ++args;
    }
}

INLINE void qspFreeCachedStats(QSPCachedStat *stats, int count)
{
    if (stats)
    {
        int i, j;
        QSPCachedStat *stat = stats;
        for (i = 0; i < count; ++i, ++stat)
        {
            switch (stat->Stat)
            {
            case QSP_STAT_LOOP:
            case QSP_STAT_MULTILINELOOP:
                if (stat->Data.Loop)
                {
                    QSPCachedLoop *loop = stat->Data.Loop;
                    qspFreeArg(&loop->Condition);
                    qspFreeCachedStats(loop->Initializer.Stats, loop->Initializer.StatsCount);
                    qspFreeCachedStats(loop->Iterator.Stats, loop->Iterator.StatsCount);
                    free(loop);
                }
                break;
            case QSP_STAT_SET:
            case QSP_STAT_LOCAL:
            case QSP_STAT_ALIAS:
                if (stat->Data.Assignment)
                {
                    QSPCachedTarget *target;
                    QSPCachedAssignment *assignment = stat->Data.Assignment;
                    qspFreeArg(&assignment->Value);
                    for (j = assignment->TargetsCount, target = assignment->Targets; j > 0; --j, ++target)
                    {
                        qspFreeArg(&target->Index);
                        if (target->Fields) free(target->Fields);
                        if (target->DynamicFields)
                        {
                            qspFreeArgs(target->DynamicFields, target->DynamicCount);
                            free(target->DynamicFields);
                        }
                    }
                    free(assignment->Targets);
                    free(assignment);
                }
                break;
            case QSP_STAT_ACT:
            case QSP_STAT_MULTILINEACT:
                if (stat->Data.Act)
                {
                    QSPCachedAct *act = stat->Data.Act;
                    qspFreeArgs(act->Args, act->ArgsCount);
                    if (act->OnPressCode) qspReleaseCodeBlock(act->OnPressCode);
                    free(act);
                }
                break;
            default:
                if (stat->Data.Args)
                {
                    qspFreeArgs(stat->Data.Args, stat->ArgsCount);
                    free(stat->Data.Args);
                }
                break;
            }
        }
        free(stats);
    }
}

void qspFreePrepLines(QSPLineOfCode *lines, int count)
{
    if (lines)
    {
        QSPLineOfCode *curLine = lines;
        while (--count >= 0)
        {
            qspFreeString(&curLine->Str);
            qspFreeCachedStats(curLine->Stats, curLine->StatsCount);
            ++curLine;
        }
        free(lines);
    }
}

QSP_BOOL qspCollectLabels(QSPLineOfCode *lines, int linesCount, QSPCodeLabel **labels, int *count)
{
    QSPString name;
    size_t newCapacity;
    QSP_CHAR *delimPos;
    QSPCodeLabel *newLabels, *foundLabels = 0;
    int i, labelsCount = 0, labelsCapacity = 0;
    for (i = 0; i < linesCount; ++i, ++lines)
    {
        if (lines->Stats && lines->Stats->Stat == QSP_STAT_LABEL)
        {
            name = lines->Str;
            qspSkipSpaces(&name);
            name.Str += QSP_STATIC_LEN(QSP_LABEL);
            delimPos = qspDelimPos(name, QSP_STATDELIM_CHAR);
            if (delimPos) name.End = delimPos;
            if (!qspCopyToNewText(qspDelSpc(name), &name))
            {
                qspFreeLabels(foundLabels, labelsCount);
                return QSP_FALSE;
            }
            qspUpperStr(&name);
            if (labelsCount >= labelsCapacity)
            {
                newCapacity = (size_t)labelsCount + 4;
                if (newCapacity > QSP_MAX_ITEMS(QSPCodeLabel))
                {
                    qspSetError(QSP_ERR_MEMORY);
                    qspFreeString(&name);
                    qspFreeLabels(foundLabels, labelsCount);
                    return QSP_FALSE;
                }
                newLabels = (QSPCodeLabel *)realloc(foundLabels, newCapacity * sizeof(QSPCodeLabel));
                if (!newLabels)
                {
                    qspSetError(QSP_ERR_MEMORY);
                    qspFreeString(&name);
                    qspFreeLabels(foundLabels, labelsCount);
                    return QSP_FALSE;
                }
                foundLabels = newLabels;
                labelsCapacity = (int)newCapacity;
            }
            foundLabels[labelsCount].Name = name;
            foundLabels[labelsCount].LineIndex = i;
            ++labelsCount;
        }
    }
    /* Release the spare capacity */
    if (labelsCount < labelsCapacity)
    {
        newLabels = (QSPCodeLabel *)realloc(foundLabels, labelsCount * sizeof(QSPCodeLabel));
        if (newLabels) /* keep old block on failure */
            foundLabels = newLabels;
    }
    *labels = foundLabels;
    *count = labelsCount;
    return QSP_TRUE;
}

void qspFreeLabels(QSPCodeLabel *labels, int count)
{
    if (labels)
    {
        QSPCodeLabel *label = labels;
        while (--count >= 0)
        {
            qspFreeString(&label->Name);
            ++label;
        }
        free(labels);
    }
}

INLINE QSP_CHAR *qspSkipQuotedString(QSPString s)
{
    QSP_CHAR *pos = s.Str, quote = *pos;
    while (++pos < s.End)
    {
        if (*pos == quote)
        {
            ++pos;
            if (pos >= s.End || *pos != quote) return pos;
        }
    }
    return 0;
}

QSP_BOOL qspUnquoteToNewText(QSPString *s, QSPString *text)
{
    QSPString quoted;
    QSP_CHAR quote, *dest, *pos, *end;
    end = qspSkipQuotedString(*s);
    if (!end)
    {
        qspSetError(QSP_ERR_QUOTNOTFOUND);
        return QSP_FALSE;
    }
    /* Take everything inside quotes */
    quote = *(s->Str);
    quoted = qspStringFromPair(s->Str + 1, end - 1);
    s->Str = end;
    if (qspIsEmpty(quoted))
    {
        *text = qspNullString;
        return QSP_TRUE;
    }
    /* Process escaped quotes */
    dest = (QSP_CHAR *)malloc(qspStrLen(quoted) * sizeof(QSP_CHAR));
    if (!dest)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    text->Str = dest;
    for (pos = quoted.Str; pos < quoted.End; ++pos, ++dest)
    {
        *dest = *pos;
        if (*pos == quote) ++pos;
    }
    text->End = dest;
    return QSP_TRUE;
}

QSP_CHAR *qspDelimPos(QSPString txt, QSP_CHAR ch)
{
    int roundBrackets = 0, squareBrackets = 0, codeBrackets = 0;
    QSP_CHAR *pos = txt.Str;
    while (pos < txt.End)
    {
        if (qspIsInClass(*pos, QSP_CHAR_QUOT))
        {
            if (!(pos = qspSkipQuotedString(qspStringFromPair(pos, txt.End)))) break;
            continue;
        }
        switch (*pos) /* allow interleaving brackets like "([)]" because the actual validation happens during code execution */
        {
        case QSP_LRBRACK_CHAR: if (!codeBrackets) QSP_INC_POSITIVE(roundBrackets); break;
        case QSP_RRBRACK_CHAR: if (!codeBrackets) QSP_DEC_POSITIVE(roundBrackets); break;
        case QSP_LSBRACK_CHAR: if (!codeBrackets) QSP_INC_POSITIVE(squareBrackets); break;
        case QSP_RSBRACK_CHAR: if (!codeBrackets) QSP_DEC_POSITIVE(squareBrackets); break;
        case QSP_LCODE_CHAR: QSP_INC_POSITIVE(codeBrackets); break;
        case QSP_RCODE_CHAR: QSP_DEC_POSITIVE(codeBrackets); break;
        }
        if (*pos == ch && !roundBrackets && !squareBrackets && !codeBrackets) /* include brackets */
            return pos;
        ++pos;
    }
    return 0;
}

QSP_CHAR *qspKeywordPos(QSPString txt, QSPString str, QSP_BOOL isIsolated)
{
    QSPString prefix;
    QSP_CHAR *startPos, *lastPos, *pos;
    int roundBrackets, squareBrackets, codeBrackets, strLen;

    strLen = qspStrLen(str);
    if (!strLen) return txt.Str;

    pos = qspStrStr(txt, str);
    if (!pos) return 0;

    startPos = txt.Str;
    lastPos = txt.End - strLen;
    prefix = qspStringFromPair(startPos, pos);
    /* Only quotes & brackets in the prefix affect parsing */
    if (qspStrCharClass(prefix, QSP_CHAR_QUOT | QSP_CHAR_LBRACKET))
        pos = startPos;
    else if (!isIsolated)
        return pos;

    roundBrackets = squareBrackets = codeBrackets = 0;
    while (pos <= lastPos)
    {
        if (qspIsInClass(*pos, QSP_CHAR_QUOT))
        {
            if (!(pos = qspSkipQuotedString(qspStringFromPair(pos, lastPos + 1)))) break;
            continue;
        }
        switch (*pos) /* allow interleaving brackets like "([)]" because the actual validation happens during code execution */
        {
        case QSP_LRBRACK_CHAR: if (!codeBrackets) QSP_INC_POSITIVE(roundBrackets); break;
        case QSP_RRBRACK_CHAR: if (!codeBrackets) QSP_DEC_POSITIVE(roundBrackets); break;
        case QSP_LSBRACK_CHAR: if (!codeBrackets) QSP_INC_POSITIVE(squareBrackets); break;
        case QSP_RSBRACK_CHAR: if (!codeBrackets) QSP_DEC_POSITIVE(squareBrackets); break;
        case QSP_LCODE_CHAR: QSP_INC_POSITIVE(codeBrackets); break;
        case QSP_RCODE_CHAR: QSP_DEC_POSITIVE(codeBrackets); break;
        }
        if (!roundBrackets && !squareBrackets && !codeBrackets) /* include brackets */
        {
            if (isIsolated)
            {
                if ((pos <= startPos || qspIsInClass(*(pos - 1), QSP_CHAR_DELIM)) && /* delimiter before */
                    (pos >= lastPos || qspIsInClass(*(pos + strLen), QSP_CHAR_DELIM))) /* delimiter after */
                {
                    txt.Str = pos;
                    if (!qspStrsPartCompare(txt, str)) return pos;
                }
            }
            else
            {
                /* It must support searching for delimiters */
                txt.Str = pos;
                if (!qspStrsPartCompare(txt, str)) return pos;
            }
        }
        ++pos;
    }
    return 0;
}

void qspPrepareStringToExecution(QSPString *str)
{
    int codeBrackets = 0;
    QSP_CHAR *pos = str->Str, *endPos = str->End;
    while (pos < endPos)
    {
        if (qspIsInClass(*pos, QSP_CHAR_QUOT)) /* we have to keep strings untouched */
        {
            if (!(pos = qspSkipQuotedString(qspStringFromPair(pos, endPos)))) break;
            continue;
        }
        switch (*pos)
        {
        case QSP_LCODE_CHAR: QSP_INC_POSITIVE(codeBrackets); break;
        case QSP_RCODE_CHAR: QSP_DEC_POSITIVE(codeBrackets); break;
        default:
            if (!codeBrackets) /* we have to keep code blocks untouched */
                *pos = QSP_CHRUPR(*pos);
            break;
        }
        ++pos;
    }
}

INLINE QSP_BOOL qspIsContinuedLine(QSPString str)
{
    int eolLen = QSP_STATIC_LEN(QSP_EOLEXT) + 1; /* a space or a tab, then the marker */
    if (qspStrLen(str) >= eolLen)
    {
        QSPString eol = qspStringFromPair(str.End - eolLen, str.End);
        QSPString marker = qspStringFromPair(eol.Str + 1, eol.End);
        return (qspStrsEqual(marker, QSP_STATIC_STR(QSP_EOLEXT)) && qspIsInClass(*eol.Str, QSP_CHAR_SPACE));
    }
    return QSP_FALSE;
}

INLINE QSP_BOOL qspAppendLineToResult(int lineNum, QSPBufString *strBuf, QSPLineOfCode *line, QSP_TINYINT codeFlags)
{
    QSPString lineStr = qspBufStringToString(*strBuf);
    /* Prepare the buffer to execution */
    qspPrepareStringToExecution(&lineStr);
    /* Transfer ownership of the buffer to QSPLineOfCode */
    return qspInitLineOfCode(line, lineStr, lineNum, codeFlags);
}

QSP_BOOL qspPreprocessData(QSPString data, QSP_TINYINT flags, QSPCodeBlock **res)
{
    QSPString str;
    size_t newBufSize;
    QSPBufString combinedBuf;
    QSPLineOfCode *lines, *newLines;
    QSP_CHAR *pos, *lineStart, *statementStart = 0, quote = 0;
    QSP_BOOL isComment = QSP_FALSE;
    int codeBrackets = 0, roundBrackets = 0, squareBrackets = 0;
    int lineNum = 1, lastLineNum = 1, linesCount = 0, linesBufSize = 8;

    if (qspIsEmpty(data))
    {
        *res = 0;
        return QSP_TRUE;
    }

    combinedBuf = qspNewBufString(0); /* the lines take the buffer, no spare capacity */
    lines = (QSPLineOfCode *)malloc(linesBufSize * sizeof(QSPLineOfCode));
    if (!lines)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }

    pos = lineStart = data.Str;
    while (pos < data.End)
    {
        data.Str = pos;
        if (!qspStrsPartCompare(data, QSP_STATIC_STR(QSP_STRSDELIM))) /* newline */
        {
            ++lineNum;
            if (!quote && !codeBrackets) /* code blocks get preprocessed later */
            {
                str = qspDelSpc(qspStringFromPair(lineStart, pos));
                if (qspIsContinuedLine(qspStringFromPair(lineStart, str.End)))
                {
                    /* Join the next line */
                    str.End -= QSP_STATIC_LEN(QSP_EOLEXT); /* keep the space */
                    if (!qspAddBufText(&combinedBuf, str))
                    {
                        qspFreeBufString(&combinedBuf);
                        qspFreePrepLines(lines, linesCount);
                        return QSP_FALSE;
                    }
                    lineStart = pos + QSP_STATIC_LEN(QSP_STRSDELIM);
                    if (statementStart == str.End) /* line continuation doesn't start a statement */
                        statementStart = 0;
                }
                else if (!roundBrackets && !squareBrackets)
                {
                    /* Flush the current line */
                    if (linesCount >= linesBufSize)
                    {
                        newBufSize = (size_t)linesCount + 16;
                        if (newBufSize > QSP_MAX_ITEMS(QSPLineOfCode))
                        {
                            qspSetError(QSP_ERR_MEMORY);
                            qspFreeBufString(&combinedBuf);
                            qspFreePrepLines(lines, linesCount);
                            return QSP_FALSE;
                        }
                        newLines = (QSPLineOfCode *)realloc(lines, newBufSize * sizeof(QSPLineOfCode));
                        if (!newLines)
                        {
                            qspSetError(QSP_ERR_MEMORY);
                            qspFreeBufString(&combinedBuf);
                            qspFreePrepLines(lines, linesCount);
                            return QSP_FALSE;
                        }
                        lines = newLines;
                        linesBufSize = (int)newBufSize;
                    }
                    if (!qspAddBufText(&combinedBuf, str))
                    {
                        qspFreeBufString(&combinedBuf);
                        qspFreePrepLines(lines, linesCount);
                        return QSP_FALSE;
                    }
                    if (!qspAppendLineToResult(lastLineNum, &combinedBuf, lines + linesCount, flags))
                    {
                        qspFreeBufString(&combinedBuf);
                        qspFreePrepLines(lines, linesCount);
                        return QSP_FALSE;
                    }
                    /* Reset state for the next line */
                    combinedBuf = qspNewBufString(0);
                    isComment = QSP_FALSE;
                    statementStart = 0;
                    lastLineNum = lineNum;
                    ++linesCount;
                    lineStart = pos + QSP_STATIC_LEN(QSP_STRSDELIM);
                }
            }
            pos += QSP_STATIC_LEN(QSP_STRSDELIM);
            continue;
        }

        if (!statementStart && !qspIsInClass(*pos, QSP_CHAR_SPACE | QSP_CHAR_NEWLINE))
            statementStart = pos;

        if (quote) /* inside a quoted string */
        {
            if (*pos == quote)
            {
                if (pos + 1 < data.End && *(pos + 1) == quote)
                    ++pos;
                else
                    quote = 0; /* end of string */
            }
        }
        else if (qspIsInClass(*pos, QSP_CHAR_QUOT))
        {
            /* New quoted string */
            quote = *pos;
        }
        else if (codeBrackets) /* inside a code block */
        {
            switch (*pos)
            {
            case QSP_LCODE_CHAR: ++codeBrackets; break;
            case QSP_RCODE_CHAR: --codeBrackets; break;
            }
        }
        else if (*pos == QSP_LCODE_CHAR)
        {
            /* New code block */
            codeBrackets = 1;
        }
        else if (!isComment) /* ignore () [] brackets inside strings, code blocks and comments */
        {
            /* Allow interleaving brackets like "([)]" because the actual validation happens during code execution */
            switch (*pos)
            {
            case QSP_COMMENT_CHAR:
                if (statementStart == pos)
                    isComment = QSP_TRUE;
                break;
            case QSP_STATDELIM_CHAR:
            case QSP_COLONDELIM_CHAR:
                if (!roundBrackets && !squareBrackets)
                    statementStart = 0;
                break;
            case QSP_LRBRACK_CHAR: QSP_INC_POSITIVE(roundBrackets); break;
            case QSP_RRBRACK_CHAR: QSP_DEC_POSITIVE(roundBrackets); break;
            case QSP_LSBRACK_CHAR: QSP_INC_POSITIVE(squareBrackets); break;
            case QSP_RSBRACK_CHAR: QSP_DEC_POSITIVE(squareBrackets); break;
            }
        }
        ++pos;
    }
    /* Append the final line */
    if (linesCount >= linesBufSize)
    {
        newBufSize = (size_t)linesCount + 1;
        if (newBufSize > QSP_MAX_ITEMS(QSPLineOfCode))
        {
            qspSetError(QSP_ERR_MEMORY);
            qspFreeBufString(&combinedBuf);
            qspFreePrepLines(lines, linesCount);
            return QSP_FALSE;
        }
        newLines = (QSPLineOfCode *)realloc(lines, newBufSize * sizeof(QSPLineOfCode));
        if (!newLines)
        {
            qspSetError(QSP_ERR_MEMORY);
            qspFreeBufString(&combinedBuf);
            qspFreePrepLines(lines, linesCount);
            return QSP_FALSE;
        }
        lines = newLines;
        linesBufSize = (int)newBufSize;
    }
    str = qspDelSpc(qspStringFromPair(lineStart, data.End));
    if (!qspAddBufText(&combinedBuf, str))
    {
        qspFreeBufString(&combinedBuf);
        qspFreePrepLines(lines, linesCount);
        return QSP_FALSE;
    }
    if (!qspAppendLineToResult(lastLineNum, &combinedBuf, lines + linesCount, flags))
    {
        qspFreeBufString(&combinedBuf);
        qspFreePrepLines(lines, linesCount);
        return QSP_FALSE;
    }
    ++linesCount;
    /* Release the spare capacity */
    if (linesCount < linesBufSize)
    {
        newLines = (QSPLineOfCode *)realloc(lines, linesCount * sizeof(QSPLineOfCode));
        if (newLines) /* keep old block on failure */
            lines = newLines;
    }

    if (!qspNewCodeBlock(lines, linesCount, flags, res))
    {
        qspFreePrepLines(lines, linesCount);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

void qspClearAllCodeBlocks(QSP_BOOL toInit)
{
    int i, j;
    QSPCachedCodeBlock *block;
    QSPCachedCodeBlocksBucket *bucket = qspCachedCodeBlocks;
    for (i = 0; i < QSP_CACHEDCODEBUCKETS; ++i, ++bucket)
    {
        if (!toInit && bucket->BlocksCount)
        {
            for (j = bucket->BlocksCount, block = bucket->Blocks; j > 0; --j, ++block)
            {
                qspFreeString(&block->Text);
                qspReleaseCodeBlock(block->Code);
            }
        }
        bucket->BlocksCount = 0;
        bucket->BlockToEvict = 0;
    }
}

QSP_BOOL qspGetCachedCodeBlock(QSPString s, QSPCodeBlock **res)
{
    QSPString text;
    QSPCodeBlock *code;
    QSPCachedCodeBlock *block;
    QSPCachedCodeBlocksBucket *bucket;
    int i, blocksCount;
    if (qspIsEmpty(s))
    {
        *res = 0;
        return QSP_TRUE;
    }
    if (qspStrLen(s) > QSP_MAXCACHEDCODELEN) /* too long to cache */
        return qspPreprocessData(s, 0, res);
    /* Find a correct bucket by hash value */
    bucket = qspCachedCodeBlocks + qspGetTextHash(s) % QSP_CACHEDCODEBUCKETS;
    /* Search for existing item in the bucket */
    blocksCount = bucket->BlocksCount;
    for (i = blocksCount, block = bucket->Blocks; i > 0; --i, ++block)
    {
        if (qspStrsEqual(block->Text, s))
        {
            qspAcquireCodeBlock(block->Code);
            *res = block->Code;
            return QSP_TRUE;
        }
    }
    /* Preprocess the new code */
    if (!qspPreprocessData(s, 0, &code))
        return QSP_FALSE;
    if (!qspCopyToNewText(s, &text))
    {
        qspReleaseCodeBlock(code);
        return QSP_FALSE;
    }
    if (blocksCount < QSP_MAXCACHEDCODEBUCKETSIZE)
    {
        /* Add a new entry */
        block = bucket->Blocks + blocksCount;
        bucket->BlocksCount++;
    }
    else
    {
        /* Release the old code */
        block = bucket->Blocks + bucket->BlockToEvict;
        qspFreeString(&block->Text);
        qspReleaseCodeBlock(block->Code);
        /* Update the next item to be evicted */
        bucket->BlockToEvict = (bucket->BlockToEvict + 1) % QSP_MAXCACHEDCODEBUCKETSIZE;
    }
    block->Code = code;
    block->Text = text;
    qspAcquireCodeBlock(block->Code);
    *res = block->Code;
    return QSP_TRUE;
}

QSP_BOOL qspParseTargetFields(QSPCachedTarget *target)
{
    QSPField fields[QSP_MAXMATHOPARGS], *newFields;
    QSPCachedArg args[QSP_MAXMATHOPARGS];
    QSPString path, dynamicNames[QSP_MAXMATHOPARGS];
    int i, fieldsCount, dynamicCount;
    path = target->Path;
    fieldsCount = qspParseFieldsPath(&path, target->VarType, fields, dynamicNames);
    if (fieldsCount < 0) return QSP_FALSE;
    if (!qspIsEmpty(path))
    {
        qspSetError(QSP_ERR_INCORRECTFIELDNAME);
        return QSP_FALSE;
    }
    if (!fieldsCount) return QSP_TRUE;
    /* Prepare code of dynamic names */
    dynamicCount = 0;
    for (i = 0; i < fieldsCount; ++i)
    {
        if (fields[i].NameIndex < 0)
        {
            if (!qspInitArg(args + dynamicCount, dynamicNames[i], QSP_TYPE_UNDEF))
            {
                qspFreeArgs(args, dynamicCount);
                return QSP_FALSE;
            }
            ++dynamicCount;
        }
    }
    newFields = (QSPField *)malloc(fieldsCount * sizeof(QSPField));
    if (!newFields)
    {
        qspSetError(QSP_ERR_MEMORY);
        qspFreeArgs(args, dynamicCount);
        return QSP_FALSE;
    }
    memcpy(newFields, fields, fieldsCount * sizeof(QSPField));
    if (dynamicCount)
    {
        QSPCachedArg *newDynamicFields = (QSPCachedArg *)malloc(dynamicCount * sizeof(QSPCachedArg));
        if (!newDynamicFields)
        {
            qspSetError(QSP_ERR_MEMORY);
            free(newFields);
            qspFreeArgs(args, dynamicCount);
            return QSP_FALSE;
        }
        memcpy(newDynamicFields, args, dynamicCount * sizeof(QSPCachedArg));
        target->DynamicCount = dynamicCount;
        target->DynamicFields = newDynamicFields;
    }
    if (!QSP_ISDEF(target->VarType))
        target->VarType = fields[fieldsCount - 1].Value.Type;
    target->FieldsCount = fieldsCount;
    target->Fields = newFields;
    return QSP_TRUE;
}

QSP_BOOL qspCalculateTargetFields(QSPCachedTarget *target, QSPField *fields, QSP_BOOL toIntern)
{
    QSPVariant name;
    QSPField *fieldsEnd;
    QSPCachedArg *fieldArg = target->DynamicFields;
    if (!fieldArg)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    memcpy(fields, target->Fields, target->FieldsCount * sizeof(QSPField));
    fieldsEnd = fields + target->FieldsCount;
    while (fields < fieldsEnd)
    {
        if (fields->NameIndex < 0)
        {
            if (!qspCalculateTypedArgValue(fieldArg, QSP_TYPE_STR, &name))
                return QSP_FALSE;
            if (!qspGetFieldNameIndex(QSP_STR(name), toIntern, &fields->NameIndex))
            {
                qspFreeVariant(&name);
                return QSP_FALSE;
            }
            qspFreeVariant(&name);
            ++fieldArg;
        }
        ++fields;
    }
    return QSP_TRUE;
}

QSP_BOOL qspCalculateArgValue(QSPCachedArg *arg, QSPVariant *res)
{
    switch (arg->Type)
    {
    case QSP_ARG_COMPILED:
        return qspCalculateValue(arg->Data.CompiledExp, arg->Data.CompiledExp->ItemsCount - 1, res);
    case QSP_ARG_LITERAL:
        return qspCopyToNewVariant(res, &arg->Data.Value);
    case QSP_ARG_EXPRESSION:
        {
            /* The text is compiled on the first evaluation */
            QSPMathExp *expression = qspCompileMathExp(arg->Data.Text);
            if (!expression) return QSP_FALSE;
            arg->Data.CompiledExp = expression;
            arg->Type = QSP_ARG_COMPILED;
            return qspCalculateValue(expression, expression->ItemsCount - 1, res);
        }
    }
    qspSetError(QSP_ERR_INTERNAL);
    return QSP_FALSE;
}
