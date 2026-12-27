// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

#include <MullionCore/EditorController.h>

#include <PhosphorDesign/Fonts.h>
#include <PhosphorPaths/QmlRuntime.h>
#include <PhosphorPaths/SuiteDirectories.h>

#include <QGuiApplication>
#include <QMutex>
#include <QMutexLocker>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStringList>
#include <QTest>
#include <QVariantMap>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(org_phosphor_works_mullionPlugin)
Q_IMPORT_QML_PLUGIN(Phosphor_StylePlugin)
Q_IMPORT_QML_PLUGIN(Phosphor_DesignPlugin)

namespace {

QMutex g_warningMutex;
QStringList* g_capturedWarnings = nullptr;
QtMessageHandler g_previousHandler = nullptr;

void captureQmlWarnings(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    QtMessageHandler prev = nullptr;
    {
        QMutexLocker locker(&g_warningMutex);
        if (g_capturedWarnings && (type == QtWarningMsg || type == QtCriticalMsg)) {
            g_capturedWarnings->append(msg);
        }
        prev = g_previousHandler;
    }
    if (prev) {
        prev(type, context, msg);
    }
}

struct ScopedWarningTrap
{
    Q_DISABLE_COPY_MOVE(ScopedWarningTrap)

    QStringList warnings;

    ScopedWarningTrap()
    {
        QMutexLocker locker(&g_warningMutex);
        g_capturedWarnings = &warnings;
        g_previousHandler = qInstallMessageHandler(captureQmlWarnings);
    }

    ~ScopedWarningTrap()
    {
        QMutexLocker locker(&g_warningMutex);
        qInstallMessageHandler(g_previousHandler);
        g_previousHandler = nullptr;
        g_capturedWarnings = nullptr;
    }

    [[nodiscard]] QStringList snapshot() const
    {
        QMutexLocker locker(&g_warningMutex);
        return warnings;
    }
};

} // namespace

class TestMainWindow : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        PhosphorPaths::applyQmlRuntimeFixes();
        PhosphorPaths::setAppDirectoryName(QStringLiteral("mullion"));
        QQuickStyle::setStyle(QStringLiteral("Phosphor.Style"));
        QGuiApplication::setApplicationDisplayName(QStringLiteral("Mullion"));
        QGuiApplication::instance()->setProperty("phosphorFollowDesktop", false);
        QVERIFY(PhosphorDesign::registerFonts());
    }

    void editorWindowLoadsWithZeroQmlWarningsAndSwitchesModesAndPanels()
    {
        ScopedWarningTrap trap;
        {
            Mullion::EditorController controller(QString{});
            controller.createNewLayout();
            controller.addZone(0.0, 0.0, 0.5, 1.0);
            controller.addZone(0.5, 0.0, 0.5, 1.0);

            QQmlApplicationEngine engine;
            engine.setInitialProperties(QVariantMap{
                {QStringLiteral("editorController"), QVariant::fromValue(&controller)},
                {QStringLiteral("initialWindowSize"), QSize(1180, 664)},
                {QStringLiteral("initialScheme"), QStringLiteral("dark")},
                {QStringLiteral("shotMode"), true},
            });
            engine.loadFromModule("org.phosphor_works.mullion", "EditorWindow");

            QCOMPARE(engine.rootObjects().size(), 1);
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
            QVERIFY(window);
            QCOMPARE(window->title(), QStringLiteral("Mullion"));

            window->show();
            QCoreApplication::processEvents();

            // Switch through panels and modes without producing any QML warnings.
            const QStringList panels = {
                QStringLiteral("screens"), QStringLiteral("templates"),
                QStringLiteral("snap"),    QStringLiteral("settings"),
                QStringLiteral("show"),    QStringLiteral("more"),
                QStringLiteral("keys"),    QString(),
            };
            for (const QString& panel : panels) {
                window->setProperty("openPanel", panel);
                QCoreApplication::processEvents();
                QCOMPARE(window->property("openPanel").toString(), panel);
            }

            controller.createNewScrollingTemplate();
            controller.scrollingTemplate()->addColumn();
            QCoreApplication::processEvents();
            QCOMPARE(window->property("isTemplate").toBool(), true);

            window->setProperty("openPanel", QStringLiteral("settings"));
            QCoreApplication::processEvents();
            window->setProperty("openPanel", QString());
            QCoreApplication::processEvents();

            window->close();
            QCoreApplication::processEvents();
        }
        QCoreApplication::processEvents();

        const QStringList warnings = trap.snapshot();
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings:\n%1").arg(warnings.join(QLatin1Char('\n')))));
    }
};

QTEST_MAIN(TestMainWindow)
#include "test_main_window.moc"
