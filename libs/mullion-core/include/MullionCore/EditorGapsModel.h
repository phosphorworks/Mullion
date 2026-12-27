// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

namespace Mullion {

class EditorController;

/// Per-layout gap override sub-model for the layout editor.
class MULLIONCORE_EXPORT EditorGapsModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int zonePadding READ zonePadding WRITE setZonePadding NOTIFY zonePaddingChanged)
    Q_PROPERTY(int outerGap READ outerGap WRITE setOuterGap NOTIFY outerGapChanged)
    Q_PROPERTY(bool hasZonePaddingOverride READ hasZonePaddingOverride NOTIFY zonePaddingChanged)
    Q_PROPERTY(bool hasOuterGapOverride READ hasOuterGapOverride NOTIFY outerGapChanged)
    Q_PROPERTY(int globalZonePadding READ globalZonePadding NOTIFY globalZonePaddingChanged)
    Q_PROPERTY(int globalOuterGap READ globalOuterGap NOTIFY globalOuterGapChanged)

    Q_PROPERTY(int zonePaddingMax READ zonePaddingMax CONSTANT)
    Q_PROPERTY(int outerGapMax READ outerGapMax CONSTANT)

    Q_PROPERTY(bool usePerSideOuterGap READ usePerSideOuterGap WRITE setUsePerSideOuterGap NOTIFY outerGapChanged)
    Q_PROPERTY(int outerGapTop READ outerGapTop WRITE setOuterGapTop NOTIFY outerGapChanged)
    Q_PROPERTY(int outerGapBottom READ outerGapBottom WRITE setOuterGapBottom NOTIFY outerGapChanged)
    Q_PROPERTY(int outerGapLeft READ outerGapLeft WRITE setOuterGapLeft NOTIFY outerGapChanged)
    Q_PROPERTY(int outerGapRight READ outerGapRight WRITE setOuterGapRight NOTIFY outerGapChanged)
    Q_PROPERTY(bool globalUsePerSideOuterGap READ globalUsePerSideOuterGap NOTIFY globalOuterGapChanged)
    Q_PROPERTY(int globalOuterGapTop READ globalOuterGapTop NOTIFY globalOuterGapChanged)
    Q_PROPERTY(int globalOuterGapBottom READ globalOuterGapBottom NOTIFY globalOuterGapChanged)
    Q_PROPERTY(int globalOuterGapLeft READ globalOuterGapLeft NOTIFY globalOuterGapChanged)
    Q_PROPERTY(int globalOuterGapRight READ globalOuterGapRight NOTIFY globalOuterGapChanged)

public:
    explicit EditorGapsModel(EditorController* controller, QObject* parent = nullptr);

    [[nodiscard]] int zonePadding() const;
    [[nodiscard]] int outerGap() const;
    [[nodiscard]] bool hasZonePaddingOverride() const;
    [[nodiscard]] bool hasOuterGapOverride() const;
    [[nodiscard]] int globalZonePadding() const;
    [[nodiscard]] int globalOuterGap() const;
    [[nodiscard]] bool usePerSideOuterGap() const;
    [[nodiscard]] int outerGapTop() const;
    [[nodiscard]] int outerGapBottom() const;
    [[nodiscard]] int outerGapLeft() const;
    [[nodiscard]] int outerGapRight() const;
    [[nodiscard]] bool globalUsePerSideOuterGap() const;
    [[nodiscard]] int globalOuterGapTop() const;
    [[nodiscard]] int globalOuterGapBottom() const;
    [[nodiscard]] int globalOuterGapLeft() const;
    [[nodiscard]] int globalOuterGapRight() const;
    [[nodiscard]] static int zonePaddingMax();
    [[nodiscard]] static int outerGapMax();
    [[nodiscard]] static int clampOverride(int value, int maxValue);

    void setZonePadding(int padding);
    void setOuterGap(int gap);
    void setUsePerSideOuterGap(bool enabled);
    void setOuterGapTop(int gap);
    void setOuterGapBottom(int gap);
    void setOuterGapLeft(int gap);
    void setOuterGapRight(int gap);
    Q_INVOKABLE void clearZonePaddingOverride();
    Q_INVOKABLE void clearOuterGapOverride();

    void setZonePaddingDirect(int padding);
    void setOuterGapDirect(int gap);
    void setUsePerSideOuterGapDirect(bool enabled);
    void setOuterGapTopDirect(int gap);
    void setOuterGapBottomDirect(int gap);
    void setOuterGapLeftDirect(int gap);
    void setOuterGapRightDirect(int gap);

    void resetOverrides();
    void loadFromJson(const QJsonObject& layoutObj);
    void writeToJson(QJsonObject& layoutObj) const;
    void applyGlobalSettings(const QVariantMap& values);

Q_SIGNALS:
    void zonePaddingChanged();
    void outerGapChanged();
    void globalZonePaddingChanged();
    void globalOuterGapChanged();

private:
    EditorController* m_controller;

    int m_zonePadding = -1;
    int m_outerGap = -1;
    bool m_usePerSideOuterGap = false;
    int m_outerGapTop = -1;
    int m_outerGapBottom = -1;
    int m_outerGapLeft = -1;
    int m_outerGapRight = -1;

    int m_cachedGlobalZonePadding;
    int m_cachedGlobalOuterGap;
    bool m_cachedGlobalUsePerSideOuterGap = false;
    int m_cachedGlobalOuterGapTop;
    int m_cachedGlobalOuterGapBottom;
    int m_cachedGlobalOuterGapLeft;
    int m_cachedGlobalOuterGapRight;
};

} // namespace Mullion
