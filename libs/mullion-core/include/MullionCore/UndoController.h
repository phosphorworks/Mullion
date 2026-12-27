// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QObject>
#include <QUndoStack>

#include <functional>

namespace Mullion {

/// Manages QUndoStack and exposes undo/redo state to QML.
class MULLIONCORE_EXPORT UndoController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY canUndoChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY canRedoChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY undoTextChanged)
    Q_PROPERTY(QString redoText READ redoText NOTIFY redoTextChanged)

public:
    explicit UndoController(QObject* parent = nullptr);
    ~UndoController() override = default;

    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;
    [[nodiscard]] QString undoText() const;
    [[nodiscard]] QString redoText() const;

    void forEachCommand(const std::function<void(QUndoCommand*)>& visit);

public Q_SLOTS:
    void undo();
    void redo();
    void clear();
    void setClean();
    [[nodiscard]] bool isClean() const;
    void push(QUndoCommand* command);
    void beginMacro(const QString& text);
    void endMacro();

Q_SIGNALS:
    void canUndoChanged();
    void canRedoChanged();
    void undoTextChanged();
    void redoTextChanged();
    void documentStateStepped();
    void cleanStateChanged(bool clean);

private Q_SLOTS:
    void onIndexChanged(int idx);
    void onCleanChanged(bool clean);

private:
    void updateProperties();

    QUndoStack* m_undoStack = nullptr;
    int m_lastIndex = 0;

    bool m_canUndo = false;
    bool m_canRedo = false;
    QString m_undoText;
    QString m_redoText;
};

} // namespace Mullion
