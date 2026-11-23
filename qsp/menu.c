/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "menu.h"
#include "callbacks.h"
#include "common.h"
#include "errors.h"
#include "locations.h"
#include "text.h"
#include "variables.h"
#include "variant.h"

INLINE void qspFreeMenuItems(QSPListItem *items, int count);
INLINE void qspFreeMenuLocs(QSPString *locs, int count);

INLINE void qspFreeMenuItems(QSPListItem *items, int count)
{
    QSPListItem *curItem;
    for (curItem = items; count > 0; --count, ++curItem)
    {
        qspFreeString(&curItem->Name);
        qspFreeString(&curItem->Image);
    }
}

INLINE void qspFreeMenuLocs(QSPString *locs, int count)
{
    QSPString *curLoc;
    for (curLoc = locs; count > 0; --count, ++curLoc)
        qspFreeString(curLoc);
}

void qspStatementShowMenu(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    QSPVariant *curItem;
    int ind, itemsCount, maxItems;
    QSPListItem menuItems[QSP_MAXMENUITEMS];
    QSPString menuLocs[QSP_MAXMENUITEMS], itemName, itemLocation, itemImage, str;
    QSPTuple tuple;
    QSP_CHAR *pos, *pos2;
    QSPVarData *varData = qspVarDataByArg(args, QSP_FALSE, 0);
    if (!varData) return;
    if (count >= 2)
        ind = qspClampNum(QSP_NUM(args[1]), 0, varData->ValsCount);
    else
        ind = 0;
    if (count == 3)
        maxItems = qspClampNum(QSP_NUM(args[2]), 0, varData->ValsCount);
    else
        maxItems = varData->ValsCount;
    itemsCount = 0;
    for (curItem = varData->Values + ind; ind < varData->ValsCount; ++ind, ++curItem)
    {
        if (itemsCount == maxItems) break;
        itemName = itemLocation = itemImage = qspNullString;
        switch (QSP_BASETYPE(curItem->Type))
        {
        case QSP_TYPE_UNDEF:
            break; /* stops collecting items */
        case QSP_TYPE_TUPLE:
            tuple = QSP_PTUPLE(curItem);
            if (tuple.FieldsCount < 2) break;
            if (tuple.FieldsCount >= 3)
            {
                if (!qspGetVariantAsString(&tuple.Fields[2].Value, &itemImage))
                {
                    qspFreeMenuItems(menuItems, itemsCount);
                    qspFreeMenuLocs(menuLocs, itemsCount);
                    return;
                }
                if (!qspIsAnyString(itemImage)) qspClearText(&itemImage);
            }
            if (!qspGetVariantAsString(&tuple.Fields[0].Value, &itemName))
            {
                qspFreeString(&itemImage);
                qspFreeMenuItems(menuItems, itemsCount);
                qspFreeMenuLocs(menuLocs, itemsCount);
                return;
            }
            if (!qspGetVariantAsString(&tuple.Fields[1].Value, &itemLocation))
            {
                qspFreeString(&itemName);
                qspFreeString(&itemImage);
                qspFreeMenuItems(menuItems, itemsCount);
                qspFreeMenuLocs(menuLocs, itemsCount);
                return;
            }
            break;
        case QSP_TYPE_STR:
            str = QSP_PSTR(curItem);
            if (!qspIsAnyString(str)) break;
            if (!(pos2 = qspStrLastChar(str, QSP_MENUDELIM_CHAR)))
            {
                qspSetError(QSP_ERR_COLONNOTFOUND);
                qspFreeMenuItems(menuItems, itemsCount);
                qspFreeMenuLocs(menuLocs, itemsCount);
                return;
            }
            if ((pos = qspStrLastChar(qspStringFromPair(str.Str, pos2), QSP_MENUDELIM_CHAR)))
            {
                if (!qspCopyToNewText(qspStringFromPair(str.Str, pos), &itemName))
                {
                    qspFreeMenuItems(menuItems, itemsCount);
                    qspFreeMenuLocs(menuLocs, itemsCount);
                    return;
                }
                if (!qspCopyToNewText(qspStringFromPair(pos + QSP_STATIC_LEN(QSP_MENUDELIM), pos2), &itemLocation))
                {
                    qspFreeString(&itemName);
                    qspFreeMenuItems(menuItems, itemsCount);
                    qspFreeMenuLocs(menuLocs, itemsCount);
                    return;
                }
                itemImage = qspStringFromPair(pos2 + QSP_STATIC_LEN(QSP_MENUDELIM), str.End);
                if (qspIsAnyString(itemImage))
                {
                    if (!qspCopyToNewText(itemImage, &itemImage))
                    {
                        qspFreeString(&itemName);
                        qspFreeString(&itemLocation);
                        qspFreeMenuItems(menuItems, itemsCount);
                        qspFreeMenuLocs(menuLocs, itemsCount);
                        return;
                    }
                }
                else
                    itemImage = qspNullString;
            }
            else
            {
                if (!qspCopyToNewText(qspStringFromPair(str.Str, pos2), &itemName))
                {
                    qspFreeMenuItems(menuItems, itemsCount);
                    qspFreeMenuLocs(menuLocs, itemsCount);
                    return;
                }
                if (!qspCopyToNewText(qspStringFromPair(pos2 + QSP_STATIC_LEN(QSP_MENUDELIM), str.End), &itemLocation))
                {
                    qspFreeString(&itemName);
                    qspFreeMenuItems(menuItems, itemsCount);
                    qspFreeMenuLocs(menuLocs, itemsCount);
                    return;
                }
            }
            break;
        }
        if (qspIsEmpty(itemName) && qspIsEmpty(itemLocation))
        {
            qspFreeString(&itemName);
            qspFreeString(&itemLocation);
            qspFreeString(&itemImage);
            break;
        }
        if (itemsCount == QSP_MAXMENUITEMS)
        {
            qspSetError(QSP_ERR_CANTADDMENUITEM);
            qspFreeString(&itemName);
            qspFreeString(&itemLocation);
            qspFreeString(&itemImage);
            qspFreeMenuItems(menuItems, itemsCount);
            qspFreeMenuLocs(menuLocs, itemsCount);
            return;
        }
        menuItems[itemsCount].Name = itemName;
        menuItems[itemsCount].Image = itemImage;
        menuLocs[itemsCount] = itemLocation;
        ++itemsCount;
    }
    if (itemsCount)
    {
        int oldLocationState = qspLocationState;
        ind = qspCallShowMenu(menuItems, itemsCount);
        qspFreeMenuItems(menuItems, itemsCount);
        if (qspLocationState != oldLocationState)
        {
            qspFreeMenuLocs(menuLocs, itemsCount);
            return;
        }
        if (ind >= 0 && ind < itemsCount)
        {
            QSPVariant arg = qspNumVariant(ind + 1);
            qspExecLocByNameWithArgs(menuLocs[ind], &arg, 1, QSP_FALSE, 0);
        }
        qspFreeMenuLocs(menuLocs, itemsCount);
    }
}
