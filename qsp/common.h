/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"
#include "text.h"

#ifndef QSP_COMMONDEFINES
    #define QSP_COMMONDEFINES

    #define QSP_NORMALSCALE 3.0

    #ifdef QSP_USE_BIGINT
        #define QSP_RANDSHIFT 17 /* xoshiro256** */
        #define QSP_RANDROTATE 45
        #define QSP_TOINT(x) qspToInt(x)
    #else
        #define QSP_RANDSHIFT 9 /* xoshiro128** */
        #define QSP_RANDROTATE 11
        #define QSP_TOINT(x) (x)
    #endif

    extern QSP_BOOL qspIsDebug;
    extern int qspTimerInterval;

    extern QSPBufString qspCurDesc;
    extern QSPBufString qspCurVars;
    extern QSPString qspCurInput;
    extern QSPString qspViewPath;
    extern QSP_TINYINT qspCurWindowsChangedState;
    extern QSP_TINYINT qspCurWindowsDisplayState;

    /* External functions */
    QSP_BOOL qspInitRuntime(unsigned int seed);
    void qspTerminateRuntime(void);
    void qspPrepareExecution(QSP_BOOL toInit);
    void qspMemClear(QSP_BOOL toInit);
    void qspSetSeed(unsigned int seed);
    QSP_BIGINT qspUniformRand(QSP_BIGINT min, QSP_BIGINT max);
    QSP_BIGINT qspNormalRand(QSP_BIGINT min, QSP_BIGINT max, QSP_BIGINT mean);
    void qspSetWindowState(int type, QSP_BOOL toShow);
    QSP_TINYINT qspGetEnabledWindows(void);
    QSP_TINYINT qspGetDisabledWindows(void);

    INLINE int qspToInt(QSP_BIGINT val)
    {
        if (val > INT_MAX)
            return INT_MAX;
        if (val < INT_MIN)
            return INT_MIN;
        return val;
    }

    INLINE QSP_BIGINT qspClampNum(QSP_BIGINT value, QSP_BIGINT min, QSP_BIGINT max)
    {
        if (value < min) return min;
        if (value > max) return max;
        return value;
    }

    INLINE QSP_BIGINT qspAddNums(QSP_BIGINT num1, QSP_BIGINT num2)
    {
        return (QSP_BIGINT)((QSP_UBIGINT)num1 + (QSP_UBIGINT)num2);
    }

    INLINE QSP_BIGINT qspSubtractNums(QSP_BIGINT num1, QSP_BIGINT num2)
    {
        return (QSP_BIGINT)((QSP_UBIGINT)num1 - (QSP_UBIGINT)num2);
    }

    INLINE QSP_BIGINT qspMultiplyNums(QSP_BIGINT num1, QSP_BIGINT num2)
    {
        return (QSP_BIGINT)((QSP_UBIGINT)num1 * (QSP_UBIGINT)num2);
    }

    INLINE QSP_BIGINT qspDivideNums(QSP_BIGINT num1, QSP_BIGINT num2)
    {
        if (num2 == -1) return (QSP_BIGINT)(-(QSP_UBIGINT)num1);
        return num1 / num2;
    }

    INLINE QSP_BIGINT qspModNums(QSP_BIGINT num1, QSP_BIGINT num2)
    {
        if (num2 == -1) return 0;
        return num1 % num2;
    }

#endif
