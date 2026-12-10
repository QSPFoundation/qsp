/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "../../declarations.h"

#ifdef _JAVA_BINDING

#include "../../callbacks.h"
#include "../../actions.h"
#include "../../common.h"
#include "../../errors.h"
#include "../../locations.h"
#include "../../objects.h"
#include "../../text.h"

static int qspOldFullRefreshCount = 0;

INLINE JNIEnv *qspGetJniEnv()
{
    JNIEnv *javaEnv;
    /* Callbacks should be called on the JVM threads only */
    (*qspJvm)->GetEnv(qspJvm, (void **)&javaEnv, JNI_VERSION_1_6);
    return javaEnv;
}

void qspInitCallbacks(void)
{
    int i;
    qspIsInCallback = QSP_FALSE;
    qspRequestedIncFile = qspNullString;
    qspOldFullRefreshCount = 0;
    for (i = 0; i < QSP_CALL_DUMMY; ++i)
        qspCallbacks[i] = 0;
}

void qspSetCallback(int type, QSP_CALLBACK func)
{
    qspCallbacks[type] = func;
}

void qspCallDebug(QSPString str)
{
    static QSP_BOOL isInDebugger = QSP_FALSE;

    /* Jump into the debugger */
    if (qspCallbacks[QSP_CALL_DEBUG] && !isInDebugger)
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniStr = qspToJavaString(javaEnv, str);
        if (!jniStr) return;

        qspPrepareCallback(&state, QSP_FALSE);

        isInDebugger = QSP_TRUE;
        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_DEBUG], jniStr);
        isInDebugger = QSP_FALSE;
        (*javaEnv)->DeleteLocalRef(javaEnv, jniStr);

        qspFinalizeCallback(&state, QSP_TRUE);
    }
}

void qspCallSetTimer(int msecs)
{
    /* Set timer interval */
    if (qspCallbacks[QSP_CALL_SETTIMER])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();

        qspPrepareCallback(&state, QSP_FALSE);
        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SETTIMER], msecs);
        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallRefreshInt(QSP_BOOL isForced)
{
    /* Refresh UI to show the latest state */
    if (qspCallbacks[QSP_CALL_REFRESHINT])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();

        qspPrepareCallback(&state, QSP_FALSE);
        if (qspFullRefreshCount != qspOldFullRefreshCount)
        {
            qspOldFullRefreshCount = qspFullRefreshCount;
            (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_REFRESHINT], isForced, JNI_TRUE);
        }
        else
            (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_REFRESHINT], isForced, JNI_FALSE);
        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallSetInputStrText(QSPString text)
{
    /* Set value of the text input control */
    if (qspCallbacks[QSP_CALL_SETINPUTSTRTEXT])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniText = qspToJavaString(javaEnv, text);
        if (!jniText) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SETINPUTSTRTEXT], jniText);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniText);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallSystem(QSPString cmd)
{
    /* Execute system call */
    if (qspCallbacks[QSP_CALL_SYSTEM])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniCmd = qspToJavaString(javaEnv, cmd);
        if (!jniCmd) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SYSTEM], jniCmd);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniCmd);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallOpenGame(QSPString file)
{
    /* Open game file */
    if (qspCallbacks[QSP_CALL_OPENGAME])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_OPENGAME], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallIncludeGame(QSPString file)
{
    /* Include game file */
    if (qspCallbacks[QSP_CALL_INCLUDEGAME])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);
        qspRequestedIncFile = file;

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_INCLUDEGAME], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallRemoveGame(QSPString file)
{
    /* Remove included game file */
    if (qspCallbacks[QSP_CALL_REMOVEGAME])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_REMOVEGAME], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallInitGame(QSP_BOOL isNewGame)
{
    /* Init game state */
    if (qspCallbacks[QSP_CALL_INITGAME])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();

        qspPrepareCallback(&state, QSP_FALSE);
        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_INITGAME], isNewGame);
        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallOpenGameStatus(QSPString file)
{
    /* Open game state (showing the dialog to choose a file) */
    if (qspCallbacks[QSP_CALL_OPENGAMESTATUS])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_OPENGAMESTATUS], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallSaveGameStatus(QSPString file)
{
    /* Save game state (showing the dialog to choose a file) */
    if (qspCallbacks[QSP_CALL_SAVEGAMESTATUS])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SAVEGAMESTATUS], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallShowMessage(QSPString text)
{
    /* Show a message */
    if (qspCallbacks[QSP_CALL_SHOWMSGSTR])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniText = qspToJavaString(javaEnv, text);
        if (!jniText) return;

        qspPrepareCallback(&state, QSP_TRUE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SHOWMSGSTR], jniText);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniText);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

int qspCallShowMenu(QSPListItem *items, int count)
{
    /* Show a menu */
    if (qspCallbacks[QSP_CALL_SHOWMENU])
    {
        QSPCallState state;
        int i, index;
        jobject jniItem;
        jobjectArray jniMenuArray;
        JNIEnv *javaEnv = qspGetJniEnv();

        /* Allocate an array */
        jniMenuArray = (*javaEnv)->NewObjectArray(javaEnv, count, qspListItemClass, 0);
        if (!jniMenuArray)
        {
            qspSetError(QSP_ERR_MEMORY);
            return -1;
        }
        for (i = 0; i < count; ++i)
        {
            jniItem = qspToJavaListItem(javaEnv, items[i].Name, items[i].Image);
            if (!jniItem)
            {
                (*javaEnv)->DeleteLocalRef(javaEnv, jniMenuArray);
                return -1;
            }
            (*javaEnv)->SetObjectArrayElement(javaEnv, jniMenuArray, i, jniItem);
            (*javaEnv)->DeleteLocalRef(javaEnv, jniItem);
        }

        qspPrepareCallback(&state, QSP_TRUE);

        /* Process user input */
        index = (*javaEnv)->CallIntMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SHOWMENU], jniMenuArray);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniMenuArray);

        qspFinalizeCallback(&state, QSP_FALSE);
        return index;
    }
    return -1;
}

void qspCallShowPicture(QSPString file)
{
    /* Show an image */
    if (qspCallbacks[QSP_CALL_SHOWIMAGE])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SHOWIMAGE], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallShowWindow(int type, QSP_BOOL toShow)
{
    /* Show (hide) a region of the UI */
    if (qspCallbacks[QSP_CALL_SHOWWINDOW])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();

        qspPrepareCallback(&state, QSP_FALSE);
        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SHOWWINDOW], type, toShow);
        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallPlayFile(QSPString file, int volume)
{
    /* Start playing a music file */
    if (qspCallbacks[QSP_CALL_PLAYFILE])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_PLAYFILE], jniFile, volume);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

QSP_BOOL qspCallIsPlayingFile(QSPString file)
{
    /* Check whether a file is still playing */
    if (qspCallbacks[QSP_CALL_ISPLAYINGFILE])
    {
        QSPCallState state;
        QSP_BOOL isPlaying;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return QSP_FALSE;

        qspPrepareCallback(&state, QSP_FALSE);

        isPlaying = (QSP_BOOL)(*javaEnv)->CallBooleanMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_ISPLAYINGFILE], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
        return isPlaying;
    }
    return QSP_FALSE;
}

void qspCallCloseFile(QSPString file)
{
    /* Stop playing a file */
    if (qspCallbacks[QSP_CALL_CLOSEFILE])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniFile = qspToJavaString(javaEnv, file);
        if (!jniFile) return;

        qspPrepareCallback(&state, QSP_FALSE);

        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_CLOSEFILE], jniFile);
        (*javaEnv)->DeleteLocalRef(javaEnv, jniFile);

        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

void qspCallSleep(int msecs)
{
    /* Wait for the specified number of milliseconds */
    if (qspCallbacks[QSP_CALL_SLEEP])
    {
        QSPCallState state;
        JNIEnv *javaEnv = qspGetJniEnv();

        qspPrepareCallback(&state, QSP_TRUE);
        (*javaEnv)->CallVoidMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_SLEEP], msecs);
        qspFinalizeCallback(&state, QSP_FALSE);
    }
}

int qspCallGetMSCount(void)
{
    /* Get the number of milliseconds since the last call of this function */
    if (qspCallbacks[QSP_CALL_GETMSCOUNT])
    {
        QSPCallState state;
        int count;
        JNIEnv *javaEnv = qspGetJniEnv();

        qspPrepareCallback(&state, QSP_FALSE);
        count = (*javaEnv)->CallIntMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_GETMSCOUNT]);
        qspFinalizeCallback(&state, QSP_FALSE);
        return count;
    }
    return 0;
}

QSPString qspCallInputBox(QSPString text)
{
    /* Get input from the user */
    if (qspCallbacks[QSP_CALL_INPUTBOX])
    {
        QSPCallState state;
        QSPString res;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniRes, jniText = qspToJavaString(javaEnv, text);
        if (!jniText) return qspNullString;

        qspPrepareCallback(&state, QSP_TRUE);

        jniRes = (*javaEnv)->CallObjectMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_INPUTBOX], jniText);

        (*javaEnv)->DeleteLocalRef(javaEnv, jniText);

        if (!qspFinalizeCallback(&state, QSP_FALSE))
        {
            (*javaEnv)->DeleteLocalRef(javaEnv, jniRes);
            return qspNullString;
        }
        if (!qspFromJavaString(javaEnv, jniRes, &res))
        {
            (*javaEnv)->DeleteLocalRef(javaEnv, jniRes);
            return qspNullString;
        }
        (*javaEnv)->DeleteLocalRef(javaEnv, jniRes);
        return res;
    }
    return qspNullString;
}

QSPString qspCallVersion(QSPString param)
{
    /* Get info from the player */
    if (qspCallbacks[QSP_CALL_VERSION])
    {
        QSPCallState state;
        QSPString res;
        JNIEnv *javaEnv = qspGetJniEnv();
        jstring jniRes, jniParam = qspToJavaString(javaEnv, param);
        if (!jniParam) return qspNullString;

        qspPrepareCallback(&state, QSP_FALSE);

        jniRes = (*javaEnv)->CallObjectMethod(javaEnv, qspApiObject, qspCallbacks[QSP_CALL_VERSION], jniParam);

        (*javaEnv)->DeleteLocalRef(javaEnv, jniParam);

        if (!qspFinalizeCallback(&state, QSP_FALSE))
        {
            (*javaEnv)->DeleteLocalRef(javaEnv, jniRes);
            return qspNullString;
        }
        if (!qspFromJavaString(javaEnv, jniRes, &res))
        {
            (*javaEnv)->DeleteLocalRef(javaEnv, jniRes);
            return qspNullString;
        }
        (*javaEnv)->DeleteLocalRef(javaEnv, jniRes);
        return res;
    }
    return qspNullString;
}

#endif
