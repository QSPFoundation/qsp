/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "names.h"
#include "errors.h"
#include "text.h"

static QSPName *qspNames = 0;
static int qspNamesEntriesCount = 0; /* used names entries */
static int qspNamesStaticCount = 0; /* never released: the empty name & registered static names */
static int qspNamesCapacity = 0; /* has to be a power of 2 */
static int *qspNamesSlots = 0; /* hash table by names, QSP_SLOTSCOUNT(qspNamesCapacity) slots */
static int qspNamesFreeIndex = 1; /* search for a free entry starts here */
static int qspNamesGeneration = 0; /* current generation */

INLINE int *qspGetNameSlot(QSPString name, unsigned int nameHash);
INLINE int *qspGetEmptyNameSlot(unsigned int nameHash);
INLINE void qspRebuildNamesSlots(void);
INLINE QSP_BOOL qspResizeNames(int newCapacity);
INLINE QSP_BOOL qspInternExactName(QSPString name, unsigned int nameHash, int *res);
INLINE int qspFindExactName(QSPString name, unsigned int nameHash);

INLINE int *qspGetNameSlot(QSPString name, unsigned int nameHash)
{
    QSPName *entry;
    int *slot, mask = QSP_SLOTSMASK(qspNamesCapacity), ind = (int)(nameHash & mask);
    while (*(slot = qspNamesSlots + ind))
    {
        entry = qspNames + *slot;
        if (entry->NameHash == nameHash && qspStrsEqual(entry->Name, name))
            return slot;
        ind = (ind + 1) & mask;
    }
    return slot;
}

INLINE int *qspGetEmptyNameSlot(unsigned int nameHash)
{
    int *slot, mask = QSP_SLOTSMASK(qspNamesCapacity), ind = (int)(nameHash & mask);
    while (*(slot = qspNamesSlots + ind))
        ind = (ind + 1) & mask;
    return slot;
}

INLINE void qspRebuildNamesSlots(void)
{
    int i, *slot;
    memset(qspNamesSlots, 0, QSP_SLOTSCOUNT(qspNamesCapacity) * sizeof(int));
    for (i = 0; i < qspNamesEntriesCount; ++i)
    {
        if (qspNames[i].Name.Str)
        {
            slot = qspGetEmptyNameSlot(qspNames[i].NameHash);
            *slot = i;
        }
    }
}

INLINE QSP_BOOL qspResizeNames(int newCapacity)
{
    int *slots;
    QSPName *names;
    if ((size_t)newCapacity > QSP_MAX_CAPACITY(QSPName, int))
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    slots = (int *)malloc(QSP_SLOTSCOUNT(newCapacity) * sizeof(int));
    if (!slots)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    names = (QSPName *)realloc(qspNames, newCapacity * sizeof(QSPName));
    if (!names)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(slots);
        return QSP_FALSE;
    }
    free(qspNamesSlots);
    qspNames = names;
    qspNamesSlots = slots;
    qspNamesCapacity = newCapacity;
    qspRebuildNamesSlots();
    return QSP_TRUE;
}

INLINE QSP_BOOL qspInternExactName(QSPString name, unsigned int nameHash, int *res)
{
    /* The name has to be uppercased */
    QSPName *entry;
    int *slot, nameIndex;
    if (qspIsEmpty(name))
    {
        *res = 0;
        return QSP_TRUE;
    }
    slot = qspGetNameSlot(name, nameHash);
    if (*slot)
    {
        qspNames[*slot].Generation = qspNamesGeneration; /* used by current generation */
        *res = *slot;
        return QSP_TRUE;
    }
    while (qspNamesFreeIndex < qspNamesEntriesCount && qspNames[qspNamesFreeIndex].Name.Str)
        ++qspNamesFreeIndex;
    nameIndex = qspNamesFreeIndex;
    if (nameIndex >= qspNamesCapacity)
    {
        if (!qspResizeNames(qspNamesCapacity * 2))
            return QSP_FALSE;
        slot = qspGetEmptyNameSlot(nameHash);
    }
    entry = qspNames + nameIndex;
    if (!qspCopyToNewText(name, &entry->Name))
        return QSP_FALSE;
    entry->NameHash = nameHash;
    entry->Generation = qspNamesGeneration;
    *slot = nameIndex;
    if (nameIndex == qspNamesEntriesCount) /* new entry added, don't count reused ones */
        ++qspNamesEntriesCount;
    ++qspNamesFreeIndex;
    *res = nameIndex;
    return QSP_TRUE;
}

INLINE int qspFindExactName(QSPString name, unsigned int nameHash)
{
    /* The name has to be uppercased */
    int *slot;
    if (qspIsEmpty(name)) return 0;
    slot = qspGetNameSlot(name, nameHash);
    if (*slot) return *slot;
    return -1;
}

QSP_BOOL qspGetExactNameIndex(QSPString name, unsigned int nameHash, QSP_BOOL toIntern, int *res)
{
    /* The name has to be uppercased */
    if (toIntern)
        return qspInternExactName(name, nameHash, res);
    *res = qspFindExactName(name, nameHash);
    return QSP_TRUE;
}

QSP_BOOL qspGetNameIndex(QSPString name, QSP_BOOL toIntern, int *res)
{
    QSPString upperName;
    if (!qspUpperText(name, &upperName)) return QSP_FALSE;
    if (!qspGetExactNameIndex(upperName, qspGetTextHash(upperName), toIntern, res))
    {
        qspFreeNewString(&upperName, &name);
        return QSP_FALSE;
    }
    qspFreeNewString(&upperName, &name);
    return QSP_TRUE;
}

int qspAddStaticName(QSPString name)
{
    QSPName *entry;
    unsigned int nameHash;
    int *slot, nameIndex;
    if (qspIsEmpty(name)) return 0;
    if (qspNamesStaticCount != qspNamesEntriesCount) return -1; /* static entries go first */
    if (qspNamesEntriesCount >= qspNamesCapacity) return -1; /* we don't resize the storage here */
    nameHash = qspGetTextHash(name);
    slot = qspGetNameSlot(name, nameHash);
    if (*slot) return *slot;
    nameIndex = qspNamesEntriesCount;
    entry = qspNames + nameIndex;
    entry->Name = name;
    entry->NameHash = nameHash;
    entry->Generation = qspNamesGeneration;
    *slot = nameIndex;
    ++qspNamesEntriesCount;
    ++qspNamesStaticCount;
    qspNamesFreeIndex = qspNamesStaticCount;
    return nameIndex;
}

QSPString qspGetNameText(int nameIndex)
{
    if (nameIndex > 0 && nameIndex < qspNamesEntriesCount)
        return qspNames[nameIndex].Name;
    return qspNullString;
}

void qspAdvanceNamesGeneration(void)
{
    ++qspNamesGeneration;
}

void qspReleaseNamesGeneration(void)
{
    /* Nothing holds the names of the previous generations once the state of the game is cleared */
    QSPName *entry;
    int i, releasedCount = 0, curGeneration = qspNamesGeneration, nextGeneration = curGeneration + 1;
    for (i = qspNamesStaticCount, entry = qspNames + i; i < qspNamesEntriesCount; ++i, ++entry)
    {
        if (entry->Name.Str)
        {
            if (entry->Generation == curGeneration)
                entry->Generation = nextGeneration; /* move to the new generation */
            else
            {
                qspFreeString(&entry->Name);
                entry->Name = qspNullString;
                ++releasedCount;
            }
        }
    }
    qspNamesGeneration = nextGeneration;
    if (releasedCount)
    {
        qspNamesFreeIndex = qspNamesStaticCount;
        qspRebuildNamesSlots();
    }
}

QSP_BOOL qspInitNames(void)
{
    qspNamesCapacity = QSP_NAMESCAPACITY;
    qspNamesSlots = (int *)malloc(QSP_SLOTSCOUNT(qspNamesCapacity) * sizeof(int));
    if (!qspNamesSlots)
    {
        qspSetError(QSP_ERR_MEMORY);
        return QSP_FALSE;
    }
    qspNames = (QSPName *)malloc(qspNamesCapacity * sizeof(QSPName));
    if (!qspNames)
    {
        qspSetError(QSP_ERR_MEMORY);
        free(qspNamesSlots);
        return QSP_FALSE;
    }
    memset(qspNamesSlots, 0, QSP_SLOTSCOUNT(qspNamesCapacity) * sizeof(int));
    qspNames->Name = qspNullString; /* 0 is the empty name */
    qspNames->NameHash = 0;
    qspNames->Generation = 0;
    qspNamesEntriesCount = 1;
    qspNamesStaticCount = 1;
    qspNamesFreeIndex = 1;
    qspNamesGeneration = 0;
    return QSP_TRUE;
}

void qspTerminateNames(void)
{
    int i;
    for (i = qspNamesStaticCount; i < qspNamesEntriesCount; ++i)
        qspFreeString(&qspNames[i].Name);
    free(qspNames);
    free(qspNamesSlots);
}
