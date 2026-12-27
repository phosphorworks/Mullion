// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/IpcLayoutService.h>

#include "../Logging.h"

#include <MullionCore/EditorIpcClient.h>

#include <PhosphorIdentity/VirtualScreenId.h>
#include <PhosphorIpc/IpcProtocol.h>
#include <PhosphorLayoutApi/LayoutId.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>
#include <PhosphorScreens/ScreenIdentity.h>
#include <PhosphorZones/AssignmentEntry.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPointer>

#include <utility>

namespace Mullion {

namespace {

namespace Target = PhosphorPlacementIpc::Target;
namespace Error = PhosphorPlacementIpc::Error;
namespace Mode = PhosphorPlacementIpc::Mode;
namespace AssignmentSource = PhosphorPlacementIpc::AssignmentSource;

QString replyErrorText(const PhosphorIpc::IpcReply& reply)
{
    return reply.errorMessage.isEmpty() ? reply.errorCode : reply.errorMessage;
}

QString normalizeScreenId(const QString& screenName)
{
    if (PhosphorIdentity::VirtualScreenId::isVirtual(screenName)
        || !PhosphorScreens::ScreenIdentity::isConnectorName(screenName)) {
        return screenName;
    }
    const QString resolved = PhosphorScreens::ScreenIdentity::idForName(screenName);
    return resolved.isEmpty() ? screenName : resolved;
}

template<typename Callback, typename Value>
void invokeGuarded(QObject* dispatcher, const QObject* context, Callback callback, Value value)
{
    if (!dispatcher || !callback) {
        return;
    }
    const bool hasContext = (context != nullptr);
    QPointer<const QObject> guard(context);
    QMetaObject::invokeMethod(
        dispatcher,
        [hasContext, guard, cb = std::move(callback), val = std::move(value)]() mutable {
            if (hasContext && guard.isNull()) {
                return;
            }
            cb(std::move(val));
        },
        Qt::QueuedConnection);
}

} // namespace

IpcLayoutService::IpcLayoutService(EditorIpcClient* client, QObject* parent)
    : ILayoutService(parent)
    , m_client(client)
{
}

void IpcLayoutService::loadLayout(const QString& layoutId, const QObject* context, LoadCallback callback)
{
    QPointer<IpcLayoutService> self(this);
    if (layoutId.isEmpty()) {
        const QString error = tr("Failed to load layout: %1").arg(tr("Layout ID cannot be empty"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    if (!m_client) {
        const QString error = tr("Failed to load layout: %1").arg(tr("not connected"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    const bool hasContext = (context != nullptr);
    QPointer<const QObject> guard(context);
    m_client->call(Target::Layouts, QLatin1StringView("get"), QJsonArray{layoutId}, this,
                   [self, hasContext, guard, layoutId, cb = std::move(callback)](const PhosphorIpc::IpcReply& reply) {
                       if (!self) {
                           return;
                       }
                       const auto deliver = [&](std::expected<QString, QString> value) {
                           if (cb && (!hasContext || !guard.isNull())) {
                               cb(std::move(value));
                           }
                       };
                       if (reply.isError()) {
                           QString error;
                           if (!reply.fromClient
                               && reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::NoLayout)) {
                               qCWarning(lcMullion) << "loadLayout: host holds no layout with id" << layoutId;
                               error = tr("That layout is no longer available.");
                           } else {
                               const QString err = replyErrorText(reply);
                               qCWarning(lcMullion) << "loadLayout: failed for" << layoutId << err;
                               error = tr("Failed to load layout: %1").arg(err);
                           }
                           Q_EMIT self->errorOccurred(error);
                           deliver(std::unexpected(error));
                           return;
                       }
                       const QJsonObject obj = reply.result.toObject();
                       if (!reply.result.isObject() || obj.isEmpty()) {
                           qCWarning(lcMullion) << "loadLayout: host returned empty layout for id" << layoutId;
                           const QString error = tr("That layout is no longer available.");
                           Q_EMIT self->errorOccurred(error);
                           deliver(std::unexpected(error));
                           return;
                       }
                       deliver(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
                   });
}

void IpcLayoutService::createLayout(const QString& jsonLayout, const QObject* context, CreateCallback callback)
{
    QPointer<IpcLayoutService> self(this);
    if (jsonLayout.isEmpty()) {
        const QString error = tr("Failed to create layout: %1").arg(tr("Layout JSON cannot be empty"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(jsonLayout.toUtf8());
    if (!doc.isObject()) {
        const QString error = tr("Failed to create layout: %1").arg(tr("Invalid layout data format"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    if (!m_client) {
        const QString error = tr("Failed to create layout: %1").arg(tr("not connected"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    // layouts.save() creates a new layout only when `id` is omitted.
    QJsonObject payload = doc.object();
    payload.remove(QLatin1String("id"));

    const bool hasContext = (context != nullptr);
    QPointer<const QObject> guard(context);
    m_client->call(Target::Layouts, QLatin1StringView("save"), QJsonArray{payload}, this,
                   [self, hasContext, guard, cb = std::move(callback)](const PhosphorIpc::IpcReply& reply) {
                       if (!self) {
                           return;
                       }
                       const auto deliver = [&](std::expected<QString, QString> value) {
                           if (cb && (!hasContext || !guard.isNull())) {
                               cb(std::move(value));
                           }
                       };
                       if (reply.isError()) {
                           const QString err = replyErrorText(reply);
                           const QString error = tr("Failed to create layout: %1").arg(err);
                           qCWarning(lcMullion) << "createLayout: failed:" << err;
                           Q_EMIT self->errorOccurred(error);
                           deliver(std::unexpected(error));
                           return;
                       }
                       const QString layoutId = reply.result.toObject().value(QLatin1String("id")).toString();
                       if (layoutId.isEmpty()) {
                           const QString error = tr("Created layout but received empty ID");
                           qCWarning(lcMullion) << error;
                           Q_EMIT self->errorOccurred(error);
                           deliver(std::unexpected(error));
                           return;
                       }
                       deliver(layoutId);
                   });
}

void IpcLayoutService::updateLayout(const QString& jsonLayout, const QObject* context, UpdateCallback callback)
{
    QPointer<IpcLayoutService> self(this);
    if (jsonLayout.isEmpty()) {
        const QString error = tr("Failed to update layout: %1").arg(tr("Layout JSON cannot be empty"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(jsonLayout.toUtf8());
    if (!doc.isObject()) {
        const QString error = tr("Failed to update layout: %1").arg(tr("Invalid layout data format"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    if (!m_client) {
        const QString error = tr("Failed to update layout: %1").arg(tr("not connected"));
        Q_EMIT errorOccurred(error);
        if (self) {
            invokeGuarded(self.data(), context, std::move(callback), std::unexpected(error));
        }
        return;
    }

    const bool hasContext = (context != nullptr);
    QPointer<const QObject> guard(context);
    m_client->call(Target::Layouts, QLatin1StringView("save"), QJsonArray{doc.object()}, this,
                   [self, hasContext, guard, cb = std::move(callback)](const PhosphorIpc::IpcReply& reply) {
                       if (!self) {
                           return;
                       }
                       const auto deliver = [&](std::expected<void, QString> value) {
                           if (cb && (!hasContext || !guard.isNull())) {
                               cb(std::move(value));
                           }
                       };
                       if (reply.isError()) {
                           const bool hostRefused = !reply.fromClient
                               && (reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::InvalidArg)
                                   || reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::NoLayout)
                                   || reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::WriteFailed)
                                   || reply.errorCode == Error::ReadOnly || reply.errorCode == Error::Refused);
                           QString error;
                           if (hostRefused) {
                               qCWarning(lcMullion) << "updateLayout: host rejected the layout:" << reply.errorCode
                                                    << reply.errorMessage;
                               error = tr("The layout could not be saved.");
                           } else {
                               const QString err = replyErrorText(reply);
                               qCWarning(lcMullion) << "updateLayout: failed:" << err;
                               error = tr("Failed to update layout: %1").arg(err);
                           }
                           Q_EMIT self->errorOccurred(error);
                           deliver(std::unexpected(error));
                           return;
                       }
                       const QString savedId = reply.result.toObject().value(QLatin1String("id")).toString();
                       if (!reply.result.isObject() || savedId.isEmpty()) {
                           qCWarning(lcMullion) << "updateLayout: host returned empty layout object";
                           const QString error = tr("The layout could not be saved.");
                           Q_EMIT self->errorOccurred(error);
                           deliver(std::unexpected(error));
                           return;
                       }
                       deliver({});
                   });
}

void IpcLayoutService::getLayoutIdForScreen(const QString& screenName, const QObject* context,
                                            ScreenLayoutCallback callback)
{
    if (screenName.isEmpty()) {
        qCWarning(lcMullion) << "getLayoutIdForScreen: empty screenName";
        invokeGuarded(this, context, std::move(callback), QString());
        return;
    }

    if (!m_client) {
        invokeGuarded(this, context, std::move(callback), QString());
        return;
    }

    const QString resolvedScreen = normalizeScreenId(screenName);
    const QStringList screenVariants = PhosphorIdentity::VirtualScreenId::isVirtual(resolvedScreen)
        ? QStringList{resolvedScreen}
        : PhosphorScreens::ScreenIdentity::variantsFor(resolvedScreen);
    QPointer<IpcLayoutService> self(this);
    const bool hasContext = (context != nullptr);
    QPointer<const QObject> guard(context);
    m_client->call(
        Target::Assignments, QLatin1StringView("resolve"), QJsonArray{resolvedScreen, 0, QString()}, this,
        [self, hasContext, guard, screenName, screenVariants,
         cb = std::move(callback)](const PhosphorIpc::IpcReply& reply) mutable {
            if (!self || !cb || (hasContext && guard.isNull())) {
                return;
            }
            if (reply.isError()) {
                qCWarning(lcMullion) << "assignments.resolve failed for screen" << screenName << replyErrorText(reply);
                cb(QString());
                return;
            }
            const auto info = PhosphorPlacementIpc::AssignmentInfo::fromJson(reply.result.toObject());
            if (!info || info->source == AssignmentSource::Default || info->mode != Mode::Snapping) {
                cb(QString());
                return;
            }
            if (info->layout.isEmpty() || info->layout == PhosphorZones::NoSnappingLayout
                || PhosphorLayout::LayoutId::isAutotile(info->layout)) {
                cb(QString());
                return;
            }
            const QString candidateLayout = info->layout;
            if (!self->m_client) {
                cb(QString());
                return;
            }
            self->m_client->call(Target::Assignments, QLatin1StringView("states"), QJsonArray{}, self.data(),
                                 [hasContext, guard, screenName, screenVariants, candidateLayout,
                                  cb = std::move(cb)](const PhosphorIpc::IpcReply& statesReply) {
                                     if (!cb || (hasContext && guard.isNull())) {
                                         return;
                                     }
                                     if (statesReply.isError() || !statesReply.result.isArray()) {
                                         qCWarning(lcMullion) << "assignments.states failed for screen" << screenName
                                                              << replyErrorText(statesReply);
                                         cb(QString());
                                         return;
                                     }
                                     const QList<PhosphorPlacementIpc::ScreenStateInfo> states =
                                         PhosphorPlacementIpc::listFromJson<PhosphorPlacementIpc::ScreenStateInfo>(
                                             statesReply.result.toArray());
                                     for (const PhosphorPlacementIpc::ScreenStateInfo& state : states) {
                                         if (!screenVariants.contains(state.screen)) {
                                             continue;
                                         }
                                         if (state.assignedMode != Mode::Snapping || state.snappingLayoutId.isEmpty()
                                             || state.snappingLayoutId == PhosphorZones::NoSnappingLayout
                                             || PhosphorLayout::LayoutId::isAutotile(state.snappingLayoutId)) {
                                             cb(QString());
                                             return;
                                         }
                                         cb(state.snappingLayoutId);
                                         return;
                                     }
                                     cb(candidateLayout);
                                 });
        });
}

void IpcLayoutService::assignLayoutToScreen(const QString& screenName, const QString& layoutId)
{
    if (screenName.isEmpty() || layoutId.isEmpty()) {
        qCWarning(lcMullion) << "assignLayoutToScreen: empty parameters, screen=" << screenName
                             << "layoutId=" << layoutId;
        return;
    }

    if (!m_client) {
        Q_EMIT errorOccurred(tr("Failed to assign layout to screen: %1").arg(tr("not connected")));
        return;
    }

    const QString resolvedScreen = normalizeScreenId(screenName);
    const QJsonObject change{
        {QStringLiteral("screen"), resolvedScreen},
        {QStringLiteral("mode"), QString(Mode::Snapping)},
        {QStringLiteral("layout"), layoutId},
    };
    QPointer<IpcLayoutService> self(this);
    m_client->call(Target::Assignments, QLatin1StringView("apply"), QJsonArray{QJsonArray{change}, false}, this,
                   [self, resolvedScreen, layoutId](const PhosphorIpc::IpcReply& reply) {
                       if (!self || !reply.isError()) {
                           return;
                       }
                       const QString err = replyErrorText(reply);
                       qCWarning(lcMullion) << "assignLayoutToScreen: failed for layout" << layoutId << "to screen"
                                            << resolvedScreen << err;
                       Q_EMIT self->errorOccurred(tr("Failed to assign layout to screen: %1").arg(err));
                   });
}

} // namespace Mullion
