// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "UndoController.h"
#include "ZoneManager.h"

#include <QString>

namespace Mullion {

/// RAII wrapper for batch operations with an undo macro.
///
/// Automatically calls beginMacro()/endMacro() on UndoController and
/// beginBatchUpdate()/endBatchUpdate() on ZoneManager.
class BatchOperationScope
{
public:
    BatchOperationScope(UndoController* undoController, ZoneManager* zoneManager, const QString& macroName)
        : m_undoController(undoController)
        , m_zoneManager(zoneManager)
    {
        if (m_undoController) {
            m_undoController->beginMacro(macroName);
        }
        if (m_zoneManager) {
            m_zoneManager->beginBatchUpdate();
        }
    }

    ~BatchOperationScope()
    {
        if (m_zoneManager) {
            m_zoneManager->endBatchUpdate();
        }
        if (m_undoController) {
            m_undoController->endMacro();
        }
    }

    BatchOperationScope(const BatchOperationScope&) = delete;
    BatchOperationScope& operator=(const BatchOperationScope&) = delete;
    BatchOperationScope(BatchOperationScope&&) = delete;
    BatchOperationScope& operator=(BatchOperationScope&&) = delete;

private:
    UndoController* m_undoController;
    ZoneManager* m_zoneManager;
};

} // namespace Mullion
