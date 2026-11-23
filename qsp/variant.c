/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "variant.h"
#include "common.h"
#include "errors.h"
#include "locations.h"
#include "mathops.h"
#include "text.h"
#include "tuples.h"
#include "variables.h"

static const QSP_BOOL qspTypeConversionTable[QSP_TYPE_DEFINED_VALUES][QSP_TYPE_DEFINED_TYPES] =
{
    /*                UNDEF      TUPLE      NUMBER     BOOL       STRING     CODE       VARREF     LOCREF */
    /* UNDEF */  { QSP_FALSE, QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_FALSE, QSP_FALSE },
    /* TUPLE */  { QSP_FALSE, QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_FALSE, QSP_FALSE },
    /* NUMBER */ { QSP_FALSE, QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_FALSE, QSP_FALSE },
    /* BOOL */   { QSP_FALSE, QSP_TRUE,  QSP_FALSE, QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_FALSE, QSP_FALSE },
    /* STRING */ { QSP_FALSE, QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_FALSE, QSP_FALSE },
    /* CODE */   { QSP_FALSE, QSP_TRUE,  QSP_TRUE,  QSP_TRUE,  QSP_FALSE, QSP_TRUE,  QSP_FALSE, QSP_FALSE },
};

INLINE QSP_BOOL qspSumSimpleVariants(QSPVariant *arg1, QSPVariant *arg2, QSPVariant *res);
INLINE QSP_BOOL qspGetVariantAsBool(QSPVariant *val);
INLINE int qspEmptyValueCompare(QSPVariant *value);
INLINE unsigned int qspAddVariantToKeyHash(unsigned int hash, QSPVariant *val);

INLINE QSP_BOOL qspSumSimpleVariants(QSPVariant *arg1, QSPVariant *arg2, QSPVariant *res)
{
    switch (QSP_BASETYPE(arg1->Type))
    {
    case QSP_TYPE_UNDEF:
        if (!qspCopyToNewVariant(res, arg2))
            return QSP_FALSE;
        break;
    case QSP_TYPE_TUPLE: /* tuples get processed before calling this function */
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    case QSP_TYPE_STR:
        switch (QSP_BASETYPE(arg2->Type))
        {
        case QSP_TYPE_UNDEF:
            if (!qspCopyToNewText(QSP_PSTR(arg1), &QSP_PSTR(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_STR;
            break;
        case QSP_TYPE_TUPLE: /* tuples get processed before calling this function */
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        case QSP_TYPE_STR:
            if (!qspConcatText(QSP_PSTR(arg1), QSP_PSTR(arg2), &QSP_PSTR(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_STR;
            break;
        case QSP_TYPE_NUM:
            {
                QSP_BOOL isValid;
                QSP_BIGINT num = qspStrToNum(QSP_PSTR(arg1), &isValid);
                if (isValid)
                    *res = qspNumVariant(qspAddNums(num, QSP_PNUM(arg2)));
                else
                {
                    QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
                    if (!qspConcatText(QSP_PSTR(arg1), qspNumToStr(buf, QSP_PNUM(arg2)), &QSP_PSTR(res)))
                        return QSP_FALSE;
                    res->Type = QSP_TYPE_STR;
                }
                break;
            }
        default:
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        }
        break;
    case QSP_TYPE_NUM:
        switch (QSP_BASETYPE(arg2->Type))
        {
        case QSP_TYPE_UNDEF:
            *res = qspNumVariant(QSP_PNUM(arg1));
            break;
        case QSP_TYPE_TUPLE: /* tuples get processed before calling this function */
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        case QSP_TYPE_STR:
            {
                QSP_BOOL isValid;
                QSP_BIGINT num = qspStrToNum(QSP_PSTR(arg2), &isValid);
                if (isValid)
                    *res = qspNumVariant(qspAddNums(QSP_PNUM(arg1), num));
                else
                {
                    QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
                    if (!qspConcatText(qspNumToStr(buf, QSP_PNUM(arg1)), QSP_PSTR(arg2), &QSP_PSTR(res)))
                        return QSP_FALSE;
                    res->Type = QSP_TYPE_STR;
                }
                break;
            }
        case QSP_TYPE_NUM:
            *res = qspNumVariant(qspAddNums(QSP_PNUM(arg1), QSP_PNUM(arg2)));
            break;
        default:
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        }
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

QSP_BOOL qspGetVariantAsString(QSPVariant *val, QSPString *res)
{
    switch (QSP_BASETYPE(val->Type))
    {
    case QSP_TYPE_TUPLE:
        return qspGetTupleAsString(QSP_PTUPLE(val), res);
    case QSP_TYPE_NUM:
        {
            QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
            return qspCopyToNewText(qspNumToStr(buf, QSP_PNUM(val)), res);
        }
    case QSP_TYPE_STR:
        return qspCopyToNewText(QSP_PSTR(val), res);
    }
    *res = qspNullString;
    return QSP_TRUE;
}

QSP_BOOL qspAppendVariantToString(QSPVariant *val, QSPBufString *res)
{
    switch (QSP_BASETYPE(val->Type))
    {
    case QSP_TYPE_TUPLE:
        return qspAppendTupleToString(QSP_PTUPLE(val), res);
    case QSP_TYPE_NUM:
        {
            QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
            return qspAddBufText(res, qspNumToStr(buf, QSP_PNUM(val)));
        }
    case QSP_TYPE_STR:
        return qspAddBufText(res, QSP_PSTR(val));
    }
    return QSP_TRUE;
}

QSP_BIGINT qspGetVariantAsNum(QSPVariant *val, QSP_BOOL *isValid)
{
    switch (QSP_BASETYPE(val->Type))
    {
    case QSP_TYPE_UNDEF:
        if (isValid) *isValid = QSP_TRUE;
        return 0;
    case QSP_TYPE_TUPLE:
        return qspTupleToNum(QSP_PTUPLE(val), isValid);
    case QSP_TYPE_NUM:
        if (isValid) *isValid = QSP_TRUE;
        return QSP_PNUM(val);
    case QSP_TYPE_STR:
        return qspStrToNum(QSP_PSTR(val), isValid);
    }
    if (isValid) *isValid = QSP_FALSE; /* shouldn't happen */
    return 0;
}

INLINE QSP_BOOL qspGetVariantAsBool(QSPVariant *val)
{
    switch (QSP_BASETYPE(val->Type))
    {
    case QSP_TYPE_TUPLE:
        return QSP_ISTRUE(QSP_PTUPLE(val).FieldsCount);
    case QSP_TYPE_NUM:
        return QSP_ISTRUE(QSP_PNUM(val));
    case QSP_TYPE_STR:
        return QSP_ISTRUE(qspStrLen(QSP_PSTR(val)));
    }
    return QSP_FALSE;
}

QSP_BOOL qspConvertVariantTo(QSPVariant *val, QSP_TINYINT type)
{
    if (val->Type != type)
    {
        if (!QSP_ISVALUE(val->Type)) /* non-value converts to nothing */
        {
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        }
        if (!qspTypeConversionTable[val->Type][type]) return QSP_TRUE; /* conversion isn't necessary */

        if (QSP_ISDEF(val->Type)) /* an undefined value already holds the empty payload of any type */
        {
            switch (type)
            {
            case QSP_TYPE_TUPLE:
                {
                    QSPTuple result;
                    if (!qspMoveValuesToTuple(val, 1, &result))
                        return QSP_FALSE;
                    QSP_PTUPLE(val) = result;
                    break;
                }
            case QSP_TYPE_NUM:
                {
                    QSP_BOOL isValid;
                    QSP_BIGINT result = qspGetVariantAsNum(val, &isValid);
                    if (!isValid)
                    {
                        qspSetError(QSP_ERR_TYPEMISMATCH);
                        return QSP_FALSE;
                    }
                    qspFreeVariant(val);
                    QSP_PNUM(val) = result;
                    break;
                }
            case QSP_TYPE_BOOL:
                {
                    QSP_BOOL result = qspGetVariantAsBool(val);
                    qspFreeVariant(val);
                    QSP_PNUM(val) = QSP_TOBOOL(result);
                    break;
                }
            case QSP_TYPE_STR:
            case QSP_TYPE_CODE:
                {
                    QSPString result;
                    if (!qspGetVariantAsString(val, &result))
                        return QSP_FALSE;
                    qspFreeVariant(val);
                    QSP_PSTR(val) = result;
                    break;
                }
            }
        }
        val->Type = type;
    }
    return QSP_TRUE;
}

QSP_BOOL qspConvertLiteralTo(QSPVariant *val, QSP_TINYINT type)
{
    if (val->Type != type)
    {
        switch (type)
        {
        case QSP_TYPE_UNDEF: /* any type allowed */
            break;
        case QSP_TYPE_VARREF:
            {
                int nameIndex;
                QSP_TINYINT varType;
                if (!qspGetVarNameIndexByArg(val, QSP_TRUE, &varType, &nameIndex))
                    return QSP_FALSE;
                if (nameIndex <= 0) break; /* raise error at runtime */
                qspFreeVariant(val);
                *val = qspVarRefVariant(nameIndex, varType);
                break;
            }
        case QSP_TYPE_LOCREF:
            {
                int nameIndex;
                if (!qspGetLocNameIndexByArg(val, QSP_TRUE, &nameIndex))
                    return QSP_FALSE;
                qspFreeVariant(val);
                *val = qspLocRefVariant(nameIndex);
                break;
            }
        case QSP_TYPE_NUM:
            if (!qspCanConvertToNum(val)) break; /* raise error at runtime */
            return qspConvertVariantTo(val, type);
        default:
            return qspConvertVariantTo(val, type);
        }
    }
    return QSP_TRUE;
}

INLINE int qspEmptyValueCompare(QSPVariant *value)
{
    /* Compares the empty value of the same type with the value */
    switch (QSP_BASETYPE(value->Type))
    {
    case QSP_TYPE_TUPLE:
        return (QSP_PTUPLE(value).FieldsCount ? -1 : 0);
    case QSP_TYPE_NUM:
        return (QSP_PNUM(value) > 0 ? -1 : (QSP_PNUM(value) < 0 ? 1 : 0));
    case QSP_TYPE_STR:
        return (qspIsEmpty(QSP_PSTR(value)) ? 0 : -1);
    }
    return 0;
}

int qspVariantsCompare(QSPVariant *first, QSPVariant *second)
{
    switch (QSP_BASETYPE(first->Type))
    {
    case QSP_TYPE_UNDEF:
        return qspEmptyValueCompare(second); /* an undefined value is the empty value of the other operand's type */
    case QSP_TYPE_TUPLE:
        return qspTupleValueCompare(QSP_PTUPLE(first), second);
    case QSP_TYPE_NUM:
        switch (QSP_BASETYPE(second->Type))
        {
        case QSP_TYPE_UNDEF:
            return -qspEmptyValueCompare(first);
        case QSP_TYPE_TUPLE:
            return -qspTupleValueCompare(QSP_PTUPLE(second), first);
        case QSP_TYPE_NUM:
            return (QSP_PNUM(first) > QSP_PNUM(second) ? 1 : (QSP_PNUM(first) < QSP_PNUM(second) ? -1 : 0));
        case QSP_TYPE_STR:
            {
                QSP_BOOL isValid;
                QSP_BIGINT num = qspStrToNum(QSP_PSTR(second), &isValid);
                if (!isValid)
                {
                    QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
                    return qspStrsCompare(qspNumToStr(buf, QSP_PNUM(first)), QSP_PSTR(second));
                }
                return (QSP_PNUM(first) > num ? 1 : (QSP_PNUM(first) < num ? -1 : 0));
            }
        }
        break;
    case QSP_TYPE_STR:
        switch (QSP_BASETYPE(second->Type))
        {
        case QSP_TYPE_UNDEF:
            return -qspEmptyValueCompare(first);
        case QSP_TYPE_TUPLE:
            return -qspTupleValueCompare(QSP_PTUPLE(second), first);
        case QSP_TYPE_NUM:
            {
                QSP_BOOL isValid;
                QSP_BIGINT num = qspStrToNum(QSP_PSTR(first), &isValid);
                if (!isValid)
                {
                    QSP_CHAR buf[QSP_MAX_BIGINT_LEN];
                    return qspStrsCompare(QSP_PSTR(first), qspNumToStr(buf, QSP_PNUM(second)));
                }
                return (num > QSP_PNUM(second) ? 1 : (num < QSP_PNUM(second) ? -1 : 0));
            }
        case QSP_TYPE_STR:
            return qspStrsCompare(QSP_PSTR(first), QSP_PSTR(second));
        }
        break;
    }
    return 0;
}

QSP_BOOL qspVariantsEqual(QSPVariant *first, QSPVariant *second)
{
    QSP_TINYINT baseType = QSP_BASETYPE(first->Type);
    if (baseType == QSP_BASETYPE(second->Type))
    {
        switch (baseType)
        {
        case QSP_TYPE_UNDEF:
            return QSP_TRUE;
        case QSP_TYPE_TUPLE:
            return qspTuplesEqual(QSP_PTUPLE(first), QSP_PTUPLE(second));
        case QSP_TYPE_NUM:
            return (QSP_PNUM(first) == QSP_PNUM(second));
        case QSP_TYPE_STR:
            return qspStrsEqual(QSP_PSTR(first), QSP_PSTR(second));
        }
    }
    return QSP_FALSE;
}

QSP_BOOL qspVariantKeysEqual(QSPVariant *first, QSPVariant *second)
{
    QSP_TINYINT baseType = QSP_BASETYPE(first->Type);
    if (baseType == QSP_BASETYPE(second->Type))
    {
        switch (baseType)
        {
        case QSP_TYPE_UNDEF:
            return QSP_TRUE;
        case QSP_TYPE_TUPLE:
            {
                QSPField *pos1 = QSP_PTUPLE(first).Fields, *pos2 = QSP_PTUPLE(second).Fields;
                QSPField *end1 = pos1 + QSP_PTUPLE(first).FieldsCount;
                if (QSP_PTUPLE(first).FieldsCount != QSP_PTUPLE(second).FieldsCount)
                    return QSP_FALSE;
                while (pos1 < end1)
                {
                    if (pos1->NameIndex != pos2->NameIndex || !qspVariantKeysEqual(&pos1->Value, &pos2->Value))
                        return QSP_FALSE;
                    ++pos1, ++pos2;
                }
                return QSP_TRUE;
            }
        case QSP_TYPE_NUM:
            return (QSP_PNUM(first) == QSP_PNUM(second));
        case QSP_TYPE_STR:
            {
                QSP_CHAR *pos1 = QSP_PSTR(first).Str, *pos2 = QSP_PSTR(second).Str;
                QSP_CHAR *end1 = QSP_PSTR(first).End;
                if (qspStrLen(QSP_PSTR(first)) != qspStrLen(QSP_PSTR(second)))
                    return QSP_FALSE;
                while (pos1 < end1)
                {
                    if (*pos1 != *pos2 && QSP_CHRUPR(*pos1) != QSP_CHRUPR(*pos2))
                        return QSP_FALSE;
                    ++pos1, ++pos2;
                }
                return QSP_TRUE;
            }
        }
    }
    return QSP_FALSE;
}

QSP_BOOL qspAutoConvertAppend(QSPVariant *arg1, QSPVariant *arg2, QSPVariant *res)
{
    switch (QSP_BASETYPE(arg1->Type))
    {
    case QSP_TYPE_UNDEF:
        switch (QSP_BASETYPE(arg2->Type))
        {
        case QSP_TYPE_UNDEF:
            qspInitVariant(res, QSP_TYPE_STR); /* undefined & undefined is an empty string */
            break;
        case QSP_TYPE_TUPLE:
            qspMoveToNewVariant(res, arg2); /* the empty value doesn't change the other one */
            break;
        case QSP_TYPE_NUM:
        case QSP_TYPE_STR:
            if (!qspGetVariantAsString(arg2, &QSP_PSTR(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_STR;
            break;
        default:
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        }
        break;
    case QSP_TYPE_TUPLE:
        switch (QSP_BASETYPE(arg2->Type))
        {
        case QSP_TYPE_UNDEF:
            qspMoveToNewVariant(res, arg1);
            break;
        case QSP_TYPE_TUPLE:
            if (!qspMergeTuples(&QSP_PTUPLE(arg1), &QSP_PTUPLE(arg2), &QSP_PTUPLE(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_TUPLE;
            break;
        case QSP_TYPE_NUM:
        case QSP_TYPE_STR:
            if (!qspAppendValueToTuple(&QSP_PTUPLE(arg1), arg2, &QSP_PTUPLE(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_TUPLE;
            break;
        default:
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        }
        break;
    case QSP_TYPE_NUM:
    case QSP_TYPE_STR:
        switch (QSP_BASETYPE(arg2->Type))
        {
        case QSP_TYPE_UNDEF:
            if (!qspGetVariantAsString(arg1, &QSP_PSTR(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_STR;
            break;
        case QSP_TYPE_TUPLE:
            if (!qspPrependValueToTuple(&QSP_PTUPLE(arg2), arg1, &QSP_PTUPLE(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_TUPLE;
            break;
        case QSP_TYPE_NUM:
        case QSP_TYPE_STR:
            if (!qspConvertVariantTo(arg1, QSP_TYPE_STR) || !qspConvertVariantTo(arg2, QSP_TYPE_STR))
                return QSP_FALSE;
            if (!qspConcatText(QSP_PSTR(arg1), QSP_PSTR(arg2), &QSP_PSTR(res)))
                return QSP_FALSE;
            res->Type = QSP_TYPE_STR;
            break;
        default:
            qspSetError(QSP_ERR_INTERNAL);
            return QSP_FALSE;
        }
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

QSP_BOOL qspAutoConvertCombine(QSPVariant *arg1, QSPVariant *arg2, QSP_CHAR op, QSPVariant *res)
{
    if (QSP_BASETYPE(arg1->Type) == QSP_TYPE_TUPLE)
    {
        QSPTuple *tuple = &QSP_PTUPLE(arg1);
        if (tuple->Fields)
        {
            int i;
            QSPField *fields = (QSPField *)malloc(tuple->FieldsCount * sizeof(QSPField));
            if (!fields)
            {
                qspSetError(QSP_ERR_MEMORY);
                return QSP_FALSE;
            }
            for (i = 0; i < tuple->FieldsCount; ++i)
            {
                if (!qspAutoConvertCombine(&tuple->Fields[i].Value, arg2, op, &fields[i].Value))
                {
                    qspFreeTupleFields(fields, i);
                    free(fields);
                    return QSP_FALSE;
                }
                fields[i].NameIndex = tuple->Fields[i].NameIndex;
            }
            QSP_PTUPLE(res) = qspTupleFromFields(fields, tuple->FieldsCount);
        }
        else
            QSP_PTUPLE(res) = qspNullTuple;
        res->Type = QSP_TYPE_TUPLE;
        return QSP_TRUE;
    }
    if (QSP_BASETYPE(arg2->Type) == QSP_TYPE_TUPLE)
    {
        QSPTuple *tuple = &QSP_PTUPLE(arg2);
        if (tuple->Fields)
        {
            int i;
            QSPField *fields = (QSPField *)malloc(tuple->FieldsCount * sizeof(QSPField));
            if (!fields)
            {
                qspSetError(QSP_ERR_MEMORY);
                return QSP_FALSE;
            }
            for (i = 0; i < tuple->FieldsCount; ++i)
            {
                if (!qspAutoConvertCombine(arg1, &tuple->Fields[i].Value, op, &fields[i].Value))
                {
                    qspFreeTupleFields(fields, i);
                    free(fields);
                    return QSP_FALSE;
                }
                fields[i].NameIndex = tuple->Fields[i].NameIndex;
            }
            QSP_PTUPLE(res) = qspTupleFromFields(fields, tuple->FieldsCount);
        }
        else
            QSP_PTUPLE(res) = qspNullTuple;
        res->Type = QSP_TYPE_TUPLE;
        return QSP_TRUE;
    }

    if (op == QSP_ADD_CHAR)
        return qspSumSimpleVariants(arg1, arg2, res);

    if (!qspConvertVariantTo(arg1, QSP_TYPE_NUM) || !qspConvertVariantTo(arg2, QSP_TYPE_NUM))
        return QSP_FALSE;

    switch (op)
    {
    case QSP_SUB_CHAR:
        QSP_PNUM(res) = qspSubtractNums(QSP_PNUM(arg1), QSP_PNUM(arg2));
        break;
    case QSP_MUL_CHAR:
        QSP_PNUM(res) = qspMultiplyNums(QSP_PNUM(arg1), QSP_PNUM(arg2));
        break;
    case QSP_DIV_CHAR:
        if (QSP_PNUM(arg2) == 0)
        {
            qspSetError(QSP_ERR_DIVBYZERO);
            return QSP_FALSE;
        }
        QSP_PNUM(res) = qspDivideNums(QSP_PNUM(arg1), QSP_PNUM(arg2));
        break;
    default:
        qspSetError(QSP_ERR_UNKNOWNACTION);
        return QSP_FALSE;
    }
    res->Type = QSP_TYPE_NUM;
    return QSP_TRUE;
}

QSP_BOOL qspMultiplyVariantByNum(QSPVariant *val, QSP_BIGINT num, QSPVariant *res)
{
    switch (QSP_BASETYPE(val->Type))
    {
    case QSP_TYPE_UNDEF:
        *res = qspNumVariant(0); /* the empty value as a number */
        break;
    case QSP_TYPE_TUPLE:
        {
            QSPVariant multiplier = qspNumVariant(num);
            return qspAutoConvertCombine(&multiplier, val, QSP_MUL_CHAR, res);
        }
    case QSP_TYPE_NUM:
    case QSP_TYPE_STR:
        if (!qspConvertVariantTo(val, QSP_TYPE_NUM))
            return QSP_FALSE;
        QSP_PNUM(res) = qspMultiplyNums(num, QSP_PNUM(val));
        res->Type = QSP_TYPE_NUM;
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    return QSP_TRUE;
}

INLINE unsigned int qspAddVariantToKeyHash(unsigned int hash, QSPVariant *val)
{
    QSP_TINYINT baseType = QSP_BASETYPE(val->Type);
    hash = qspAddValueToHash(hash, (unsigned int)baseType);
    switch (baseType)
    {
    case QSP_TYPE_TUPLE:
        {
            int count = QSP_PTUPLE(val).FieldsCount;
            QSPField *item = QSP_PTUPLE(val).Fields;
            hash = qspAddValueToHash(hash, (unsigned int)count);
            while (--count >= 0)
            {
                hash = qspAddVariantToKeyHash(hash, &item->Value);
                if (item->NameIndex > 0)
                    hash = qspAddValueToHash(hash, (unsigned int)item->NameIndex);
                ++item;
            }
            break;
        }
    case QSP_TYPE_NUM:
        hash = qspAddValueToHash(hash, (unsigned int)QSP_PNUM(val)); /* the low bits are enough, equality decides */
        break;
    case QSP_TYPE_STR:
        {
            QSP_CHAR *pos = QSP_PSTR(val).Str, *end = QSP_PSTR(val).End;
            while (pos < end)
            {
                hash = qspAddValueToHash(hash, (unsigned int)QSP_CHRUPR(*pos));
                ++pos;
            }
            break;
        }
    }
    return hash;
}

unsigned int qspGetVariantKeyHash(QSPVariant *val)
{
    return qspFinalizeHash(qspAddVariantToKeyHash(QSP_HASHSEED, val));
}
