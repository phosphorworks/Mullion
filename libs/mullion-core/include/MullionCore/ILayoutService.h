// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QObject>
#include <QString>

#include <expected>
#include <functional>

namespace Mullion {

/// Asynchronous interface for layout persistence operations.
///
/// Abstracts layout loading, saving, and screen assignment to support
/// placement IPC and test doubles without blocking the GUI thread.
class MULLIONCORE_EXPORT ILayoutService : public QObject
{
    Q_OBJECT

public:
    using LoadCallback = std::function<void(std::expected<QString, QString> result)>;
    using CreateCallback = std::function<void(std::expected<QString, QString> result)>;
    using UpdateCallback = std::function<void(std::expected<void, QString> result)>;
    using ScreenLayoutCallback = std::function<void(const QString& layoutId)>;

    explicit ILayoutService(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~ILayoutService() override = default;

    virtual void loadLayout(const QString& layoutId, const QObject* context, LoadCallback callback) = 0;
    virtual void createLayout(const QString& jsonLayout, const QObject* context, CreateCallback callback) = 0;
    virtual void updateLayout(const QString& jsonLayout, const QObject* context, UpdateCallback callback) = 0;
    virtual void getLayoutIdForScreen(const QString& screenName, const QObject* context,
                                      ScreenLayoutCallback callback) = 0;
    virtual void assignLayoutToScreen(const QString& screenName, const QString& layoutId) = 0;

Q_SIGNALS:
    void errorOccurred(const QString& error);
};

} // namespace Mullion
