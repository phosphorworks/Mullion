// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorCommandLine.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/EditorLaunchController.h>

#include <QCoreApplication>
#include <QFile>
#include <QList>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <atomic>
#include <memory>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

using namespace Mullion;

namespace {

EditorLaunchController::AcquireResult runSecondaryForward(const QString& socketPath, const QStringList& arguments,
                                                          const QString& activationToken)
{
    std::atomic<bool> done{false};
    EditorLaunchController::AcquireResult result = EditorLaunchController::AcquireResult::Failed;
    const std::unique_ptr<QThread> worker(QThread::create([&]() {
        EditorLaunchController secondary(socketPath);
        result = secondary.acquireOrForward(arguments, activationToken, 100);
        done.store(true);
    }));
    worker->start();
    const bool finished = QTest::qWaitFor(
        [&done]() {
            return done.load();
        },
        5000);
    worker->wait();
    return finished ? result : EditorLaunchController::AcquireResult::Failed;
}

int holdLockFile(const QString& path)
{
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) {
        return -1;
    }
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

} // namespace

class TestEditorLaunchController : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaultSocketPathTargetsMullion()
    {
        const QString path = EditorLaunchController::defaultSocketPath();
        QVERIFY(!path.isEmpty());
        QVERIFY2(path.contains(QStringLiteral("mullion")), qPrintable(path));
    }

    void primaryCreatesDirForwardsArgsAndToken()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString socketPath = dir.filePath(QStringLiteral("nested/dir/mullion.sock"));

        QList<EditorLaunchOptions> received;
        QStringList tokens;
        EditorLaunchController primary(socketPath);
        primary.setLaunchHandler([&received](const EditorLaunchOptions& opts) {
            received.append(opts);
        });
        primary.setActivationHandler([&tokens](const QString& token) {
            tokens.append(token);
        });
        primary.setScreenResolver([]() {
            return QStringLiteral("FALLBACK-SCREEN");
        });

        QCOMPARE(primary.acquireOrForward({QStringLiteral("mullion")}), EditorLaunchController::AcquireResult::Primary);

        const auto secondaryResult =
            runSecondaryForward(socketPath,
                                {QStringLiteral("mullion"), QStringLiteral("--screen"), QStringLiteral("DP-2"),
                                 QStringLiteral("--layout"), QStringLiteral("layout-1"), QStringLiteral("--preview")},
                                QStringLiteral("xdg-mullion-token-1"));
        QCOMPARE(secondaryResult, EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(received.size(), 1);
        QCOMPARE(received.first().screenId, QStringLiteral("DP-2"));
        QCOMPARE(received.first().layoutId, QStringLiteral("layout-1"));
        QVERIFY(received.first().preview);
        QVERIFY(!received.first().createNew);
        QVERIFY(!received.first().newTemplate);
        QCOMPARE(tokens, QStringList{QStringLiteral("xdg-mullion-token-1")});
    }

    void forwardedLaunchesResolveScreenAndHandleConflictsAndMalformedArgs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString socketPath = dir.filePath(QStringLiteral("mullion-args.sock"));

        QList<EditorLaunchOptions> received;
        QStringList tokens;
        EditorLaunchController primary(socketPath);
        primary.setLaunchHandler([&received](const EditorLaunchOptions& opts) {
            received.append(opts);
        });
        primary.setActivationHandler([&tokens](const QString& token) {
            tokens.append(token);
        });
        primary.setScreenResolver([]() {
            return QStringLiteral("HDMI-A-1");
        });

        QCOMPARE(primary.acquireOrForward({QStringLiteral("mullion")}), EditorLaunchController::AcquireResult::Primary);

        QCOMPARE(runSecondaryForward(socketPath, {QStringLiteral("mullion"), QStringLiteral("--new")},
                                     QStringLiteral("tok-new")),
                 EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(received.size(), 1);
        QCOMPARE(received.last().screenId, QStringLiteral("HDMI-A-1"));
        QVERIFY(received.last().createNew);
        QVERIFY(!received.last().preview);

        QCOMPARE(runSecondaryForward(socketPath,
                                     {QStringLiteral("mullion"), QStringLiteral("-s"), QStringLiteral("DP-3"),
                                      QStringLiteral("-t"), QStringLiteral("tpl-42")},
                                     QStringLiteral("tok-tpl")),
                 EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(received.size(), 2);
        QCOMPARE(received.last().screenId, QStringLiteral("DP-3"));
        QCOMPARE(received.last().templateId, QStringLiteral("tpl-42"));
        QVERIFY(!received.last().newTemplate);

        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("--preview and --new are mutually exclusive")));
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("--new and --layout are mutually exclusive")));
        QCOMPARE(runSecondaryForward(socketPath,
                                     {QStringLiteral("mullion"), QStringLiteral("--new"), QStringLiteral("--layout"),
                                      QStringLiteral("ignored-id"), QStringLiteral("--preview")},
                                     QStringLiteral("tok-conflict")),
                 EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(received.size(), 3);
        QCOMPARE(received.last().screenId, QStringLiteral("HDMI-A-1"));
        QVERIFY(received.last().createNew);
        QVERIFY(received.last().layoutId.isEmpty());
        QVERIFY(!received.last().preview);

        for (const QString& flag :
             {QStringLiteral("--help"), QStringLiteral("-h"), QStringLiteral("--version"), QStringLiteral("-v")}) {
            QTest::ignoreMessage(QtWarningMsg,
                                 QRegularExpression(QStringLiteral("Ignoring forwarded --help or --version request")));
            QCOMPARE(runSecondaryForward(socketPath, {QStringLiteral("mullion"), flag}, QStringLiteral("tok-meta")),
                     EditorLaunchController::AcquireResult::Forwarded);
        }

        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("Ignoring invalid forwarded editor arguments")));
        QCOMPARE(runSecondaryForward(socketPath, {QStringLiteral("mullion"), QStringLiteral("--bogus-flag")},
                                     QStringLiteral("tok-bad")),
                 EditorLaunchController::AcquireResult::Forwarded);

        QCOMPARE(runSecondaryForward(socketPath, {QStringLiteral("mullion")}, QStringLiteral("tok-after-bad")),
                 EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(tokens,
                     (QStringList{QStringLiteral("tok-new"), QStringLiteral("tok-tpl"), QStringLiteral("tok-conflict"),
                                  QStringLiteral("tok-after-bad")}));
        QCOMPARE(received.size(), 4);
        QCOMPARE(received.last().screenId, QStringLiteral("HDMI-A-1"));
        QVERIFY(received.last().layoutId.isEmpty());
        QVERIFY(!received.last().createNew);
        QVERIFY(!received.last().newTemplate);
    }

    void deliversParkedActivationWhenHandlerAttaches()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString socketPath = dir.filePath(QStringLiteral("parked.sock"));

        QList<EditorLaunchOptions> received;
        QStringList tokens;
        EditorLaunchController primary(socketPath);
        primary.setActivationHandler([&tokens](const QString& token) {
            tokens.append(token);
        });
        primary.setScreenResolver([]() {
            return QStringLiteral("DP-9");
        });
        QCOMPARE(primary.acquireOrForward({QStringLiteral("mullion")}), EditorLaunchController::AcquireResult::Primary);

        QCOMPARE(
            runSecondaryForward(socketPath,
                                {QStringLiteral("mullion"), QStringLiteral("--screen"), QStringLiteral("DP-2"),
                                 QStringLiteral("--layout"), QStringLiteral("layout-9"), QStringLiteral("--preview")},
                                QStringLiteral("tok-parked")),
            EditorLaunchController::AcquireResult::Forwarded);
        QCoreApplication::processEvents();
        QVERIFY(received.isEmpty());
        QVERIFY(tokens.isEmpty());

        primary.setLaunchHandler([&received](const EditorLaunchOptions& opts) {
            received.append(opts);
        });
        QCOMPARE(received.size(), 1);
        QCOMPARE(received.first().screenId, QStringLiteral("DP-2"));
        QCOMPARE(received.first().layoutId, QStringLiteral("layout-9"));
        QVERIFY(received.first().preview);
        QCOMPARE(tokens, QStringList{QStringLiteral("tok-parked")});
    }

    void retriesWhenLockReleasesAndFailsWhenHeld()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString retrySocket = dir.filePath(QStringLiteral("retry.sock"));
        const int retryFd = holdLockFile(retrySocket + QStringLiteral(".lock"));
        QVERIFY(retryFd >= 0);
        const std::unique_ptr<QThread> releaser(QThread::create([retryFd]() {
            QThread::msleep(200);
            ::close(retryFd);
        }));
        releaser->start();
        const auto joinReleaser = qScopeGuard([&releaser]() {
            releaser->wait();
        });
        EditorLaunchController recovered(retrySocket);
        QCOMPARE(recovered.acquireOrForward({QStringLiteral("mullion")}, QString(), 2000),
                 EditorLaunchController::AcquireResult::Primary);

        const QString heldSocket = dir.filePath(QStringLiteral("held.sock"));
        const int heldFd = holdLockFile(heldSocket + QStringLiteral(".lock"));
        QVERIFY(heldFd >= 0);
        const auto closeHeld = qScopeGuard([heldFd]() {
            ::close(heldFd);
        });
        EditorLaunchController blocked(heldSocket);
        QCOMPARE(blocked.acquireOrForward({QStringLiteral("mullion")}, QString(), 50),
                 EditorLaunchController::AcquireResult::Failed);
    }

    void wiredToRealEditorControllerAppliesForwardedLaunches()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString socketPath = dir.filePath(QStringLiteral("real-controller.sock"));

        QStringList tokens;
        EditorController controller(QString{});
        EditorLaunchController primary(socketPath, &controller);
        primary.setActivationHandler([&tokens](const QString& token) {
            tokens.append(token);
        });
        primary.setScreenResolver([]() {
            return QStringLiteral("DP-1");
        });

        QCOMPARE(primary.acquireOrForward({QStringLiteral("mullion")}), EditorLaunchController::AcquireResult::Primary);

        QCOMPARE(runSecondaryForward(socketPath,
                                     {QStringLiteral("mullion"), QStringLiteral("--screen"), QStringLiteral("DP-1"),
                                      QStringLiteral("--new")},
                                     QStringLiteral("tok-real-1")),
                 EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(tokens.size(), 1);
        QCOMPARE(controller.targetScreen(), QStringLiteral("DP-1"));
        QCOMPARE(controller.editorMode(), EditorController::ModeLayout);
        QVERIFY(!controller.previewMode());
        QVERIFY(!controller.layoutId().isEmpty());
        QVERIFY(controller.hasUnsavedChanges());
        QVERIFY(!controller.isSaved());

        QSignalSpy confirmSpy(&controller, &EditorController::launchRequestRequiresConfirmation);
        QCOMPARE(runSecondaryForward(socketPath,
                                     {QStringLiteral("mullion"), QStringLiteral("--new-scrolling-template")},
                                     QStringLiteral("tok-real-2")),
                 EditorLaunchController::AcquireResult::Forwarded);
        QTRY_COMPARE(tokens.size(), 2);
        QCOMPARE(confirmSpy.count(), 1);
        QCOMPARE(controller.editorMode(), EditorController::ModeLayout);
        QVERIFY(!controller.pendingActionDescription().isEmpty());

        controller.confirmPendingLaunch();
        QCOMPARE(controller.editorMode(), EditorController::ModeScrollingTemplate);
        QVERIFY(!controller.previewMode());
        QVERIFY(controller.pendingActionDescription().isEmpty());
        QCOMPARE(tokens, (QStringList{QStringLiteral("tok-real-1"), QStringLiteral("tok-real-2")}));
    }
};

QTEST_MAIN(TestEditorLaunchController)
#include "test_editor_launch_controller.moc"
