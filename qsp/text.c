/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "text.h"
#include "codetools.h"
#include "errors.h"
#include "locations.h"
#include "mathops.h"
#include "variant.h"

QSPString qspNullString;
unsigned char qspAsciiClasses[128];

INLINE void qspFillSymbolClass(unsigned char symbolClass, QSP_CHAR *symbols)
{
    while (*symbols)
    {
        qspAsciiClasses[*symbols] |= symbolClass;
        ++symbols;
    }
}

void qspInitSymbolClasses(void)
{
    int i;
    for (i = 0; i < sizeof(qspAsciiClasses); ++i)
        qspAsciiClasses[i] = 0;

    qspFillSymbolClass(QSP_CHAR_SPACE, QSP_SPACES);
    qspFillSymbolClass(QSP_CHAR_NEWLINE, QSP_NEWLINES);
    qspFillSymbolClass(QSP_CHAR_QUOT, QSP_QUOTS);
    qspFillSymbolClass(QSP_CHAR_DIGIT, QSP_DIGITS);
    qspFillSymbolClass(QSP_CHAR_DELIM, QSP_DELIMS);
    qspFillSymbolClass(QSP_CHAR_LBRACKET, QSP_LCODE QSP_LRBRACK QSP_LSBRACK);
    qspFillSymbolClass(QSP_CHAR_TYPEPREFIX, QSP_TUPLETYPE QSP_NUMTYPE QSP_STRTYPE);
    qspFillSymbolClass(QSP_CHAR_FIELDREF, QSP_FIELDDELIM);
}

QSP_BOOL qspConcatText(QSPString val1, QSPString val2, QSPString *res)
{
    int firstLen = qspStrLen(val1), secondLen = qspStrLen(val2);
    size_t destLen = (size_t)firstLen + secondLen;
    if (destLen > QSP_MAX_ITEMS(QSP_CHAR))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    if (destLen)
    {
        QSP_CHAR *dest = (QSP_CHAR *)malloc(destLen * sizeof(QSP_CHAR));
        if (!dest)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        if (firstLen)
            memcpy(dest, val1.Str, firstLen * sizeof(QSP_CHAR));
        if (secondLen)
            memcpy(dest + firstLen, val2.Str, secondLen * sizeof(QSP_CHAR));
        res->Str = dest;
        res->End = dest + destLen;
        return QSP_TRUE;
    }
    *res = qspNullString;
    return QSP_TRUE;
}

QSP_BOOL qspCopyToNewText(QSPString s, QSPString *res)
{
    int strLen = qspStrLen(s);
    if (strLen)
    {
        QSP_CHAR *dest = (QSP_CHAR *)malloc(strLen * sizeof(QSP_CHAR));
        if (!dest)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        memcpy(dest, s.Str, strLen * sizeof(QSP_CHAR));
        res->Str = dest;
        res->End = dest + strLen;
        return QSP_TRUE;
    }
    *res = qspNullString;
    return QSP_TRUE;
}

QSP_BOOL qspCopyStrs(QSPString **dest, QSPString *src, int start, int end)
{
    int count = end - start;
    if (src && count)
    {
        int i;
        QSPString *destStrs = (QSPString *)malloc(count * sizeof(QSPString));
        if (!destStrs)
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        for (i = 0; start < end; ++i, ++start)
        {
            if (!qspCopyToNewText(src[start], destStrs + i))
            {
                qspFreeStrs(destStrs, i);
                return QSP_FALSE;
            }
        }
        *dest = destStrs;
    }
    else
        *dest = 0;
    return QSP_TRUE;
}

void qspFreeStrs(QSPString *strs, int count)
{
    if (strs)
    {
        QSPString *curStr;
        for (curStr = strs; count > 0; --count, ++curStr)
            qspFreeString(curStr);
        free(strs);
    }
}

QSP_BOOL qspIsStrNumber(QSPString s)
{
    QSP_CHAR *pos;
    qspSkipSpaces(&s);
    pos = s.Str;
    if (pos < s.End)
    {
        if (*pos == QSP_NEGATION_CHAR)
            pos += QSP_STATIC_LEN(QSP_NEGATION);
        else if (*pos == QSP_AFFIRMATION_CHAR)
            pos += QSP_STATIC_LEN(QSP_AFFIRMATION);
    }
    else
        return QSP_FALSE;
    if (pos < s.End && *pos >= QSP_FMT('0') && *pos <= QSP_FMT('9'))
    {
        do
        {
            ++pos;
        } while (pos < s.End && *pos >= QSP_FMT('0') && *pos <= QSP_FMT('9'));
    }
    else
        return QSP_FALSE;
    s.Str = pos;
    return !qspSkipSpaces(&s);
}

QSP_BIGINT qspStrToNum(QSPString s, QSP_BOOL *isValid)
{
    QSP_BIGINT num;
    QSP_CHAR *pos;
    QSP_BOOL isNeg = QSP_FALSE;
    qspSkipSpaces(&s);
    pos = s.Str;
    if (pos < s.End)
    {
        if (*pos == QSP_NEGATION_CHAR)
        {
            isNeg = QSP_TRUE;
            pos += QSP_STATIC_LEN(QSP_NEGATION);
        }
        else if (*pos == QSP_AFFIRMATION_CHAR)
            pos += QSP_STATIC_LEN(QSP_AFFIRMATION);
    }
    else /* a special case, i.e. an empty string must be convertible to 0 */
    {
        if (isValid) *isValid = QSP_TRUE;
        return 0;
    }
    if (pos < s.End && *pos >= QSP_FMT('0') && *pos <= QSP_FMT('9'))
    {
        s.Str = pos;
        num = qspParseNumber(&s, isNeg);
    }
    else
    {
        if (isValid) *isValid = QSP_FALSE;
        return 0;
    }
    if (qspSkipSpaces(&s))
    {
        if (isValid) *isValid = QSP_FALSE;
        return 0;
    }
    if (isValid) *isValid = QSP_TRUE;
    return num;
}

QSPString qspNumToStr(QSP_CHAR *buf, QSP_BIGINT val)
{
    QSP_UBIGINT num;
    QSP_CHAR temp, *last, *str = buf, *first = str;
    if (val < 0)
    {
        *str++ = QSP_NEGATION_CHAR;
        num = -(QSP_UBIGINT)val;
        ++first;
    }
    else
        num = val;
    do
    {
        *str++ = (QSP_CHAR)(num % 10 + QSP_FMT('0'));
        num /= 10;
    } while (num > 0);
    last = str--;
    while (first < str)
    {
        temp = *str;
        *str = *first;
        *first = temp;
        --str;
        ++first;
    }
    return qspStringFromPair(buf, last);
}

QSP_BOOL qspReplaceText(QSPString txt, QSPString searchTxt, QSPString repTxt, int maxReplacements, QSP_BOOL canReturnSelf, QSPString *res)
{
    if (maxReplacements > 0)
    {
        int searchLen = qspStrLen(searchTxt);
        if (searchLen)
        {
            QSP_CHAR *pos = qspStrStr(txt, searchTxt);
            if (pos)
            {
                QSPBufString buf = qspNewBufString(256);
                do
                {
                    if (!qspAddBufText(&buf, qspStringFromPair(txt.Str, pos)))
                    {
                        qspFreeBufString(&buf);
                        return QSP_FALSE;
                    }
                    if (!qspAddBufText(&buf, repTxt))
                    {
                        qspFreeBufString(&buf);
                        return QSP_FALSE;
                    }
                    txt.Str = pos + searchLen;
                    if (--maxReplacements == 0) break;
                    pos = qspStrStr(txt, searchTxt);
                } while (pos);
                if (!qspAddBufText(&buf, txt))
                {
                    qspFreeBufString(&buf);
                    return QSP_FALSE;
                }
                *res = qspBufStringToString(buf);
                return QSP_TRUE;
            }
        }
    }
    if (canReturnSelf)
    {
        *res = txt;
        return QSP_TRUE;
    }
    return qspCopyToNewText(txt, res);
}

QSP_BOOL qspFormatText(QSPString txt, QSPString *res)
{
    QSPVariant val;
    QSPBufString buf;
    QSP_CHAR *pos;
    QSPString expr, textCopy;
    if (!qspCopyToNewText(txt, &textCopy))
        return QSP_FALSE;
    pos = qspStrStr(textCopy, QSP_STATIC_STR(QSP_LSUBEX));
    if (!pos)
    {
        *res = textCopy;
        return QSP_TRUE;
    }
    /* Expressions can release the text, so we work with a copy */
    txt = textCopy;
    buf = qspNewBufString(128);
    do
    {
        if (!qspAddBufText(&buf, qspStringFromPair(txt.Str, pos)))
        {
            qspFreeBufString(&buf);
            qspFreeString(&textCopy);
            return QSP_FALSE;
        }
        txt.Str = pos + QSP_STATIC_LEN(QSP_LSUBEX);
        pos = qspKeywordPos(txt, QSP_STATIC_STR(QSP_RSUBEX), QSP_FALSE);
        if (!pos)
        {
            qspSetError(QSP_ERR_BRACKETNOTFOUND);
            qspFreeBufString(&buf);
            qspFreeString(&textCopy);
            return QSP_FALSE;
        }
        expr = qspStringFromPair(txt.Str, pos);
        if (!qspCalculateExprValue(expr, &val))
        {
            qspFreeBufString(&buf);
            qspFreeString(&textCopy);
            return QSP_FALSE;
        }
        if (!qspAppendVariantToString(&val, &buf))
        {
            qspFreeVariant(&val);
            qspFreeBufString(&buf);
            qspFreeString(&textCopy);
            return QSP_FALSE;
        }
        qspFreeVariant(&val);
        txt.Str = pos + QSP_STATIC_LEN(QSP_RSUBEX);
        pos = qspStrStr(txt, QSP_STATIC_STR(QSP_LSUBEX));
    } while (pos);
    if (!qspAddBufText(&buf, txt))
    {
        qspFreeBufString(&buf);
        qspFreeString(&textCopy);
        return QSP_FALSE;
    }
    qspFreeString(&textCopy);
    *res = qspBufStringToString(buf);
    return QSP_TRUE;
}
