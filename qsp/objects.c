/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "objects.h"
#include "common.h"
#include "errors.h"
#include "game.h"
#include "locations.h"
#include "statements.h"
#include "text.h"
#include "variables.h"

QSPObj qspCurObjects[QSP_MAXOBJECTS];
QSPObjsGroup qspCurObjsGroups[QSP_MAXOBJECTS];
int qspCurObjsCount = 0;
int qspCurObjsGroupsCount = 0;
int qspCurSelObject = -1;

INLINE int qspObjsGroupCompare(const void *name, const void *compareTo);
INLINE int qspObjsGroupFloorCompare(const void *name, const void *compareTo);
INLINE QSP_BOOL qspGetObjsGroupIndex(QSPString objName, int *res);
INLINE int qspAddObjsGroup(QSPString objName);
INLINE void qspRemoveObjsGroupByIndex(int index);
INLINE QSP_BOOL qspRemoveObjectByIndex(int index);
INLINE void qspSendObjectsRemovalNotifications(QSPString *objNames, int count);
INLINE void qspRemoveObjectByIndexWithEvent(int index);
INLINE void qspClearObjectsByNameWithEvents(QSPString objName, int maxObjects);
INLINE void qspAddObjectWithEvent(QSPString objName, QSPString objImage, int objInd);
INLINE void qspUpdateObjsGroup(QSPString objName, QSPString objDesc, QSPString objImage, QSP_BOOL toUpdateImage);
INLINE void qspResetObjsGroupByIndex(int index);
INLINE QSP_BOOL qspAppendObjectsAsCode(QSPBufString *res);

INLINE int qspObjsGroupCompare(const void *name, const void *compareTo)
{
    return qspStrsCompare(*(QSPString *)name, ((QSPObjsGroup *)compareTo)->Name);
}

INLINE int qspObjsGroupFloorCompare(const void *name, const void *compareTo)
{
    QSPString key = *(QSPString *)name;
    QSPObjsGroup *objsGroup = (QSPObjsGroup *)compareTo;

    /* It's safe to check (item + 1) because the item never points to the last array item */
    if (qspStrsCompare(key, (objsGroup + 1)->Name) < 0 && qspStrsCompare(key, objsGroup->Name) >= 0)
        return 0;

    return qspStrsCompare(key, objsGroup->Name);
}

void qspClearAllObjects(QSP_BOOL toInit)
{
    if (!toInit)
    {
        int i;
        QSPObj *curObj;
        QSPObjsGroup *curObjsGroup;
        for (i = qspCurObjsCount, curObj = qspCurObjects; i > 0; --i, ++curObj)
        {
            qspFreeString(&curObj->Name);
            qspFreeString(&curObj->Image);
        }
        for (i = qspCurObjsGroupsCount, curObjsGroup = qspCurObjsGroups; i > 0; --i, ++curObjsGroup)
        {
            qspFreeString(&curObjsGroup->Name);
            qspFreeString(&curObjsGroup->Desc);
            qspFreeString(&curObjsGroup->Image);
        }
        if (qspCurObjsCount) qspCurWindowsChangedState |= QSP_WIN_OBJS;
    }
    qspCurObjsCount = 0;
    qspCurObjsGroupsCount = 0;
    qspCurSelObject = -1;
}

INLINE QSP_BOOL qspGetObjsGroupIndex(QSPString objName, int *res)
{
    if (qspCurObjsGroupsCount)
    {
        QSPObjsGroup *objsGroup;
        QSPString upperName;
        if (!qspUpperText(objName, &upperName)) return QSP_FALSE;
        objsGroup = (QSPObjsGroup *)bsearch(&upperName, qspCurObjsGroups, qspCurObjsGroupsCount, sizeof(QSPObjsGroup), qspObjsGroupCompare);
        qspFreeNewString(&upperName, &objName);
        if (objsGroup)
        {
            *res = (int)(objsGroup - qspCurObjsGroups);
            return QSP_TRUE;
        }
    }
    *res = -1;
    return QSP_TRUE;
}

INLINE int qspAddObjsGroup(QSPString objName)
{
    QSPObjsGroup *objsGroup;
    int floorItem, groupsCount = qspCurObjsGroupsCount;
    if (groupsCount == QSP_MAXOBJECTS)
    {
        qspSetError(QSP_ERR_CANTADDOBJECT);
        return -1;
    }
    if (!qspCopyToNewText(objName, &objName))
        return -1;
    qspUpperStr(&objName);
    floorItem = groupsCount - 1;
    if (groupsCount > 0)
    {
        /* Find the first item that's smaller than objName */
        objsGroup = qspCurObjsGroups + floorItem;
        if (qspStrsCompare(objName, objsGroup->Name) < 0)
        {
            objsGroup = (QSPObjsGroup *)bsearch(&objName, qspCurObjsGroups, floorItem, sizeof(QSPObjsGroup), qspObjsGroupFloorCompare);
            floorItem = (objsGroup ? (int)(objsGroup - qspCurObjsGroups) : -1);
        }
    }
    /* Shift existing items to allocate extra space */
    ++floorItem;
    objsGroup = qspCurObjsGroups + floorItem;
    memmove(objsGroup + 1, objsGroup, (groupsCount - floorItem) * sizeof(QSPObjsGroup));
    /* Add new object group */
    objsGroup->Name = objName;
    objsGroup->Desc = qspNullString;
    objsGroup->Image = qspNullString;
    objsGroup->UpdatedFields = 0;
    objsGroup->ObjsCount = 0;
    ++qspCurObjsGroupsCount;
    return floorItem;
}

INLINE void qspRemoveObjsGroupByIndex(int index)
{
    if (index >= 0 && index < qspCurObjsGroupsCount)
    {
        QSPObjsGroup *objsGroup = qspCurObjsGroups + index;
        qspFreeString(&objsGroup->Name);
        qspFreeString(&objsGroup->Desc);
        qspFreeString(&objsGroup->Image);
        --qspCurObjsGroupsCount;
        memmove(objsGroup, objsGroup + 1, (qspCurObjsGroupsCount - index) * sizeof(QSPObjsGroup));
        qspCurWindowsChangedState |= QSP_WIN_OBJS;
    }
}

INLINE QSP_BOOL qspRemoveObjectByIndex(int index)
{
    if (index >= 0 && index < qspCurObjsCount)
    {
        int groupIndex;
        QSPObj *obj = qspCurObjects + index;
        if (!qspGetObjsGroupIndex(obj->Name, &groupIndex))
            return QSP_FALSE;
        if (groupIndex >= 0)
        {
            QSPObjsGroup *objsGroup = qspCurObjsGroups + groupIndex;
            if (--objsGroup->ObjsCount <= 0)
                qspRemoveObjsGroupByIndex(groupIndex);
        }
        if (qspCurSelObject >= index) qspCurSelObject = -1;
        qspFreeString(&obj->Name);
        qspFreeString(&obj->Image);
        --qspCurObjsCount;
        memmove(obj, obj + 1, (qspCurObjsCount - index) * sizeof(QSPObj));
        qspCurWindowsChangedState |= QSP_WIN_OBJS;
    }
    return QSP_TRUE;
}

INLINE void qspSendObjectsRemovalNotifications(QSPString *objNames, int count)
{
    if (count >= 2)
    {
        QSPVariant removedObjName;
        int i, oldLocationState;
        removedObjName.Type = QSP_TYPE_STR;
        oldLocationState = qspLocationState;
        for (i = 0; i < count; ++i)
        {
            QSP_STR(removedObjName) = objNames[i];
            qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_OBJDELETED), &removedObjName, 1);
            if (qspLocationState != oldLocationState) return;
        }
    }
    else if (count == 1)
    {
        QSPVariant removedObjName = qspStrVariant(objNames[0], QSP_TYPE_STR);
        qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_OBJDELETED), &removedObjName, 1);
    }
}

INLINE void qspRemoveObjectByIndexWithEvent(int index)
{
    if (index >= 0 && index < qspCurObjsCount)
    {
        QSPString objName;
        if (!qspCopyToNewText(qspCurObjects[index].Name, &objName))
            return;
        if (!qspRemoveObjectByIndex(index))
        {
            qspFreeString(&objName);
            return;
        }
        qspSendObjectsRemovalNotifications(&objName, 1);
        qspFreeString(&objName);
    }
}

void qspClearAllObjectsWithEvents(void)
{
    int objsCount = qspCurObjsCount;
    if (objsCount)
    {
        int i;
        QSPString *objNames = (QSPString *)malloc(objsCount * sizeof(QSPString));
        if (!objNames)
        {
            qspSetError(QSP_ERR_MEMORY);
            return;
        }
        /* Add objects to the notification list */
        for (i = 0; i < objsCount; ++i)
            objNames[i] = qspMoveToNewText(&qspCurObjects[i].Name);
        /* Remove all objects */
        qspClearAllObjects(QSP_FALSE);
        qspSendObjectsRemovalNotifications(objNames, objsCount);
        qspFreeStrs(objNames, objsCount);
    }
}

INLINE void qspClearObjectsByNameWithEvents(QSPString objName, int maxObjects)
{
    if (maxObjects > 0 && qspCurObjsCount)
    {
        QSPBufString buf;
        QSPString bufName, upperName;
        int i, objsCount = 0, objsBufSize = 4;
        QSPString *newObjNames, *objNames = (QSPString *)malloc(objsBufSize * sizeof(QSPString));
        if (!objNames)
        {
            qspSetError(QSP_ERR_MEMORY);
            return;
        }
        /* Prepare the name */
        if (!qspUpperText(objName, &upperName))
        {
            qspFreeStrs(objNames, objsCount);
            return;
        }
        /* Fill the list with objects to remove */
        buf = qspNewBufString(32);
        i = 0;
        while (i < qspCurObjsCount && objsCount < maxObjects)
        {
            if (!qspUpdateBufString(&buf, qspCurObjects[i].Name))
            {
                qspFreeNewString(&upperName, &objName);
                qspFreeBufString(&buf);
                qspFreeStrs(objNames, objsCount);
                return;
            }
            bufName = qspBufStringToString(buf);
            qspUpperStr(&bufName);
            if (qspStrsEqual(bufName, upperName))
            {
                /* Add object to the notification list */
                if (objsCount >= objsBufSize)
                {
                    objsBufSize = objsCount + 8;
                    newObjNames = (QSPString *)realloc(objNames, objsBufSize * sizeof(QSPString));
                    if (!newObjNames)
                    {
                        qspSetError(QSP_ERR_MEMORY);
                        qspFreeNewString(&upperName, &objName);
                        qspFreeBufString(&buf);
                        qspFreeStrs(objNames, objsCount);
                        return;
                    }
                    objNames = newObjNames;
                }
                if (!qspCopyToNewText(qspCurObjects[i].Name, objNames + objsCount))
                {
                    qspFreeNewString(&upperName, &objName);
                    qspFreeBufString(&buf);
                    qspFreeStrs(objNames, objsCount);
                    return;
                }
                ++objsCount;
                /* Remove the object & don't update the current index as the array shifts */
                if (!qspRemoveObjectByIndex(i))
                {
                    qspFreeNewString(&upperName, &objName);
                    qspFreeBufString(&buf);
                    qspFreeStrs(objNames, objsCount);
                    return;
                }
                continue;
            }
            ++i;
        }
        qspFreeNewString(&upperName, &objName);
        qspFreeBufString(&buf);
        qspSendObjectsRemovalNotifications(objNames, objsCount);
        qspFreeStrs(objNames, objsCount);
    }
}

QSP_BOOL qspObjsCountByName(QSPString objName, int *res)
{
    int groupIndex;
    if (!qspGetObjsGroupIndex(objName, &groupIndex))
        return QSP_FALSE;
    if (groupIndex >= 0)
    {
        QSPObjsGroup *objsGroup = qspCurObjsGroups + groupIndex;
        *res = objsGroup->ObjsCount;
        return QSP_TRUE;
    }
    *res = 0;
    return QSP_TRUE;
}

INLINE void qspAddObjectWithEvent(QSPString objName, QSPString objImage, int objInd)
{
    int groupIndex;
    QSPObj *obj;
    QSPString name, image;
    QSPVariant addedObjProps[2];
    if (objInd < 0 || objInd > qspCurObjsCount) return;
    if (qspCurObjsCount == QSP_MAXOBJECTS)
    {
        qspSetError(QSP_ERR_CANTADDOBJECT);
        return;
    }
    if (!qspCopyToNewText(objName, &name))
        return;
    if (!qspCopyToNewText(objImage, &image))
    {
        qspFreeString(&name);
        return;
    }
    /* Update object group */
    if (!qspGetObjsGroupIndex(objName, &groupIndex))
    {
        qspFreeString(&name);
        qspFreeString(&image);
        return;
    }
    if (groupIndex < 0)
    {
        /* Create object group for every object name */
        groupIndex = qspAddObjsGroup(objName);
        if (groupIndex < 0)
        {
            qspFreeString(&name);
            qspFreeString(&image);
            return;
        }
    }
    qspCurObjsGroups[groupIndex].ObjsCount++;
    if (qspCurSelObject >= objInd) qspCurSelObject = -1;
    /* Place the object at the specified position */
    obj = qspCurObjects + objInd;
    memmove(obj + 1, obj, (qspCurObjsCount - objInd) * sizeof(QSPObj));
    ++qspCurObjsCount;
    obj->Name = name;
    obj->Image = image;
    qspCurWindowsChangedState |= QSP_WIN_OBJS;
    /* Send notification */
    addedObjProps[0] = qspStrVariant(objName, QSP_TYPE_STR);
    addedObjProps[1] = qspStrVariant(objImage, QSP_TYPE_STR);
    qspExecLocByVarNameWithArgs(QSP_STATIC_STR(QSP_LOC_OBJADDED), addedObjProps, 2);
}

INLINE void qspUpdateObjsGroup(QSPString objName, QSPString objDesc, QSPString objImage, QSP_BOOL toUpdateImage)
{
    int groupIndex;
    QSPObjsGroup *objsGroup;
    if (!qspGetObjsGroupIndex(objName, &groupIndex)) return;
    if (groupIndex < 0) return;
    objsGroup = qspCurObjsGroups + groupIndex;
    if (objsGroup->UpdatedFields & QSP_OBJUPDATED_DESC)
    {
        if (!qspStrsEqual(objsGroup->Desc, objDesc))
        {
            if (!qspUpdateText(&objsGroup->Desc, objDesc)) return;
            qspCurWindowsChangedState |= QSP_WIN_OBJS;
        }
    }
    else
    {
        if (!qspUpdateText(&objsGroup->Desc, objDesc)) return;
        objsGroup->UpdatedFields |= QSP_OBJUPDATED_DESC;
        qspCurWindowsChangedState |= QSP_WIN_OBJS;
    }
    if (toUpdateImage)
    {
        if (objsGroup->UpdatedFields & QSP_OBJUPDATED_IMAGE)
        {
            if (!qspStrsEqual(objsGroup->Image, objImage))
            {
                if (!qspUpdateText(&objsGroup->Image, objImage)) return;
                qspCurWindowsChangedState |= QSP_WIN_OBJS;
            }
        }
        else
        {
            if (!qspUpdateText(&objsGroup->Image, objImage)) return;
            objsGroup->UpdatedFields |= QSP_OBJUPDATED_IMAGE;
            qspCurWindowsChangedState |= QSP_WIN_OBJS;
        }
    }
}

INLINE void qspResetObjsGroupByIndex(int index)
{
    if (index >= 0 && index < qspCurObjsGroupsCount)
    {
        QSPObjsGroup *objsGroup = qspCurObjsGroups + index;
        if (objsGroup->UpdatedFields & QSP_OBJUPDATED_DESC)
        {
            qspClearText(&objsGroup->Desc);
            qspCurWindowsChangedState |= QSP_WIN_OBJS;
        }
        if (objsGroup->UpdatedFields & QSP_OBJUPDATED_IMAGE)
        {
            qspClearText(&objsGroup->Image);
            qspCurWindowsChangedState |= QSP_WIN_OBJS;
        }
        objsGroup->UpdatedFields = 0;
    }
}

INLINE QSP_BOOL qspAppendObjectsAsCode(QSPBufString *res)
{
    int i;
    QSPObj *curObj;
    QSPObjsGroup *curObjsGroup;
    /* Add objects */
    curObj = qspCurObjects;
    for (i = qspCurObjsCount; i > 0; --i, ++curObj)
    {
        if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT("ADDOBJ "))))
            return QSP_FALSE;
        if (!qspAddBufQuotedText(res, curObj->Name, QSP_STATIC_STR(QSP_DEFQUOT)))
            return QSP_FALSE;
        if (curObj->Image.Str)
        {
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT(", "))))
                return QSP_FALSE;
            if (!qspAddBufQuotedText(res, curObj->Image, QSP_STATIC_STR(QSP_DEFQUOT)))
                return QSP_FALSE;
        }
        if (!qspAddBufText(res, QSP_STATIC_STR(QSP_STRSDELIM)))
            return QSP_FALSE;
    }
    /* Update object groups */
    curObjsGroup = qspCurObjsGroups;
    for (i = qspCurObjsGroupsCount; i > 0; --i, ++curObjsGroup)
    {
        /* Check for updates since object groups exist even for unmodified objects */
        if (curObjsGroup->UpdatedFields)
        {
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT("MODOBJ "))))
                return QSP_FALSE;
            if (!qspAddBufQuotedText(res, curObjsGroup->Name, QSP_STATIC_STR(QSP_DEFQUOT)))
                return QSP_FALSE;
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT(", "))))
                return QSP_FALSE;
            if (!qspAddBufQuotedText(res, curObjsGroup->Desc, QSP_STATIC_STR(QSP_DEFQUOT)))
                return QSP_FALSE;
            if (curObjsGroup->UpdatedFields & QSP_OBJUPDATED_IMAGE)
            {
                if (!qspAddBufText(res, QSP_STATIC_STR(QSP_FMT(", "))))
                    return QSP_FALSE;
                if (!qspAddBufQuotedText(res, curObjsGroup->Image, QSP_STATIC_STR(QSP_DEFQUOT)))
                    return QSP_FALSE;
            }
            if (!qspAddBufText(res, QSP_STATIC_STR(QSP_STRSDELIM)))
                return QSP_FALSE;
        }
    }
    return QSP_TRUE;
}

QSP_BOOL qspGetAllObjectsAsCode(QSPString *res)
{
    QSPBufString buf = qspNewBufString(256);
    if (!qspAppendObjectsAsCode(&buf))
    {
        qspFreeBufString(&buf);
        return QSP_FALSE;
    }
    *res = qspBufStringToString(buf);
    return QSP_TRUE;
}

QSP_BOOL qspGetObjectInfoByIndex(int index, QSPObjectItem *info)
{
    if (index >= 0 && index < qspCurObjsCount)
    {
        int groupIndex;
        QSPObj *obj = qspCurObjects + index;
        if (!qspGetObjsGroupIndex(obj->Name, &groupIndex))
            return QSP_FALSE;
        if (groupIndex >= 0)
        {
            QSPObjsGroup *objsGroup = qspCurObjsGroups + groupIndex;
            info->Name = obj->Name;
            info->Title = ((objsGroup->UpdatedFields & QSP_OBJUPDATED_DESC) ? objsGroup->Desc : obj->Name);
            info->Image = ((objsGroup->UpdatedFields & QSP_OBJUPDATED_IMAGE) ? objsGroup->Image : obj->Image);
        }
        else
        {
            info->Name = obj->Name;
            info->Title = obj->Name;
            info->Image = obj->Image;
        }
        return QSP_TRUE;
    }
    return QSP_FALSE;
}

void qspStatementAddObject(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    QSPString objImage = (count >= 2 && qspIsAnyString(QSP_STR(args[1]))) ? QSP_STR(args[1]) : qspNullString;
    if (count == 3)
    {
        int objPos = qspClampNum(QSP_NUM(args[2]), 1, qspCurObjsCount + 1);
        qspAddObjectWithEvent(QSP_STR(args[0]), objImage, objPos - 1);
    }
    else
        qspAddObjectWithEvent(QSP_STR(args[0]), objImage, qspCurObjsCount);
}

void qspStatementDelObj(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT extArg)
{
    switch (extArg)
    {
    case QSP_STAT_DELOBJ:
        {
            int maxObjects = (count == 2 ? QSP_TOINT(QSP_NUM(args[1])) : 1);
            qspClearObjectsByNameWithEvents(QSP_STR(args[0]), maxObjects);
            break;
        }
    case QSP_STAT_KILLOBJ:
        if (count)
        {
            int objPos = qspClampNum(QSP_NUM(args[0]), 0, qspCurObjsCount + 1);
            qspRemoveObjectByIndexWithEvent(objPos - 1);
        }
        else
            qspClearAllObjectsWithEvents();
        break;
    }
}

void qspStatementModObj(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    if (count == 3)
    {
        QSPString objImage = (qspIsAnyString(QSP_STR(args[2])) ? QSP_STR(args[2]) : qspNullString);
        qspUpdateObjsGroup(QSP_STR(args[0]), QSP_STR(args[1]), objImage, QSP_TRUE);
    }
    else
        qspUpdateObjsGroup(QSP_STR(args[0]), QSP_STR(args[1]), qspNullString, QSP_FALSE);
}

void qspStatementResetObj(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    int groupIndex;
    if (count)
    {
        if (!qspGetObjsGroupIndex(QSP_STR(args[0]), &groupIndex))
            return;
        qspResetObjsGroupByIndex(groupIndex);
    }
    else
    {
        for (groupIndex = 0; groupIndex < qspCurObjsGroupsCount; ++groupIndex)
            qspResetObjsGroupByIndex(groupIndex);
    }
}

void qspStatementUnSelect(QSPVariant *QSP_UNUSED(args), QSP_TINYINT QSP_UNUSED(count), QSP_TINYINT QSP_UNUSED(extArg))
{
    qspCurSelObject = -1;
}
