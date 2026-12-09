/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "variables.h"
#include "codetools.h"
#include "coding.h"
#include "common.h"
#include "errors.h"
#include "locations.h"
#include "mathops.h"
#include "memory.h"
#include "regexp.h"
#include "statements.h"

QSPVar *qspGlobalVars = 0;
int qspGlobalVarsCount = 0;
int qspGlobalVarsCapacity = 0;

static QSPVar qspNullVar;

/* Special variables */
static int qspArgsNameIndex = 0;
static int qspResultNameIndex = 0;

/* Local variables */
QSPVar *qspLocalVars = 0; /* all local variables */
int qspLocalVarsCount = 0;
int qspLocalVarsCapacity = 0;
int qspLocalScopeBase = 0; /* defines the current local scope (index in qspLocalVars) */
int qspLocalVarsBase = 0; /* local variables below it are hidden from the running code */
int qspLocalVarsGeneration = 0; /* current generation */

QSP_TINYINT qspSpecToBaseTypeTable[128];

INLINE int qspValuePositionsAscCompare(const void *arg1, const void *arg2);
INLINE int qspValuePositionsDescCompare(const void *arg1, const void *arg2);
INLINE QSP_BOOL qspGetArrayValsType(QSPVarData *varData, QSP_TINYINT *valsType);
INLINE void qspInitVar(QSPVar *var, int nameIndex);
INLINE QSPVar *qspGetGlobalVar(int nameIndex);
INLINE void qspUpdateGlobalVarPosition(QSPVar *var);
INLINE QSP_BOOL qspRebuildGlobalVars(int newCapacity);
INLINE QSPVar *qspCreateGlobalVar(int nameIndex);
INLINE QSPVar *qspAddGlobalVar(int nameIndex);
INLINE QSPVar *qspCreateLocalVar(QSPVar *globalVar);
INLINE void qspReleaseLocalVars(int varsBase);
INLINE void qspReleaseSharedVarData(QSPSharedVarData *sharedData);
INLINE void qspResetVar(QSPVar *var);
INLINE QSPSharedVarData *qspShareVarByArg(QSPVariant *arg);
INLINE void qspMoveReferenceToVar(QSPVar *var, QSPSharedVarData *sharedData);
INLINE QSPVar *qspAddLocalVar(int nameIndex);
INLINE QSP_BOOL qspFillVarValues(QSPVarData *varData, QSPVariant *vals, int count, QSP_BOOL toMove);
INLINE QSP_BOOL qspFillVarKeys(QSPVarData *varData, QSPVarKey *keys, int count, int valIndexOffset, QSP_BOOL toMove);
INLINE QSPVar *qspVarReference(int nameIndex, QSP_BOOL toCreate);
INLINE QSPVarData *qspVarData(int nameIndex, QSP_BOOL toCreate);
INLINE QSP_BOOL qspGetVarNameIndex(QSPString name, QSP_BOOL toIntern, QSP_TINYINT *varType, int *nameIndex);
INLINE int *qspGetVarKeySlot(QSPVarData *varData, QSPVariant *key, unsigned int hash);
INLINE int *qspGetEmptyVarKeySlot(QSPVarData *varData, unsigned int hash);
INLINE int *qspGetVarKeySlotByIndex(QSPVarData *varData, int keyIndex);
INLINE void qspRebuildVarKeysSlots(QSPVarData *varData);
INLINE QSP_BOOL qspResizeVarKeys(QSPVarData *varData, int newCapacity);
INLINE void qspRemoveVarKey(QSPVarData *varData, int keyIndex);
INLINE void qspMoveVarKey(QSPVarData *varData, int keyIndex, int newKeyIndex);
INLINE QSP_BOOL qspMoveVarItem(QSPVarData *varData, int valIndex, int newIndex);
INLINE void qspRemoveVarItem(QSPVarData *varData, int valIndex);
INLINE int qspGetVarKeyLowerBound(QSPVarData *varData, int valIndex);
INLINE QSP_BOOL qspIsPosIndex(QSPVariant *index);
INLINE int qspReserveVarItemIndex(QSPVarData *varData, QSPVariant index);
INLINE QSP_BOOL qspResolveTarget(QSPCachedTarget *target, QSP_BOOL toCreate, QSPResolvedTarget *res);
INLINE void qspFreeResolvedTarget(QSPResolvedTarget *resolved, QSPCachedTarget *target);
INLINE QSP_BOOL qspGetVarItemValue(QSPVarData *varData, int valIndex, QSP_TINYINT varType, QSPVariant *res);
INLINE QSP_BOOL qspGetVarItemFieldValue(QSPVarData *varData, int valIndex, QSP_TINYINT varType, QSPField *fields, int count, QSPVariant *res);
INLINE void qspResetTargetValue(QSPCachedTarget *target);
INLINE QSPVariant *qspReserveVarItem(QSPVarData *varData, int valIndex);
INLINE void qspSetVarItemValue(QSPVarData *varData, int valIndex, QSPVariant *val);
INLINE void qspSetVarItemFieldValue(QSPVarData *varData, int valIndex, QSPField *fields, int count, QSPVariant *val);
INLINE void qspSetVarFieldValue(QSPVarData *varData, QSPVariant index, QSP_TINYINT varType, QSPField *fields, int count, QSPVariant *val, QSP_CHAR op);
INLINE void qspSetTargetValue(QSPCachedTarget *target, QSPVariant *val, QSP_CHAR op);
INLINE void qspMoveTupleToArray(QSPVarData *dest, QSPTuple *src, int start, int count);
INLINE void qspCopyArray(QSPVarData *dest, QSPVarData *src, int start, int count);
INLINE void qspMoveArray(QSPVarData *dest, QSPVarData *src, int start, int count);
INLINE void qspSortArray(QSPVarData *varData, QSP_TINYINT varType, QSP_BOOL isAscending);
INLINE void qspSetTargetsValues(QSPCachedAssignment *assignment, QSPVariant *val, QSP_CHAR op);

void qspInitVarTypes(void)
{
    int i;
    for (i = 0; i < sizeof(qspSpecToBaseTypeTable); ++i)
        qspSpecToBaseTypeTable[i] = QSP_TYPE_UNDEF; /* no prefix: values as they are */

    qspSpecToBaseTypeTable[QSP_NUMTYPE_CHAR] = QSP_TYPE_NUM;
    qspSpecToBaseTypeTable[QSP_STRTYPE_CHAR] = QSP_TYPE_STR;
    qspSpecToBaseTypeTable[QSP_TUPLETYPE_CHAR] = QSP_TYPE_TUPLE;
}

INLINE int qspValuePositionsAscCompare(const void *arg1, const void *arg2)
{
    return qspVariantsCompare(*(QSPVariant **)arg1, *(QSPVariant **)arg2); /* base types of values should be the same */
}

INLINE int qspValuePositionsDescCompare(const void *arg1, const void *arg2)
{
    return qspVariantsCompare(*(QSPVariant **)arg2, *(QSPVariant **)arg1); /* base types of values should be the same */
}

INLINE QSP_BOOL qspGetArrayValsType(QSPVarData *varData, QSP_TINYINT *valsType)
{
    QSP_TINYINT type = QSP_TYPE_UNDEF;
    QSPVariant *curValue = varData->Values, *end = varData->Values + varData->ValsCount;
    while (curValue < end)
    {
        if (QSP_ISDEF(curValue->Type))
        {
            if (!QSP_ISDEF(type))
                type = QSP_BASETYPE(curValue->Type);
            else if (QSP_BASETYPE(curValue->Type) != type)
            {
                *valsType = QSP_TYPE_UNDEF;
                return QSP_FALSE;
            }
        }
        ++curValue;
    }
    *valsType = type;
    return QSP_TRUE;
}

INLINE void qspInitVar(QSPVar *var, int nameIndex)
{
    var->NameIndex = nameIndex;
    var->LocalIndex = 0;
    var->GlobalIndex = 0;
    var->IsRef = QSP_FALSE;
    qspInitVarData(&var->Data.Own);
}

QSP_BOOL qspInitVars(void)
{
    qspInitVar(&qspNullVar, 0);
    qspGlobalVarsCount = 0;
    qspGlobalVarsCapacity = QSP_VARSGLOBALCAPACITY;
    qspGlobalVars = (QSPVar *)malloc(QSP_SLOTSCOUNT(qspGlobalVarsCapacity) * sizeof(QSPVar));
    if (!qspGlobalVars)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    memset(qspGlobalVars, 0, QSP_SLOTSCOUNT(qspGlobalVarsCapacity) * sizeof(QSPVar));
    qspLocalVarsCount = 0;
    qspLocalVarsCapacity = QSP_VARSLOCALCAPACITY;
    qspLocalVars = (QSPVar *)malloc(qspLocalVarsCapacity * sizeof(QSPVar));
    if (!qspLocalVars)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(qspGlobalVars);
        return QSP_FALSE;
    }
    qspLocalScopeBase = 0;
    qspLocalVarsBase = 0;
    qspLocalVarsGeneration = 0;
    return QSP_TRUE;
}

void qspTerminateVars(void)
{
    /* Remove all variables & free the buffers */
    qspClearLocalVars();
    qspClearGlobalVars();
    free(qspGlobalVars);
    free(qspLocalVars);
}

void qspClearGlobalVars(void)
{
    /* Remove all global variables, variables referenced by aliases get emptied */
    QSPVar *var;
    int ind = 0, count = qspGlobalVarsCount, mask = QSP_SLOTSMASK(qspGlobalVarsCapacity);
    /* Start at empty entry, vars before the current one are in place */
    while (qspGlobalVars[ind].NameIndex) ++ind;
    while (count > 0)
    {
        ind = (ind + 1) & mask;
        var = qspGlobalVars + ind;
        if (var->NameIndex)
        {
            if (var->IsRef && var->Data.Shared->RefsCount > 1)
            {
                /* Shared variable, move it to the right position before the current one */
                qspEmptyVarData(&var->Data.Shared->Data);
                qspUpdateGlobalVarPosition(var);
            }
            else
            {
                qspResetVar(var);
                if (var->LocalIndex)
                {
                    /* Referenced by local variables, move it to the right position before the current one */
                    qspUpdateGlobalVarPosition(var);
                }
                else
                {
                    var->NameIndex = 0; /* removed vars leave empty entries */
                    --qspGlobalVarsCount;
                }
            }
            --count;
        }
    }
}

void qspClearLocalVars(void)
{
    qspReleaseLocalVars(0);
    qspLocalScopeBase = 0;
    qspLocalVarsBase = 0;
    ++qspLocalVarsGeneration;
}

void qspClearAllVars(QSP_BOOL toInit)
{
    if (!toInit)
    {
        qspClearLocalVars();
        qspClearGlobalVars();
    }
}

void qspRegisterSpecialVariables(void)
{
    qspArgsNameIndex = qspAddStaticName(QSP_STATIC_STR(QSP_VAR_ARGS));
    qspResultNameIndex = qspAddStaticName(QSP_STATIC_STR(QSP_VAR_RESULT));
}

INLINE QSPVar *qspGetGlobalVar(int nameIndex)
{
    QSPVar *var;
    int mask = QSP_SLOTSMASK(qspGlobalVarsCapacity), ind = (int)(qspGetIndexHash(nameIndex) & mask);
    while ((var = qspGlobalVars + ind)->NameIndex && var->NameIndex != nameIndex)
        ind = (ind + 1) & mask;
    return var;
}

INLINE void qspUpdateGlobalVarPosition(QSPVar *var)
{
    QSPVar *newVar, *localVar;
    int prevLocalIndex, newGlobalIndex;
    if (!var->NameIndex) return;
    newVar = qspGetGlobalVar(var->NameIndex);
    if (newVar->NameIndex) return;
    *newVar = *var;
    qspInitVar(var, 0);
    /* Update global index for the local variables */
    newGlobalIndex = (int)(newVar - qspGlobalVars) + 1;
    prevLocalIndex = newVar->LocalIndex;
    while (prevLocalIndex)
    {
        localVar = qspLocalVars + prevLocalIndex - 1;
        localVar->GlobalIndex = newGlobalIndex;
        prevLocalIndex = localVar->LocalIndex;
    }
}

INLINE QSP_BOOL qspRebuildGlobalVars(int newCapacity)
{
    int i, oldSlotsCount, newSlotsCount;
    QSPVar *oldVar, *newVars, *oldVars;
    if ((size_t)newCapacity > QSP_MAX_CAPACITY(QSPVar, QSPVar))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    newSlotsCount = QSP_SLOTSCOUNT(newCapacity);
    newVars = (QSPVar *)malloc(newSlotsCount * sizeof(QSPVar));
    if (!newVars)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    oldVars = qspGlobalVars;
    oldSlotsCount = QSP_SLOTSCOUNT(qspGlobalVarsCapacity);
    memset(newVars, 0, newSlotsCount * sizeof(QSPVar));
    qspGlobalVars = newVars;
    qspGlobalVarsCapacity = newCapacity;
    for (i = 0, oldVar = oldVars; i < oldSlotsCount; ++i, ++oldVar)
        qspUpdateGlobalVarPosition(oldVar);
    free(oldVars);
    return QSP_TRUE;
}

INLINE QSPVar *qspCreateGlobalVar(int nameIndex)
{
    if (nameIndex > 0)
    {
        QSPVar *var;
        if (qspGlobalVarsCount >= qspGlobalVarsCapacity)
        {
            if (!qspRebuildGlobalVars(qspGlobalVarsCapacity * 2))
                return 0;
        }
        var = qspGetGlobalVar(nameIndex);
        if (var->NameIndex)
        {
            qspSetError(QSP_ERR_INTERNAL);
            return 0;
        }
        qspInitVar(var, nameIndex);
        ++qspGlobalVarsCount;
        return var;
    }
    qspSetError(QSP_ERR_INTERNAL);
    return 0;
}

INLINE QSPVar *qspAddGlobalVar(int nameIndex)
{
    QSPVar *var = qspGetGlobalVar(nameIndex);
    if (!var->NameIndex)
        return qspCreateGlobalVar(nameIndex);
    return var;
}

INLINE void qspReleaseSharedVarData(QSPSharedVarData *sharedData)
{
    if (--sharedData->RefsCount == 0)
    {
        qspEmptyVarData(&sharedData->Data);
        free(sharedData);
    }
}

INLINE void qspResetVar(QSPVar *var)
{
    if (var->IsRef)
    {
        qspReleaseSharedVarData(var->Data.Shared);
        var->IsRef = QSP_FALSE;
        qspInitVarData(&var->Data.Own);
    }
    else
        qspEmptyVarData(&var->Data.Own);
}

INLINE QSPSharedVarData *qspShareVarByArg(QSPVariant *arg)
{
    QSPVar *var;
    int nameIndex;
    QSPSharedVarData *sharedData;
    if (!qspGetVarNameIndexByArg(arg, QSP_TRUE, 0, &nameIndex))
        return 0;
    if (nameIndex <= 0)
    {
        qspSetError(QSP_ERR_INCORRECTVARNAME);
        return 0;
    }
    var = qspVarReference(nameIndex, QSP_TRUE);
    if (!var) return 0;
    if (var->IsRef)
        sharedData = var->Data.Shared;
    else
    {
        sharedData = (QSPSharedVarData *)malloc(sizeof(QSPSharedVarData));
        if (!sharedData)
        {
            qspSetError(QSP_ERR_MEMORY);
            return 0;
        }
        qspMoveVarData(&var->Data.Own, &sharedData->Data);
        sharedData->RefsCount = 1;
        var->IsRef = QSP_TRUE;
        var->Data.Shared = sharedData;
    }
    ++sharedData->RefsCount; /* reference for the caller */
    return sharedData;
}

INLINE void qspMoveReferenceToVar(QSPVar *var, QSPSharedVarData *sharedData)
{
    /* The var owns the reference */
    qspResetVar(var);
    var->IsRef = QSP_TRUE;
    var->Data.Shared = sharedData;
}

INLINE QSPVar *qspCreateLocalVar(QSPVar *globalVar)
{
    QSPVar *localVar;
    if (qspLocalVarsCount >= qspLocalVarsCapacity)
    {
        QSPVar *newVars;
        size_t newCapacity = (size_t)qspLocalVarsCapacity * 2;
        if (newCapacity > QSP_MAX_ITEMS(QSPVar))
        {
            qspSetError(QSP_ERR_MEMORY);
            return 0;
        }
        newVars = (QSPVar *)realloc(qspLocalVars, newCapacity * sizeof(QSPVar));
        if (!newVars)
        {
            qspSetError(QSP_ERR_MEMORY);
            return 0;
        }
        qspLocalVars = newVars;
        qspLocalVarsCapacity = (int)newCapacity;
    }
    localVar = qspLocalVars + qspLocalVarsCount;
    localVar->NameIndex = globalVar->NameIndex;
    localVar->LocalIndex = globalVar->LocalIndex;
    localVar->GlobalIndex = (int)(globalVar - qspGlobalVars) + 1;
    localVar->IsRef = QSP_FALSE;
    qspInitVarData(&localVar->Data.Own);
    globalVar->LocalIndex = ++qspLocalVarsCount; /* 1-based */
    return localVar;
}

INLINE void qspReleaseLocalVars(int varsBase)
{
    /* Restore previous bindings in reverse order */
    QSPVar *globalVar, *localVar = qspLocalVars + qspLocalVarsCount - 1;
    while (qspLocalVarsCount > varsBase)
    {
        globalVar = qspGlobalVars + localVar->GlobalIndex - 1;
        globalVar->LocalIndex = localVar->LocalIndex;
        qspResetVar(localVar);
        --qspLocalVarsCount;
        --localVar;
    }
}

int qspAllocateLocalScope(void)
{
    int oldLocalScopeBase = qspLocalScopeBase;
    qspLocalScopeBase = qspLocalVarsCount;
    return oldLocalScopeBase;
}

void qspReleaseLocalScope(int oldLocalScopeBase)
{
    qspReleaseLocalVars(qspLocalScopeBase);
    qspLocalScopeBase = oldLocalScopeBase;
}

void qspRestoreLocalScope(int oldLocalVarsCount, int oldLocalScopeBase, int oldLocalVarsBase)
{
    qspReleaseLocalVars(oldLocalVarsCount);
    qspLocalScopeBase = oldLocalScopeBase;
    qspLocalVarsBase = oldLocalVarsBase;
}

INLINE QSPVar *qspAddLocalVar(int nameIndex)
{
    /* Check if the variable already exists in the current scope */
    QSPVar *globalVar = qspGetGlobalVar(nameIndex);
    if (globalVar->LocalIndex > qspLocalScopeBase)
        return qspLocalVars + globalVar->LocalIndex - 1;

    /* It doesn't exist yet, so we have to add it */
    if (qspLocalVarsCount - qspLocalScopeBase >= QSP_MAXLOCALVARS)
    {
        qspSetError(QSP_ERR_TOOMANYVARS);
        return 0;
    }
    if (!globalVar->NameIndex)
    {
        if (qspGlobalVarsCount >= QSP_MAXGLOBALVARS)
        {
            qspSetError(QSP_ERR_TOOMANYVARS);
            return 0;
        }
        globalVar = qspCreateGlobalVar(nameIndex);
        if (!globalVar) return 0;
    }
    return qspCreateLocalVar(globalVar);
}

QSPVarData *qspAddGlobalVarByName(QSPString name)
{
    int nameIndex;
    QSPVar *var;
    if (!qspGetExactVarNameIndex(name, QSP_TRUE, 0, &nameIndex)) /* validates the name */
        return 0;
    if (nameIndex <= 0)
    {
        qspSetError(QSP_ERR_INCORRECTVARNAME);
        return 0;
    }
    var = qspAddGlobalVar(nameIndex);
    if (!var) return 0;
    return qspGetVarData(var);
}

INLINE QSP_BOOL qspFillVarValues(QSPVarData *varData, QSPVariant *vals, int count, QSP_BOOL toMove)
{
    int i;
    QSPVariant *values;
    if (!count) return QSP_TRUE;
    values = (QSPVariant *)malloc(count * sizeof(QSPVariant));
    if (!values)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    if (toMove)
    {
        for (i = 0; i < count; ++i)
            qspMoveToNewVariant(vals + i, values + i);
    }
    else
    {
        for (i = 0; i < count; ++i)
        {
            if (!qspCopyToNewVariant(vals + i, values + i))
            {
                qspFreeVariants(values, i);
                free(values);
                return QSP_FALSE;
            }
        }
    }
    varData->Values = values;
    varData->ValsCapacity = varData->ValsCount = count;
    return QSP_TRUE;
}

INLINE QSP_BOOL qspFillVarKeys(QSPVarData *varData, QSPVarKey *keys, int count, int valIndexOffset, QSP_BOOL toMove)
{
    int i, capacity, *slots;
    QSPVarKey *newKeys;
    if (!count) return QSP_TRUE;
    capacity = QSP_VARSKEYSCAPACITY;
    while (capacity < count) capacity *= 2;
    if ((size_t)capacity > QSP_MAX_CAPACITY(QSPVarKey, int))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    slots = (int *)malloc(QSP_SLOTSCOUNT(capacity) * sizeof(int));
    if (!slots)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    newKeys = (QSPVarKey *)malloc(capacity * sizeof(QSPVarKey));
    if (!newKeys)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(slots);
        return QSP_FALSE;
    }
    if (toMove)
    {
        for (i = 0; i < count; ++i)
        {
            qspMoveToNewVariant(&keys[i].Key, &newKeys[i].Key);
            newKeys[i].Hash = keys[i].Hash;
            newKeys[i].Index = keys[i].Index - valIndexOffset;
        }
    }
    else
    {
        for (i = 0; i < count; ++i)
        {
            if (!qspCopyToNewVariant(&keys[i].Key, &newKeys[i].Key))
            {
                while (--i >= 0)
                    qspFreeVariant(&newKeys[i].Key);
                free(slots);
                free(newKeys);
                return QSP_FALSE;
            }
            newKeys[i].Hash = keys[i].Hash;
            newKeys[i].Index = keys[i].Index - valIndexOffset;
        }
    }
    varData->Keys = newKeys;
    varData->KeysSlots = slots;
    varData->KeysCount = count;
    varData->KeysCapacity = capacity;
    qspRebuildVarKeysSlots(varData);
    return QSP_TRUE;
}

QSP_BOOL qspAllocateLocalScopeWithArgs(QSPVariant *args, int count, QSP_BOOL toMove, int *oldLocalScopeBase)
{
    QSPVar *var, *globalVar;
    *oldLocalScopeBase = qspAllocateLocalScope();

    globalVar = qspAddGlobalVar(qspArgsNameIndex);
    if (!globalVar) return QSP_FALSE;
    var = qspCreateLocalVar(globalVar);
    if (!var) return QSP_FALSE;
    if (!qspFillVarValues(qspGetVarData(var), args, count, toMove)) return QSP_FALSE;

    globalVar = qspAddGlobalVar(qspResultNameIndex);
    if (!globalVar) return QSP_FALSE;
    if (!qspCreateLocalVar(globalVar))
        return QSP_FALSE;
    return QSP_TRUE;
}

QSP_BOOL qspSetArgs(QSPVariant *args, int count)
{
    QSPVarData newData, *varData;
    QSPVar *var = qspAddGlobalVar(qspArgsNameIndex);
    if (!var) return QSP_FALSE;
    qspInitVarData(&newData);
    if (!qspFillVarValues(&newData, args, count, QSP_FALSE)) return QSP_FALSE;
    varData = qspGetVarData(var);
    qspEmptyVarData(varData);
    qspMoveVarData(&newData, varData);
    return QSP_TRUE;
}

QSP_BOOL qspApplyResult(QSPVariant *res)
{
    QSPVarData *varData = qspVarData(qspResultNameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;

    if (varData->ValsCount)
        return qspCopyToNewVariant(varData->Values, res);

    qspInitVariant(res, QSP_TYPE_UNDEF);
    return QSP_TRUE;
}

int qspHideLocalVars(void)
{
    int oldLocalVarsBase = qspLocalVarsBase;
    qspLocalVarsBase = qspLocalVarsCount;
    return oldLocalVarsBase;
}

void qspRestoreHiddenLocalVars(int oldLocalVarsBase)
{
    /* Local scopes should be released already */
    qspLocalVarsBase = oldLocalVarsBase;
}

INLINE QSPVar *qspVarReference(int nameIndex, QSP_BOOL toCreate)
{
    QSPVar *var = qspGetGlobalVar(nameIndex);
    if (var->NameIndex)
    {
        /* Local variable with this name hides the global one */
        if (var->LocalIndex > qspLocalVarsBase)
            return qspLocalVars + var->LocalIndex - 1;
        return var;
    }

    if (toCreate)
    {
        /* Create it in the global scope */
        if (qspGlobalVarsCount >= QSP_MAXGLOBALVARS)
        {
            qspSetError(QSP_ERR_TOOMANYVARS);
            return 0;
        }
        return qspCreateGlobalVar(nameIndex);
    }
    return &qspNullVar;
}

INLINE QSPVarData *qspVarData(int nameIndex, QSP_BOOL toCreate)
{
    QSPVar *var = qspVarReference(nameIndex, toCreate);
    return (var ? qspGetVarData(var) : 0);
}

QSP_BOOL qspFindVarDataByName(QSPString name, QSPVarData **res)
{
    int nameIndex;
    if (!qspGetVarNameIndex(name, QSP_FALSE, 0, &nameIndex))
        return QSP_FALSE;
    if (!nameIndex)
    {
        *res = 0;
        return QSP_TRUE;
    }
    if (nameIndex < 0) /* fast track */
    {
        *res = qspGetVarData(&qspNullVar);
        return QSP_TRUE;
    }
    *res = qspVarData(nameIndex, QSP_FALSE);
    return QSP_TRUE;
}

QSPVarData *qspVarDataByArg(QSPVariant *arg, QSP_BOOL toCreate, QSP_TINYINT *varType)
{
    int nameIndex;
    if (!qspGetVarNameIndexByArg(arg, toCreate, varType, &nameIndex))
        return 0;
    if (!nameIndex)
    {
        qspSetError(QSP_ERR_INCORRECTVARNAME);
        return 0;
    }
    return qspVarData(nameIndex, toCreate);
}

QSP_BOOL qspGetExactVarNameIndex(QSPString name, QSP_BOOL toIntern, QSP_TINYINT *varType, int *nameIndex)
{
    unsigned int nameHash;
    QSPString plainName = qspPrepareVarName(name, &nameHash); /* validates the name */
    if (qspIsEmpty(plainName))
    {
        *nameIndex = 0;
        return QSP_TRUE;
    }
    if (!qspGetExactNameIndex(plainName, nameHash, toIntern, nameIndex))
        return QSP_FALSE;
    if (varType) *varType = qspGetVarType(name);
    return QSP_TRUE;
}

INLINE QSP_BOOL qspGetVarNameIndex(QSPString name, QSP_BOOL toIntern, QSP_TINYINT *varType, int *nameIndex)
{
    QSPString upperName;
    name = qspDelSpc(name);
    if (!qspUpperText(name, &upperName))
        return QSP_FALSE;
    if (!qspGetExactVarNameIndex(upperName, toIntern, varType, nameIndex))
    {
        qspFreeNewString(&upperName, &name);
        return QSP_FALSE;
    }
    qspFreeNewString(&upperName, &name);
    return QSP_TRUE;
}

QSP_BOOL qspGetVarNameIndexByArg(QSPVariant *arg, QSP_BOOL toIntern, QSP_TINYINT *varType, int *nameIndex)
{
    switch (QSP_BASETYPE(arg->Type))
    {
    case QSP_TYPE_VARREF:
        if (varType) *varType = QSP_PVARTYPE(arg);
        *nameIndex = QSP_PINDEX(arg);
        return QSP_TRUE;
    case QSP_TYPE_STR:
        return qspGetVarNameIndex(QSP_PSTR(arg), toIntern, varType, nameIndex);
    }
    *nameIndex = 0;
    return QSP_TRUE;
}

INLINE int *qspGetVarKeySlot(QSPVarData *varData, QSPVariant *key, unsigned int hash)
{
    QSPVarKey *curKey;
    int *slot, mask = QSP_SLOTSMASK(varData->KeysCapacity), ind = (int)(hash & mask);
    while (*(slot = varData->KeysSlots + ind) >= 0)
    {
        curKey = varData->Keys + *slot;
        if (curKey->Hash == hash && qspVariantKeysEqual(&curKey->Key, key))
            return slot;
        ind = (ind + 1) & mask;
    }
    return slot;
}

INLINE int *qspGetEmptyVarKeySlot(QSPVarData *varData, unsigned int hash)
{
    int mask = QSP_SLOTSMASK(varData->KeysCapacity), ind = (int)(hash & mask);
    while (varData->KeysSlots[ind] >= 0)
        ind = (ind + 1) & mask;
    return varData->KeysSlots + ind;
}

INLINE int *qspGetVarKeySlotByIndex(QSPVarData *varData, int keyIndex)
{
    int mask = QSP_SLOTSMASK(varData->KeysCapacity), ind = (int)(varData->Keys[keyIndex].Hash & mask);
    while (varData->KeysSlots[ind] != keyIndex)
        ind = (ind + 1) & mask;
    return varData->KeysSlots + ind;
}

INLINE void qspRebuildVarKeysSlots(QSPVarData *varData)
{
    int i, *slot, keysCount = varData->KeysCount, slotsCount = QSP_SLOTSCOUNT(varData->KeysCapacity);
    for (i = 0; i < slotsCount; ++i)
        varData->KeysSlots[i] = -1;
    for (i = 0; i < keysCount; ++i)
    {
        slot = qspGetEmptyVarKeySlot(varData, varData->Keys[i].Hash);
        *slot = i;
    }
}

INLINE QSP_BOOL qspResizeVarKeys(QSPVarData *varData, int newCapacity)
{
    int *slots;
    QSPVarKey *keys;
    if ((size_t)newCapacity > QSP_MAX_CAPACITY(QSPVarKey, int))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    slots = (int *)malloc(QSP_SLOTSCOUNT(newCapacity) * sizeof(int)); /* the slots get rebuilt */
    if (!slots)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    keys = (QSPVarKey *)realloc(varData->Keys, newCapacity * sizeof(QSPVarKey));
    if (!keys)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(slots);
        return QSP_FALSE;
    }
    if (varData->KeysSlots) free(varData->KeysSlots);
    varData->Keys = keys;
    varData->KeysSlots = slots;
    varData->KeysCapacity = newCapacity;
    qspRebuildVarKeysSlots(varData);
    return QSP_TRUE;
}

QSPVarKey *qspAddVarKey(QSPVarData *varData, unsigned int hash, int valIndex)
{
    int *slot;
    QSPVarKey *key;
    if (valIndex < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return 0;
    }
    if (varData->KeysCount >= varData->KeysCapacity)
    {
        int newCapacity = (varData->KeysCapacity ? varData->KeysCapacity * 2 : QSP_VARSKEYSCAPACITY);
        if (!qspResizeVarKeys(varData, newCapacity))
            return 0;
    }
    if (!qspReserveVarItem(varData, valIndex)) /* make sure the item exists */
        return 0;
    slot = qspGetEmptyVarKeySlot(varData, hash);
    *slot = varData->KeysCount; /* store the new key index */
    key = varData->Keys + varData->KeysCount;
    key->Hash = hash;
    key->Index = valIndex;
    ++varData->KeysCount;
    return key;
}

INLINE void qspRemoveVarKey(QSPVarData *varData, int keyIndex)
{
    int lastKeyIndex, mask, curInd, curKeyIndex, *slot, *slots;
    if (keyIndex < 0 || keyIndex >= varData->KeysCount) return;
    /* Remove the key & empty the slot */
    qspFreeVariant(&varData->Keys[keyIndex].Key);
    slot = qspGetVarKeySlotByIndex(varData, keyIndex);
    *slot = -1;
    /* Re-insert the following keys up to the next empty slot, lookups stop at empty slots */
    slots = varData->KeysSlots;
    mask = QSP_SLOTSMASK(varData->KeysCapacity);
    curInd = ((int)(slot - slots) + 1) & mask;
    while ((curKeyIndex = slots[curInd]) >= 0)
    {
        slots[curInd] = -1;
        slot = qspGetEmptyVarKeySlot(varData, varData->Keys[curKeyIndex].Hash);
        *slot = curKeyIndex;
        curInd = (curInd + 1) & mask;
    }
    /* The following keys move down, the slots store key indices & have to follow */
    lastKeyIndex = varData->KeysCount - 1;
    if (lastKeyIndex - keyIndex <= varData->KeysCapacity / 16)
    {
        /* Few keys follow, finding their slots is cheaper, break-even is about 1/16 */
        for (curKeyIndex = keyIndex + 1; curKeyIndex <= lastKeyIndex; ++curKeyIndex)
        {
            slot = qspGetVarKeySlotByIndex(varData, curKeyIndex);
            --(*slot);
        }
    }
    else
    {
        /* Update all slots */
        int i, slotsCount = QSP_SLOTSCOUNT(varData->KeysCapacity);
        for (i = 0; i < slotsCount; ++i)
            slots[i] -= (slots[i] > keyIndex);
    }
    memmove(varData->Keys + keyIndex, varData->Keys + keyIndex + 1, (lastKeyIndex - keyIndex) * sizeof(QSPVarKey));
    varData->KeysCount = lastKeyIndex;
}

INLINE void qspMoveVarKey(QSPVarData *varData, int keyIndex, int newKeyIndex)
{
    /* It trusts the passed indices */
    QSPVarKey movedKey = varData->Keys[keyIndex];
    int *keySlot = qspGetVarKeySlotByIndex(varData, keyIndex);
    if (newKeyIndex < keyIndex)
    {
        /* Keys from new position to the old position move up */
        if (keyIndex - newKeyIndex <= varData->KeysCapacity / 16)
        {
            int *curSlot, curKeyIndex;
            for (curKeyIndex = keyIndex - 1; curKeyIndex >= newKeyIndex; --curKeyIndex)
            {
                curSlot = qspGetVarKeySlotByIndex(varData, curKeyIndex);
                ++(*curSlot);
            }
        }
        else
        {
            int i, lastKeyIndex = varData->KeysCount - 1, *slots = varData->KeysSlots, slotsCount = QSP_SLOTSCOUNT(varData->KeysCapacity);
            if (keyIndex < lastKeyIndex)
            {
                for (i = 0; i < slotsCount; ++i)
                    slots[i] += (slots[i] >= newKeyIndex && slots[i] < keyIndex);
            }
            else
            {
                for (i = 0; i < slotsCount; ++i)
                    slots[i] += (slots[i] >= newKeyIndex);
            }
        }
        memmove(varData->Keys + newKeyIndex + 1, varData->Keys + newKeyIndex, (keyIndex - newKeyIndex) * sizeof(QSPVarKey));
    }
    else
    {
        /* Keys after the old position up to the new position move down */
        if (newKeyIndex - keyIndex <= varData->KeysCapacity / 16)
        {
            int *curSlot, curKeyIndex;
            for (curKeyIndex = keyIndex + 1; curKeyIndex <= newKeyIndex; ++curKeyIndex)
            {
                curSlot = qspGetVarKeySlotByIndex(varData, curKeyIndex);
                --(*curSlot);
            }
        }
        else
        {
            int i, lastKeyIndex = varData->KeysCount - 1, *slots = varData->KeysSlots, slotsCount = QSP_SLOTSCOUNT(varData->KeysCapacity);
            if (newKeyIndex < lastKeyIndex)
            {
                for (i = 0; i < slotsCount; ++i)
                    slots[i] -= (slots[i] > keyIndex && slots[i] <= newKeyIndex);
            }
            else
            {
                for (i = 0; i < slotsCount; ++i)
                    slots[i] -= (slots[i] > keyIndex);
            }
        }
        memmove(varData->Keys + keyIndex, varData->Keys + keyIndex + 1, (newKeyIndex - keyIndex) * sizeof(QSPVarKey));
    }
    varData->Keys[newKeyIndex] = movedKey;
    *keySlot = newKeyIndex;
}

INLINE QSP_BOOL qspMoveVarItem(QSPVarData *varData, int valIndex, int newIndex)
{
    QSPVariant movedValue;
    int keyIndex, newKeyIndex, lastIndex;
    if (valIndex < 0 || newIndex < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    if (valIndex > varData->ValsCount) /* undefined item is moved */
        valIndex = varData->ValsCount;
    /* Make sure both items exist */
    lastIndex = (valIndex > newIndex ? valIndex : newIndex);
    if (!qspReserveVarItem(varData, lastIndex)) return QSP_FALSE;
    if (newIndex == valIndex) return QSP_TRUE;
    keyIndex = qspGetVarKeyIndex(varData, valIndex);
    movedValue = varData->Values[valIndex];
    if (newIndex < valIndex)
    {
        /* Items from new position to the old position move up */
        int i, startKeyIndex, endKeyIndex;
        memmove(varData->Values + newIndex + 1, varData->Values + newIndex, (valIndex - newIndex) * sizeof(QSPVariant));
        startKeyIndex = qspGetVarKeyLowerBound(varData, newIndex);
        endKeyIndex = qspGetVarKeyLowerBound(varData, valIndex);
        newKeyIndex = startKeyIndex;
        for (i = startKeyIndex; i < endKeyIndex; ++i)
            varData->Keys[i].Index++;
    }
    else
    {
        /* Items after the old position up to new position move down */
        int i, startKeyIndex, endKeyIndex;
        memmove(varData->Values + valIndex, varData->Values + valIndex + 1, (newIndex - valIndex) * sizeof(QSPVariant));
        startKeyIndex = qspGetVarKeyLowerBound(varData, valIndex + 1);
        endKeyIndex = qspGetVarKeyLowerBound(varData, newIndex + 1);
        newKeyIndex = endKeyIndex - 1;
        for (i = startKeyIndex; i < endKeyIndex; ++i)
            varData->Keys[i].Index--;
    }
    varData->Values[newIndex] = movedValue;
    if (keyIndex >= 0) /* -1 for keyless item */
    {
        qspMoveVarKey(varData, keyIndex, newKeyIndex);
        varData->Keys[newKeyIndex].Index = newIndex;
    }
    return QSP_TRUE;
}

INLINE void qspRemoveVarItem(QSPVarData *varData, int valIndex)
{
    int keyIndex, lastValIndex = varData->ValsCount - 1;
    if (valIndex < 0 || valIndex > lastValIndex) return;
    /* Move the item to the end */
    if (!qspMoveVarItem(varData, valIndex, lastValIndex)) return;
    /* Remove it */
    keyIndex = qspGetVarKeyIndex(varData, lastValIndex);
    if (keyIndex >= 0) /* -1 for keyless item */
        qspRemoveVarKey(varData, keyIndex);
    qspFreeVariant(varData->Values + lastValIndex);
    varData->ValsCount = lastValIndex;
}

INLINE int qspGetVarKeyLowerBound(QSPVarData *varData, int valIndex)
{
    /* Value index has to be validated already */
    int low, high, keysCount = varData->KeysCount, keylessCount = varData->ValsCount - keysCount;
    /* Search from valIndex - keylessCount to valIndex inclusive */
    low = (valIndex > keylessCount ? valIndex - keylessCount : 0);
    high = (valIndex < keysCount ? valIndex : keysCount);
    if (low < high)
    {
        int keyIndex;
        QSPVarKey *keys = varData->Keys;
        /* Search only when keyed and keyless items are mixed on both sides of the value index */
        if (keys[low].Index >= valIndex) return low; /* all keys from low are at or after value index */
        if (keys[high - 1].Index < valIndex) return high; /* all keys before high are before value index */
        while (low < high)
        {
            keyIndex = (low + high) / 2;
            if (keys[keyIndex].Index < valIndex)
                low = keyIndex + 1;
            else
                high = keyIndex;
        }
    }
    return low; /* the first key at or after the item */
}

int qspGetVarKeyIndex(QSPVarData *varData, int valIndex)
{
    /* Value index has to be validated already */
    int keyIndex = qspGetVarKeyLowerBound(varData, valIndex);
    if (keyIndex < varData->KeysCount && varData->Keys[keyIndex].Index == valIndex)
        return keyIndex;
    return -1;
}

INLINE QSP_BOOL qspIsPosIndex(QSPVariant *index)
{
    /* Numbers specify positions */
    switch (QSP_BASETYPE(index->Type))
    {
    case QSP_TYPE_UNDEF:
    case QSP_TYPE_NUM:
        return QSP_TRUE;
    }
    return QSP_FALSE;
}

int qspGetVarItemIndex(QSPVarData *varData, QSPVariant index)
{
    if (qspIsPosIndex(&index))
        return QSP_TOINT(QSP_NUM(index));

    if (varData->KeysCount > 0)
    {
        int *slot = qspGetVarKeySlot(varData, &index, qspGetVariantKeyHash(&index));
        if (*slot >= 0) return varData->Keys[*slot].Index;
    }
    return -1;
}

INLINE int qspReserveVarItemIndex(QSPVarData *varData, QSPVariant index)
{
    QSPVarKey *key;
    QSPVariant keyVal;
    unsigned int hash;
    if (qspIsPosIndex(&index))
        return QSP_TOINT(QSP_NUM(index));

    hash = qspGetVariantKeyHash(&index);
    if (varData->KeysCount > 0)
    {
        int *slot = qspGetVarKeySlot(varData, &index, hash);
        if (*slot >= 0) return varData->Keys[*slot].Index;
    }
    /* The key points to a new array item */
    if (!qspCopyToNewVariant(&index, &keyVal))
        return -1;
    key = qspAddVarKey(varData, hash, varData->ValsCount);
    if (!key)
    {
        qspFreeVariant(&keyVal);
        return -1;
    }
    key->Key = keyVal;
    return key->Index;
}

INLINE QSP_BOOL qspResolveTarget(QSPCachedTarget *target, QSP_BOOL toCreate, QSPResolvedTarget *res)
{
    /* Init target fields no matter what mode we use */
    if (target->Path.Str && !target->Fields && !qspParseTargetFields(target)) return QSP_FALSE;
    if (target->DynamicFields)
    {
        QSPField *fields = (QSPField *)qspAllocateMemory(target->FieldsCount * sizeof(QSPField));
        if (!fields) return QSP_FALSE;
        res->Fields = fields;
    }
    else
        res->Fields = target->Fields;

    /* The index & field names have to be calculated first */
    switch (target->Index.Type)
    {
    case QSP_ARG_NONE: /* plain variable */
        if (target->DynamicFields && !qspCalculateTargetFields(target, toCreate, res->Fields)) break;
        if (!(res->VarData = qspVarData(target->NameIndex, toCreate))) break;
        res->Index = qspNumVariant(0);
        return QSP_TRUE;
    case QSP_ARG_EMPTY: /* x[] means a new item */
        if (target->DynamicFields && !qspCalculateTargetFields(target, toCreate, res->Fields)) break;
        if (!(res->VarData = qspVarData(target->NameIndex, toCreate))) break;
        res->Index = qspNumVariant(res->VarData->ValsCount);
        return QSP_TRUE;
    default: /* regular x[expr] */
        if (!qspCalculateArgValue(&target->Index, &res->Index)) break;
        if (target->DynamicFields && !qspCalculateTargetFields(target, toCreate, res->Fields))
        {
            qspFreeVariant(&res->Index);
            break;
        }
        if (!(res->VarData = qspVarData(target->NameIndex, toCreate)))
        {
            qspFreeVariant(&res->Index);
            break;
        }
        return QSP_TRUE;
    }
    if (target->DynamicFields) qspReleaseMemory(res->Fields);
    return QSP_FALSE;
}

INLINE void qspFreeResolvedTarget(QSPResolvedTarget *resolved, QSPCachedTarget *target)
{
    if (target->DynamicFields) qspReleaseMemory(resolved->Fields);
    qspFreeVariant(&resolved->Index);
}

INLINE QSP_BOOL qspGetVarItemValue(QSPVarData *varData, int valIndex, QSP_TINYINT varType, QSPVariant *res)
{
    QSPVariant *value = ((valIndex >= 0 && valIndex < varData->ValsCount) ? varData->Values + valIndex : 0);
    return qspInitVariantFrom(res, value, varType);
}

INLINE QSP_BOOL qspGetVarItemFieldValue(QSPVarData *varData, int valIndex, QSP_TINYINT varType, QSPField *fields, int count, QSPVariant *res)
{
    QSPVariant *value = ((valIndex >= 0 && valIndex < varData->ValsCount) ? varData->Values + valIndex : 0);
    value = qspGetTupleFieldValueByPath(value, fields, count);
    return qspInitVariantFrom(res, value, varType);
}

QSP_BOOL qspGetVarValueByIndex(int nameIndex, QSP_TINYINT varType, QSPVariant index, QSPVariant *res)
{
    int arrIndex;
    QSPVarData *varData = qspVarData(nameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;
    arrIndex = qspGetVarItemIndex(varData, index);
    return qspGetVarItemValue(varData, arrIndex, varType, res);
}

QSP_BOOL qspGetFirstVarValue(int nameIndex, QSP_TINYINT varType, QSPVariant *res)
{
    QSPVarData *varData = qspVarData(nameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;
    return qspGetVarItemValue(varData, 0, varType, res);
}

QSP_BOOL qspGetLastVarValue(int nameIndex, QSP_TINYINT varType, QSPVariant *res)
{
    QSPVarData *varData = qspVarData(nameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;
    return qspGetVarItemValue(varData, varData->ValsCount - 1, varType, res);
}

QSP_BOOL qspGetVarFieldValueByIndex(int nameIndex, QSP_TINYINT varType, QSPVariant index, QSPField *fields, int count, QSPVariant *res)
{
    int arrIndex;
    QSPVarData *varData = qspVarData(nameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;
    arrIndex = qspGetVarItemIndex(varData, index);
    return qspGetVarItemFieldValue(varData, arrIndex, varType, fields, count, res);
}

QSP_BOOL qspGetFirstVarFieldValue(int nameIndex, QSP_TINYINT varType, QSPField *fields, int count, QSPVariant *res)
{
    QSPVarData *varData = qspVarData(nameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;
    return qspGetVarItemFieldValue(varData, 0, varType, fields, count, res);
}

QSP_BOOL qspGetLastVarFieldValue(int nameIndex, QSP_TINYINT varType, QSPField *fields, int count, QSPVariant *res)
{
    QSPVarData *varData = qspVarData(nameIndex, QSP_FALSE);
    if (!varData) return QSP_FALSE;
    return qspGetVarItemFieldValue(varData, varData->ValsCount - 1, varType, fields, count, res);
}

QSP_BOOL qspGetVarValueByArg(QSPVariant *arg, QSPVariant index, QSPVariant *res)
{
    int arrIndex;
    QSP_TINYINT varType;
    QSPVarData *varData = qspVarDataByArg(arg, QSP_FALSE, &varType);
    if (!varData) return QSP_FALSE;
    arrIndex = qspGetVarItemIndex(varData, index);
    return qspGetVarItemValue(varData, arrIndex, varType, res);
}

QSP_BOOL qspGetFieldNameIndex(QSPString name, QSP_BOOL toIntern, int *nameIndex)
{
    /* Any text except the empty one can be a field name */
    if (qspIsEmpty(name))
    {
        qspSetError(QSP_ERR_INCORRECTFIELDNAME);
        return QSP_FALSE;
    }
    return qspGetNameIndex(name, toIntern, nameIndex);
}

QSP_BOOL qspInitPlainField(QSPField *field, QSPString name)
{
    QSPString fieldName = qspPrepareVarName(name, 0); /* validates the name */
    if (qspIsEmpty(fieldName) || qspIsInClass(*fieldName.Str, QSP_CHAR_TYPEPREFIX))
    {
        /* Field names can't double the type prefix */
        qspSetError(QSP_ERR_INCORRECTFIELDNAME);
        return QSP_FALSE;
    }
    field->Value = qspGetEmptyVariant(qspGetVarType(name)); /* type of value if the field is missing */
    return qspGetFieldNameIndex(fieldName, QSP_TRUE, &field->NameIndex);
}

QSP_BOOL qspInitQuotedField(QSPField *field, QSPString name, QSP_TINYINT fieldType)
{
    field->Value = qspGetEmptyVariant(fieldType); /* type of value if the field is missing */
    if (qspStrStr(name, QSP_STATIC_STR(QSP_LSUBEX)))
    {
        field->NameIndex = -1; /* calculated on every usage */
        return QSP_TRUE;
    }
    return qspGetFieldNameIndex(name, QSP_TRUE, &field->NameIndex);
}

QSP_BOOL qspParseFieldName(QSPString *s, QSPField *field, QSPString *code)
{
    QSPString name;
    QSP_CHAR *namePos = s->Str;
    /* Type prefix of a quoted name is outside the quotes */
    if (namePos < s->End && qspIsInClass(*namePos, QSP_CHAR_TYPEPREFIX)) ++namePos;
    if (namePos < s->End && qspIsInClass(*namePos, QSP_CHAR_QUOT))
    {
        QSP_TINYINT fieldType = qspGetVarType(*s);
        s->Str = namePos;
        if (!qspUnquoteToNewText(s, &name)) return QSP_FALSE;
        if (!qspInitQuotedField(field, name, fieldType))
        {
            qspFreeString(&name);
            return QSP_FALSE;
        }
        qspFreeString(&name);
        *code = qspStringFromPair(namePos, s->Str);
        return QSP_TRUE;
    }
    /* Plain name with its own type prefix */
    *code = qspNullString;
    name = qspParseToDelim(s, QSP_CHAR_DELIM | QSP_CHAR_FIELDREF);
    return qspInitPlainField(field, name);
}

int qspParseFieldsPath(QSPString *s, QSP_TINYINT varType, QSPField *fields, QSPString *dynamicNames)
{
    QSP_TINYINT fieldType;
    int count = 0;
    while (1)
    {
        if (count == QSP_MAXMATHOPARGS)
        {
            qspSetError(QSP_ERR_COMPLEXEXPRESSION);
            return -1;
        }
        qspSkipSpaces(s);
        if (!qspParseFieldName(s, fields + count, dynamicNames + count))
            return -1;
        fieldType = fields[count].Value.Type; /* specified type prefix */
        ++count;
        qspSkipSpaces(s);
        if (!qspParseChar(s, QSP_FIELDDELIM_CHAR)) break;
        if (QSP_ISDEF(fieldType) && fieldType != QSP_TYPE_TUPLE)
        {
            qspSetError(QSP_ERR_INCORRECTFIELDNAME); /* we don't allow scalar value prefixes in between */
            return -1;
        }
    }
    if (QSP_ISDEF(varType) && QSP_ISDEF(fieldType) && fieldType != varType)
    {
        qspSetError(QSP_ERR_INCORRECTFIELDNAME); /* type prefixes should match */
        return -1;
    }
    return count;
}

int qspGetFieldsFromPath(QSPTuple path, QSP_BOOL toIntern, QSPField *fields)
{
    /* Path items are the exact field names */
    int i;
    QSPField *item;
    if (path.FieldsCount > QSP_MAXMATHOPARGS)
    {
        qspSetError(QSP_ERR_COMPLEXEXPRESSION);
        return -1;
    }
    for (i = 0, item = path.Fields; i < path.FieldsCount; ++i, ++item)
    {
        if (!QSP_ISSTR(item->Value.Type))
        {
            qspSetError(QSP_ERR_INCORRECTFIELDNAME); /* only strings are names */
            return -1;
        }
        fields[i].Value = qspGetEmptyVariant(QSP_TYPE_UNDEF);
        if (!qspGetFieldNameIndex(QSP_STR(item->Value), toIntern, &fields[i].NameIndex))
            return -1;
    }
    return path.FieldsCount;
}

QSP_BOOL qspGetVarFieldValueByArg(QSPVariant *arg, QSPVariant index, QSPTuple path, QSPVariant *res)
{
    QSPField fields[QSP_MAXMATHOPARGS];
    int count, arrIndex;
    QSP_TINYINT varType;
    QSPVarData *varData = qspVarDataByArg(arg, QSP_FALSE, &varType);
    if (!varData) return QSP_FALSE;
    count = qspGetFieldsFromPath(path, QSP_FALSE, fields);
    if (count < 0) return QSP_FALSE;
    arrIndex = qspGetVarItemIndex(varData, index);
    return qspGetVarItemFieldValue(varData, arrIndex, varType, fields, count, res);
}

QSP_BOOL qspGetVarStrValue(QSPString name, int valIndex, QSPString *res)
{
    QSPVarData *varData;
    if (!qspFindVarDataByName(name, &varData))
        return QSP_FALSE;
    if (varData && valIndex >= 0 && valIndex < varData->ValsCount)
        return qspGetVariantAsString(varData->Values + valIndex, res);
    *res = qspNullString;
    return QSP_TRUE;
}

QSP_BOOL qspGetVarNumValue(QSPString name, int valIndex, QSP_BIGINT *res)
{
    QSPVarData *varData;
    if (!qspFindVarDataByName(name, &varData))
        return QSP_FALSE;
    if (varData && valIndex >= 0 && valIndex < varData->ValsCount)
    {
        *res = qspGetVariantAsNum(varData->Values + valIndex, 0);
        return QSP_TRUE;
    }
    *res = 0;
    return QSP_TRUE;
}

INLINE void qspResetTargetValue(QSPCachedTarget *target)
{
    QSPResolvedTarget resolved;
    int arrIndex;
    /* Missing items have nothing to reset, so we don't create them */
    if (!qspResolveTarget(target, QSP_FALSE, &resolved)) return;
    arrIndex = qspGetVarItemIndex(resolved.VarData, resolved.Index);
    if (arrIndex >= 0 && arrIndex < resolved.VarData->ValsCount)
    {
        QSPVariant *curValue = qspGetTupleFieldValueByPath(resolved.VarData->Values + arrIndex, resolved.Fields, target->FieldsCount);
        if (curValue && QSP_ISDEF(curValue->Type))
        {
            qspFreeVariant(curValue);
            qspInitVariant(curValue, QSP_TYPE_UNDEF);
        }
    }
    qspFreeResolvedTarget(&resolved, target);
}

INLINE QSPVariant *qspReserveVarItem(QSPVarData *varData, int valIndex)
{
    if (valIndex >= 0)
    {
        int oldCount = varData->ValsCount;
        if (valIndex >= oldCount)
        {
            if (valIndex >= varData->ValsCapacity)
            {
                QSPVariant *newValues;
                size_t newCapacity = (valIndex > 0 ? (size_t)valIndex + 4 : 1); /* allocate only 1 item for the first value */
                if (newCapacity > QSP_MAX_ITEMS(QSPVariant))
                {
                    qspSetError(QSP_ERR_MEMORY);
                    return 0;
                }
                newValues = (QSPVariant *)realloc(varData->Values, newCapacity * sizeof(QSPVariant));
                if (!newValues)
                {
                    qspSetError(QSP_ERR_MEMORY);
                    return 0;
                }
                varData->Values = newValues;
                varData->ValsCapacity = (int)newCapacity;
            }
            varData->ValsCount = valIndex + 1;
            qspInitUndefinedVariants(varData->Values + oldCount, valIndex - oldCount + 1);
        }
        return varData->Values + valIndex;
    }
    return 0;
}

INLINE void qspSetVarItemValue(QSPVarData *varData, int valIndex, QSPVariant *val)
{
    /* The value has to be converted to the type of the variable already */
    QSPVariant *item = qspReserveVarItem(varData, valIndex);
    if (!item) return;
    qspFreeVariant(item);
    qspMoveToNewVariant(val, item);
}

INLINE void qspSetVarItemFieldValue(QSPVarData *varData, int valIndex, QSPField *fields, int count, QSPVariant *val)
{
    /* The value has to be converted to the type of the variable already */
    QSPVariant *item = qspReserveVarItem(varData, valIndex);
    if (!item) return;
    item = qspReserveTupleFieldValueByPath(item, fields, count);
    if (!item) return;
    qspFreeVariant(item);
    qspMoveToNewVariant(val, item);
}

INLINE void qspSetVarFieldValue(QSPVarData *varData, QSPVariant index, QSP_TINYINT varType, QSPField *fields, int count, QSPVariant *val, QSP_CHAR op)
{
    int arrIndex = -1;
    if (op != QSP_EQUAL_CHAR)
    {
        /* Replace the value with its combination with the current value */
        QSPVariant oldVal, combinedVal;
        arrIndex = qspGetVarItemIndex(varData, index);
        if (!qspGetVarItemFieldValue(varData, arrIndex, varType, fields, count, &oldVal))
            return;
        if (!qspAutoConvertCombine(&oldVal, val, op, &combinedVal))
        {
            qspFreeVariant(&oldVal);
            return;
        }
        qspFreeVariant(&oldVal);
        qspFreeVariant(val);
        qspMoveToNewVariant(&combinedVal, val);
    }
    /* We create a new key only when the value can be assigned */
    if (!qspConvertVariantTo(val, varType))
        return;
    if (arrIndex < 0)
    {
        arrIndex = qspReserveVarItemIndex(varData, index);
        if (arrIndex < 0) return;
    }
    qspSetVarItemFieldValue(varData, arrIndex, fields, count, val);
}

INLINE void qspSetTargetValue(QSPCachedTarget *target, QSPVariant *val, QSP_CHAR op)
{
    QSPResolvedTarget resolved;
    int arrIndex = -1;
    if (!qspResolveTarget(target, QSP_TRUE, &resolved)) return;
    if (target->FieldsCount)
    {
        qspSetVarFieldValue(resolved.VarData, resolved.Index, target->VarType, resolved.Fields, target->FieldsCount, val, op);
        qspFreeResolvedTarget(&resolved, target);
        return;
    }
    if (op != QSP_EQUAL_CHAR)
    {
        /* Replace the value with its combination with the current value */
        QSPVariant oldVal, combinedVal;
        arrIndex = qspGetVarItemIndex(resolved.VarData, resolved.Index);
        if (!qspGetVarItemValue(resolved.VarData, arrIndex, target->VarType, &oldVal))
        {
            qspFreeResolvedTarget(&resolved, target);
            return;
        }
        if (!qspAutoConvertCombine(&oldVal, val, op, &combinedVal))
        {
            qspFreeVariant(&oldVal);
            qspFreeResolvedTarget(&resolved, target);
            return;
        }
        qspFreeVariant(&oldVal);
        qspFreeVariant(val);
        qspMoveToNewVariant(&combinedVal, val);
    }
    /* We create a new key only when the value can be assigned */
    if (!qspConvertVariantTo(val, target->VarType))
    {
        qspFreeResolvedTarget(&resolved, target);
        return;
    }
    if (arrIndex < 0)
    {
        arrIndex = qspReserveVarItemIndex(resolved.VarData, resolved.Index);
        if (arrIndex < 0)
        {
            qspFreeResolvedTarget(&resolved, target);
            return;
        }
    }
    qspSetVarItemValue(resolved.VarData, arrIndex, val);
    qspFreeResolvedTarget(&resolved, target);
}

INLINE void qspMoveTupleToArray(QSPVarData *dest, QSPTuple *src, int start, int count)
{
    int i, keysCount;
    QSPVariant *values;
    QSPField *field;
    /* Validate parameters */
    if (start < 0 || count < 0 || count > src->FieldsCount - start)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
    /* Clear the dest array anyway */
    qspEmptyVarData(dest);
    if (!count) return;
    field = src->Fields + start;
    keysCount = 0;
    for (i = 0; i < count; ++i)
        if (field[i].NameIndex > 0) ++keysCount;
    values = (QSPVariant *)malloc(count * sizeof(QSPVariant));
    if (!values)
    {
        qspSetError(QSP_ERR_MEMORY);
        return;
    }
    if (keysCount)
    {
        /* Field names become text keys */
        QSPVarKey *key, *keys = (QSPVarKey *)malloc(keysCount * sizeof(QSPVarKey));
        if (!keys)
        {
            qspSetError(QSP_ERR_MEMORY);
            free(values);
            return;
        }
        key = keys;
        for (i = 0; i < count; ++i)
        {
            if (field[i].NameIndex > 0)
            {
                key->Key = qspStrVariant(qspGetNameText(field[i].NameIndex), QSP_TYPE_STR);
                key->Hash = qspGetVariantKeyHash(&key->Key);
                key->Index = i;
                ++key;
            }
        }
        if (!qspFillVarKeys(dest, keys, keysCount, 0, QSP_FALSE))
        {
            free(keys);
            free(values);
            return;
        }
        free(keys);
    }
    /* Move tuple items */
    for (i = 0; i < count; ++i)
        qspMoveToNewVariant(&field[i].Value, values + i);
    dest->Values = values;
    dest->ValsCapacity = dest->ValsCount = count;
}

INLINE void qspCopyArray(QSPVarData *dest, QSPVarData *src, int start, int count)
{
    int keyIndex, keysCount;
    /* Validate parameters */
    if (start < 0 || count < 0 || count > src->ValsCount - start)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
    if (dest == src) return;
    /* Clear the dest array anyway */
    qspEmptyVarData(dest);
    if (!count) return;
    /* Copy array values */
    if (!qspFillVarValues(dest, src->Values + start, count, QSP_FALSE))
        return;
    /* Copy keys of the copied items, they stay ordered */
    keyIndex = qspGetVarKeyLowerBound(src, start);
    keysCount = qspGetVarKeyLowerBound(src, start + count) - keyIndex;
    if (keysCount > 0)
    {
        if (!qspFillVarKeys(dest, src->Keys + keyIndex, keysCount, start, QSP_FALSE))
        {
            qspEmptyVarData(dest);
            return;
        }
    }
}

INLINE void qspMoveArray(QSPVarData *dest, QSPVarData *src, int start, int count)
{
    int i, keyIndex, keysCount;
    QSPVariant *values;
    /* Validate parameters */
    if (start < 0 || count < 0 || count > src->ValsCount - start)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
    if (dest == src) return;
    /* Clear the dest array anyway */
    qspEmptyVarData(dest);
    if (!count) return;
    if (count == src->ValsCount)
    {
        /* Move everything */
        qspMoveVarData(src, dest);
        return;
    }
    values = (QSPVariant *)malloc(count * sizeof(QSPVariant));
    if (!values)
    {
        qspSetError(QSP_ERR_MEMORY);
        return;
    }
    /* Get key range of the moved items */
    keyIndex = qspGetVarKeyLowerBound(src, start);
    keysCount = qspGetVarKeyLowerBound(src, start + count) - keyIndex;
    if (keysCount > 0)
    {
        if (keysCount == src->KeysCount)
        {
            /* Fast track, move all keys */
            for (i = 0; i < keysCount; ++i)
                src->Keys[i].Index -= start;
            dest->Keys = src->Keys;
            dest->KeysSlots = src->KeysSlots;
            dest->KeysCount = keysCount;
            dest->KeysCapacity = src->KeysCapacity;
            src->Keys = 0;
            src->KeysSlots = 0;
            src->KeysCount = 0;
            src->KeysCapacity = 0;
        }
        else
        {
            /* Move keys, the following keys get shifted */
            if (!qspFillVarKeys(dest, src->Keys + keyIndex, keysCount, start, QSP_TRUE))
            {
                free(values);
                return;
            }
            src->KeysCount -= keysCount;
            memmove(src->Keys + keyIndex, src->Keys + keyIndex + keysCount, (src->KeysCount - keyIndex) * sizeof(QSPVarKey));
            qspRebuildVarKeysSlots(src);
        }
    }
    /* Move array values, the following values get shifted */
    memcpy(values, src->Values + start, count * sizeof(QSPVariant));
    dest->Values = values;
    dest->ValsCapacity = dest->ValsCount = count;
    src->ValsCount -= count;
    memmove(src->Values + start, src->Values + start + count, (src->ValsCount - start) * sizeof(QSPVariant));
    /* Items of the following keys get shifted */
    for (i = keyIndex; i < src->KeysCount; ++i)
        src->Keys[i].Index -= count;
}

QSP_BOOL qspCopyArrayToTuple(QSPVarData *src, int start, int count, QSPTuple *res)
{
    int i, keyIndex, keysCount;
    QSPField *fields;
    /* Validate parameters */
    if (start < 0 || count < 0 || count > src->ValsCount - start)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return QSP_FALSE;
    }
    if (!count)
    {
        *res = qspNullTuple;
        return QSP_TRUE;
    }
    if ((size_t)count > QSP_MAX_ITEMS(QSPField))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    fields = (QSPField *)malloc(count * sizeof(QSPField));
    if (!fields)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    for (i = 0; i < count; ++i)
    {
        fields[i].NameIndex = 0;
        if (!qspCopyToNewVariant(src->Values + start + i, &fields[i].Value))
        {
            qspFreeTupleFields(fields, i);
            free(fields);
            return QSP_FALSE;
        }
    }
    /* String keys of the copied items become field names */
    keyIndex = qspGetVarKeyLowerBound(src, start);
    keysCount = qspGetVarKeyLowerBound(src, start + count) - keyIndex;
    if (keysCount > 0)
    {
        QSPVarKey *key;
        for (key = src->Keys + keyIndex; keysCount > 0; --keysCount, ++key)
        {
            if (QSP_ISSTR(key->Key.Type))
            {
                if (!qspGetNameIndex(QSP_STR(key->Key), QSP_TRUE, &fields[key->Index - start].NameIndex))
                {
                    qspFreeTupleFields(fields, count);
                    free(fields);
                    return QSP_FALSE;
                }
            }
        }
    }
    *res = qspTupleFromFields(fields, count);
    return QSP_TRUE;
}

INLINE void qspSortArray(QSPVarData *varData, QSP_TINYINT varType, QSP_BOOL isAscending)
{
    QSP_TINYINT valsType;
    QSPVariant *curValue, *sortedValues, **valuePositions;
    int i, keysCount, valsCount;
    valsCount = varData->ValsCount;
    if (valsCount < 2) return;
    if (!qspGetArrayValsType(varData, &valsType))
    {
        qspSetError(QSP_ERR_TYPEMISMATCH);
        return;
    }
    if (!QSP_ISDEF(valsType)) return; /* nothing but holes */
    if (QSP_ISDEF(varType) && varType != valsType)
    {
        qspSetError(QSP_ERR_TYPEMISMATCH);
        return;
    }
    valuePositions = (QSPVariant **)malloc(valsCount * sizeof(QSPVariant *));
    if (!valuePositions)
    {
        qspSetError(QSP_ERR_MEMORY);
        return;
    }
    sortedValues = (QSPVariant *)malloc(valsCount * sizeof(QSPVariant));
    if (!sortedValues)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(valuePositions);
        return;
    }
    curValue = varData->Values;
    for (i = 0; i < valsCount; ++i, ++curValue)
        valuePositions[i] = curValue;
    /* Sort positions of values by comparing values */
    if (isAscending)
        qsort(valuePositions, valsCount, sizeof(QSPVariant *), qspValuePositionsAscCompare);
    else
        qsort(valuePositions, valsCount, sizeof(QSPVariant *), qspValuePositionsDescCompare);
    /* Reorder keys, they follow their items & stay ordered by index in Values */
    keysCount = varData->KeysCount;
    if (keysCount > 0)
    {
        QSPVarKey *curKey, *sortedKeys;
        int keyIndex, *keyIndices;
        /* Key index of every item, -1 without a key */
        keyIndices = (int *)malloc(valsCount * sizeof(int));
        if (!keyIndices)
        {
            qspSetError(QSP_ERR_MEMORY);
            free(sortedValues);
            free(valuePositions);
            return;
        }
        sortedKeys = (QSPVarKey *)malloc(varData->KeysCapacity * sizeof(QSPVarKey));
        if (!sortedKeys)
        {
            qspSetError(QSP_ERR_MEMORY);
            free(keyIndices);
            free(sortedValues);
            free(valuePositions);
            return;
        }
        for (i = 0; i < valsCount; ++i)
            keyIndices[i] = -1;
        for (i = 0; i < keysCount; ++i)
            keyIndices[varData->Keys[i].Index] = i;
        /* Place the keys in the order of their sorted items */
        curKey = sortedKeys;
        for (i = 0; i < valsCount; ++i)
        {
            keyIndex = keyIndices[valuePositions[i] - varData->Values];
            if (keyIndex >= 0)
            {
                *curKey = varData->Keys[keyIndex];
                curKey->Index = i;
                ++curKey;
            }
        }
        free(keyIndices);
        free(varData->Keys);
        varData->Keys = sortedKeys;
        qspRebuildVarKeysSlots(varData); /* the slots follow the new order */
    }
    /* Reorder values */
    curValue = sortedValues;
    for (i = 0; i < valsCount; ++i, ++curValue)
        qspMoveToNewVariant(valuePositions[i], curValue);
    free(valuePositions);
    free(varData->Values);
    varData->Values = sortedValues;
    varData->ValsCapacity = valsCount;
}

int qspArraySizeByArg(QSPVariant *arg)
{
    QSPVarData *varData = qspVarDataByArg(arg, QSP_FALSE, 0);
    if (!varData) return 0;
    return varData->ValsCount;
}

int qspArrayPosByArg(QSPVariant *arg, QSPVariant *val, int ind)
{
    QSP_TINYINT varType;
    QSPVariant defaultValue, *curValue;
    QSPVarData *varData;
    if (ind < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return -1;
    }
    varData = qspVarDataByArg(arg, QSP_FALSE, &varType);
    if (!varData) return -1;
    if (!qspConvertVariantTo(val, varType))
        return -1;
    defaultValue = qspGetEmptyVariant(QSP_BASETYPE(val->Type));
    while (ind < varData->ValsCount)
    {
        curValue = varData->Values + ind;
        if (!QSP_ISDEF(curValue->Type)) curValue = &defaultValue; /* check undefined values */
        if (qspVariantsEqual(val, curValue)) return ind;
        ++ind;
    }
    return -1;
}

int qspArrayPosRegExpByArg(QSPVariant *arg, QSPString regExpStr, int ind)
{
    QSPVariant defaultValue, *curValue;
    QSPRegExp *regExp;
    QSPVarData *varData;
    QSP_BOOL isMatched;
    if (ind < 0)
    {
        qspSetError(QSP_ERR_INTERNAL);
        return -1;
    }
    varData = qspVarDataByArg(arg, QSP_FALSE, 0);
    if (!varData) return -1;
    regExp = qspRegExpGetCompiled(regExpStr);
    if (!regExp) return -1;
    defaultValue = qspGetEmptyVariant(QSP_TYPE_STR);
    while (ind < varData->ValsCount)
    {
        curValue = varData->Values + ind;
        if (!QSP_ISDEF(curValue->Type)) curValue = &defaultValue; /* check undefined values */
        if (QSP_ISSTR(curValue->Type))
        {
            if (!qspRegExpStrMatch(regExp, QSP_PSTR(curValue), &isMatched))
                return -1;
            if (isMatched) return ind;
        }
        ++ind;
    }
    return -1;
}

QSP_BOOL qspArrayMinMaxItemByArg(QSPVariant *arg, QSP_BOOL isMin, QSPVariant *res)
{
    int i;
    QSPVariant resultValue, *bestValue, *curValue;
    QSP_TINYINT varType, valsType;
    QSPVarData *varData = qspVarDataByArg(arg, QSP_FALSE, &varType);
    if (!varData) return QSP_FALSE;
    if (QSP_ISDEF(varType))
        valsType = varType;
    else if (!qspGetArrayValsType(varData, &valsType))
    {
        qspSetError(QSP_ERR_TYPEMISMATCH);
        return QSP_FALSE;
    }
    resultValue = qspGetEmptyVariant(valsType);
    if (!QSP_ISDEF(valsType)) /* nothing but holes */
    {
        *res = resultValue;
        return QSP_TRUE;
    }
    bestValue = 0;
    for (i = 0; i < varData->ValsCount; ++i)
    {
        curValue = varData->Values + i;
        if (!QSP_ISDEF(curValue->Type)) curValue = &resultValue;
        if (QSP_BASETYPE(curValue->Type) == valsType)
        {
            if (bestValue)
            {
                if (isMin)
                {
                    if (qspVariantsCompare(curValue, bestValue) < 0)
                        bestValue = curValue;
                }
                else if (qspVariantsCompare(curValue, bestValue) > 0)
                    bestValue = curValue;
            }
            else
                bestValue = curValue;
        }
    }
    if (bestValue)
        return qspCopyToNewVariant(bestValue, res);
    *res = resultValue;
    return QSP_TRUE;
}

INLINE void qspSetTargetsValues(QSPCachedAssignment *assignment, QSPVariant *val, QSP_CHAR op)
{
    int i, oldLocationState, varsCount = assignment->TargetsCount;
    QSPCachedTarget *targets = assignment->Targets;
    if (varsCount == 1)
    {
        qspSetTargetValue(targets, val, op);
        return;
    }
    /* Examples:
     * a,b=2,3
     * a,b=5
     * a,b,c=4,5
     * a,b=5,6,7
     * a,b=[]
     * */
    oldLocationState = qspLocationState;
    switch (QSP_BASETYPE(val->Type))
    {
    case QSP_TYPE_TUPLE:
        {
            QSPTuple *tuple = &QSP_PTUPLE(val);
            int valuesCount = tuple->FieldsCount;
            if (varsCount < valuesCount)
            {
                /* Assign variables that contain single values */
                QSPTuple restFields;
                QSPVariant restValues;
                int lastVarIndex = varsCount - 1;
                for (i = 0; i < lastVarIndex; ++i)
                {
                    qspSetTargetValue(targets + i, &tuple->Fields[i].Value, op);
                    if (qspLocationState != oldLocationState)
                        return;
                }
                /* Only 1 variable left, fill it with a tuple containing all the values left */
                if (!qspMoveFieldsToTuple(tuple->Fields + i, valuesCount - i, &restFields))
                    return;
                restValues = qspTupleVariant(restFields);
                qspSetTargetValue(targets + lastVarIndex, &restValues, op);
                qspFreeVariant(&restValues);
            }
            else
            {
                /* Assign all values to the variables */
                for (i = 0; i < valuesCount; ++i)
                {
                    qspSetTargetValue(targets + i, &tuple->Fields[i].Value, op);
                    if (qspLocationState != oldLocationState)
                        return;
                }
                /* No values left, reset the rest of vars with default values */
                while (i < varsCount)
                {
                    qspResetTargetValue(targets + i);
                    if (qspLocationState != oldLocationState)
                        return;
                    ++i;
                }
            }
            break;
        }
    case QSP_TYPE_UNDEF:
    case QSP_TYPE_NUM:
    case QSP_TYPE_STR:
        /* Consider it a tuple with 1 item */
        qspSetTargetValue(targets, val, op);
        if (qspLocationState != oldLocationState)
            return;
        for (i = 1; i < varsCount; ++i)
        {
            qspResetTargetValue(targets + i);
            if (qspLocationState != oldLocationState)
                return;
        }
        break;
    default:
        qspSetError(QSP_ERR_INTERNAL);
        return;
    }
}

void qspStatementSetVarsValues(QSPCachedStat *stat)
{
    QSPVariant v;
    QSPCachedAssignment *assignment = stat->Data.Assignment;
    if (!qspCalculateArgValue(&assignment->Value, &v)) return;
    qspSetTargetsValues(assignment, &v, assignment->Operation);
    qspFreeVariant(&v);
}

void qspStatementLocal(QSPCachedStat *stat)
{
    int i;
    QSPVariant v;
    QSPCachedTarget *target;
    QSPCachedAssignment *assignment = stat->Data.Assignment;
    if (assignment->Value.Type != QSP_ARG_NONE)
    {
        /* We have to evaluate expression before allocation of local vars */
        if (!qspCalculateArgValue(&assignment->Value, &v)) return;
    }
    else
        v = qspGetEmptyVariant(QSP_TYPE_UNDEF);
    for (i = assignment->TargetsCount, target = assignment->Targets; i > 0; --i, ++target)
    {
        if (!qspAddLocalVar(target->NameIndex))
        {
            qspFreeVariant(&v);
            return;
        }
    }
    if (assignment->Operation)
    {
        qspSetTargetsValues(assignment, &v, QSP_EQUAL_CHAR);
        qspFreeVariant(&v);
    }
}

void qspStatementAlias(QSPCachedStat *stat)
{
    int i, namesCount;
    QSPVariant names;
    QSPVar *var;
    QSPSharedVarData *sharedVars[QSP_MAXSTATARGS];
    QSPCachedAssignment *assignment = stat->Data.Assignment;
    /* We have to evaluate expression before allocation of local vars */
    if (!qspCalculateArgValue(&assignment->Value, &names)) return;
    namesCount = (QSP_ISTUPLE(names.Type) ? QSP_TUPLE(names).FieldsCount : 1);
    if (namesCount != assignment->TargetsCount)
    {
        qspSetError(QSP_ERR_ARGSCOUNT);
        qspFreeVariant(&names);
        return;
    }
    /* Share the arrays before the local variables exist */
    if (QSP_ISTUPLE(names.Type))
    {
        QSPVariant *name;
        for (i = 0; i < namesCount; ++i)
        {
            name = &QSP_TUPLE(names).Fields[i].Value;
            if (!((sharedVars[i] = qspShareVarByArg(name))))
            {
                while (--i >= 0) qspReleaseSharedVarData(sharedVars[i]);
                qspFreeVariant(&names);
                return;
            }
        }
    }
    else
    {
        if (!((sharedVars[0] = qspShareVarByArg(&names))))
        {
            qspFreeVariant(&names);
            return;
        }
    }
    qspFreeVariant(&names);
    for (i = 0; i < namesCount; ++i)
    {
        if (!((var = qspAddLocalVar(assignment->Targets[i].NameIndex))))
        {
            while (i < namesCount)
            {
                qspReleaseSharedVarData(sharedVars[i]);
                ++i;
            }
            return;
        }
        qspMoveReferenceToVar(var, sharedVars[i]);
    }
}

void qspStatementSetVar(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    QSPField fields[QSP_MAXMATHOPARGS];
    QSPVariant index;
    QSP_TINYINT varType;
    int fieldsCount = 0;
    QSPVarData *varData = qspVarDataByArg(args, QSP_TRUE, &varType);
    if (!varData) return;
    if (count == 4)
    {
        fieldsCount = qspGetFieldsFromPath(QSP_TUPLE(args[3]), QSP_TRUE, fields);
        if (fieldsCount < 0) return;
    }
    index = (count == 2 ? qspNumVariant(0) : args[2]);
    qspSetVarFieldValue(varData, index, varType, fields, fieldsCount, args + 1, QSP_EQUAL_CHAR);
}

void qspStatementInsVar(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    QSP_TINYINT varType;
    int valIndex, newIndex;
    QSPVarData *varData = qspVarDataByArg(args, QSP_TRUE, &varType);
    if (!varData) return;
    if (!qspConvertVariantTo(args + 1, varType))
        return;
    if (count == 2)
    {
        /* New last item */
        qspSetVarItemValue(varData, varData->ValsCount, args + 1);
        return;
    }
    if (qspIsPosIndex(args + 2))
    {
        /* Insert by position */
        if (count == 3)
        {
            /* New last item, move it to the specified position */
            valIndex = varData->ValsCount;
            newIndex = QSP_TOINT(QSP_NUM(args[2]));
        }
        else
        {
            /* The item at the position ends up at the new position */
            valIndex = QSP_TOINT(QSP_NUM(args[2]));
            newIndex = QSP_TOINT(QSP_NUM(args[3]));
        }
        if (valIndex < 0 || newIndex < 0) return;
    }
    else
    {
        /* Insert by key */
        if (count == 3)
        {
            /* Same as SETVAR */
            valIndex = qspReserveVarItemIndex(varData, args[2]);
            if (valIndex < 0) return;
            newIndex = valIndex;
        }
        else
        {
            /* The item of the key ends up at the new position */
            newIndex = QSP_TOINT(QSP_NUM(args[3]));
            if (newIndex < 0) return;
            if (newIndex > varData->ValsCount)
            {
                /* Fill the gap first, a new key adds its item right after it */
                if (!qspReserveVarItem(varData, newIndex - 1))
                    return;
            }
            valIndex = qspReserveVarItemIndex(varData, args[2]);
            if (valIndex < 0) return;
        }
    }
    /* Move item to the new position and update the value */
    if (!qspMoveVarItem(varData, valIndex, newIndex)) return;
    qspSetVarItemValue(varData, newIndex, args + 1);
}

void qspStatementUnpackArr(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    int startInd, itemsCount;
    QSPTuple *src;
    QSPVarData *dest = qspVarDataByArg(args, QSP_TRUE, 0);
    if (!dest) return;
    src = &QSP_TUPLE(args[1]);
    if (count >= 3)
        startInd = qspClampNum(QSP_NUM(args[2]), 0, src->FieldsCount);
    else
        startInd = 0;
    if (count == 4)
        itemsCount = qspClampNum(QSP_NUM(args[3]), 0, src->FieldsCount - startInd);
    else
        itemsCount = src->FieldsCount - startInd;
    qspMoveTupleToArray(dest, src, startInd, itemsCount);
}

void qspStatementMoveArr(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT extArg)
{
    int startInd, itemsCount;
    QSPVarData *dest, *src;
    if (!((dest = qspVarDataByArg(args, QSP_TRUE, 0)))) return;
    if (!((src = qspVarDataByArg(args + 1, QSP_FALSE, 0)))) return;
    if (count >= 3)
        startInd = qspClampNum(QSP_NUM(args[2]), 0, src->ValsCount);
    else
        startInd = 0;
    if (count == 4)
        itemsCount = qspClampNum(QSP_NUM(args[3]), 0, src->ValsCount - startInd);
    else
        itemsCount = src->ValsCount - startInd;
    switch (extArg)
    {
    case QSP_STAT_COPYARR:
        qspCopyArray(dest, src, startInd, itemsCount);
        break;
    case QSP_STAT_MOVEARR:
        qspMoveArray(dest, src, startInd, itemsCount);
        break;
    }
}

void qspStatementSortArr(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    QSP_TINYINT varType;
    QSPVarData *varData = qspVarDataByArg(args, QSP_FALSE, &varType); /* we don't create a new array */
    if (!varData) return;
    if (count == 2)
        qspSortArray(varData, varType, QSP_ISFALSE(QSP_NUM(args[1])));
    else
        qspSortArray(varData, varType, QSP_TRUE);
}

void qspStatementScanStr(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    QSPRegExp *regExp;
    QSPVariant *item;
    QSP_CHAR *foundPos;
    QSPString text, foundText;
    int curInd, groupInd, foundLen;
    QSPVarData *varData = qspVarDataByArg(args, QSP_TRUE, 0);
    if (!varData) return;
    regExp = qspRegExpGetCompiled(QSP_STR(args[2]));
    if (!regExp) return;
    text = QSP_STR(args[1]);
    groupInd = (count == 4 ? QSP_TOINT(QSP_NUM(args[3])) : 0);
    if (groupInd < 0) groupInd = 0;
    qspEmptyVarData(varData); /* clear the dest array anyway */
    curInd = 0;
    if (!qspRegExpStrSearch(regExp, text, 0, groupInd, &foundPos, &foundLen))
        return;
    while (foundPos && foundLen)
    {
        if (!qspCopyToNewText(qspStringFromLen(foundPos, foundLen), &foundText))
        {
            qspEmptyVarData(varData);
            return;
        }
        item = qspReserveVarItem(varData, curInd);
        if (!item)
        {
            qspFreeString(&foundText);
            qspEmptyVarData(varData);
            return;
        }
        *item = qspStrVariant(foundText, QSP_TYPE_STR);
        ++curInd;
        if (!qspRegExpStrSearch(regExp, text, foundPos + foundLen, groupInd, &foundPos, &foundLen))
        {
            qspEmptyVarData(varData);
            return;
        }
    }
}

void qspStatementKillVar(QSPVariant *args, QSP_TINYINT count, QSP_TINYINT QSP_UNUSED(extArg))
{
    if (count)
    {
        QSPVarData *varData = qspVarDataByArg(args, QSP_FALSE, 0); /* we don't create a new array */
        if (!varData) return;
        if (count > 1)
        {
            /* The item or its field */
            QSPField fields[QSP_MAXMATHOPARGS];
            int fieldsCount = 0, arrIndex = qspGetVarItemIndex(varData, args[1]);
            if (count == 3)
            {
                fieldsCount = qspGetFieldsFromPath(QSP_TUPLE(args[2]), QSP_FALSE, fields);
                if (fieldsCount < 0) return;
            }
            if (!fieldsCount)
            {
                /* Empty path removes the item itself */
                qspRemoveVarItem(varData, arrIndex);
            }
            else if (arrIndex >= 0 && arrIndex < varData->ValsCount)
            {
                /* The last field is the one that was specified */
                QSPVariant *value = qspGetTupleFieldValueByPath(varData->Values + arrIndex, fields, fieldsCount - 1);
                if (value && QSP_ISTUPLE(value->Type))
                    qspRemoveTupleField(&QSP_PTUPLE(value), fields[fieldsCount - 1].NameIndex);
            }
        }
        else
            qspEmptyVarData(varData);
    }
    else
        qspClearGlobalVars();
}
