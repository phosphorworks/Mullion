// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace PhosphorZones {
class ScrollingTemplate;
}

namespace Mullion {

class EditorController;

/// Scrolling-template edit state sub-model.
class MULLIONCORE_EXPORT EditorTemplateModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY columnsChanged)
    Q_PROPERTY(int defaultWidthKind READ defaultWidthKind WRITE setDefaultWidthKind NOTIFY defaultsChanged)
    Q_PROPERTY(qreal defaultWidthValue READ defaultWidthValue WRITE setDefaultWidthValue NOTIFY defaultsChanged)
    Q_PROPERTY(int defaultPresetIndex READ defaultPresetIndex WRITE setDefaultPresetIndex NOTIFY defaultsChanged)
    Q_PROPERTY(int defaultDisplay READ defaultDisplay WRITE setDefaultDisplay NOTIFY defaultsChanged)
    Q_PROPERTY(QVariantList presetWidths READ presetWidths WRITE setPresetWidths NOTIFY presetsChanged)
    Q_PROPERTY(QVariantList presetHeights READ presetHeights WRITE setPresetHeights NOTIFY presetsChanged)
    Q_PROPERTY(bool isSystem READ isSystem NOTIFY isSystemChanged)

public:
    EditorTemplateModel(EditorController* controller, QObject* parent);

    [[nodiscard]] QString description() const
    {
        return m_description;
    }
    [[nodiscard]] QVariantList columns() const
    {
        return m_columns;
    }
    [[nodiscard]] int defaultWidthKind() const
    {
        return m_defaultWidthKind;
    }
    [[nodiscard]] qreal defaultWidthValue() const
    {
        return m_defaultWidthValue;
    }
    [[nodiscard]] int defaultPresetIndex() const
    {
        return m_defaultPresetIndex;
    }
    [[nodiscard]] int defaultDisplay() const
    {
        return m_defaultDisplay;
    }
    [[nodiscard]] QVariantList presetWidths() const
    {
        return m_presetWidths;
    }
    [[nodiscard]] QVariantList presetHeights() const
    {
        return m_presetHeights;
    }
    [[nodiscard]] bool isSystem() const
    {
        return m_isSystem;
    }

    void setDescription(const QString& description);
    void setDefaultWidthKind(int kind);
    void setDefaultWidthValue(qreal value);
    void setDefaultPresetIndex(int index);
    void setDefaultDisplay(int display);
    void setPresetWidths(const QVariantList& widths);
    void setPresetHeights(const QVariantList& heights);

    Q_INVOKABLE void addColumn();
    Q_INVOKABLE void removeColumn(int index);
    Q_INVOKABLE void moveColumn(int from, int to);
    Q_INVOKABLE void setColumnWidth(int index, qreal width, bool interactive = false);
    Q_INVOKABLE void setColumnDisplay(int index, int display);
    Q_INVOKABLE void beginWidthDrag();
    Q_INVOKABLE QVariantMap scrollingConstants() const;

    void applyState(const QVariantMap& state);
    [[nodiscard]] QVariantMap snapshot() const;
    void resetState(const QVariantMap& state, bool isSystem);
    void clearSystemFlag();
    [[nodiscard]] QJsonObject toWirePayload(const QString& id, const QString& name) const;
    [[nodiscard]] static QVariantMap stateFromTemplate(const PhosphorZones::ScrollingTemplate& templ);

Q_SIGNALS:
    void descriptionChanged();
    void columnsChanged();
    void defaultsChanged();
    void presetsChanged();
    void isSystemChanged();

private:
    void pushCommand(const QString& label, const QVariantMap& oldState, const QVariantMap& newState,
                     const QString& mergeKey = QString());

    EditorController* m_controller;
    QString m_description;
    QVariantList m_columns;
    int m_defaultWidthKind = 0;
    qreal m_defaultWidthValue = 0.0;
    int m_defaultPresetIndex = 0;
    int m_defaultDisplay = 0;
    QVariantList m_presetWidths;
    QVariantList m_presetHeights;
    bool m_isSystem = false;
    int m_gesture = 0;
};

} // namespace Mullion
