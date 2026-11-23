/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"
#include "errors.h"

#ifndef QSP_TEXTDEFINES
    #define QSP_TEXTDEFINES

    #define QSP_STRSDELIM QSP_FMT("\r\n")
    #define QSP_LSUBEX QSP_FMT("<<")
    #define QSP_RSUBEX QSP_FMT(">>")
    #define QSP_HASHSEED 2166136261u
    #define QSP_SLOTSCOUNT(capacity) ((capacity) * 2) /* hash tables are half full at most */
    #define QSP_SLOTSMASK(capacity) (QSP_SLOTSCOUNT(capacity) - 1) /* the capacity has to be a power of 2 */
    #define QSP_MAX_CAPACITY(itemType, slotType) (QSP_MAX_ITEMS(itemType) < QSP_MAX_ITEMS(slotType) / 2 ? \
        QSP_MAX_ITEMS(itemType) : QSP_MAX_ITEMS(slotType) / 2)

    /* Frequently used classes of characters */
    enum
    {
        QSP_CHAR_SPACE = 1 << 0, /* spaces */
        QSP_CHAR_NEWLINE = 1 << 1, /* newlines */
        QSP_CHAR_QUOT = 1 << 2, /* quotes */
        QSP_CHAR_DIGIT = 1 << 3, /* digits */
        QSP_CHAR_DELIM = 1 << 4, /* delimiters */
        QSP_CHAR_LBRACKET = 1 << 5, /* opening brackets of an expression */
        QSP_CHAR_TYPEPREFIX = 1 << 6, /* type prefix */
        QSP_CHAR_FIELDREF = 1 << 7 /* field delimiter */
    };

    typedef struct
    {
        QSP_CHAR *Str;
        int Len;
        int Capacity;
        int CapacityIncrement;
    } QSPBufString;

    extern QSPString qspNullString;
    extern unsigned char qspAsciiClasses[128];

    /* External functions */
    void qspInitSymbolClasses(void);
    QSP_BOOL qspConcatText(QSPString val1, QSPString val2, QSPString *res);
    QSP_BOOL qspCopyToNewText(QSPString s, QSPString *res);
    QSP_BOOL qspCopyStrs(QSPString **dest, QSPString *src, int start, int end);
    void qspFreeStrs(QSPString *strs, int count);
    QSP_BOOL qspIsStrNumber(QSPString s);
    QSP_BIGINT qspStrToNum(QSPString s, QSP_BOOL *isValid);
    QSPString qspNumToStr(QSP_CHAR *buf, QSP_BIGINT val);
    QSP_BOOL qspReplaceText(QSPString txt, QSPString searchTxt, QSPString repTxt, int maxReplacements, QSP_BOOL canReturnSelf, QSPString *res);
    QSP_BOOL qspFormatText(QSPString txt, QSPString *res);
    int qspToWLower(int);
    int qspToWUpper(int);

    INLINE QSPString qspStringFromC(QSP_CHAR *s)
    {
        QSPString string;
        string.Str = s;
        while (*s) ++s;
        string.End = s;
        return string;
    }

    INLINE QSPString qspStringFromPair(QSP_CHAR *start, QSP_CHAR *end)
    {
    #if defined(__GNUC__)
        return (QSPString) { start, end };
    #else
        QSPString string;
        string.Str = start;
        string.End = end;
        return string;
    #endif
    }

    INLINE QSPString qspStringFromLen(QSP_CHAR *s, int len)
    {
    #if defined(__GNUC__)
        return (QSPString) { s, (s + len) };
    #else
        QSPString string;
        string.Str = s;
        string.End = s + len;
        return string;
    #endif
    }

    INLINE QSPString qspStringFromString(QSPString s, int maxLen)
    {
        int len = (int)(s.End - s.Str);
        if (maxLen < len)
            s.End = s.Str + maxLen;
        return s;
    }

    INLINE int qspStrLen(QSPString s)
    {
        return (int)(s.End - s.Str);
    }

    INLINE QSP_BOOL qspIsEmpty(QSPString s)
    {
        return (s.Str == s.End);
    }

    INLINE void qspFreeString(QSPString *s)
    {
        if (s->Str) free(s->Str);
    }

    INLINE void qspFreeNewString(QSPString *strToRelease, QSPString *strToKeep)
    {
        if (strToRelease->Str && strToRelease->Str != strToKeep->Str) free(strToRelease->Str);
    }

    INLINE void qspClearText(QSPString *s)
    {
        if (s->Str)
        {
            free(s->Str);
            s->Str = s->End = 0; /* assign the null string */
        }
    }

    INLINE QSP_BOOL qspUpdateText(QSPString *dest, QSPString val)
    {
        QSPString text;
        if (!qspCopyToNewText(val, &text)) return QSP_FALSE;
        qspFreeString(dest);
        *dest = text;
        return QSP_TRUE;
    }

    INLINE QSPString qspMoveToNewText(QSPString *s)
    {
        QSPString string = *s;
        s->Str = s->End = 0; /* assign the null string */
        return string;
    }

    INLINE QSP_BOOL qspIsCharAtPos(QSPString str, QSP_CHAR *pos, QSP_CHAR ch)
    {
        return (pos >= str.Str && pos < str.End && *pos == ch);
    }

    INLINE QSP_BOOL qspIsInList(QSP_CHAR ch, QSP_CHAR *list)
    {
        while (*list)
            if (*list++ == ch) return QSP_TRUE;
        return QSP_FALSE;
    }

    INLINE QSP_BOOL qspIsInClass(QSP_CHAR ch, int charClass)
    {
        return (ch < sizeof(qspAsciiClasses)) && ((qspAsciiClasses[ch] & charClass) != 0);
    }

    INLINE QSP_BOOL qspIsInClassAtPos(QSPString str, QSP_CHAR *pos, int charClass)
    {
        return (pos >= str.Str && pos < str.End && qspIsInClass(*pos, charClass));
    }

    INLINE QSP_BOOL qspSkipSpaces(QSPString *s)
    {
        QSP_CHAR *pos = s->Str, *end = s->End;
        while (pos < end && qspIsInClass(*pos, QSP_CHAR_SPACE | QSP_CHAR_NEWLINE)) ++pos;
        s->Str = pos;
        return (pos != end);
    }

    INLINE QSPString qspDelSpc(QSPString s)
    {
        QSP_CHAR *begin = s.Str, *end = s.End;
        while (begin < end && qspIsInClass(*begin, QSP_CHAR_SPACE | QSP_CHAR_NEWLINE)) ++begin;
        while (begin < end && qspIsInClass(*(end - 1), QSP_CHAR_SPACE | QSP_CHAR_NEWLINE)) --end;
        return qspStringFromPair(begin, end);
    }

    INLINE QSP_BOOL qspIsAnyString(QSPString s)
    {
        return qspSkipSpaces(&s);
    }

    INLINE QSP_BIGINT qspParseNumber(QSPString *s, QSP_BOOL isNegative)
    {
        /* Too big numbers get the limit */
        int digit;
        QSP_UBIGINT maxNum, num = 0;
        QSP_CHAR *pos = s->Str, *end = s->End;
        if (isNegative)
            maxNum = -(QSP_UBIGINT)QSP_MIN_BIGINT;
        else
            maxNum = QSP_MAX_BIGINT;
        while (pos < end && *pos >= QSP_FMT('0') && *pos <= QSP_FMT('9'))
        {
            digit = *pos - QSP_FMT('0');
            if (num >= maxNum / 10 && num > (maxNum - digit) / 10) /* small numbers need only the 1st check */
                num = maxNum;
            else
                num = num * 10 + digit;
            ++pos;
        }
        s->Str = pos;
        if (isNegative) num = -num;
        return (QSP_BIGINT)num;
    }

    INLINE QSPString qspParseToDelim(QSPString *s, int delimClass)
    {
        QSP_CHAR *startPos = s->Str, *pos = startPos, *end = s->End;
        while (pos < end && !qspIsInClass(*pos, delimClass)) ++pos;
        s->Str = pos;
        return qspStringFromPair(startPos, pos);
    }

    INLINE QSP_BOOL qspParseChar(QSPString *s, QSP_CHAR ch)
    {
        if (qspIsEmpty(*s) || *(s->Str) != ch) return QSP_FALSE;
        ++s->Str;
        return QSP_TRUE;
    }

    INLINE unsigned int qspAddValueToHash(unsigned int hash, unsigned int value)
    {
        return (hash ^ value) * 16777619u;
    }

    INLINE unsigned int qspFinalizeHash(unsigned int hash)
    {
        return hash ^ (hash >> 16);
    }

    INLINE unsigned int qspGetTextHash(QSPString s)
    {
        /* FNV-1a, folded to improve the low bits */
        unsigned int hash = QSP_HASHSEED;
        QSP_CHAR *pos = s.Str, *end = s.End;
        while (pos < end)
        {
            hash = qspAddValueToHash(hash, *pos);
            ++pos;
        }
        return qspFinalizeHash(hash);
    }

    INLINE unsigned int qspGetIndexHash(int index)
    {
        return qspFinalizeHash((unsigned int)index * 2654435761u);
    }

    INLINE void qspLowerStr(QSPString *str)
    {
        QSP_CHAR *pos = str->Str, *end = str->End;
        while (pos < end)
        {
            *pos = (QSP_CHAR)QSP_CHRLWR(*pos);
            ++pos;
        }
    }

    INLINE void qspUpperStr(QSPString *str)
    {
        QSP_CHAR *pos = str->Str, *end = str->End;
        while (pos < end)
        {
            *pos = (QSP_CHAR)QSP_CHRUPR(*pos);
            ++pos;
        }
    }

    INLINE QSP_BOOL qspUpperText(QSPString txt, QSPString *res)
    {
        /* The text itself when it's uppercase already, otherwise its uppercased copy */
        QSPString rest, upperTxt;
        QSP_CHAR ch, *pos = txt.Str, *end = txt.End;
        while (pos < end)
        {
            ch = (QSP_CHAR)QSP_CHRUPR(*pos);
            if (ch != *pos)
            {
                /* Previous text is uppercase already */
                if (!qspCopyToNewText(txt, &upperTxt))
                    return QSP_FALSE;
                /* Convert only the rest of the input text */
                pos = upperTxt.Str + (pos - txt.Str);
                *pos = ch;
                rest = qspStringFromPair(pos + 1, upperTxt.End);
                qspUpperStr(&rest);
                *res = upperTxt;
                return QSP_TRUE;
            }
            ++pos;
        }
        *res = txt;
        return QSP_TRUE;
    }

    INLINE int qspStrsPartCompare(QSPString str, QSPString part)
    {
        int delta;
        QSP_CHAR *pos1 = str.Str, *pos2 = part.Str;
        QSP_CHAR *end1 = str.End, *end2 = part.End;
        while (pos2 < end2 && pos1 < end1)
        {
            if ((delta = (int)*pos1 - *pos2)) return delta;
            ++pos1, ++pos2;
        }
        return (pos2 == end2) ? 0 : -1;
    }

    INLINE QSP_BOOL qspStrsEqual(QSPString str1, QSPString str2)
    {
        int len1 = qspStrLen(str1);
        int len2 = qspStrLen(str2);
        if (len1 != len2) return QSP_FALSE;
        if (len1 < 16) /* the loop is cheaper for short strings */
        {
            QSP_CHAR *pos1 = str1.Str, *pos2 = str2.Str, *end1 = str1.End;
            while (pos1 < end1)
            {
                if (*pos1 != *pos2) return QSP_FALSE;
                ++pos1, ++pos2;
            }
            return QSP_TRUE;
        }
        return !memcmp(str1.Str, str2.Str, len1 * sizeof(QSP_CHAR));
    }

    INLINE int qspStrsCompare(QSPString str1, QSPString str2)
    {
        int delta;
        QSP_CHAR *pos1 = str1.Str, *pos2 = str2.Str;
        QSP_CHAR *end1 = str1.End, *end2 = str2.End;
        while (pos2 < end2 && pos1 < end1)
        {
            if ((delta = (int)*pos1 - *pos2)) return delta;
            ++pos1, ++pos2;
        }
        return (pos1 == end1) ? ((pos2 == end2) ? 0 : -1) : 1;
    }

    INLINE QSP_CHAR *qspStrChar(QSPString str, QSP_CHAR ch)
    {
        QSP_CHAR *pos = str.Str;
        while (pos < str.End)
        {
            if (*pos == ch) return pos;
            ++pos;
        }
        return 0;
    }

    INLINE QSP_CHAR *qspStrLastChar(QSPString str, QSP_CHAR ch)
    {
        QSP_CHAR *lastPos = 0, *pos = str.Str;
        while (pos < str.End)
        {
            if (*pos == ch) lastPos = pos;
            ++pos;
        }
        return lastPos;
    }

    INLINE QSP_CHAR *qspStrCharClass(QSPString str, int charClass)
    {
        QSP_CHAR *pos = str.Str;
        while (pos < str.End)
        {
            if (qspIsInClass(*pos, charClass))
                return pos;
            ++pos;
        }
        return 0;
    }

    INLINE QSP_CHAR *qspStrStr(QSPString str, QSPString strSearch)
    {
        int strLen, searchLen, bytesToCompare;
        QSP_CHAR *pos, *lastPos, firstChar;

        searchLen = qspStrLen(strSearch);
        if (!searchLen) return str.Str;

        strLen = qspStrLen(str);
        if (searchLen > strLen) return 0;

        lastPos = str.End - searchLen;
        firstChar = strSearch.Str[0];

        if (searchLen == 1)
        {
            for (pos = str.Str; pos <= lastPos; ++pos)
                if (*pos == firstChar) return pos;
            return 0;
        }

        bytesToCompare = (int)((searchLen - 1) * sizeof(QSP_CHAR));
        for (pos = str.Str; pos <= lastPos; ++pos)
        {
            if (*pos == firstChar && !memcmp(pos + 1, strSearch.Str + 1, bytesToCompare))
                return pos;
        }
        return 0;
    }

    INLINE QSPBufString qspNewBufString(int capacityIncrement)
    {
        QSPBufString res;
        res.Str = 0;
        res.Len = 0;
        res.Capacity = 0;
        res.CapacityIncrement = capacityIncrement;
        return res;
    }

    INLINE QSPBufString qspStringToBufString(QSPString str, int capacityIncrement)
    {
        QSPBufString res;
        res.Str = str.Str;
        res.Len = qspStrLen(str);
        res.Capacity = res.Len;
        res.CapacityIncrement = capacityIncrement;
        return res;
    }

    INLINE QSPString qspBufStringToString(QSPBufString buf)
    {
    #if defined(__GNUC__)
        return (QSPString) { buf.Str, (buf.Str + buf.Len) };
    #else
        QSPString res;
        res.Str = buf.Str;
        res.End = buf.Str + buf.Len;
        return res;
    #endif
    }

    INLINE void qspFreeBufString(QSPBufString *buf)
    {
        if (buf->Str) free(buf->Str);
    }

    INLINE QSP_BOOL qspAddBufText(QSPBufString *dest, QSPString val)
    {
        int valLen = qspStrLen(val);
        if (!valLen) return QSP_TRUE;
        if (valLen > dest->Capacity - dest->Len)
        {
            QSP_CHAR *newStr;
            size_t newCapacity = (size_t)dest->Len + valLen + dest->CapacityIncrement;
            if (newCapacity > QSP_MAX_ITEMS(QSP_CHAR))
            {
                qspSetError(QSP_ERR_MEMORY);
                return QSP_FALSE;
            }
            newStr = (QSP_CHAR *)realloc(dest->Str, newCapacity * sizeof(QSP_CHAR));
            if (!newStr)
            {
                qspSetError(QSP_ERR_MEMORY);
                return QSP_FALSE;
            }
            dest->Str = newStr;
            dest->Capacity = (int)newCapacity;
        }
        memcpy(dest->Str + dest->Len, val.Str, valLen * sizeof(QSP_CHAR));
        dest->Len += valLen;
        return QSP_TRUE;
    }

    INLINE QSP_BOOL qspAddBufQuotedText(QSPBufString *dest, QSPString val, QSPString quote)
    {
        QSP_CHAR *pos;
        int quoteLen = qspStrLen(quote);
        if (!qspAddBufText(dest, quote))
            return QSP_FALSE;
        while ((pos = qspStrStr(val, quote)))
        {
            /* Quote in text gets doubled */
            pos += quoteLen;
            if (!qspAddBufText(dest, qspStringFromPair(val.Str, pos)))
                return QSP_FALSE;
            if (!qspAddBufText(dest, quote))
                return QSP_FALSE;
            val.Str = pos;
        }
        if (!qspAddBufText(dest, val))
            return QSP_FALSE;
        return qspAddBufText(dest, quote);
    }

    INLINE void qspClearBufString(QSPBufString *s)
    {
        if (s->Str)
        {
            free(s->Str);
            s->Str = 0;
            s->Len = 0;
            s->Capacity = 0;
            /* Keep old CapacityIncrement */
        }
    }

    INLINE QSP_BOOL qspUpdateBufString(QSPBufString *buf, QSPString val)
    {
        buf->Len = 0; /* assign the whole string */
        return qspAddBufText(buf, val);
    }

#endif
