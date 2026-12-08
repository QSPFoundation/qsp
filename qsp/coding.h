/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"
#include "text.h"

#ifndef QSP_CODINGDEFINES
    #define QSP_CODINGDEFINES

    #define QSP_CODREMOV 5

    typedef struct
    {
        QSPString Text;
        QSPString *RawStrs;
        QSPString *Strs;
        int StrsCount;
    } QSPFileStrs;

    typedef struct
    {
        QSPBufString Text;
        QSP_BOOL IsUCS2;
    } QSPBufFileStrs;

    extern const unsigned char qspCP1251ToUpperTable[];
    extern const unsigned char qspCP1251ToLowerTable[];
    extern const unsigned char qspKOI8RToUpperTable[];
    extern const unsigned char qspKOI8RToLowerTable[];

    /* External functions */
    QSP_BOOL qspStrsFromFileData(void *data, int dataSize, QSPFileStrs *res);
    void qspFreeFileStrs(QSPFileStrs *fileStrs);
    QSPBufFileStrs qspNewBufFileStrs(QSP_BOOL isUCS2, int capacityIncrement);
    int qspStrsToFileData(QSPBufFileStrs *fileStrs, void *buf, int bufSize);
    void qspFreeBufFileStrs(QSPBufFileStrs *fileStrs);
    QSP_BOOL qspAppendIntVal(QSPBufFileStrs *fileStrs, QSP_BIGINT val);
    QSP_BOOL qspAppendStrVal(QSPBufFileStrs *fileStrs, QSPString val);
    QSP_BOOL qspAppendRawStrVal(QSPBufFileStrs *fileStrs, QSPString val);
    QSP_BOOL qspAppendVariant(QSPBufFileStrs *fileStrs, QSPVariant val);
    QSP_BOOL qspReadVariant(QSPString *strs, int strsCount, int *curIndex, QSPVariant *val);

#endif
