/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "../../declarations.h"

#ifdef _JAVA_BINDING

#include "../../actions.h"
#include "../../callbacks.h"
#include "../../common.h"
#include "../../errors.h"
#include "../../game.h"
#include "../../locations.h"
#include "../../mathops.h"
#include "../../menu.h"
#include "../../names.h"
#include "../../objects.h"
#include "../../statements.h"
#include "../../text.h"
#include "../../time.h"
#include "../../tuples.h"
#include "../../variables.h"
#include "../../variant.h"

JavaVM *qspJvm;
jclass qspApiClass;
jobject qspApiObject;

jclass qspListItemClass;
jclass qspObjectItemClass;
jfieldID qspListItemNameField;
jfieldID qspListItemImageField;
jfieldID qspObjectItemNameField;
jfieldID qspObjectItemTitleField;
jfieldID qspObjectItemImageField;
jclass qspStringClass;
jclass qspVariantClass;
jclass qspVarItemClass;
jfieldID qspVariantTypeField;
jfieldID qspVariantNumField;
jfieldID qspVariantStrField;
jfieldID qspVariantTupleField;
jfieldID qspVariantNamesField;
jfieldID qspVarItemValueField;
jfieldID qspVarItemKeyField;
jclass qspExecutionStateClass;
jclass qspErrorInfoClass;

jstring qspToJavaString(JNIEnv *env, QSPString str)
{
    jstring res = (*env)->NewString(env, (jchar *)str.Str, qspStrLen(str));
    if (!res)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    return res;
}

QSP_BOOL qspFromJavaString(JNIEnv *env, jstring str, QSPString *res)
{
    jsize length;
    QSP_CHAR *chars;
    if (!str)
    {
        *res = qspNullString;
        return QSP_TRUE;
    }
    length = (*env)->GetStringLength(env, str);
    if (!length)
    {
        *res = qspNullString;
        return QSP_TRUE;
    }
    chars = (QSP_CHAR *)malloc(length * sizeof(QSP_CHAR));
    if (!chars)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    (*env)->GetStringRegion(env, str, 0, length, (jchar *)chars);
    *res = qspStringFromLen(chars, length);
    return QSP_TRUE;
}

INLINE QSP_BIGINT qspFromJavaNum(jlong num)
{
    if (num > (jlong)QSP_MAX_BIGINT)
        return (QSP_BIGINT)QSP_MAX_BIGINT;
    if (num < (jlong)QSP_MIN_BIGINT)
        return QSP_MIN_BIGINT;
    return (QSP_BIGINT)num;
}

INLINE QSP_BOOL qspSetJavaStringField(JNIEnv *env, jobject obj, jfieldID field, QSPString str)
{
    jstring jniStr = qspToJavaString(env, str);
    if (!jniStr) return QSP_FALSE;
    (*env)->SetObjectField(env, obj, field, jniStr);
    (*env)->DeleteLocalRef(env, jniStr);
    return QSP_TRUE;
}

jobject qspToJavaListItem(JNIEnv *env, QSPString name, QSPString image)
{
    jobject jniListItem = (*env)->AllocObject(env, qspListItemClass);
    if (!jniListItem)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    if (!qspSetJavaStringField(env, jniListItem, qspListItemNameField, name))
    {
        (*env)->DeleteLocalRef(env, jniListItem);
        return 0;
    }
    if (!qspSetJavaStringField(env, jniListItem, qspListItemImageField, image))
    {
        (*env)->DeleteLocalRef(env, jniListItem);
        return 0;
    }
    return jniListItem;
}

jobject qspToJavaObjectItem(JNIEnv *env, QSPString name, QSPString title, QSPString image)
{
    jobject jniListItem = (*env)->AllocObject(env, qspObjectItemClass);
    if (!jniListItem)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    if (!qspSetJavaStringField(env, jniListItem, qspObjectItemNameField, name))
    {
        (*env)->DeleteLocalRef(env, jniListItem);
        return 0;
    }
    if (!qspSetJavaStringField(env, jniListItem, qspObjectItemTitleField, title))
    {
        (*env)->DeleteLocalRef(env, jniListItem);
        return 0;
    }
    if (!qspSetJavaStringField(env, jniListItem, qspObjectItemImageField, image))
    {
        (*env)->DeleteLocalRef(env, jniListItem);
        return 0;
    }
    return jniListItem;
}

jobject qspToJavaVariant(JNIEnv *env, QSPVariant *value)
{
    jobject jniVariant = (*env)->AllocObject(env, qspVariantClass);
    if (!jniVariant)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    (*env)->SetIntField(env, jniVariant, qspVariantTypeField, value->Type);
    switch (QSP_BASETYPE(value->Type))
    {
    case QSP_TYPE_TUPLE:
        {
            int i;
            jobject jniItem;
            QSPTuple tuple = QSP_PTUPLE(value);
            jobjectArray jniItems = (*env)->NewObjectArray(env, tuple.FieldsCount, qspVariantClass, 0);
            if (!jniItems)
            {
                qspSetError(QSP_ERR_MEMORY);
                (*env)->DeleteLocalRef(env, jniVariant);
                return 0;
            }
            for (i = 0; i < tuple.FieldsCount; ++i)
            {
                jniItem = qspToJavaVariant(env, &tuple.Fields[i].Value);
                if (!jniItem)
                {
                    (*env)->DeleteLocalRef(env, jniItems);
                    (*env)->DeleteLocalRef(env, jniVariant);
                    return 0;
                }
                (*env)->SetObjectArrayElement(env, jniItems, i, jniItem);
                (*env)->DeleteLocalRef(env, jniItem);
            }
            (*env)->SetObjectField(env, jniVariant, qspVariantTupleField, jniItems);
            (*env)->DeleteLocalRef(env, jniItems);
            if (qspTupleHasNames(tuple))
            {
                jstring jniName;
                jobjectArray jniNames = (*env)->NewObjectArray(env, tuple.FieldsCount, qspStringClass, 0);
                if (!jniNames)
                {
                    qspSetError(QSP_ERR_MEMORY);
                    (*env)->DeleteLocalRef(env, jniVariant);
                    return 0;
                }
                for (i = 0; i < tuple.FieldsCount; ++i)
                {
                    if (tuple.Fields[i].NameIndex > 0)
                    {
                        jniName = qspToJavaString(env, qspGetNameText(tuple.Fields[i].NameIndex));
                        if (!jniName)
                        {
                            (*env)->DeleteLocalRef(env, jniNames);
                            (*env)->DeleteLocalRef(env, jniVariant);
                            return 0;
                        }
                        (*env)->SetObjectArrayElement(env, jniNames, i, jniName);
                        (*env)->DeleteLocalRef(env, jniName);
                    }
                }
                (*env)->SetObjectField(env, jniVariant, qspVariantNamesField, jniNames);
                (*env)->DeleteLocalRef(env, jniNames);
            }
            break;
        }
    case QSP_TYPE_NUM:
        (*env)->SetLongField(env, jniVariant, qspVariantNumField, QSP_PNUM(value));
        break;
    case QSP_TYPE_STR:
        if (!qspSetJavaStringField(env, jniVariant, qspVariantStrField, QSP_PSTR(value)))
        {
            (*env)->DeleteLocalRef(env, jniVariant);
            return 0;
        }
        break;
    }
    return jniVariant;
}

INLINE QSP_BOOL qspFromJavaTuple(JNIEnv *env, jobject variant, QSPTuple *res)
{
    int i, count;
    jobject jniItem;
    jobjectArray jniNames;
    QSPTuple tuple;
    QSPField *field;
    jobjectArray jniItems = (jobjectArray)(*env)->GetObjectField(env, variant, qspVariantTupleField);
    if (!jniItems)
    {
        *res = qspNullTuple;
        return QSP_TRUE;
    }
    count = (*env)->GetArrayLength(env, jniItems);
    if (!qspNewTuple(count, &tuple))
    {
        (*env)->DeleteLocalRef(env, jniItems);
        return QSP_FALSE;
    }
    for (i = 0, field = tuple.Fields; i < count; ++i, ++field)
    {
        field->NameIndex = 0;
        jniItem = (*env)->GetObjectArrayElement(env, jniItems, i);
        if (jniItem)
        {
            if (!qspFromJavaVariant(env, jniItem, &field->Value))
            {
                qspFreeTupleFields(tuple.Fields, i);
                free(tuple.Fields);
                (*env)->DeleteLocalRef(env, jniItem);
                (*env)->DeleteLocalRef(env, jniItems);
                return QSP_FALSE;
            }
            (*env)->DeleteLocalRef(env, jniItem);
        }
        else
            qspInitVariant(&field->Value, QSP_TYPE_UNDEF);
    }
    (*env)->DeleteLocalRef(env, jniItems);
    jniNames = (jobjectArray)(*env)->GetObjectField(env, variant, qspVariantNamesField);
    if (jniNames)
    {
        QSPString name;
        jstring jniName;
        count = (*env)->GetArrayLength(env, jniNames);
        if (count > tuple.FieldsCount) count = tuple.FieldsCount;
        for (i = 0; i < count; ++i)
        {
            jniName = (jstring)(*env)->GetObjectArrayElement(env, jniNames, i);
            if (!qspFromJavaString(env, jniName, &name))
            {
                (*env)->DeleteLocalRef(env, jniName);
                (*env)->DeleteLocalRef(env, jniNames);
                qspFreeTuple(&tuple);
                return QSP_FALSE;
            }
            if (!qspGetNameIndex(name, QSP_FALSE, &tuple.Fields[i].NameIndex))
            {
                qspFreeString(&name);
                (*env)->DeleteLocalRef(env, jniName);
                (*env)->DeleteLocalRef(env, jniNames);
                qspFreeTuple(&tuple);
                return QSP_FALSE;
            }
            qspFreeString(&name);
            (*env)->DeleteLocalRef(env, jniName);
        }
        (*env)->DeleteLocalRef(env, jniNames);
    }
    *res = tuple;
    return QSP_TRUE;
}

QSP_BOOL qspFromJavaVariant(JNIEnv *env, jobject variant, QSPVariant *res)
{
    QSPVariant value;
    jint type = (variant ? (*env)->GetIntField(env, variant, qspVariantTypeField) : QSP_TYPE_UNDEF);
    if (QSP_ISVALUE(type))
        qspInitVariant(&value, (QSP_TINYINT)type);
    else
        qspInitVariant(&value, QSP_TYPE_UNDEF);

    switch (QSP_BASETYPE(value.Type))
    {
    case QSP_TYPE_TUPLE:
        if (!qspFromJavaTuple(env, variant, &QSP_TUPLE(value)))
            return QSP_FALSE;
        break;
    case QSP_TYPE_NUM:
        QSP_NUM(value) = qspFromJavaNum((*env)->GetLongField(env, variant, qspVariantNumField));
        break;
    case QSP_TYPE_STR:
        {
            jstring jniStr = (jstring)(*env)->GetObjectField(env, variant, qspVariantStrField);
            if (jniStr)
            {
                if (!qspFromJavaString(env, jniStr, &QSP_STR(value)))
                {
                    (*env)->DeleteLocalRef(env, jniStr);
                    return QSP_FALSE;
                }
                (*env)->DeleteLocalRef(env, jniStr);
            }
            break;
        }
    }
    *res = value;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspSetJavaVariantField(JNIEnv *env, jobject obj, jfieldID field, QSPVariant *value)
{
    jobject jniVariant = qspToJavaVariant(env, value);
    if (!jniVariant) return QSP_FALSE;
    (*env)->SetObjectField(env, obj, field, jniVariant);
    (*env)->DeleteLocalRef(env, jniVariant);
    return QSP_TRUE;
}

jobject qspToJavaVarItem(JNIEnv *env, QSPVariant *value, QSPVariant *key)
{
    jobject jniVarItem = (*env)->AllocObject(env, qspVarItemClass);
    if (!jniVarItem)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    if (!qspSetJavaVariantField(env, jniVarItem, qspVarItemValueField, value))
    {
        (*env)->DeleteLocalRef(env, jniVarItem);
        return 0;
    }
    if (!qspSetJavaVariantField(env, jniVarItem, qspVarItemKeyField, key))
    {
        (*env)->DeleteLocalRef(env, jniVarItem);
        return 0;
    }
    return jniVarItem;
}

INLINE void qspReleaseJavaReferences(JNIEnv *env)
{
    (*env)->DeleteGlobalRef(env, qspApiObject);
    (*env)->DeleteGlobalRef(env, qspApiClass);
    (*env)->DeleteGlobalRef(env, qspListItemClass);
    (*env)->DeleteGlobalRef(env, qspObjectItemClass);
    (*env)->DeleteGlobalRef(env, qspStringClass);
    (*env)->DeleteGlobalRef(env, qspVariantClass);
    (*env)->DeleteGlobalRef(env, qspVarItemClass);
    (*env)->DeleteGlobalRef(env, qspExecutionStateClass);
    (*env)->DeleteGlobalRef(env, qspErrorInfoClass);
}

/* ------------------------------------------------------------ */
/* Debugger */

/* Enable the debugger */
JNIEXPORT void JNICALL Java_com_libqsp_jni_QSPLib_enableDebugMode(JNIEnv *env, jobject api, jboolean isDebug)
{
    qspIsDebug = (QSP_BOOL)isDebug;
}
/* Get current execution state */
JNIEXPORT jobject JNICALL Java_com_libqsp_jni_QSPLib_getCurrentState(JNIEnv *env, jobject api)
{
    jfieldID fieldId;
    QSPString locName;
    jobject jniExecutionState = (*env)->AllocObject(env, qspExecutionStateClass);
    if (!jniExecutionState)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }

    locName = (qspRunLoc ? qspRunLoc->Name : qspNullString);

    fieldId = (*env)->GetFieldID(env, qspExecutionStateClass , "loc", "Ljava/lang/String;");
    if (!qspSetJavaStringField(env, jniExecutionState, fieldId, locName))
    {
        (*env)->DeleteLocalRef(env, jniExecutionState);
        return 0;
    }

    fieldId = (*env)->GetFieldID(env, qspExecutionStateClass , "actIndex", "I");
    (*env)->SetIntField(env, jniExecutionState, fieldId, qspRunActIndex);

    fieldId = (*env)->GetFieldID(env, qspExecutionStateClass , "lineNum", "I");
    (*env)->SetIntField(env, jniExecutionState, fieldId, qspGetTopLineNum());

    fieldId = (*env)->GetFieldID(env, qspExecutionStateClass , "intLineNum", "I");
    (*env)->SetIntField(env, jniExecutionState, fieldId, qspGetIntLineNum());

    return jniExecutionState;
}
/* ------------------------------------------------------------ */
/* Version details */

/* Get version of the libqsp */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getVersion(JNIEnv *env, jobject api)
{
    return qspToJavaString(env, QSP_STATIC_STR(QSP_VER));
}
/* Get build datetime of the libqsp */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getCompiledDateTime(JNIEnv *env, jobject api)
{
    return qspToJavaString(env, QSP_STATIC_STR(QSP_FMT(__DATE__) QSP_FMT(", ") QSP_FMT(__TIME__)));
}
/* ------------------------------------------------------------ */
/* Get name of the current location */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getCurrentLocation(JNIEnv *env, jobject api)
{
    return qspToJavaString(env, (qspCurLoc ? qspCurLoc->Name : qspNullString));
}
/* ------------------------------------------------------------ */
/* Main description */

/* Get text of the main description */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getMainDesc(JNIEnv *env, jobject api)
{
    return qspToJavaString(env, qspBufStringToString(qspCurDesc));
}
/* ------------------------------------------------------------ */
/* Additional description */

/* Get text of the additional description */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getVarsDesc(JNIEnv *env, jobject api)
{
    return qspToJavaString(env, qspBufStringToString(qspCurVars));
}
/* ------------------------------------------------------------ */
/* Synchronize the value of the text input control */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_setInputStrText(JNIEnv *env, jobject api, jstring val)
{
    QSP_BOOL res;
    QSPString str;
    if (!qspFromJavaString(env, val, &str))
        return QSP_FALSE;
    res = qspUpdateText(&qspCurInput, str);
    qspFreeString(&str);
    return res;
}
/* ------------------------------------------------------------ */
/* Actions */

/* Get current actions */
JNIEXPORT jobjectArray JNICALL Java_com_libqsp_jni_QSPLib_getActions(JNIEnv *env, jobject api)
{
    int i;
    jobject item;
    jobjectArray res = (*env)->NewObjectArray(env, qspCurActsCount, qspListItemClass, 0);
    if (!res)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    for (i = 0; i < qspCurActsCount; ++i)
    {
        item = qspToJavaListItem(env, qspCurActions[i].Desc, qspCurActions[i].Image);
        if (!item)
        {
            (*env)->DeleteLocalRef(env, res);
            return 0;
        }
        (*env)->SetObjectArrayElement(env, res, i, item);
        (*env)->DeleteLocalRef(env, item);
    }
    return res;
}
/* Set index of the selected action */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_setSelActIndex(JNIEnv *env, jobject api, jint ind, jboolean toRefreshUI)
{
    if (ind >= 0 && ind < qspCurActsCount && ind != qspCurSelAction)
    {
        qspPrepareExecution(QSP_FALSE);
        qspCurSelAction = ind;
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_ACTSELECTED), 0, 0);
        if (qspErrorNum) return JNI_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return JNI_TRUE;
}
/* Execute the selected action */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_execSelAction(JNIEnv *env, jobject api, jboolean toRefreshUI)
{
    if (qspCurSelAction >= 0)
    {
        qspPrepareExecution(QSP_FALSE);
        qspExecAction(qspCurSelAction);
        if (qspErrorNum) return JNI_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return JNI_TRUE;
}
/* Get index of the selected action */
JNIEXPORT jint JNICALL Java_com_libqsp_jni_QSPLib_getSelActIndex(JNIEnv *env, jobject api)
{
    return qspCurSelAction;
}
/* ------------------------------------------------------------ */
/* Objects */

/* Get current objects */
JNIEXPORT jobjectArray JNICALL Java_com_libqsp_jni_QSPLib_getObjects(JNIEnv *env, jobject api)
{
    int i;
    jobject item;
    QSPObjectItem obj;
    jobjectArray res = (*env)->NewObjectArray(env, qspCurObjsCount, qspObjectItemClass, 0);
    if (!res)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    for (i = 0; i < qspCurObjsCount; ++i)
    {
        if (!qspGetObjectInfoByIndex(i, &obj))
        {
            (*env)->DeleteLocalRef(env, res);
            return 0;
        }
        item = qspToJavaObjectItem(env, obj.Name, obj.Title, obj.Image);
        if (!item)
        {
            (*env)->DeleteLocalRef(env, res);
            return 0;
        }
        (*env)->SetObjectArrayElement(env, res, i, item);
        (*env)->DeleteLocalRef(env, item);
    }
    return res;
}
/* Set index of the selected object */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_setSelObjIndex(JNIEnv *env, jobject api, jint ind, jboolean toRefreshUI)
{
    if (ind >= 0 && ind < qspCurObjsCount && ind != qspCurSelObject)
    {
        qspPrepareExecution(QSP_FALSE);
        qspCurSelObject = ind;
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_OBJSELECTED), 0, 0);
        if (qspErrorNum) return JNI_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return JNI_TRUE;
}
/* Get index of the selected object */
JNIEXPORT jint JNICALL Java_com_libqsp_jni_QSPLib_getSelObjIndex(JNIEnv *env, jobject api)
{
    return qspCurSelObject;
}
/* ------------------------------------------------------------ */
/* Get the state of changes per window */
JNIEXPORT jint JNICALL Java_com_libqsp_jni_QSPLib_getWindowsChangedState(JNIEnv *env, jobject api)
{
    return qspCurWindowsChangedState;
}
/* Synchronize visibility of a region of the UI */
JNIEXPORT void JNICALL Java_com_libqsp_jni_QSPLib_showWindow(JNIEnv *env, jobject api, jint type, jboolean toShow)
{
    qspSetWindowState(type, toShow);
}
/* ------------------------------------------------------------ */
/* Variables */

/* Get the number of items in an array */
JNIEXPORT jint JNICALL Java_com_libqsp_jni_QSPLib_getVarValuesCount(JNIEnv *env, jobject api, jstring name)
{
    QSPVarData *varData;
    QSPString varName;
    if (!qspFromJavaString(env, name, &varName))
        return 0;
    if (!qspFindVarDataByName(varName, &varData))
    {
        qspFreeString(&varName);
        return 0;
    }
    qspFreeString(&varName);
    if (varData) return varData->ValsCount;
    return 0;
}
/* Get index of an item by key */
JNIEXPORT jint JNICALL Java_com_libqsp_jni_QSPLib_getVarIndexByKey(JNIEnv *env, jobject api, jstring name, jobject key)
{
    QSPVarData *varData;
    QSPString varName;
    if (!qspFromJavaString(env, name, &varName))
        return -1;
    if (!qspFindVarDataByName(varName, &varData))
    {
        qspFreeString(&varName);
        return -1;
    }
    qspFreeString(&varName);
    if (varData)
    {
        int arrIndex;
        QSPVariant index;
        if (!qspFromJavaVariant(env, key, &index))
            return -1;
        arrIndex = qspGetVarItemIndex(varData, index);
        qspFreeVariant(&index);
        if (arrIndex >= 0 && arrIndex < varData->ValsCount) return arrIndex;
    }
    return -1;
}
/* Get value & key of the specified array item */
JNIEXPORT jobject JNICALL Java_com_libqsp_jni_QSPLib_getVarValue(JNIEnv *env, jobject api, jstring name, jint ind)
{
    QSPVarData *varData;
    QSPString varName;
    if (!qspFromJavaString(env, name, &varName))
        return 0;
    if (!qspFindVarDataByName(varName, &varData))
    {
        qspFreeString(&varName);
        return 0;
    }
    qspFreeString(&varName);
    if (varData && ind >= 0 && ind < varData->ValsCount)
    {
        int keyIndex = qspGetVarKeyIndex(varData, ind);
        QSPVariant key = (keyIndex >= 0 ? varData->Keys[keyIndex].Key : qspGetEmptyVariant(QSP_TYPE_UNDEF));
        return qspToJavaVarItem(env, varData->Values + ind, &key);
    }
    return 0;
}
/* Get display string of the specified value */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_convertValueToString(JNIEnv *env, jobject api, jobject value)
{
    jstring res;
    QSPString text;
    QSPVariant val;
    if (!qspFromJavaVariant(env, value, &val))
        return qspToJavaString(env, qspNullString);
    if (!qspGetVariantAsString(&val, &text))
    {
        qspFreeVariant(&val);
        return qspToJavaString(env, qspNullString);
    }
    qspFreeVariant(&val);
    res = qspToJavaString(env, text);
    qspFreeString(&text);
    return res;
}
/* Get numeric value of the specified array item */
JNIEXPORT jlong JNICALL Java_com_libqsp_jni_QSPLib_getNumVarValue(JNIEnv *env, jobject api, jstring name, jint ind)
{
    QSP_BIGINT res;
    QSPString varName;
    if (!qspFromJavaString(env, name, &varName))
        return 0;
    if (!qspGetVarNumValue(varName, ind, &res))
    {
        qspFreeString(&varName);
        return 0;
    }
    qspFreeString(&varName);
    return res;
}
/* Get string value of the specified array item */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getStrVarValue(JNIEnv *env, jobject api, jstring name, jint ind)
{
    jstring res;
    QSPString text, varName;
    if (!qspFromJavaString(env, name, &varName))
        return qspToJavaString(env, qspNullString);
    if (!qspGetVarStrValue(varName, ind, &text))
    {
        qspFreeString(&varName);
        return qspToJavaString(env, qspNullString);
    }
    qspFreeString(&varName);
    res = qspToJavaString(env, text);
    qspFreeString(&text);
    return res;
}
/* ------------------------------------------------------------ */
/* Code execution */

/* Execute a line of code */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_execString(JNIEnv *env, jobject api, jstring s, jboolean toRefreshUI)
{
    QSPString codeStr;
    qspPrepareExecution(QSP_FALSE);
    if (!qspFromJavaString(env, s, &codeStr))
        return JNI_FALSE;
    qspExecStringAsCode(codeStr);
    qspFreeString(&codeStr);
    if (qspErrorNum) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}
/* Calculate string value of an expression (causes execution of code) */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_calculateStrExpr(JNIEnv *env, jobject api, jstring s, jboolean toRefreshUI)
{
    jstring res;
    QSPString codeStr;
    QSPVariant value;
    qspPrepareExecution(QSP_FALSE);
    if (!qspFromJavaString(env, s, &codeStr))
        return qspToJavaString(env, qspNullString);
    if (!qspCalculateExprValue(codeStr, &value))
        value = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    qspFreeString(&codeStr);
    if (qspErrorNum) return qspToJavaString(env, qspNullString);
    if (!qspConvertVariantTo(&value, QSP_TYPE_STR))
    {
        qspFreeVariant(&value);
        return qspToJavaString(env, qspNullString);
    }
    res = qspToJavaString(env, QSP_STR(value));
    qspFreeVariant(&value);
    if (!res) return 0;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return res;
}
/* Calculate numeric value of an expression (causes execution of code) */
JNIEXPORT jlong JNICALL Java_com_libqsp_jni_QSPLib_calculateNumExpr(JNIEnv *env, jobject api, jstring s, jboolean toRefreshUI)
{
    QSP_BIGINT res;
    QSPString codeStr;
    QSPVariant value;
    qspPrepareExecution(QSP_FALSE);
    if (!qspFromJavaString(env, s, &codeStr))
        return 0;
    if (!qspCalculateExprValue(codeStr, &value))
        value = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    qspFreeString(&codeStr);
    if (qspErrorNum) return 0;
    if (!qspConvertVariantTo(&value, QSP_TYPE_NUM))
    {
        qspFreeVariant(&value);
        return 0;
    }
    res = QSP_NUM(value);
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return res;
}
/* Execute code of the specified location */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_execLocationCode(JNIEnv *env, jobject api, jstring name, jboolean toRefreshUI)
{
    QSPString locName;
    qspPrepareExecution(QSP_FALSE);
    if (!qspFromJavaString(env, name, &locName))
        return JNI_FALSE;
    qspExecLocByNameWithArgs(locName, 0, 0, QSP_TRUE, 0);
    qspFreeString(&locName);
    if (qspErrorNum) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}
/* Execute code of the special "COUNTER" location */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_execCounter(JNIEnv *env, jobject api, jboolean toRefreshUI)
{
    if (!qspIsInCallback)
    {
        qspPrepareExecution(QSP_FALSE);
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_COUNTER), 0, 0);
        if (qspErrorNum) return JNI_FALSE;
        if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    }
    return JNI_TRUE;
}
/* Execute code of the special "USERCOM" location */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_execUserInput(JNIEnv *env, jobject api, jboolean toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_USERCOMMAND), 0, 0);
    if (qspErrorNum) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}
/* ------------------------------------------------------------ */
/* Errors */

/* Get details of the last error */
JNIEXPORT jobject JNICALL Java_com_libqsp_jni_QSPLib_getLastErrorData(JNIEnv *env, jobject api)
{
    jfieldID fieldId;
    jobject jniErrorInfo = (*env)->AllocObject(env, qspErrorInfoClass);
    if (!jniErrorInfo)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "errorNum", "I");
    (*env)->SetIntField(env, jniErrorInfo, fieldId, qspLastError.ErrorNum);

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "errorDesc", "Ljava/lang/String;");
    if (!qspSetJavaStringField(env, jniErrorInfo, fieldId, qspLastError.ErrorDesc))
    {
        (*env)->DeleteLocalRef(env, jniErrorInfo);
        return 0;
    }

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "locName", "Ljava/lang/String;");
    if (!qspSetJavaStringField(env, jniErrorInfo, fieldId, qspLastError.LocName))
    {
        (*env)->DeleteLocalRef(env, jniErrorInfo);
        return 0;
    }

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "actIndex", "I");
    (*env)->SetIntField(env, jniErrorInfo, fieldId, qspLastError.ActIndex);

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "topLineNum", "I");
    (*env)->SetIntField(env, jniErrorInfo, fieldId, qspLastError.TopLineNum);

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "intLineNum", "I");
    (*env)->SetIntField(env, jniErrorInfo, fieldId, qspLastError.IntLineNum);

    fieldId = (*env)->GetFieldID(env, qspErrorInfoClass , "intLine", "Ljava/lang/String;");
    if (!qspSetJavaStringField(env, jniErrorInfo, fieldId, qspLastError.IntLine))
    {
        (*env)->DeleteLocalRef(env, jniErrorInfo);
        return 0;
    }

    return jniErrorInfo;
}
/* Get error description by numeric code */
JNIEXPORT jstring JNICALL Java_com_libqsp_jni_QSPLib_getErrorDesc(JNIEnv *env, jobject api, jint errorNum)
{
    return qspToJavaString(env, qspGetErrorDesc(errorNum));
}
/* ------------------------------------------------------------ */
/* Game controls */
#ifdef __ANDROID__

#include <unistd.h>

/* Loading a new game from FileDescriptor */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_loadGameWorldFromFD(JNIEnv *env, jobject api, jint fileDescriptor)
{
    FILE *f;
    int nativeFd;
    QSP_BOOL res;
    if (fileDescriptor < 0) return QSP_FALSE;
    nativeFd = dup(fileDescriptor);
    if (nativeFd < 0) return QSP_FALSE;
    if (!(f = fdopen(nativeFd, "rb")))
    {
        close(nativeFd);
        return QSP_FALSE;
    }
    qspPrepareExecution(QSP_FALSE);
    res = qspOpenQuestFromFILE(f);
    fclose(f);
    return res;
}
/* Including a game file from FileDescriptor */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_includeGameWorldFromFD(JNIEnv *env, jobject api, jint fileDescriptor)
{
    FILE *f;
    int nativeFd;
    QSP_BOOL res;
    if (fileDescriptor < 0) return QSP_FALSE;
    nativeFd = dup(fileDescriptor);
    if (nativeFd < 0) return QSP_FALSE;
    if (!(f = fdopen(nativeFd, "rb")))
    {
        close(nativeFd);
        return QSP_FALSE;
    }
    qspPrepareExecution(QSP_FALSE);
    res = qspIncludeQuestFromFILE(f);
    fclose(f);
    return res;
}
/* Saving state using FileDescriptor */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_saveGameByFD(JNIEnv *env, jobject api, jint fileDescriptor, jboolean toRefreshUI)
{
    FILE *f;
    int nativeFd;
    QSP_BOOL res;
    if (fileDescriptor < 0) return QSP_FALSE;
    nativeFd = dup(fileDescriptor);
    if (nativeFd < 0) return QSP_FALSE;
    if (!(f = fdopen(nativeFd, "wb")))
    {
        close(nativeFd);
        return QSP_FALSE;
    }
    qspPrepareExecution(QSP_FALSE);
    res = qspSaveGameStatusToFILE(f);
    fclose(f);
    if (!res) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}
/* Loading state using FileDescriptor */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_openSavedGameFromFD(JNIEnv *env, jobject api, jint fileDescriptor, jboolean toRefreshUI)
{
    FILE *f;
    int nativeFd;
    QSP_BOOL res;
    if (fileDescriptor < 0) return QSP_FALSE;
    nativeFd = dup(fileDescriptor);
    if (nativeFd < 0) return QSP_FALSE;
    if (!(f = fdopen(nativeFd, "rb")))
    {
        close(nativeFd);
        return QSP_FALSE;
    }
    qspPrepareExecution(QSP_FALSE);
    res = qspOpenGameStatusFromFILE(f);
    fclose(f);
    if (!res) return JNI_FALSE;
    if (qspErrorNum) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}

#endif

/* Load a new game from data */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_loadGameWorldFromData(JNIEnv *env, jobject api, jbyteArray data)
{
    QSP_BOOL res;
    jint dataSize;
    jbyte *arrayData;
    qspPrepareExecution(QSP_FALSE);
    arrayData = (*env)->GetByteArrayElements(env, data, 0);
    if (!arrayData)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    dataSize = (*env)->GetArrayLength(env, data);
    res = qspOpenGame(arrayData, dataSize);
    (*env)->ReleaseByteArrayElements(env, data, arrayData, JNI_ABORT);
    return res;
}
/* Include a game file from data */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_includeGameWorldFromData(JNIEnv *env, jobject api, jbyteArray data)
{
    QSP_BOOL res;
    jint dataSize;
    jbyte *arrayData;
    qspPrepareExecution(QSP_FALSE);
    arrayData = (*env)->GetByteArrayElements(env, data, 0);
    if (!arrayData)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    dataSize = (*env)->GetArrayLength(env, data);
    res = qspIncludeGame(arrayData, dataSize);
    (*env)->ReleaseByteArrayElements(env, data, arrayData, JNI_ABORT);
    return res;
}
/* Remove game data included by the host */
JNIEXPORT void JNICALL Java_com_libqsp_jni_QSPLib_removeIncludedGameWorld(JNIEnv *env, jobject api)
{
    qspPrepareExecution(QSP_FALSE);
    qspRemoveIncludedGames(-1, -1);
}
/* Save game state to a buffer */
JNIEXPORT jbyteArray JNICALL Java_com_libqsp_jni_QSPLib_saveGameAsData(JNIEnv *env, jobject api, jboolean toRefreshUI)
{
    jbyteArray res;
    void *newBuf, *dataBuf;
    size_t newBufSize;
    int dataBufSize = 64 * 1024;
    qspPrepareExecution(QSP_FALSE);
    dataBuf = malloc(dataBufSize);
    if (!dataBuf)
    {
        qspSetError(QSP_ERR_MEMORY);
        return 0;
    }
    while (1)
    {
        if (qspSaveGameStatus(dataBuf, &dataBufSize, QSP_TRUE))
            break;
        if (!dataBufSize)
        {
            free(dataBuf);
            return 0;
        }
        /* Happens when we passed insufficient buffer, the new value contains required buffer size */
        /* We have to reserve some extra space to account for game updates during subsequent calls */
        newBufSize = (size_t)dataBufSize + QSP_SAVEDGAMEDATAEXTRASPACE;
        if (newBufSize > QSP_MAX_ITEMS(unsigned char))
        {
            qspSetError(QSP_ERR_MEMORY);
            free(dataBuf);
            return 0;
        }
        if (!(newBuf = realloc(dataBuf, newBufSize)))
        {
            qspSetError(QSP_ERR_MEMORY);
            free(dataBuf);
            return 0;
        }
        dataBuf = newBuf;
        dataBufSize = (int)newBufSize;
    }
    res = (*env)->NewByteArray(env, dataBufSize);
    if (!res)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(dataBuf);
        return 0;
    }
    (*env)->SetByteArrayRegion(env, res, 0, dataBufSize, (jbyte *)dataBuf);
    free(dataBuf);
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return res;
}
/* Load game state from data */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_openSavedGameFromData(JNIEnv *env, jobject api, jbyteArray data, jboolean toRefreshUI)
{
    QSP_BOOL res;
    jint dataSize;
    jbyte *arrayData;
    qspPrepareExecution(QSP_FALSE);
    arrayData = (*env)->GetByteArrayElements(env, data, 0);
    if (!arrayData)
    {
        qspSetError(QSP_ERR_MEMORY);
        return JNI_FALSE;
    }
    dataSize = (*env)->GetArrayLength(env, data);
    res = qspOpenGameStatus(arrayData, dataSize);
    (*env)->ReleaseByteArrayElements(env, data, arrayData, JNI_ABORT);
    if (!res) return JNI_FALSE;
    if (qspErrorNum) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}
/* Restart current game */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_restartGame(JNIEnv *env, jobject api, jboolean toRefreshUI)
{
    qspPrepareExecution(QSP_FALSE);
    if (!qspRestartGame(QSP_TRUE)) return JNI_FALSE;
    if (qspErrorNum) return JNI_FALSE;
    if (toRefreshUI) qspCallRefreshInt(QSP_FALSE);
    return JNI_TRUE;
}
/* ------------------------------------------------------------ */
/* Initialization of the engine */
JNIEXPORT jboolean JNICALL Java_com_libqsp_jni_QSPLib_init(JNIEnv *env, jobject api, jint seed)
{
    jclass clazz;

    /* Get JVM references */
    (*env)->GetJavaVM(env, &qspJvm);

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib");
    if (!clazz) return JNI_FALSE;
    qspApiClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspApiClass) return JNI_FALSE;
    qspApiObject = (jobject)(*env)->NewGlobalRef(env, api);
    if (!qspApiObject) return JNI_FALSE;

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib$ListItem");
    if (!clazz) return JNI_FALSE;
    qspListItemClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspListItemClass) return JNI_FALSE;
    qspListItemNameField = (*env)->GetFieldID(env, qspListItemClass, "name", "Ljava/lang/String;");
    qspListItemImageField = (*env)->GetFieldID(env, qspListItemClass, "image", "Ljava/lang/String;");

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib$ObjectItem");
    if (!clazz) return JNI_FALSE;
    qspObjectItemClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspObjectItemClass) return JNI_FALSE;
    qspObjectItemNameField = (*env)->GetFieldID(env, qspObjectItemClass, "name", "Ljava/lang/String;");
    qspObjectItemTitleField = (*env)->GetFieldID(env, qspObjectItemClass, "title", "Ljava/lang/String;");
    qspObjectItemImageField = (*env)->GetFieldID(env, qspObjectItemClass, "image", "Ljava/lang/String;");

    clazz = (*env)->FindClass(env, "java/lang/String");
    if (!clazz) return JNI_FALSE;
    qspStringClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspStringClass) return JNI_FALSE;

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib$Variant");
    if (!clazz) return JNI_FALSE;
    qspVariantClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspVariantClass) return JNI_FALSE;
    qspVariantTypeField = (*env)->GetFieldID(env, qspVariantClass, "type", "I");
    qspVariantNumField = (*env)->GetFieldID(env, qspVariantClass, "num", "J");
    qspVariantStrField = (*env)->GetFieldID(env, qspVariantClass, "str", "Ljava/lang/String;");
    qspVariantTupleField = (*env)->GetFieldID(env, qspVariantClass, "tuple", "[Lcom/libqsp/jni/QSPLib$Variant;");
    qspVariantNamesField = (*env)->GetFieldID(env, qspVariantClass, "names", "[Ljava/lang/String;");

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib$VarItem");
    if (!clazz) return JNI_FALSE;
    qspVarItemClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspVarItemClass) return JNI_FALSE;
    qspVarItemValueField = (*env)->GetFieldID(env, qspVarItemClass, "value", "Lcom/libqsp/jni/QSPLib$Variant;");
    qspVarItemKeyField = (*env)->GetFieldID(env, qspVarItemClass, "key", "Lcom/libqsp/jni/QSPLib$Variant;");

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib$ExecutionState");
    if (!clazz) return JNI_FALSE;
    qspExecutionStateClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspExecutionStateClass) return JNI_FALSE;

    clazz = (*env)->FindClass(env, "com/libqsp/jni/QSPLib$ErrorInfo");
    if (!clazz) return JNI_FALSE;
    qspErrorInfoClass = (jclass)(*env)->NewGlobalRef(env, clazz);
    if (!qspErrorInfoClass) return JNI_FALSE;

    if (!qspInitRuntime((unsigned int)seed))
    {
        qspReleaseJavaReferences(env);
        return JNI_FALSE;
    }

    /* Get references to callbacks */
    qspSetCallback(QSP_CALL_DEBUG, (*env)->GetMethodID(env, qspApiClass, "onDebug", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_ISPLAYINGFILE, (*env)->GetMethodID(env, qspApiClass, "onIsPlayingFile", "(Ljava/lang/String;)Z"));
    qspSetCallback(QSP_CALL_PLAYFILE, (*env)->GetMethodID(env, qspApiClass, "onPlayFile", "(Ljava/lang/String;I)V"));
    qspSetCallback(QSP_CALL_CLOSEFILE, (*env)->GetMethodID(env, qspApiClass, "onCloseFile", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_SHOWIMAGE, (*env)->GetMethodID(env, qspApiClass, "onShowImage", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_SHOWWINDOW, (*env)->GetMethodID(env, qspApiClass, "onShowWindow", "(IZ)V"));
    qspSetCallback(QSP_CALL_SHOWMENU, (*env)->GetMethodID(env, qspApiClass, "onShowMenu", "([Lcom/libqsp/jni/QSPLib$ListItem;)I"));
    qspSetCallback(QSP_CALL_SHOWMSGSTR, (*env)->GetMethodID(env, qspApiClass, "onShowMessage", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_REFRESHINT, (*env)->GetMethodID(env, qspApiClass, "onRefreshInt", "(ZZ)V"));
    qspSetCallback(QSP_CALL_SETTIMER, (*env)->GetMethodID(env, qspApiClass, "onSetTimer", "(I)V"));
    qspSetCallback(QSP_CALL_SETINPUTSTRTEXT, (*env)->GetMethodID(env, qspApiClass, "onSetInputStrText", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_SYSTEM, (*env)->GetMethodID(env, qspApiClass, "onSystem", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_OPENGAME, (*env)->GetMethodID(env, qspApiClass, "onOpenGame", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_INCLUDEGAME, (*env)->GetMethodID(env, qspApiClass, "onIncludeGame", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_REMOVEGAME, (*env)->GetMethodID(env, qspApiClass, "onRemoveGame", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_INITGAME, (*env)->GetMethodID(env, qspApiClass, "onInitGame", "(Z)V"));
    qspSetCallback(QSP_CALL_OPENGAMESTATUS, (*env)->GetMethodID(env, qspApiClass, "onOpenGameStatus", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_SAVEGAMESTATUS, (*env)->GetMethodID(env, qspApiClass, "onSaveGameStatus", "(Ljava/lang/String;)V"));
    qspSetCallback(QSP_CALL_SLEEP, (*env)->GetMethodID(env, qspApiClass, "onSleep", "(I)V"));
    qspSetCallback(QSP_CALL_GETMSCOUNT, (*env)->GetMethodID(env, qspApiClass, "onGetMsCount", "()I"));
    qspSetCallback(QSP_CALL_INPUTBOX, (*env)->GetMethodID(env, qspApiClass, "onInputBox", "(Ljava/lang/String;)Ljava/lang/String;"));
    qspSetCallback(QSP_CALL_VERSION, (*env)->GetMethodID(env, qspApiClass, "onVersion", "(Ljava/lang/String;)Ljava/lang/String;"));

    return JNI_TRUE;
}
/* Deallocate all resources */
JNIEXPORT void JNICALL Java_com_libqsp_jni_QSPLib_terminate(JNIEnv *env, jobject api)
{
    qspTerminateRuntime();
    qspReleaseJavaReferences(env);
}

#endif
