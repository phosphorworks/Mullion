// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "TemplateStrategy.h"
#include "mullioncore_export.h"

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QVariantList>

namespace Mullion {

/// Service for applying built-in layout templates.
class MULLIONCORE_EXPORT TemplateService : public QObject
{
    Q_OBJECT

public:
    explicit TemplateService(QObject* parent = nullptr);
    ~TemplateService() override;

    QVariantList applyTemplate(const QString& templateType, int columns = 2, int rows = 2);
    [[nodiscard]] QStringList availableTemplates() const;

private:
    QMap<QString, TemplateStrategy*> m_strategies;
};

} // namespace Mullion
