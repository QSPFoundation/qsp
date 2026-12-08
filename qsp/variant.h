/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"
#include "text.h"
#include "tuples.h"

#ifndef QSP_VARIANTDEFINES
    #define QSP_VARIANTDEFINES

    /* External functions */
    QSP_BOOL qspGetVariantAsString(QSPVariant *val, QSPString *res);
    QSP_BOOL qspAppendVariantToString(QSPVariant *val, QSPBufString *res);
    QSP_BIGINT qspGetVariantAsNum(QSPVariant *val, QSP_BOOL *isValid);
    QSP_BOOL qspConvertVariantTo(QSPVariant *val, QSP_TINYINT type);
    QSP_BOOL qspConvertLiteralTo(QSPVariant *val, QSP_TINYINT type);
    int qspVariantsCompare(QSPVariant *first, QSPVariant *second);
    QSP_BOOL qspVariantsEqual(QSPVariant *first, QSPVariant *second);
    QSP_BOOL qspVariantKeysEqual(QSPVariant *first, QSPVariant *second);
    QSP_BOOL qspAutoConvertAppend(QSPVariant *arg1, QSPVariant *arg2, QSPVariant *res);
    QSP_BOOL qspAutoConvertCombine(QSPVariant *arg1, QSPVariant *arg2, QSP_CHAR op, QSPVariant *res);
    QSP_BOOL qspMultiplyVariantByNum(QSPVariant *val, QSP_BIGINT num, QSPVariant *res);
    unsigned int qspGetVariantKeyHash(QSPVariant *val);

    INLINE void qspFreeVariant(QSPVariant *val)
    {
        switch (QSP_BASETYPE(val->Type))
        {
        case QSP_TYPE_TUPLE:
            qspFreeTuple(&QSP_PTUPLE(val));
            break;
        case QSP_TYPE_STR:
            qspFreeString(&QSP_PSTR(val));
            break;
        }
    }

    INLINE void qspFreeVariants(QSPVariant *args, int count)
    {
        while (--count >= 0)
        {
            qspFreeVariant(args);
            ++args;
        }
    }

    INLINE void qspInitVariant(QSPVariant *value, QSP_TINYINT type)
    {
        /* Works fine with all types including QSP_TYPE_UNDEF */
        memset(&value->Val, 0, sizeof(value->Val));
        value->Type = type;
    }

    INLINE void qspInitUndefinedVariants(QSPVariant *values, int count)
    {
        /* Zeroed memory is an undefined value */
        memset(values, 0, count * sizeof(QSPVariant));
    }

    INLINE QSPVariant qspGetEmptyVariant(QSP_TINYINT type)
    {
        QSPVariant ret;
        qspInitVariant(&ret, type);
        return ret;
    }

    INLINE QSPVariant qspNumVariant(QSP_BIGINT value)
    {
        QSPVariant ret;
        ret.Type = QSP_TYPE_NUM;
        QSP_NUM(ret) = value;
        return ret;
    }

    INLINE QSPVariant qspStrVariant(QSPString value, QSP_TINYINT type)
    {
        QSPVariant ret;
        ret.Type = type;
        QSP_STR(ret) = value;
        return ret;
    }

    INLINE QSPVariant qspLocRefVariant(int nameIndex)
    {
        QSPVariant ret;
        ret.Type = QSP_TYPE_LOCREF;
        QSP_INDEX(ret) = nameIndex;
        return ret;
    }

    INLINE QSPVariant qspVarRefVariant(int nameIndex, QSP_TINYINT varType)
    {
        QSPVariant ret;
        ret.Type = QSP_TYPE_VARREF;
        QSP_INDEX(ret) = nameIndex;
        QSP_VARTYPE(ret) = varType;
        return ret;
    }

    INLINE QSPVariant qspTupleVariant(QSPTuple value)
    {
        QSPVariant ret;
        ret.Type = QSP_TYPE_TUPLE;
        QSP_TUPLE(ret) = value;
        return ret;
    }

    INLINE QSP_BOOL qspCopyToNewVariant(QSPVariant *src, QSPVariant *res)
    {
        switch (QSP_BASETYPE(res->Type = src->Type))
        {
        case QSP_TYPE_UNDEF:
            res->Val = src->Val;
            break;
        case QSP_TYPE_TUPLE:
            return qspCopyToNewTuple(QSP_PTUPLE(src), &QSP_PTUPLE(res));
        case QSP_TYPE_NUM:
            QSP_PNUM(res) = QSP_PNUM(src);
            break;
        case QSP_TYPE_STR:
            return qspCopyToNewText(QSP_PSTR(src), &QSP_PSTR(res));
        case QSP_TYPE_VARREF:
        case QSP_TYPE_LOCREF:
            res->Val.Ref = src->Val.Ref;
            break;
        default:
            qspInitVariant(res, src->Type); /* shouldn't happen */
            break;
        }
        return QSP_TRUE;
    }

    INLINE QSP_BOOL qspInitVariantFrom(QSPVariant *dest, QSPVariant *src, QSP_TINYINT baseType)
    {
        if (src)
        {
            if (!QSP_ISDEF(baseType) || QSP_BASETYPE(src->Type) == baseType)
                return qspCopyToNewVariant(src, dest);
        }
        qspInitVariant(dest, baseType);
        return QSP_TRUE;
    }

    INLINE void qspApplyTypePrefix(QSPVariant *val, QSP_TINYINT baseType)
    {
        if (QSP_ISDEF(baseType) && QSP_BASETYPE(val->Type) != baseType)
        {
            qspFreeVariant(val);
            qspInitVariant(val, baseType);
        }
    }

    INLINE void qspMoveToNewVariant(QSPVariant *src, QSPVariant *res)
    {
        res->Val = src->Val;
        res->Type = src->Type;
        qspInitVariant(src, src->Type);
    }

    INLINE QSP_BOOL qspCanConvertToNum(QSPVariant *val)
    {
        switch (QSP_BASETYPE(val->Type))
        {
        case QSP_TYPE_TUPLE:
            {
                QSP_BOOL isValid;
                qspTupleToNum(QSP_PTUPLE(val), &isValid);
                if (!isValid) return QSP_FALSE;
                break;
            }
        case QSP_TYPE_STR:
            {
                QSP_BOOL isValid;
                qspStrToNum(QSP_PSTR(val), &isValid);
                if (!isValid) return QSP_FALSE;
                break;
            }
        }
        return QSP_TRUE;
    }

#endif
