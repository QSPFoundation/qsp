/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"

#ifndef QSP_REGEXPDEFINES
    #define QSP_REGEXPDEFINES

    #define QSP_CACHEDREGEXPBUCKETS 32
    #define QSP_MAXCACHEDREGEXPBUCKETSIZE 8

    typedef struct
    {
        QSPString Text;
        regex_t *CompiledExp;
    } QSPRegExp;

    typedef struct
    {
        QSPRegExp Exps[QSP_MAXCACHEDREGEXPBUCKETSIZE];
        int ExpsCount;
        int ExpToEvict;
    } QSPCachedRegExpsBucket;

    /* External functions */
    void qspClearAllRegExps(QSP_BOOL toInit);
    QSPRegExp *qspRegExpGetCompiled(QSPString exp);
    QSP_BOOL qspRegExpStrMatch(QSPRegExp *exp, QSPString str, QSP_BOOL *res);
    QSP_BOOL qspRegExpStrSearch(QSPRegExp *exp, QSPString str, QSP_CHAR *startPos, int groupInd, QSP_CHAR **foundPos, int *foundLen);

#endif
