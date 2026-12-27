// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <PhosphorIpc/IpcCallContext.h>
#include <PhosphorIpc/IpcPendingReply.h>
#include <PhosphorIpc/IpcProtocol.h>
#include <PhosphorIpc/IpcRouter.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QTemporaryDir>

#include <functional>
#include <vector>

namespace MullionTest {

namespace Target = PhosphorPlacementIpc::Target;

class FakeLayoutsTarget : public QObject, protected PhosphorIpc::IpcCallContext
{
    Q_OBJECT

public:
    QJsonObject getResult;
    QString getErrorCode;
    QString getErrorMessage;
    QString lastGetId;

    QJsonObject saveResult;
    QString saveErrorCode;
    QString saveErrorMessage;
    QJsonObject saveErrorDetail;
    QJsonObject lastSavedPayload;
    QList<QJsonObject> savedPayloads;
    int saveCalls = 0;
    bool deferSave = false;
    std::vector<PhosphorIpc::IpcPendingReply> pendingSaveReplies;
    std::function<void(const QJsonObject&)> onSave;

    QJsonObject importResult;
    QString importErrorCode;
    QString importErrorMessage;

    QString exportErrorCode;
    QString exportErrorMessage;
    QString lastExportId;
    QString lastExportPath;

    Q_INVOKABLE QJsonObject get(const QString& id)
    {
        lastGetId = id;
        if (!getErrorCode.isEmpty()) {
            sendErrorReply(getErrorCode, getErrorMessage);
            return {};
        }
        return getResult;
    }

    Q_INVOKABLE QJsonObject save(const QJsonObject& layout)
    {
        ++saveCalls;
        lastSavedPayload = layout;
        savedPayloads.append(layout);
        if (onSave) {
            onSave(layout);
        }
        if (deferSave) {
            pendingSaveReplies.push_back(deferReply());
            return {};
        }
        if (!saveErrorCode.isEmpty()) {
            sendErrorReply(saveErrorCode, saveErrorMessage, saveErrorDetail);
            return {};
        }
        return saveResult;
    }

    Q_INVOKABLE QJsonObject importFile(const QString& path)
    {
        Q_UNUSED(path)
        if (!importErrorCode.isEmpty()) {
            sendErrorReply(importErrorCode, importErrorMessage);
            return {};
        }
        return importResult;
    }

    Q_INVOKABLE void exportFile(const QString& id, const QString& path)
    {
        lastExportId = id;
        lastExportPath = path;
        if (!exportErrorCode.isEmpty()) {
            sendErrorReply(exportErrorCode, exportErrorMessage);
        }
    }

Q_SIGNALS:
    void changed(const QJsonObject& change);
};

class FakeAssignmentsTarget : public QObject, protected PhosphorIpc::IpcCallContext
{
    Q_OBJECT

public:
    PhosphorPlacementIpc::AssignmentInfo resolveResult;
    QString resolveErrorCode;
    QList<PhosphorPlacementIpc::ScreenStateInfo> stateList;
    QString statesErrorCode;
    QJsonArray lastApplyChanges;
    bool lastApplySessionOnly = true;
    int applyCalls = 0;
    QString applyErrorCode;
    QString applyErrorMessage;

    Q_INVOKABLE QJsonObject resolve(const QString& screen, int desktop, const QString& activity)
    {
        Q_UNUSED(screen)
        Q_UNUSED(desktop)
        Q_UNUSED(activity)
        if (!resolveErrorCode.isEmpty()) {
            sendErrorReply(resolveErrorCode, QStringLiteral("resolve failed"));
            return {};
        }
        return resolveResult.toJson();
    }

    Q_INVOKABLE QJsonArray states()
    {
        if (!statesErrorCode.isEmpty()) {
            sendErrorReply(statesErrorCode, QStringLiteral("states failed"));
            return {};
        }
        return PhosphorPlacementIpc::listToJson(stateList);
    }

    Q_INVOKABLE QJsonObject apply(const QJsonArray& changes, bool sessionOnly)
    {
        ++applyCalls;
        lastApplyChanges = changes;
        lastApplySessionOnly = sessionOnly;
        for (const QJsonValue& item : changes) {
            const QJsonObject obj = item.toObject();
            if (obj.contains(QStringLiteral("desktop")) && obj.value(QStringLiteral("desktop")).toInt(-1) < 1) {
                sendErrorReply(QString::fromLatin1(PhosphorIpc::ErrorCode::InvalidArg),
                               QStringLiteral("'desktop' is not a number from 1"));
                return {};
            }
            if (obj.contains(QStringLiteral("activity"))
                && obj.value(QStringLiteral("activity")).toString().isEmpty()) {
                sendErrorReply(QString::fromLatin1(PhosphorIpc::ErrorCode::InvalidArg),
                               QStringLiteral("'activity' is not the ID of an activity"));
                return {};
            }
        }
        if (!applyErrorCode.isEmpty()) {
            sendErrorReply(applyErrorCode, applyErrorMessage);
            return {};
        }
        return QJsonObject{{QStringLiteral("revision"), 1}};
    }

Q_SIGNALS:
    void changed(const QJsonObject& change);
};

class FakeScreensTarget : public QObject, protected PhosphorIpc::IpcCallContext
{
    Q_OBJECT

public:
    QList<PhosphorPlacementIpc::ScreenInfo> screenList;

    Q_INVOKABLE QJsonArray list()
    {
        return PhosphorPlacementIpc::listToJson(screenList);
    }

    Q_INVOKABLE QJsonObject get(const QString& screen)
    {
        for (const auto& info : std::as_const(screenList)) {
            if (info.screen == screen) {
                return info.toJson();
            }
            for (const auto& part : info.parts) {
                if (part.screen == screen) {
                    PhosphorPlacementIpc::ScreenInfo partInfo;
                    partInfo.screen = part.screen;
                    partInfo.name = part.name;
                    partInfo.geometry = part.geometry;
                    partInfo.availableGeometry = part.availableGeometry;
                    partInfo.primary = part.primary;
                    partInfo.pixelSize = part.pixelSize;
                    partInfo.pixelSizeKnown = part.pixelSizeKnown;
                    partInfo.stripAxis = part.stripAxis;
                    partInfo.monitor = info.screen;
                    partInfo.index = part.index;
                    partInfo.region = part.region;
                    return partInfo.toJson();
                }
            }
        }
        sendErrorReply(QString::fromLatin1(PhosphorIpc::ErrorCode::NoScreen), QStringLiteral("no screen"));
        return {};
    }

Q_SIGNALS:
    void changed(const QJsonObject& change);
};

class FakeDesktopsTarget : public QObject, protected PhosphorIpc::IpcCallContext
{
    Q_OBJECT

public:
    QList<PhosphorPlacementIpc::DesktopInfo> desktopList;
    PhosphorPlacementIpc::ActivityList activityList;

    Q_INVOKABLE QJsonArray list()
    {
        return PhosphorPlacementIpc::listToJson(desktopList);
    }

    Q_INVOKABLE QJsonObject activities()
    {
        return activityList.toJson();
    }

Q_SIGNALS:
    void changed(const QJsonObject& change);
    void activitiesChanged(const QJsonObject& change);
};

class FakePlacementTarget : public QObject, protected PhosphorIpc::IpcCallContext
{
    Q_OBJECT

public:
    PhosphorPlacementIpc::PlacementStatus placementStatus;

    Q_INVOKABLE QJsonObject status()
    {
        return placementStatus.toJson();
    }

Q_SIGNALS:
    void statusChanged(const QJsonObject& status);
};

class FakeSettingsTarget : public QObject, protected PhosphorIpc::IpcCallContext
{
    Q_OBJECT

public:
    QJsonObject values;
    QJsonObject lastSetPatch;
    QList<QJsonArray> getCalls;
    int setCalls = 0;
    QString setErrorCode;
    QString setErrorMessage;
    bool deferSet = false;
    std::vector<PhosphorIpc::IpcPendingReply> pendingSetReplies;
    std::function<void(const QJsonObject&)> onSet;

    Q_INVOKABLE QJsonObject get(const QJsonArray& keys)
    {
        getCalls.append(keys);
        if (keys.isEmpty()) {
            return values;
        }
        QJsonObject out;
        for (const QJsonValue& keyVal : keys) {
            const QString key = keyVal.toString();
            if (values.contains(key)) {
                out.insert(key, values.value(key));
            }
        }
        return out;
    }

    Q_INVOKABLE QJsonObject set(const QJsonObject& patch)
    {
        ++setCalls;
        lastSetPatch = patch;
        if (onSet) {
            onSet(patch);
        }
        if (deferSet) {
            pendingSetReplies.push_back(deferReply());
            return {};
        }
        if (!setErrorCode.isEmpty()) {
            sendErrorReply(setErrorCode, setErrorMessage);
            return {};
        }
        for (auto it = patch.constBegin(); it != patch.constEnd(); ++it) {
            values.insert(it.key(), it.value());
        }
        return QJsonObject{{QStringLiteral("ok"), true}};
    }

Q_SIGNALS:
    void changed(const QJsonObject& change);
};

/// In-process fake placement IPC server over an isolated socket.
/// Declares IpcRouter LAST so targets always outlive router registration.
struct FakePlacementServer
{
    QTemporaryDir dir;
    QString socketPath;
    FakeLayoutsTarget layouts;
    FakeAssignmentsTarget assignments;
    FakeScreensTarget screens;
    FakeDesktopsTarget desktops;
    FakePlacementTarget placement;
    FakeSettingsTarget settings;
    PhosphorIpc::IpcRouter router;

    FakePlacementServer()
    {
        if (!dir.isValid()) {
            return;
        }
        socketPath = dir.filePath(QStringLiteral("placement.sock"));
        (void)router.registerTarget(QString(Target::Layouts), &layouts);
        (void)router.registerTarget(QString(Target::Assignments), &assignments);
        (void)router.registerTarget(QString(Target::Screens), &screens);
        (void)router.registerTarget(QString(Target::Desktops), &desktops);
        (void)router.registerTarget(QString(Target::Placement), &placement);
        (void)router.registerTarget(QString(Target::Settings), &settings);

        namespace Event = PhosphorPlacementIpc::Event;
        QObject::connect(&layouts, &FakeLayoutsTarget::changed, &router, [this](const QJsonObject& payload) {
            router.broadcastEvent(QString(Target::Layouts), QString(Event::Changed), QJsonArray{payload});
        });
        QObject::connect(&screens, &FakeScreensTarget::changed, &router, [this](const QJsonObject& payload) {
            router.broadcastEvent(QString(Target::Screens), QString(Event::Changed), QJsonArray{payload});
        });
        QObject::connect(&desktops, &FakeDesktopsTarget::changed, &router, [this](const QJsonObject& payload) {
            router.broadcastEvent(QString(Target::Desktops), QString(Event::Changed), QJsonArray{payload});
        });
        QObject::connect(&desktops, &FakeDesktopsTarget::activitiesChanged, &router,
                         [this](const QJsonObject& payload) {
                             router.broadcastEvent(QString(Target::Desktops), QString(Event::ActivitiesChanged),
                                                   QJsonArray{payload});
                         });
        QObject::connect(&placement, &FakePlacementTarget::statusChanged, &router, [this](const QJsonObject& payload) {
            router.broadcastEvent(QString(Target::Placement), QString(Event::StatusChanged), QJsonArray{payload});
        });
        QObject::connect(&settings, &FakeSettingsTarget::changed, &router, [this](const QJsonObject& payload) {
            router.broadcastEvent(QString(Target::Settings), QString(Event::Changed), QJsonArray{payload});
        });
    }

    ~FakePlacementServer()
    {
        router.stop();
    }

    bool start()
    {
        return !socketPath.isEmpty() && router.start(socketPath);
    }
};

} // namespace MullionTest
