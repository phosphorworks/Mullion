// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "ILayoutService.h"
#include "mullioncore_export.h"

#include <QPointer>

namespace Mullion {

class EditorIpcClient;

/// Asynchronous placement-IPC implementation of ILayoutService.
///
/// Communicates with the placement host over PhosphorPlacementIpc (`layouts.*`
/// and `assignments.*`) through a borrowed EditorIpcClient.
class MULLIONCORE_EXPORT IpcLayoutService : public ILayoutService
{
    Q_OBJECT

public:
    explicit IpcLayoutService(EditorIpcClient* client, QObject* parent = nullptr);
    ~IpcLayoutService() override = default;

    void loadLayout(const QString& layoutId, const QObject* context, LoadCallback callback) override;
    void createLayout(const QString& jsonLayout, const QObject* context, CreateCallback callback) override;
    void updateLayout(const QString& jsonLayout, const QObject* context, UpdateCallback callback) override;
    void getLayoutIdForScreen(const QString& screenName, const QObject* context,
                              ScreenLayoutCallback callback) override;
    void assignLayoutToScreen(const QString& screenName, const QString& layoutId) override;

private:
    QPointer<EditorIpcClient> m_client;
};

} // namespace Mullion
