#include "../../declarations.h"

#ifdef _JAVA_BINDING

#include "../../errors.h"
#include "../../game.h"

QSP_BOOL qspOpenQuestFromFILE(FILE *f)
{
    QSP_BOOL res;
    void *buf;
    int fileSize;
    fseek(f, 0, SEEK_END);
    fileSize = ftell(f);
    if (fileSize <= 0)
    {
        qspSetError(QSP_ERR_CANTLOADFILE);
        return QSP_FALSE;
    }
    buf = malloc(fileSize);
    if (!buf)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    fseek(f, 0, SEEK_SET);
    fread(buf, 1, fileSize, f);
    res = qspOpenGame(buf, fileSize);
    free(buf);
    return res;
}

QSP_BOOL qspIncludeQuestFromFILE(QSPString file, FILE *f)
{
    QSP_BOOL res;
    void *buf;
    int fileSize;
    fseek(f, 0, SEEK_END);
    fileSize = ftell(f);
    if (fileSize <= 0)
    {
        qspSetError(QSP_ERR_CANTLOADFILE);
        return QSP_FALSE;
    }
    buf = malloc(fileSize);
    if (!buf)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    fseek(f, 0, SEEK_SET);
    fread(buf, 1, fileSize, f);
    res = qspIncludeGame(file, buf, fileSize);
    free(buf);
    return res;
}

QSP_BOOL qspOpenGameStatusFromFILE(FILE *f)
{
    QSP_BOOL res;
    void *buf;
    int fileSize;
    fseek(f, 0, SEEK_END);
    fileSize = ftell(f);
    if (fileSize <= 0)
    {
        qspSetError(QSP_ERR_CANTLOADFILE);
        return QSP_FALSE;
    }
    buf = malloc(fileSize);
    if (!buf)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    fseek(f, 0, SEEK_SET);
    fread(buf, 1, fileSize, f);
    res = qspOpenGameStatus(buf, fileSize);
    free(buf);
    return res;
}

QSP_BOOL qspSaveGameStatusToFILE(FILE *f)
{
    size_t newBufSize;
    int dataBufSize = 64 * 1024;
    void *newBuf, *dataBuf = malloc(dataBufSize);
    if (!dataBuf)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    while (1)
    {
        if (qspSaveGameStatus(dataBuf, &dataBufSize, QSP_TRUE))
            break;
        if (!dataBufSize)
        {
            free(dataBuf);
            return QSP_FALSE;
        }
        newBufSize = (size_t)dataBufSize + QSP_SAVEDGAMEDATAEXTRASPACE;
        if (newBufSize > QSP_MAX_ITEMS(unsigned char))
        {
            qspSetError(QSP_ERR_MEMORY);
            free(dataBuf);
            return QSP_FALSE;
        }
        if (!(newBuf = realloc(dataBuf, newBufSize)))
        {
            qspSetError(QSP_ERR_MEMORY);
            free(dataBuf);
            return QSP_FALSE;
        }
        dataBuf = newBuf;
        dataBufSize = (int)newBufSize;
    }
    fwrite(dataBuf, 1, dataBufSize, f);
    free(dataBuf);
    return QSP_TRUE;
}

#endif
