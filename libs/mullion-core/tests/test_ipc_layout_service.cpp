// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FakePlacementServer.h"

#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/IpcLayoutService.h>

#include <PhosphorIpc/IpcProtocol.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>
#include <QUuid>

#include <expected>
#include <memory>

using namespace Mullion;
using MullionTest::FakePlacementServer;
namespace Mode = PhosphorPlacementIpc::Mode;
namespace AssignmentSource = PhosphorPlacementIpc::AssignmentSource;

class TestIpcLayoutService : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void updateLayoutReportsHostRefusal()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.layouts.saveErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::InvalidArg);
        server.layouts.saveErrorMessage = QStringLiteral("bad layout");

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        QSignalSpy errors(&service, &ILayoutService::errorOccurred);

        bool callbackRan = false;
        bool ok = true;
        QString errorText;
        service.updateLayout(QStringLiteral("{\"id\":\"x\"}"), this, [&](const std::expected<void, QString>& res) {
            callbackRan = true;
            ok = res.has_value();
            if (!res) {
                errorText = res.error();
            }
        });

        QTRY_VERIFY(callbackRan);
        QVERIFY(!ok);
        QVERIFY(!errorText.isEmpty());
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.constFirst().constFirst().toString(), errorText);
    }

    void updateLayoutRejectsEmptyObjectResult()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.layouts.saveResult = QJsonObject{};

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        QSignalSpy errors(&service, &ILayoutService::errorOccurred);

        bool callbackRan = false;
        bool ok = true;
        QString errorText;
        service.updateLayout(QStringLiteral("{\"id\":\"x\"}"), this, [&](const std::expected<void, QString>& res) {
            callbackRan = true;
            ok = res.has_value();
            if (!res) {
                errorText = res.error();
            }
        });

        QTRY_VERIFY(callbackRan);
        QVERIFY(!ok);
        QVERIFY(!errorText.isEmpty());
        QCOMPARE(errors.count(), 1);
    }

    void updateLayoutReportsHostAcceptance()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), QStringLiteral("layout-1")}};

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        QSignalSpy errors(&service, &ILayoutService::errorOccurred);

        bool callbackRan = false;
        bool ok = false;
        service.updateLayout(QStringLiteral("{\"id\":\"layout-1\"}"), this,
                             [&](const std::expected<void, QString>& res) {
                                 callbackRan = true;
                                 ok = res.has_value();
                             });

        QTRY_VERIFY(callbackRan);
        QVERIFY(ok);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(server.layouts.lastSavedPayload.value(QStringLiteral("id")).toString(), QStringLiteral("layout-1"));
    }

    void createLayoutOmitsIdAndReturnsCreatedId()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        const QString createdId = QUuid::createUuid().toString();
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), createdId}};

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        QSignalSpy errors(&service, &ILayoutService::errorOccurred);

        bool callbackRan = false;
        QString returnedId;
        service.createLayout(QStringLiteral("{\"id\":\"draft-id\",\"name\":\"Grid\"}"), this,
                             [&](const std::expected<QString, QString>& res) {
                                 callbackRan = true;
                                 if (res) {
                                     returnedId = *res;
                                 }
                             });

        QTRY_VERIFY(callbackRan);
        QCOMPARE(returnedId, createdId);
        QCOMPARE(errors.count(), 0);
        QVERIFY(!server.layouts.lastSavedPayload.contains(QStringLiteral("id")));
    }

    void loadLayoutReportsMissingLayoutAndReturnsDocument()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.layouts.getErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::NoLayout);
        server.layouts.getErrorMessage = QStringLiteral("no layout");

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        QSignalSpy errors(&service, &ILayoutService::errorOccurred);

        bool callbackRan = false;
        QString doc;
        QString loadError;
        service.loadLayout(QStringLiteral("missing"), this, [&](const std::expected<QString, QString>& res) {
            callbackRan = true;
            if (res) {
                doc = *res;
            } else {
                loadError = res.error();
            }
        });
        QTRY_VERIFY(callbackRan);
        QVERIFY(doc.isEmpty());
        QVERIFY(!loadError.isEmpty());
        QCOMPARE(errors.count(), 1);

        server.layouts.getErrorCode.clear();
        server.layouts.getResult =
            QJsonObject{{QStringLiteral("id"), QStringLiteral("x")}, {QStringLiteral("name"), QStringLiteral("Demo")}};
        callbackRan = false;
        service.loadLayout(QStringLiteral("x"), this, [&](const std::expected<QString, QString>& res) {
            callbackRan = true;
            if (res) {
                doc = *res;
            }
        });
        QTRY_VERIFY(callbackRan);
        QCOMPARE(QJsonDocument::fromJson(doc.toUtf8()).object().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Demo"));
        QCOMPARE(errors.count(), 1);
    }

    void getLayoutIdForScreenFiltersDefaultAndNonSnapping()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);

        const auto makeAssignment = [](const QString& screen, const QString& mode, const QString& layout,
                                       const QString& source) {
            PhosphorPlacementIpc::AssignmentInfo info;
            info.screen = screen;
            info.mode = mode;
            info.layout = layout;
            info.source = source;
            return info;
        };

        const auto resolveOnce = [&](const PhosphorPlacementIpc::AssignmentInfo& info) {
            server.assignments.resolveResult = info;
            bool done = false;
            QString out;
            service.getLayoutIdForScreen(QStringLiteral("DP-1"), this, [&](const QString& id) {
                done = true;
                out = id;
            });
            const bool completed = QTest::qWaitFor([&done] {
                return done;
            });
            return completed ? out : QStringLiteral("<timeout>");
        };

        QCOMPARE(resolveOnce(makeAssignment(QStringLiteral("DP-1"), QString(Mode::Snapping),
                                            QStringLiteral("{11111111-1111-1111-1111-111111111111}"),
                                            QString(AssignmentSource::Default))),
                 QString());

        QCOMPARE(resolveOnce(makeAssignment(QStringLiteral("DP-1"), QString(Mode::Tiling),
                                            QStringLiteral("autotile:master-stack"), QString(AssignmentSource::Saved))),
                 QString());

        const QString defaultId = QStringLiteral("{11111111-1111-1111-1111-111111111111}");
        PhosphorPlacementIpc::ScreenStateInfo modePinState;
        modePinState.screen = QStringLiteral("DP-1");
        modePinState.mode = QString(Mode::Snapping);
        modePinState.assignedMode = modePinState.mode;
        modePinState.layoutId = defaultId;
        modePinState.snappingLayoutId = QString();
        server.assignments.stateList = {modePinState};
        QCOMPARE(resolveOnce(makeAssignment(QStringLiteral("DP-1"), QString(Mode::Snapping), defaultId,
                                            QString(AssignmentSource::Saved))),
                 QString());

        const QString assignedId = QStringLiteral("{22222222-2222-2222-2222-222222222222}");
        PhosphorPlacementIpc::ScreenStateInfo assignedState;
        assignedState.screen = QStringLiteral("DP-1");
        assignedState.mode = QString(Mode::Snapping);
        assignedState.assignedMode = assignedState.mode;
        assignedState.layoutId = assignedId;
        assignedState.snappingLayoutId = assignedId;
        server.assignments.stateList = {assignedState};
        QCOMPARE(resolveOnce(makeAssignment(QStringLiteral("DP-1"), QString(Mode::Snapping), assignedId,
                                            QString(AssignmentSource::Saved))),
                 assignedId);

        assignedState.mode = QString(Mode::Off);
        server.assignments.stateList = {assignedState};
        auto offAssignment = makeAssignment(QStringLiteral("DP-1"), QString(Mode::Snapping), assignedId,
                                            QString(AssignmentSource::Saved));
        offAssignment.enabled = false;
        QCOMPARE(resolveOnce(offAssignment), assignedId);
    }

    void assignLayoutToScreenOmitsDesktopAndActivity()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        QSignalSpy errors(&service, &ILayoutService::errorOccurred);

        const QString layoutId = QUuid::createUuid().toString();
        service.assignLayoutToScreen(QStringLiteral("MON-1"), layoutId);
        QTRY_COMPARE(server.assignments.applyCalls, 1);

        bool fenceDone = false;
        server.layouts.getResult = QJsonObject{{QStringLiteral("id"), layoutId}};
        service.loadLayout(layoutId, this, [&](const std::expected<QString, QString>&) {
            fenceDone = true;
        });
        QTRY_VERIFY(fenceDone);

        QCOMPARE(errors.count(), 0);
        QCOMPARE(server.assignments.lastApplySessionOnly, false);
        QCOMPARE(server.assignments.lastApplyChanges.size(), 1);
        const QJsonObject change = server.assignments.lastApplyChanges.first().toObject();
        QCOMPARE(change.value(QStringLiteral("screen")).toString(), QStringLiteral("MON-1"));
        QCOMPARE(change.value(QStringLiteral("mode")).toString(), QString(Mode::Snapping));
        QCOMPARE(change.value(QStringLiteral("layout")).toString(), layoutId);
        QVERIFY(!change.contains(QStringLiteral("desktop")));
        QVERIFY(!change.contains(QStringLiteral("activity")));
    }

    void destroyedContextSkipsAsyncCallback()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.layouts.getResult = QJsonObject{{QStringLiteral("id"), QStringLiteral("x")}};

        EditorIpcClient client(server.socketPath);
        client.start();
        QTRY_VERIFY(client.isConnected());

        IpcLayoutService service(&client);
        auto context = std::make_unique<QObject>();
        bool callbackRan = false;
        service.loadLayout(QStringLiteral("x"), context.get(), [&](const std::expected<QString, QString>&) {
            callbackRan = true;
        });
        context.reset();

        bool fenceDone = false;
        service.loadLayout(QStringLiteral("x"), this, [&](const std::expected<QString, QString>&) {
            fenceDone = true;
        });
        QTRY_VERIFY(fenceDone);
        QVERIFY(!callbackRan);
    }
};

QTEST_MAIN(TestIpcLayoutService)
#include "test_ipc_layout_service.moc"
