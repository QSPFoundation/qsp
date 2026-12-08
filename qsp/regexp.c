/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "regexp.h"
#include "errors.h"
#include "text.h"

QSPCachedRegExpsBucket qspCachedRegExps[QSP_CACHEDREGEXPBUCKETS];

INLINE QSPString qspGetSafeString(QSPString s);

INLINE QSPString qspGetSafeString(QSPString s)
{
    /* Oniguruma expects a valid pointer even for empty string */
    return (s.Str ? s : QSP_STATIC_STR(QSP_FMT("")));
}

void qspClearAllRegExps(QSP_BOOL toInit)
{
    int i, j;
    QSPRegExp *exp;
    QSPCachedRegExpsBucket *bucket = qspCachedRegExps;
    for (i = 0; i < QSP_CACHEDREGEXPBUCKETS; ++i, ++bucket)
    {
        if (!toInit && bucket->ExpsCount)
        {
            for (j = bucket->ExpsCount, exp = bucket->Exps; j > 0; --j, ++exp)
            {
                qspFreeString(&exp->Text);
                onig_free(exp->CompiledExp);
            }
        }
        bucket->ExpsCount = 0;
        bucket->ExpToEvict = 0;
    }
}

QSPRegExp *qspRegExpGetCompiled(QSPString exp)
{
    int i, expsCount, onigRes;
    QSPString safeExp, text;
    regex_t *onigExp;
    OnigErrorInfo onigInfo;
    QSPRegExp *compExp;
    QSPCachedRegExpsBucket *bucket;
    bucket = qspCachedRegExps + qspGetTextHash(exp) % QSP_CACHEDREGEXPBUCKETS;
    expsCount = bucket->ExpsCount;
    for (i = expsCount, compExp = bucket->Exps; i > 0; --i, ++compExp)
    {
        if (qspStrsEqual(exp, compExp->Text))
            return compExp;
    }
    safeExp = qspGetSafeString(exp);
    onigRes = onig_new(&onigExp, (OnigUChar *)safeExp.Str, (OnigUChar *)safeExp.End,
        ONIG_OPTION_DEFAULT, QSP_ONIG_ENC, ONIG_SYNTAX_PERL_NG, &onigInfo);
    if (ONIG_IS_PATTERN_ERROR(onigRes))
    {
        qspSetError(QSP_ERR_INCORRECTREGEXP);
        return 0;
    }
    if (onigRes != ONIG_NORMAL)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return 0;
    }
    if (!qspCopyToNewText(exp, &text))
    {
        onig_free(onigExp);
        return 0;
    }
    if (expsCount < QSP_MAXCACHEDREGEXPBUCKETSIZE)
    {
        compExp = bucket->Exps + expsCount;
        bucket->ExpsCount++;
    }
    else
    {
        compExp = bucket->Exps + bucket->ExpToEvict;
        qspFreeString(&compExp->Text);
        onig_free(compExp->CompiledExp);
        bucket->ExpToEvict = (bucket->ExpToEvict + 1) % QSP_MAXCACHEDREGEXPBUCKETSIZE;
    }
    compExp->Text = text;
    compExp->CompiledExp = onigExp;
    return compExp;
}

QSP_BOOL qspRegExpStrMatch(QSPRegExp *exp, QSPString str, QSP_BOOL *res)
{
    int onigRes;
    QSPString safeStr = qspGetSafeString(str);
    OnigUChar *onigBeg = (OnigUChar *)safeStr.Str, *onigEnd = (OnigUChar *)safeStr.End;
    onigRes = onig_match(exp->CompiledExp, onigBeg, onigEnd, onigBeg, 0, ONIG_OPTION_NONE);
    if (onigRes == ONIG_MISMATCH)
    {
        *res = QSP_FALSE;
        return QSP_TRUE;
    }
    if (onigRes < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    *res = (QSP_BOOL)(onigRes == onigEnd - onigBeg);
    return QSP_TRUE;
}

QSP_BOOL qspRegExpStrSearch(QSPRegExp *exp, QSPString str, QSP_CHAR *startPos, int groupInd, QSP_CHAR **foundPos, int *foundLen)
{
    int onigRes;
    OnigRegion onigReg;
    QSP_CHAR *pos = 0;
    QSPString safeStr = qspGetSafeString(str);
    OnigUChar *onigStart, *onigBeg = (OnigUChar *)safeStr.Str, *onigEnd = (OnigUChar *)safeStr.End;
    onigStart = (startPos ? (OnigUChar *)startPos : onigBeg); /* allows correct searching within the whole string */
    onig_region_init(&onigReg);
    onigRes = onig_search(exp->CompiledExp, onigBeg, onigEnd, onigStart, onigEnd, &onigReg, ONIG_OPTION_NONE);
    if (onigRes == ONIG_MISMATCH)
    {
        onig_region_free(&onigReg, 0);
        if (foundLen) *foundLen = 0;
        *foundPos = 0;
        return QSP_TRUE;
    }
    if (onigRes < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        onig_region_free(&onigReg, 0);
        return QSP_FALSE;
    }
    if (groupInd >= 0 && groupInd < onigReg.num_regs && onigReg.beg[groupInd] >= 0)
    {
        pos = str.Str + (onigReg.beg[groupInd] / sizeof(QSP_CHAR));
        if (foundLen) *foundLen = (int)((onigReg.end[groupInd] - onigReg.beg[groupInd]) / sizeof(QSP_CHAR));
    }
    onig_region_free(&onigReg, 0);
    if (foundLen && !pos) *foundLen = 0;
    *foundPos = pos;
    return QSP_TRUE;
}
