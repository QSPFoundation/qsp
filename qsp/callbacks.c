/* Copyright (C) 2001-2025 Val Argunov (byte AT qsp DOT org) */
/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "declarations.h"
#include "callbacks.h"
#include "errors.h"
#include "locations.h"
#include "variables.h"

QSP_CALLBACK qspCallbacks[QSP_CALL_DUMMY];
QSP_BOOL qspIsInCallback = QSP_FALSE;
QSPString qspRequestedIncFile;

void qspPrepareCallback(QSPCallState *state, QSP_BOOL toRefreshUI)
{
    state->LocationState = qspLocationState;
    state->LocalVarsGeneration = qspLocalVarsGeneration;
    state->LocalVarsCount = qspLocalVarsCount;
    state->LocalScopeBase = qspLocalScopeBase;
    state->LocalVarsBase = qspLocalVarsBase;
    state->RequestedIncFile = qspRequestedIncFile;
    state->IsInCallback = qspIsInCallback;
    /* Switch to the callback mode */
    qspRequestedIncFile = qspNullString;
    qspIsInCallback = QSP_TRUE;

    if (toRefreshUI) qspCallRefreshInt(QSP_TRUE);
}

QSP_BOOL qspFinalizeCallback(QSPCallState *state, QSP_BOOL toResetLocationState)
{
    /* Restore the previous mode */
    qspRequestedIncFile = state->RequestedIncFile;
    qspIsInCallback = state->IsInCallback;

    if (qspLocationState != state->LocationState)
    {
        if (toResetLocationState)
        {
            if (qspLocalVarsGeneration == state->LocalVarsGeneration)
            {
                /* Continue execution if local variables weren't reset */
                qspRestoreLocalScope(state->LocalVarsCount, state->LocalScopeBase, state->LocalVarsBase);
                qspLocationState = state->LocationState;
            }
            qspResetError(QSP_FALSE);
        }
        return QSP_FALSE;
    }
    return QSP_TRUE;
}
