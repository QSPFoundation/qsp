/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "game.h"
#include "actions.h"
#include "callbacks.h"
#include "codetools.h"
#include "coding.h"
#include "common.h"
#include "errors.h"
#include "locations.h"
#include "mathops.h"
#include "names.h"
#include "objects.h"
#include "playlist.h"
#include "statements.h"
#include "text.h"
#include "time.h"
#include "variables.h"

int qspQstCRC = 0;

QSPString qspCurIncFiles[QSP_MAXINCFILES];
int qspCurIncFilesCount = 0;

static const unsigned int qspCRCTable[256] =
{
    0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA, 0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3,
    0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988, 0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91,
    0x1DB71064, 0x6AB020F2, 0xF3B97148, 0x84BE41DE, 0x1ADAD47D, 0x6DDDE4EB, 0xF4D4B551, 0x83D385C7,
    0x136C9856, 0x646BA8C0, 0xFD62F97A, 0x8A65C9EC, 0x14015C4F, 0x63066CD9, 0xFA0F3D63, 0x8D080DF5,
    0x3B6E20C8, 0x4C69105E, 0xD56041E4, 0xA2677172, 0x3C03E4D1, 0x4B04D447, 0xD20D85FD, 0xA50AB56B,
    0x35B5A8FA, 0x42B2986C, 0xDBBBC9D6, 0xACBCF940, 0x32D86CE3, 0x45DF5C75, 0xDCD60DCF, 0xABD13D59,
    0x26D930AC, 0x51DE003A, 0xC8D75180, 0xBFD06116, 0x21B4F4B5, 0x56B3C423, 0xCFBA9599, 0xB8BDA50F,
    0x2802B89E, 0x5F058808, 0xC60CD9B2, 0xB10BE924, 0x2F6F7C87, 0x58684C11, 0xC1611DAB, 0xB6662D3D,
    0x76DC4190, 0x01DB7106, 0x98D220BC, 0xEFD5102A, 0x71B18589, 0x06B6B51F, 0x9FBFE4A5, 0xE8B8D433,
    0x7807C9A2, 0x0F00F934, 0x9609A88E, 0xE10E9818, 0x7F6A0DBB, 0x086D3D2D, 0x91646C97, 0xE6635C01,
    0x6B6B51F4, 0x1C6C6162, 0x856530D8, 0xF262004E, 0x6C0695ED, 0x1B01A57B, 0x8208F4C1, 0xF50FC457,
    0x65B0D9C6, 0x12B7E950, 0x8BBEB8EA, 0xFCB9887C, 0x62DD1DDF, 0x15DA2D49, 0x8CD37CF3, 0xFBD44C65,
    0x4DB26158, 0x3AB551CE, 0xA3BC0074, 0xD4BB30E2, 0x4ADFA541, 0x3DD895D7, 0xA4D1C46D, 0xD3D6F4FB,
    0x4369E96A, 0x346ED9FC, 0xAD678846, 0xDA60B8D0, 0x44042D73, 0x33031DE5, 0xAA0A4C5F, 0xDD0D7CC9,
    0x5005713C, 0x270241AA, 0xBE0B1010, 0xC90C2086, 0x5768B525, 0x206F85B3, 0xB966D409, 0xCE61E49F,
    0x5EDEF90E, 0x29D9C998, 0xB0D09822, 0xC7D7A8B4, 0x59B33D17, 0x2EB40D81, 0xB7BD5C3B, 0xC0BA6CAD,
    0xEDB88320, 0x9ABFB3B6, 0x03B6E20C, 0x74B1D29A, 0xEAD54739, 0x9DD277AF, 0x04DB2615, 0x73DC1683,
    0xE3630B12, 0x94643B84, 0x0D6D6A3E, 0x7A6A5AA8, 0xE40ECF0B, 0x9309FF9D, 0x0A00AE27, 0x7D079EB1,
    0xF00F9344, 0x8708A3D2, 0x1E01F268, 0x6906C2FE, 0xF762575D, 0x806567CB, 0x196C3671, 0x6E6B06E7,
    0xFED41B76, 0x89D32BE0, 0x10DA7A5A, 0x67DD4ACC, 0xF9B9DF6F, 0x8EBEEFF9, 0x17B7BE43, 0x60B08ED5,
    0xD6D6A3E8, 0xA1D1937E, 0x38D8C2C4, 0x4FDFF252, 0xD1BB67F1, 0xA6BC5767, 0x3FB506DD, 0x48B2364B,
    0xD80D2BDA, 0xAF0A1B4C, 0x36034AF6, 0x41047A60, 0xDF60EFC3, 0xA867DF55, 0x316E8EEF, 0x4669BE79,
    0xCB61B38C, 0xBC66831A, 0x256FD2A0, 0x5268E236, 0xCC0C7795, 0xBB0B4703, 0x220216B9, 0x5505262F,
    0xC5BA3BBE, 0xB2BD0B28, 0x2BB45A92, 0x5CB36A04, 0xC2D7FFA7, 0xB5D0CF31, 0x2CD99E8B, 0x5BDEAE1D,
    0x9B64C2B0, 0xEC63F226, 0x756AA39C, 0x026D930A, 0x9C0906A9, 0xEB0E363F, 0x72076785, 0x05005713,
    0x95BF4A82, 0xE2B87A14, 0x7BB12BAE, 0x0CB61B38, 0x92D28E9B, 0xE5D5BE0D, 0x7CDCEFB7, 0x0BDBDF21,
    0x86D3D2D4, 0xF1D4E242, 0x68DDB3F8, 0x1FDA836E, 0x81BE16CD, 0xF6B9265B, 0x6FB077E1, 0x18B74777,
    0x88085AE6, 0xFF0F6A70, 0x66063BCA, 0x11010B5C, 0x8F659EFF, 0xF862AE69, 0x616BFFD3, 0x166CCF45,
    0xA00AE278, 0xD70DD2EE, 0x4E048354, 0x3903B3C2, 0xA7672661, 0xD06016F7, 0x4969474D, 0x3E6E77DB,
    0xAED16A4A, 0xD9D65ADC, 0x40DF0B66, 0x37D83BF0, 0xA9BCAE53, 0xDEBB9EC5, 0x47B2CF7F, 0x30B5FFE9,
    0xBDBDF21C, 0xCABAC28A, 0x53B39330, 0x24B4A3A6, 0xBAD03605, 0xCDD70693, 0x54DE5729, 0x23D967BF,
    0xB3667A2E, 0xC4614AB8, 0x5D681B02, 0x2A6F2B94, 0xB40BBE37, 0xC30C8EA1, 0x5A05DF1B, 0x2D02EF8D
};

INLINE int qspCRC(void *, int);
INLINE int qspSearchIncFile(QSPString file);
INLINE void qspIncludeGameFile(QSPString file);
INLINE void qspRestoreCurrentIncFiles(void);
INLINE void qspRemoveIncFile(QSPString file);
INLINE QSP_BOOL qspCheckGame(QSPString *rawStrs, QSPString *strs, int count);
INLINE QSP_BOOL qspPrepareGameData(void *data, int dataSize, QSPFileStrs *res);
INLINE QSP_BOOL qspLoadGameData(QSPString *rawStrs, QSPString *strs);
INLINE QSP_BOOL qspAppendGameStatus(QSPBufFileStrs *fileStrs, QSP_BIGINT msecsCount);
INLINE QSP_BOOL qspSkipLines(int totalLinesCount, int linesToSkip, int *index);
INLINE QSP_BOOL qspGetIntValueAndSkipLine(QSPString *strs, int totalLinesCount, int *index, int *value);
INLINE QSP_BOOL qspCheckVarNameAndSkipLine(QSPString *strs, int totalLinesCount, int *index);
INLINE QSP_BOOL qspCheckGameStatus(QSPString *rawStrs, QSPString *strs, int strsCount, QSP_BOOL toCheckCRC);
INLINE void qspFreeLoadedGameState(QSPLoadedGameState *state);
INLINE QSP_BOOL qspLoadGameStatus(QSPString *strs, int strsCount, QSPLoadedGameState *res);

INLINE int qspCRC(void *data, int len)
{
    /* CRC-32B */
    unsigned int crc = ~0;
    unsigned char *ptr = (unsigned char *)data;
    while (len--)
        crc = qspCRCTable[(crc & 0xFF) ^ *ptr++] ^ (crc >> 8);
    return (int)~crc;
}

void qspClearAllIncludes(QSP_BOOL toInit)
{
    if (!toInit)
    {
        int i;
        for (i = 0; i < qspCurIncFilesCount; ++i)
            qspFreeString(qspCurIncFiles + i);
        qspTruncateWorld(qspMainLocsCount);
    }
    qspCurIncFilesCount = 0;
}

INLINE int qspSearchIncFile(QSPString file)
{
    int i;
    for (i = 0; i < qspCurIncFilesCount; ++i)
    {
        if (qspStrsEqual(qspCurIncFiles[i], file))
            return i;
    }
    return -1;
}

INLINE void qspIncludeGameFile(QSPString file)
{
    if (!qspMainLocsCount)
    {
        qspSetError(QSP_ERR_GAMENOTLOADED);
        return;
    }
    if (!qspIsAnyString(file)) return;
    if (qspSearchIncFile(file) >= 0) return;
    if (qspCurIncFilesCount == QSP_MAXINCFILES)
    {
        qspSetError(QSP_ERR_CANTINCFILE);
        return;
    }
    if (!qspCopyToNewText(file, qspCurIncFiles + qspCurIncFilesCount))
        return;
    ++qspCurIncFilesCount;
    qspCallIncludeGame(file);
}

INLINE void qspRestoreCurrentIncFiles(void)
{
    QSPString *files;
    int i, count, oldLocationState = qspLocationState;
    qspCallRemoveGame(qspNullString);
    if (qspLocationState != oldLocationState) return;
    /* Copy files, the host can change the includes */
    count = qspCurIncFilesCount;
    if (!qspCopyStrs(&files, qspCurIncFiles, 0, count))
        return;
    for (i = 0; i < count; ++i)
    {
        if (qspIsAnyString(files[i]))
        {
            qspCallIncludeGame(files[i]);
            if (qspLocationState != oldLocationState) break;
        }
    }
    qspFreeStrs(files, count);
}

INLINE void qspRemoveIncFile(QSPString file)
{
    int fileIndex = qspSearchIncFile(file);
    if (fileIndex >= 0)
    {
        int i;
        qspRemoveIncFileLocations(fileIndex);
        qspFreeString(qspCurIncFiles + fileIndex);
        --qspCurIncFilesCount;
        memmove(qspCurIncFiles + fileIndex, qspCurIncFiles + fileIndex + 1, (qspCurIncFilesCount - fileIndex) * sizeof(QSPString));
        for (i = qspMainLocsCount; i < qspLocsCount; ++i)
        {
            if (qspLocs[i]->FileIndex > fileIndex)
                --qspLocs[i]->FileIndex;
        }
    }
}

QSP_BOOL qspRestartGame(QSP_BOOL toReset)
{
    if (!qspMainLocsCount)
    {
        qspSetError(QSP_ERR_GAMENOTLOADED);
        return QSP_FALSE;
    }
    if (toReset)
    {
        int oldLocationState = qspLocationState;
        qspTimerInterval = QSP_DEFTIMERINTERVAL;
        qspCurWindowsDisplayState = QSP_WIN_MAIN | QSP_WIN_VARS | QSP_WIN_ACTS | QSP_WIN_OBJS | QSP_WIN_INPUT;
        qspMemClear(QSP_FALSE);
        /* Execute callbacks to update the current state */
        qspCallRemoveGame(qspNullString);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspResetTime(0);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspCallSetTimer(QSP_DEFTIMERINTERVAL);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspCallSetInputStrText(qspNullString);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspCallShowPicture(qspNullString);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspCallCloseFile(qspNullString);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspCallShowWindow(qspGetDisabledWindows(), QSP_FALSE);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        qspCallShowWindow(qspGetEnabledWindows(), QSP_TRUE);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
        /* Extra initialization of the game state */
        qspCallInitGame(QSP_TRUE);
        if (qspLocationState != oldLocationState) return QSP_FALSE;
    }
    if (!qspMainLocsCount) /* callbacks can reset the world */
    {
        qspSetError(QSP_ERR_GAMENOTLOADED);
        return QSP_FALSE;
    }
    qspNavigateToLocation(qspLocs[0], QSP_TRUE, 0, 0);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspCheckGame(QSPString *rawStrs, QSPString *strs, int count)
{
    int i, ind;
    QSP_BIGINT locsCount, actsCount;
    QSP_BOOL isLatestFormat = qspStrsEqual(rawStrs[0], QSP_STATIC_STR(QSP_GAMEID));
    ind = (isLatestFormat ? 4 : 30);
    if (ind >= count) return QSP_FALSE;
    locsCount = (isLatestFormat ? qspStrToNum(strs[3], 0) : qspStrToNum(rawStrs[0], 0));
    if (locsCount <= 0) return QSP_FALSE;
    for (i = 0; i < locsCount; ++i)
    {
        /* Location data: name, desc, code */
        if ((ind += 3) >= count) return QSP_FALSE;
        if (isLatestFormat)
        {
            actsCount = qspStrToNum(strs[ind++], 0);
            if (actsCount < 0 || actsCount > QSP_MAXACTIONS) return QSP_FALSE;
        }
        else
            actsCount = 20;
        /* Actions: image, description, code */
        if ((ind += (actsCount * (isLatestFormat ? 3 : 2))) >= count) return QSP_FALSE;
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspPrepareGameData(void *data, int dataSize, QSPFileStrs *res)
{
    QSPFileStrs fileStrs;
    if (!qspStrsFromFileData(data, dataSize, &fileStrs))
        return QSP_FALSE;
    if (!qspCheckGame(fileStrs.RawStrs, fileStrs.Strs, fileStrs.StrsCount))
    {
        qspSetError(QSP_ERR_CANTLOADFILE);
        qspFreeFileStrs(&fileStrs);
        return QSP_FALSE;
    }
    *res = fileStrs;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspLoadGameData(QSPString *rawStrs, QSPString *strs)
{
    QSP_BOOL isLatestFormat;
    QSPLocation *curLoc;
    QSPLocAct *curAct;
    int i, j, ind, locsCount, actsCount;
    isLatestFormat = qspStrsEqual(rawStrs[0], QSP_STATIC_STR(QSP_GAMEID));
    locsCount = (isLatestFormat ? qspStrToNum(strs[3], 0) : qspStrToNum(rawStrs[0], 0));
    ind = (isLatestFormat ? 4 : 30);
    for (i = 0; i < locsCount; ++i)
    {
        if (!qspAddLocation(strs[ind++], &curLoc)) /* the first location with the name wins */
            return QSP_FALSE;
        if (curLoc)
        {
            curLoc->Desc = qspMoveToNewText(&strs[ind++]);
            if (!qspPreprocessData(strs[ind++], QSP_CODE_TOPLEVEL, &curLoc->OnVisitCode))
                return QSP_FALSE;
        }
        else
            ind += 2;
        actsCount = (isLatestFormat ? qspStrToNum(strs[ind++], 0) : 20);
        if (curLoc)
        {
            if (actsCount)
            {
                curAct = curLoc->Actions = (QSPLocAct *)malloc(actsCount * sizeof(QSPLocAct));
                if (!curAct)
                {
                    qspSetError(QSP_ERR_MEMORY);
                    return QSP_FALSE;
                }
                for (j = 0; j < actsCount; ++j, ++curAct)
                {
                    curAct->Image = (isLatestFormat ? qspMoveToNewText(&strs[ind++]) : qspNullString);
                    curAct->Desc = qspMoveToNewText(&strs[ind++]);
                    if (!qspPreprocessData(strs[ind++], QSP_CODE_TOPLEVEL, &curAct->OnPressCode))
                    {
                        qspFreeString(&curAct->Image);
                        qspFreeString(&curAct->Desc);
                        return QSP_FALSE;
                    }
                    ++curLoc->ActionsCount;
                }
            }
        }
        else
            ind += actsCount * (isLatestFormat ? 3 : 2);
    }
    return QSP_TRUE;
}

QSP_BOOL qspOpenGame(void *data, int dataSize)
{
    QSPFileStrs fileStrs;
    if (!qspPrepareGameData(data, dataSize, &fileStrs))
        return QSP_FALSE;
    qspClearAllIncludes(QSP_FALSE);
    qspTruncateWorld(0); /* clear the world */
    qspAdvanceNamesGeneration(); /* names are used by the preprocessed code */
    if (!qspLoadGameData(fileStrs.RawStrs, fileStrs.Strs))
    {
        qspFreeFileStrs(&fileStrs);
        qspTruncateWorld(0);
        return QSP_FALSE;
    }
    qspFreeFileStrs(&fileStrs);
    qspMainLocsCount = qspLocsCount;
    qspQstCRC = qspCRC(data, dataSize);
    return QSP_TRUE;
}

QSP_BOOL qspIncludeGame(QSPString file, void *data, int dataSize)
{
    QSPFileStrs fileStrs;
    int fileIndex, oldLocsCount;
    if (!qspMainLocsCount)
    {
        qspSetError(QSP_ERR_GAMENOTLOADED);
        return QSP_FALSE;
    }
    if (!qspIsAnyString(file))
    {
        qspSetError(QSP_ERR_CANTINCFILE);
        return QSP_FALSE;
    }
    fileIndex = qspSearchIncFile(file);
    if (fileIndex < 0 && qspCurIncFilesCount == QSP_MAXINCFILES)
    {
        qspSetError(QSP_ERR_CANTINCFILE);
        return QSP_FALSE;
    }
    if (!qspPrepareGameData(data, dataSize, &fileStrs))
        return QSP_FALSE;
    oldLocsCount = qspLocsCount;
    if (!qspLoadGameData(fileStrs.RawStrs, fileStrs.Strs))
    {
        qspFreeFileStrs(&fileStrs);
        qspTruncateWorld(oldLocsCount);
        return QSP_FALSE;
    }
    qspFreeFileStrs(&fileStrs);
    if (qspLocsCount > oldLocsCount)
    {
        int i;
        if (fileIndex < 0)
        {
            if (!qspCopyToNewText(file, qspCurIncFiles + qspCurIncFilesCount))
            {
                qspTruncateWorld(oldLocsCount);
                return QSP_FALSE;
            }
            fileIndex = qspCurIncFilesCount++;
        }
        /* Added locations are always at the end */
        for (i = oldLocsCount; i < qspLocsCount; ++i)
            qspLocs[i]->FileIndex = fileIndex;
    }
    return QSP_TRUE;
}

INLINE QSP_BOOL qspAppendGameStatus(QSPBufFileStrs *fileStrs, QSP_BIGINT msecsCount)
{
    QSPLineOfCode *line;
    QSPLocation *loc;
    QSPString locName;
    QSPVar *var;
    QSPVarData *varData;
    int i, j, varsCount;
    locName = (qspCurLoc ? qspCurLoc->Name : qspNullString);
    if (!qspAppendRawStrVal(fileStrs, QSP_STATIC_STR(QSP_SAVEDGAMEID)))
        return QSP_FALSE;
    if (!qspAppendRawStrVal(fileStrs, QSP_STATIC_STR(QSP_VER)))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, qspQstCRC))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, msecsCount))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, qspCurSelAction))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, qspCurSelObject))
        return QSP_FALSE;
    if (!qspAppendStrVal(fileStrs, qspViewPath))
        return QSP_FALSE;
    if (!qspAppendStrVal(fileStrs, qspCurInput))
        return QSP_FALSE;
    if (!qspAppendStrVal(fileStrs, qspBufStringToString(qspCurDesc)))
        return QSP_FALSE;
    if (!qspAppendStrVal(fileStrs, qspBufStringToString(qspCurVars)))
        return QSP_FALSE;
    if (!qspAppendStrVal(fileStrs, locName))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, qspCurWindowsDisplayState))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, qspTimerInterval))
        return QSP_FALSE;
    if (!qspAppendIntVal(fileStrs, qspPLFilesCount))
        return QSP_FALSE;
    for (i = 0; i < qspPLFilesCount; ++i)
    {
        if (!qspAppendStrVal(fileStrs, qspPLFiles[i].Name))
            return QSP_FALSE;
        if (!qspAppendIntVal(fileStrs, qspPLFiles[i].Volume))
            return QSP_FALSE;
    }
    if (!qspAppendIntVal(fileStrs, qspCurIncFilesCount))
        return QSP_FALSE;
    for (i = 0; i < qspCurIncFilesCount; ++i)
    {
        if (!qspAppendStrVal(fileStrs, qspCurIncFiles[i]))
            return QSP_FALSE;
    }
    if (!qspAppendIntVal(fileStrs, qspCurActsCount))
        return QSP_FALSE;
    for (i = 0; i < qspCurActsCount; ++i)
    {
        if (!qspAppendStrVal(fileStrs, qspCurActions[i].Desc))
            return QSP_FALSE;
        if (!qspAppendStrVal(fileStrs, qspCurActions[i].Image))
            return QSP_FALSE;
        if (!qspAppendIntVal(fileStrs, qspCurActions[i].OnPressLinesCount))
            return QSP_FALSE;
        if (qspCurActions[i].OnPressLinesCount)
        {
            if (!qspAppendIntVal(fileStrs, qspCurActions[i].OnPressCode->Flags))
                return QSP_FALSE;
            line = qspCurActions[i].OnPressCode->Lines + qspCurActions[i].OnPressStartLine;
            for (j = 0; j < qspCurActions[i].OnPressLinesCount; ++j, ++line)
            {
                if (!qspAppendStrVal(fileStrs, line->Str))
                    return QSP_FALSE;
                if (!qspAppendIntVal(fileStrs, line->LineNum))
                    return QSP_FALSE;
            }
        }
        loc = qspCurActions[i].Location;
        locName = (loc ? loc->Name : qspNullString);
        if (!qspAppendStrVal(fileStrs, locName))
            return QSP_FALSE;
        if (!qspAppendIntVal(fileStrs, qspCurActions[i].ActIndex))
            return QSP_FALSE;
        if (!qspAppendIntVal(fileStrs, qspCurActions[i].TopLineNum))
            return QSP_FALSE;
    }
    if (!qspAppendIntVal(fileStrs, qspCurObjsCount))
        return QSP_FALSE;
    for (i = 0; i < qspCurObjsCount; ++i)
    {
        if (!qspAppendStrVal(fileStrs, qspCurObjects[i].Name))
            return QSP_FALSE;
        if (!qspAppendStrVal(fileStrs, qspCurObjects[i].Image))
            return QSP_FALSE;
    }
    if (!qspAppendIntVal(fileStrs, qspCurObjsGroupsCount))
        return QSP_FALSE;
    for (i = 0; i < qspCurObjsGroupsCount; ++i)
    {
        if (!qspAppendStrVal(fileStrs, qspCurObjsGroups[i].Name))
            return QSP_FALSE;
        if (!qspAppendStrVal(fileStrs, qspCurObjsGroups[i].Desc))
            return QSP_FALSE;
        if (!qspAppendStrVal(fileStrs, qspCurObjsGroups[i].Image))
            return QSP_FALSE;
        if (!qspAppendIntVal(fileStrs, qspCurObjsGroups[i].UpdatedFields))
            return QSP_FALSE;
        if (!qspAppendIntVal(fileStrs, qspCurObjsGroups[i].ObjsCount))
            return QSP_FALSE;
    }
    /* We don't save empty variables */
    varsCount = 0;
    var = qspGlobalVars;
    for (i = QSP_SLOTSCOUNT(qspGlobalVarsCapacity); i > 0; --i, ++var)
    {
        if (var->NameIndex && qspGetVarData(var)->ValsCount)
            ++varsCount;
    }
    if (!qspAppendIntVal(fileStrs, varsCount))
        return QSP_FALSE;
    var = qspGlobalVars;
    for (i = QSP_SLOTSCOUNT(qspGlobalVarsCapacity); i > 0; --i, ++var)
    {
        if (var->NameIndex)
        {
            varData = qspGetVarData(var);
            if (varData->ValsCount)
            {
                if (!qspAppendStrVal(fileStrs, qspGetNameText(var->NameIndex)))
                    return QSP_FALSE;
                if (!qspAppendIntVal(fileStrs, varData->ValsCount))
                    return QSP_FALSE;
                for (j = 0; j < varData->ValsCount; ++j)
                {
                    if (!qspAppendVariant(fileStrs, varData->Values[j]))
                        return QSP_FALSE;
                }
                if (!qspAppendIntVal(fileStrs, varData->KeysCount))
                    return QSP_FALSE;
                for (j = 0; j < varData->KeysCount; ++j)
                {
                    if (!qspAppendIntVal(fileStrs, varData->Keys[j].Index))
                        return QSP_FALSE;
                    if (!qspAppendVariant(fileStrs, varData->Keys[j].Key))
                        return QSP_FALSE;
                }
            }
        }
    }
    return QSP_TRUE;
}

QSP_BOOL qspSaveGameStatus(void *buf, int *bufSize, QSP_BOOL isUCS)
{
    QSPBufFileStrs fileStrs;
    QSP_BIGINT msecsCount;
    int dataSize, oldLocationState;
    if (!qspMainLocsCount)
    {
        qspSetError(QSP_ERR_GAMENOTLOADED);
        *bufSize = 0;
        return QSP_FALSE;
    }
    oldLocationState = qspLocationState;
    /* Call ONGSAVE without local variables */
    qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_GAMETOBESAVED), 0, 0);
    if (qspLocationState != oldLocationState)
    {
        *bufSize = 0;
        return QSP_FALSE;
    }
    qspRefreshPlayList();
    if (qspLocationState != oldLocationState)
    {
        *bufSize = 0;
        return QSP_FALSE;
    }
    msecsCount = qspGetTime();
    if (qspLocationState != oldLocationState)
    {
        *bufSize = 0;
        return QSP_FALSE;
    }
    fileStrs = qspNewBufFileStrs(isUCS, 2048);
    if (!qspAppendGameStatus(&fileStrs, msecsCount))
    {
        *bufSize = 0;
        qspFreeBufFileStrs(&fileStrs);
        return QSP_FALSE;
    }
    dataSize = qspStrsToFileData(&fileStrs, buf, *bufSize);
    qspFreeBufFileStrs(&fileStrs);
    if (dataSize < 0)
    {
        *bufSize = 0;
        return QSP_FALSE;
    }
    if (dataSize > *bufSize)
    {
        *bufSize = dataSize;
        return QSP_FALSE;
    }
    *bufSize = dataSize;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspSkipLines(int totalLinesCount, int linesToSkip, int *index)
{
    if ((*index += linesToSkip) >= totalLinesCount) return QSP_FALSE;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspGetIntValueAndSkipLine(QSPString *strs, int totalLinesCount, int *index, int *value)
{
    QSP_BIGINT num;
    if (*index >= totalLinesCount) return QSP_FALSE;
    num = qspStrToNum(strs[*index], 0);
    *value = QSP_TOINT(num);
    if (*value != num) return QSP_FALSE;
    return qspSkipLines(totalLinesCount, 1, index);
}

INLINE QSP_BOOL qspCheckVarNameAndSkipLine(QSPString *strs, int totalLinesCount, int *index)
{
    QSPString plainName;
    if (*index >= totalLinesCount) return QSP_FALSE;
    plainName = qspPrepareVarName(strs[*index], 0);
    if (qspIsEmpty(plainName)) return QSP_FALSE;
    return qspSkipLines(totalLinesCount, 1, index);
}

INLINE QSP_BOOL qspCheckGameStatus(QSPString *rawStrs, QSPString *strs, int strsCount, QSP_BOOL toCheckCRC)
{
    QSPVariant val;
    int i, j, ind, count, groupsCount, varValuesCount, keyIndex, temp, selAction, selObject;
    ind = 4;
    if (ind >= strsCount) return QSP_FALSE;
    if (!qspStrsEqual(rawStrs[0], QSP_STATIC_STR(QSP_SAVEDGAMEID)) ||
        qspStrsCompare(rawStrs[1], QSP_STATIC_STR(QSP_GAMEMINVER)) < 0 ||
        qspStrsCompare(rawStrs[1], QSP_STATIC_STR(QSP_VER)) > 0) return QSP_FALSE;
    if (toCheckCRC)
    {
        QSP_BIGINT savedCRC = qspStrToNum(strs[2], 0);
        if (savedCRC != qspQstCRC) return QSP_FALSE;
    }
    /* qspCurSelAction */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &selAction)) return QSP_FALSE;
    /* qspCurSelObject */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &selObject)) return QSP_FALSE;
    /* view path, input, main desc, vars desc, location, windows state */
    if (!qspSkipLines(strsCount, 6, &ind)) return QSP_FALSE;
    /* qspTimerInterval */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &temp)) return QSP_FALSE;
    if (temp < 0) return QSP_FALSE;
    /* playlist files count */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &count)) return QSP_FALSE;
    if (count < 0 || count > QSP_MAXPLFILES) return QSP_FALSE;
    /* playlist files: name + volume */
    if (!qspSkipLines(strsCount, 2 * count, &ind)) return QSP_FALSE;
    /* included files count */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &count)) return QSP_FALSE;
    if (count < 0 || count > QSP_MAXINCFILES) return QSP_FALSE;
    /* included files */
    if (!qspSkipLines(strsCount, count, &ind)) return QSP_FALSE;
    /* qspCurActsCount */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &count)) return QSP_FALSE;
    if (count < 0 || count > QSP_MAXACTIONS || selAction >= count) return QSP_FALSE;
    /* actions */
    for (i = 0; i < count; ++i)
    {
        /* description + image */
        if (!qspSkipLines(strsCount, 2, &ind)) return QSP_FALSE;
        /* lines of code count */
        if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &groupsCount)) return QSP_FALSE;
        if (groupsCount < 0) return QSP_FALSE;
        if ((size_t)groupsCount > QSP_MAX_ITEMS(QSPLineOfCode))
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        if (groupsCount)
        {
            /* flags */
            if (!qspSkipLines(strsCount, 1, &ind)) return QSP_FALSE;
            /* lines */
            for (j = 0; j < groupsCount; ++j)
            {
                /* line of code */
                if (!qspSkipLines(strsCount, 1, &ind)) return QSP_FALSE;
                /* line number */
                if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &temp)) return QSP_FALSE;
                if (temp < 0) return QSP_FALSE;
            }
        }
        /* action's location + source index */
        if (!qspSkipLines(strsCount, 2, &ind)) return QSP_FALSE;
        /* action's top-level line */
        if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &temp)) return QSP_FALSE;
        if (temp < 0) return QSP_FALSE;
    }
    /* qspCurObjsCount */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &count)) return QSP_FALSE;
    if (count < 0 || count > QSP_MAXOBJECTS || selObject >= count) return QSP_FALSE;
    /* objects: name + image */
    if (!qspSkipLines(strsCount, 2 * count, &ind)) return QSP_FALSE;
    /* qspCurObjsGroupsCount */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &count)) return QSP_FALSE;
    if (count < 0 || count > QSP_MAXOBJECTS) return QSP_FALSE;
    /* object groups */
    for (i = 0; i < count; ++i)
    {
        /* name + description + image */
        if (!qspSkipLines(strsCount, 3, &ind)) return QSP_FALSE;
        /* updatedFields */
        if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &temp)) return QSP_FALSE;
        if (temp < 0) return QSP_FALSE;
        /* objects count */
        if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &temp)) return QSP_FALSE;
        if (temp < 0 || temp > QSP_MAXOBJECTS) return QSP_FALSE;
    }
    /* variables count */
    if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &count)) return QSP_FALSE;
    if (count < 0 || count > QSP_MAXGLOBALVARS) return QSP_FALSE;
    /* variables */
    for (i = 0; i < count; ++i)
    {
        /* variable's name */
        if (!qspCheckVarNameAndSkipLine(strs, strsCount, &ind)) return QSP_FALSE;
        /* values count */
        if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &varValuesCount)) return QSP_FALSE;
        if (varValuesCount < 0) return QSP_FALSE;
        if ((size_t)varValuesCount > QSP_MAX_ITEMS(QSPVariant))
        {
            qspSetError(QSP_ERR_MEMORY);
            return QSP_FALSE;
        }
        /* values */
        for (j = 0; j < varValuesCount; ++j)
        {
            /* var type + var value */
            if (!qspReadVariant(strs, strsCount, &ind, &val)) return QSP_FALSE;
            qspFreeVariant(&val);
        }
        /* keys count */
        if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &groupsCount)) return QSP_FALSE;
        if (groupsCount < 0 || groupsCount > varValuesCount) return QSP_FALSE;
        /* keys */
        keyIndex = -1;
        for (j = 0; j < groupsCount; ++j)
        {
            /* value index, the positions keep growing */
            if (!qspGetIntValueAndSkipLine(strs, strsCount, &ind, &temp)) return QSP_FALSE;
            if (temp <= keyIndex || temp >= varValuesCount) return QSP_FALSE;
            keyIndex = temp;
            /* key type + key value */
            if (!qspReadVariant(strs, strsCount, &ind, &val)) return QSP_FALSE;
            qspFreeVariant(&val);
        }
    }
    return (ind == strsCount - 1); /* the last line is always empty */
}

INLINE void qspFreeLoadedGameState(QSPLoadedGameState *state)
{
    int i;
    qspFreeString(&state->CurLocName);
    for (i = 0; i < state->ActsCount; ++i)
        qspFreeString(state->ActsLocNames + i);
}

INLINE QSP_BOOL qspLoadGameStatus(QSPString *strs, int strsCount, QSPLoadedGameState *res)
{
    QSPVarData *varData;
    QSPVarKey *varKey;
    QSPLineOfCode *lines;
    QSPVariant key;
    QSPString curLocName, actsLocNames[QSP_MAXACTIONS], lineStr;
    QSP_TINYINT codeFlags;
    int i, j, ind, varsCount, valsCount, index, actsCount;
    qspMSCount = qspStrToNum(strs[3], 0);
    qspCurSelAction = qspStrToNum(strs[4], 0);
    qspCurSelObject = qspStrToNum(strs[5], 0);
    qspViewPath = qspMoveToNewText(&strs[6]);
    qspCurInput = qspMoveToNewText(&strs[7]);
    qspCurDesc = qspStringToBufString(qspMoveToNewText(&strs[8]), 512);
    qspCurVars = qspStringToBufString(qspMoveToNewText(&strs[9]), 512);
    curLocName = qspMoveToNewText(&strs[10]);
    qspCurWindowsDisplayState = (QSP_TINYINT)qspStrToNum(strs[11], 0);
    qspTimerInterval = qspStrToNum(strs[12], 0);
    qspPLFilesCount = qspStrToNum(strs[13], 0);
    ind = 14;
    for (i = 0; i < qspPLFilesCount; ++i)
    {
        qspPLFiles[i].Name = qspMoveToNewText(&strs[ind++]);
        qspPLFiles[i].Volume = qspStrToNum(strs[ind++], 0);
    }
    qspCurIncFilesCount = qspStrToNum(strs[ind++], 0);
    for (i = 0; i < qspCurIncFilesCount; ++i)
        qspCurIncFiles[i] = qspMoveToNewText(&strs[ind++]);
    actsCount = qspStrToNum(strs[ind++], 0);
    for (i = 0; i < actsCount; ++i)
    {
        qspCurActions[i].Desc = qspMoveToNewText(&strs[ind++]);
        qspCurActions[i].Image = qspMoveToNewText(&strs[ind++]);
        valsCount = qspCurActions[i].OnPressLinesCount = qspStrToNum(strs[ind++], 0);
        if (valsCount)
        {
            codeFlags = (QSP_TINYINT)qspStrToNum(strs[ind++], 0);
            lines = (QSPLineOfCode *)malloc(valsCount * sizeof(QSPLineOfCode));
            if (!lines)
            {
                qspSetError(QSP_ERR_MEMORY);
                qspFreeString(&qspCurActions[i].Desc);
                qspFreeString(&qspCurActions[i].Image);
                while (--i >= 0)
                    qspFreeString(actsLocNames + i);
                qspFreeString(&curLocName);
                return QSP_FALSE;
            }
            for (j = 0; j < valsCount; ++j)
            {
                lineStr = qspMoveToNewText(&strs[ind++]);
                if (!qspInitLineOfCode(lines + j, lineStr, 0, codeFlags))
                {
                    qspFreeString(&lineStr);
                    qspFreePrepLines(lines, j);
                    qspFreeString(&qspCurActions[i].Desc);
                    qspFreeString(&qspCurActions[i].Image);
                    while (--i >= 0)
                        qspFreeString(actsLocNames + i);
                    qspFreeString(&curLocName);
                    return QSP_FALSE;
                }
                lines[j].LineNum = qspStrToNum(strs[ind++], 0);
            }
            if (!qspNewCodeBlock(lines, valsCount, codeFlags, &qspCurActions[i].OnPressCode))
            {
                qspFreePrepLines(lines, valsCount);
                qspFreeString(&qspCurActions[i].Desc);
                qspFreeString(&qspCurActions[i].Image);
                while (--i >= 0)
                    qspFreeString(actsLocNames + i);
                qspFreeString(&curLocName);
                return QSP_FALSE;
            }
        }
        else
            qspCurActions[i].OnPressCode = 0;
        qspCurActions[i].OnPressStartLine = 0;
        qspCurActions[i].Location = 0;
        actsLocNames[i] = qspMoveToNewText(&strs[ind++]);
        qspCurActions[i].ActIndex = qspStrToNum(strs[ind++], 0);
        qspCurActions[i].TopLineNum = qspStrToNum(strs[ind++], 0);
        ++qspCurActsCount;
    }
    qspCurObjsCount = qspStrToNum(strs[ind++], 0);
    for (i = 0; i < qspCurObjsCount; ++i)
    {
        qspCurObjects[i].Name = qspMoveToNewText(&strs[ind++]);
        qspCurObjects[i].Image = qspMoveToNewText(&strs[ind++]);
    }
    qspCurObjsGroupsCount = qspStrToNum(strs[ind++], 0);
    for (i = 0; i < qspCurObjsGroupsCount; ++i)
    {
        qspCurObjsGroups[i].Name = qspMoveToNewText(&strs[ind++]);
        qspCurObjsGroups[i].Desc = qspMoveToNewText(&strs[ind++]);
        qspCurObjsGroups[i].Image = qspMoveToNewText(&strs[ind++]);
        qspCurObjsGroups[i].UpdatedFields = (QSP_TINYINT)qspStrToNum(strs[ind++], 0);
        qspCurObjsGroups[i].ObjsCount = qspStrToNum(strs[ind++], 0);
    }
    varsCount = qspStrToNum(strs[ind++], 0);
    for (i = 0; i < varsCount; ++i)
    {
        varData = qspAddGlobalVarByName(strs[ind++]);
        if (!varData)
        {
            while (--actsCount >= 0)
                qspFreeString(actsLocNames + actsCount);
            qspFreeString(&curLocName);
            return QSP_FALSE;
        }
        qspEmptyVarData(varData); /* make sure the variable is empty */
        valsCount = qspStrToNum(strs[ind++], 0);
        if (valsCount)
        {
            varData->Values = (QSPVariant *)malloc(valsCount * sizeof(QSPVariant));
            if (!varData->Values)
            {
                qspSetError(QSP_ERR_MEMORY);
                while (--actsCount >= 0)
                    qspFreeString(actsLocNames + actsCount);
                qspFreeString(&curLocName);
                return QSP_FALSE;
            }
            varData->ValsCapacity = valsCount;
            for (j = 0; j < valsCount; ++j)
            {
                if (!qspReadVariant(strs, strsCount, &ind, varData->Values + j))
                {
                    while (--actsCount >= 0)
                        qspFreeString(actsLocNames + actsCount);
                    qspFreeString(&curLocName);
                    return QSP_FALSE;
                }
                ++varData->ValsCount;
            }
        }
        valsCount = qspStrToNum(strs[ind++], 0);
        for (j = 0; j < valsCount; ++j)
        {
            index = qspStrToNum(strs[ind++], 0);
            if (!qspReadVariant(strs, strsCount, &ind, &key))
            {
                while (--actsCount >= 0)
                    qspFreeString(actsLocNames + actsCount);
                qspFreeString(&curLocName);
                return QSP_FALSE;
            }
            if (QSP_ISDEF(key.Type)) /* an undefined key means no key */
            {
                varKey = qspAddVarKey(varData, qspGetVariantKeyHash(&key), index);
                if (!varKey)
                {
                    qspFreeVariant(&key);
                    while (--actsCount >= 0)
                        qspFreeString(actsLocNames + actsCount);
                    qspFreeString(&curLocName);
                    return QSP_FALSE;
                }
                varKey->Key = key;
            }
        }
    }
    res->CurLocName = curLocName;
    for (i = 0; i < actsCount; ++i)
        res->ActsLocNames[i] = actsLocNames[i];
    res->ActsCount = actsCount;
    return QSP_TRUE;
}

QSP_BOOL qspOpenGameStatus(void *data, int dataSize)
{
    QSP_BIGINT isDebug;
    QSPLocation *loc;
    QSPLoadedGameState state;
    QSPFileStrs fileStrs;
    int i, oldLocationState;
    if (!qspMainLocsCount)
    {
        qspSetError(QSP_ERR_GAMENOTLOADED);
        return QSP_FALSE;
    }
    if (!qspGetVarNumValue(QSP_STATIC_STR(QSP_VAR_DEBUG), 0, &isDebug))
        return QSP_FALSE;
    if (!qspStrsFromFileData(data, dataSize, &fileStrs))
        return QSP_FALSE;
    if (!qspCheckGameStatus(fileStrs.RawStrs, fileStrs.Strs, fileStrs.StrsCount, QSP_ISFALSE(isDebug)))
    {
        qspSetError(QSP_ERR_CANTLOADFILE);
        qspFreeFileStrs(&fileStrs);
        return QSP_FALSE;
    }
    ++qspLocationState;
    ++qspFullRefreshCount;
    qspMemClear(QSP_FALSE);
    qspUpdateLocation(&qspCurLoc, 0);
    if (!qspLoadGameStatus(fileStrs.Strs, fileStrs.StrsCount, &state))
    {
        qspFreeFileStrs(&fileStrs);
        qspMemClear(QSP_FALSE);
        return QSP_FALSE;
    }
    qspFreeFileStrs(&fileStrs);
    qspCurWindowsChangedState = QSP_WIN_ALL;
    oldLocationState = qspLocationState;
    /* Restore included files first, the current location & the actions can belong to them */
    qspRestoreCurrentIncFiles();
    if (qspLocationState != oldLocationState)
    {
        qspFreeLoadedGameState(&state);
        return QSP_FALSE;
    }
    if (!qspGetLocByName(state.CurLocName, &loc))
    {
        qspFreeLoadedGameState(&state);
        return QSP_FALSE;
    }
    qspUpdateLocation(&qspCurLoc, loc);
    for (i = 0; i < state.ActsCount; ++i)
    {
        if (i < qspCurActsCount)
        {
            if (!qspGetLocByName(state.ActsLocNames[i], &loc))
            {
                qspFreeLoadedGameState(&state);
                return QSP_FALSE;
            }
            qspUpdateLocation(&qspCurActions[i].Location, loc);
        }
    }
    qspFreeLoadedGameState(&state);
    /* Execute callbacks to update the current state */
    qspResetTime(qspMSCount);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    qspCallSetTimer(qspTimerInterval);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    qspCallSetInputStrText(qspCurInput);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    qspCallShowPicture(qspViewPath);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    qspPlayPLFiles();
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    qspCallShowWindow(qspGetDisabledWindows(), QSP_FALSE);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    qspCallShowWindow(qspGetEnabledWindows(), QSP_TRUE);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    /* Extra initialization of the game state */
    qspCallInitGame(QSP_FALSE);
    if (qspLocationState != oldLocationState) return QSP_FALSE;
    /* Call ONGLOAD with restored global variables */
    qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_GAMELOADED), 0, 0);
    return QSP_TRUE;
}

void qspStatementOpenQst(QSPVariant *args, QSP_TINYINT QSP_UNUSED(count), QSP_TINYINT extArg)
{
    switch (extArg)
    {
    case QSP_STAT_OPENQST:
        if (qspIsAnyString(QSP_STR(args[0])))
        {
            int oldLocationState = qspLocationState;
            qspCallOpenGame(QSP_STR(args[0]));
            if (qspLocationState != oldLocationState) return;
            qspRestartGame(QSP_FALSE);
        }
        break;
    case QSP_STAT_INCLIB:
        qspIncludeGameFile(QSP_STR(args[0]));
        break;
    }
}

void qspStatementFreeLib(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    if (!qspCurIncFilesCount) return;
    if (count)
    {
        if (qspIsAnyString(QSP_STR(args[0])))
        {
            qspRemoveIncFile(QSP_STR(args[0]));
            qspCallRemoveGame(QSP_STR(args[0])); /* call the host anyway */
        }
    }
    else
    {
        qspClearAllIncludes(QSP_FALSE);
        qspCallRemoveGame(qspNullString);
    }
}

void qspStatementOpenGame(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    if (count && qspIsAnyString(QSP_STR(args[0])))
        qspCallOpenGameStatus(QSP_STR(args[0]));
    else
        qspCallOpenGameStatus(qspNullString);
}

void qspStatementSaveGame(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    if (count && qspIsAnyString(QSP_STR(args[0])))
        qspCallSaveGameStatus(QSP_STR(args[0]));
    else
        qspCallSaveGameStatus(qspNullString);
}
