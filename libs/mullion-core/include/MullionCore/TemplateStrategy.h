// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QObject>
#include <QString>
#include <QVariantList>

namespace Mullion {

/// Base class for layout template strategies.
class MULLIONCORE_EXPORT TemplateStrategy : public QObject
{
    Q_OBJECT

public:
    explicit TemplateStrategy(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~TemplateStrategy() override = default;

    virtual QVariantList createZones(int columns, int rows) = 0;
    [[nodiscard]] virtual QString templateType() const = 0;
};

class MULLIONCORE_EXPORT GridTemplateStrategy : public TemplateStrategy
{
public:
    explicit GridTemplateStrategy(QObject* parent = nullptr)
        : TemplateStrategy(parent)
    {
    }
    QVariantList createZones(int columns, int rows) override;
    [[nodiscard]] QString templateType() const override
    {
        return QStringLiteral("grid");
    }
};

class MULLIONCORE_EXPORT ColumnsTemplateStrategy : public TemplateStrategy
{
public:
    explicit ColumnsTemplateStrategy(QObject* parent = nullptr)
        : TemplateStrategy(parent)
    {
    }
    QVariantList createZones(int columns, int rows) override;
    [[nodiscard]] QString templateType() const override
    {
        return QStringLiteral("columns");
    }
};

class MULLIONCORE_EXPORT RowsTemplateStrategy : public TemplateStrategy
{
public:
    explicit RowsTemplateStrategy(QObject* parent = nullptr)
        : TemplateStrategy(parent)
    {
    }
    QVariantList createZones(int columns, int rows) override;
    [[nodiscard]] QString templateType() const override
    {
        return QStringLiteral("rows");
    }
};

class MULLIONCORE_EXPORT PriorityTemplateStrategy : public TemplateStrategy
{
public:
    explicit PriorityTemplateStrategy(QObject* parent = nullptr)
        : TemplateStrategy(parent)
    {
    }
    QVariantList createZones(int columns, int rows) override;
    [[nodiscard]] QString templateType() const override
    {
        return QStringLiteral("priority");
    }
};

class MULLIONCORE_EXPORT FocusTemplateStrategy : public TemplateStrategy
{
public:
    explicit FocusTemplateStrategy(QObject* parent = nullptr)
        : TemplateStrategy(parent)
    {
    }
    QVariantList createZones(int columns, int rows) override;
    [[nodiscard]] QString templateType() const override
    {
        return QStringLiteral("focus");
    }
};

} // namespace Mullion
