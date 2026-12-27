// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

#include "FakePlacementServer.h"

#include <MullionCore/EditorController.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorTemplateModel.h>

#include <PhosphorDesign/Fonts.h>
#include <PhosphorPaths/QmlRuntime.h>
#include <PhosphorPaths/SuiteDirectories.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QColor>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QProcessEnvironment>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>
#include <QVariantMap>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(org_phosphor_works_mullionPlugin)
Q_IMPORT_QML_PLUGIN(Phosphor_StylePlugin)
Q_IMPORT_QML_PLUGIN(Phosphor_DesignPlugin)

namespace {

QMutex g_uiWarningMutex;
QStringList* g_uiWarnings = nullptr;
QtMessageHandler g_prevUiHandler = nullptr;

void trapUiWarnings(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    QtMessageHandler prev = nullptr;
    {
        QMutexLocker locker(&g_uiWarningMutex);
        if (g_uiWarnings && (type == QtWarningMsg || type == QtCriticalMsg)) {
            g_uiWarnings->append(msg);
        }
        prev = g_prevUiHandler;
    }
    if (prev) {
        prev(type, context, msg);
    }
}

struct ScopedUiWarningTrap
{
    Q_DISABLE_COPY_MOVE(ScopedUiWarningTrap)

    QStringList warnings;

    ScopedUiWarningTrap()
    {
        QMutexLocker locker(&g_uiWarningMutex);
        g_uiWarnings = &warnings;
        g_prevUiHandler = qInstallMessageHandler(trapUiWarnings);
    }

    ~ScopedUiWarningTrap()
    {
        QMutexLocker locker(&g_uiWarningMutex);
        qInstallMessageHandler(g_prevUiHandler);
        g_prevUiHandler = nullptr;
        g_uiWarnings = nullptr;
    }

    void removeContaining(const QString& needle)
    {
        QMutexLocker locker(&g_uiWarningMutex);
        warnings.removeIf([&needle](const QString& w) {
            return w.contains(needle);
        });
    }

    [[nodiscard]] QStringList snapshot() const
    {
        QMutexLocker locker(&g_uiWarningMutex);
        return warnings;
    }
};

void seedRichServer(MullionTest::FakePlacementServer& server, const QString& layoutId)
{
    PhosphorPlacementIpc::ScreenInfo s1;
    s1.screen = QStringLiteral("DP-1");
    s1.output = QStringLiteral("DP-1");
    s1.geometry = QRect(0, 0, 2560, 1440);
    s1.availableGeometry = QRect(0, 0, 2560, 1400);
    s1.primary = true;
    s1.stripAxis = QString(PhosphorPlacementIpc::StripAxis::Horizontal);

    PhosphorPlacementIpc::ScreenInfo s2;
    s2.screen = QStringLiteral("DP-2");
    s2.output = QStringLiteral("DP-2");
    s2.geometry = QRect(2560, 180, 1080, 1920);
    s2.availableGeometry = QRect(2560, 180, 1080, 1920);
    s2.stripAxis = QString(PhosphorPlacementIpc::StripAxis::Vertical);
    server.screens.screenList = {s1, s2};

    PhosphorPlacementIpc::DesktopInfo d1;
    d1.number = 1;
    d1.id = QStringLiteral("desk-1");
    d1.name = QStringLiteral("Main");
    PhosphorPlacementIpc::DesktopInfo d2;
    d2.number = 2;
    d2.id = QStringLiteral("desk-2");
    d2.name = QStringLiteral("Code");
    server.desktops.desktopList = {d1, d2};

    PhosphorPlacementIpc::ActivityInfo a1;
    a1.id = QStringLiteral("act-work");
    a1.name = QStringLiteral("Work");
    PhosphorPlacementIpc::ActivityInfo a2;
    a2.id = QStringLiteral("act-home");
    a2.name = QStringLiteral("Home");
    server.desktops.activityList.available = true;
    server.desktops.activityList.activities = {a1, a2};

    server.placement.placementStatus.capabilities = {QString(PhosphorPlacementIpc::Capability::Activities)};

    const QJsonObject z1{
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Id), QUuid::createUuid().toString()},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Main")},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::ZoneNumber), 1},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::RelativeGeometry),
         QJsonObject{{QStringLiteral("x"), 0.0},
                     {QStringLiteral("y"), 0.0},
                     {QStringLiteral("width"), 0.6},
                     {QStringLiteral("height"), 1.0}}},
    };
    const QJsonObject z2{
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Id), QUuid::createUuid().toString()},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Top")},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::ZoneNumber), 2},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::RelativeGeometry),
         QJsonObject{{QStringLiteral("x"), 0.6},
                     {QStringLiteral("y"), 0.0},
                     {QStringLiteral("width"), 0.4},
                     {QStringLiteral("height"), 0.5}}},
    };
    const QJsonObject z3{
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Id), QUuid::createUuid().toString()},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Bottom")},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::ZoneNumber), 3},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::RelativeGeometry),
         QJsonObject{{QStringLiteral("x"), 0.6},
                     {QStringLiteral("y"), 0.5},
                     {QStringLiteral("width"), 0.4},
                     {QStringLiteral("height"), 0.5}}},
    };
    server.layouts.getResult = QJsonObject{
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Id), layoutId},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Priority")},
        {QLatin1String(PhosphorZones::ZoneJsonKeys::Zones), QJsonArray{z1, z2, z3}},
        {QStringLiteral("kind"), QString(PhosphorPlacementIpc::LayoutKind::Zones)},
    };
    server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), layoutId}};
}

QQuickItem* findQuickItem(QQuickItem* root, const QString& objectName)
{
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == objectName) {
        return root;
    }
    const auto children = root->childItems();
    for (QQuickItem* child : children) {
        if (QQuickItem* found = findQuickItem(child, objectName)) {
            return found;
        }
    }
    return nullptr;
}

QQuickWindow* loadWindow(QQmlApplicationEngine& engine, Mullion::EditorController& controller,
                         const QString& scheme = QStringLiteral("dark"), bool shotMode = true)
{
    engine.setInitialProperties(QVariantMap{
        {QStringLiteral("editorController"), QVariant::fromValue(&controller)},
        {QStringLiteral("initialWindowSize"), QSize(1180, 664)},
        {QStringLiteral("initialScheme"), scheme},
        {QStringLiteral("shotMode"), shotMode},
    });
    engine.loadFromModule("org.phosphor_works.mullion", "EditorWindow");
    if (engine.rootObjects().isEmpty()) {
        return nullptr;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (window) {
        window->show();
        QCoreApplication::processEvents();
    }
    return window;
}

} // namespace

class TestEditorUi : public QObject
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

    void selectionToolsInspectorAndContextMenuWork()
    {
        ScopedUiWarningTrap trap;
        {
            MullionTest::FakePlacementServer server;
            QVERIFY(server.start());
            const QString layoutId = QUuid::createUuid().toString();
            seedRichServer(server, layoutId);

            Mullion::EditorController controller(server.socketPath);
            QTRY_VERIFY(controller.isConnected());
            controller.loadLayout(layoutId);
            QTRY_COMPARE(controller.zones().size(), 3);

            QQmlApplicationEngine engine;
            QQuickWindow* window = loadWindow(engine, controller);
            QVERIFY(window);

            auto* toolsLoader = window->findChild<QObject*>(QStringLiteral("zoneToolsLoader"));
            auto* inspectorLoader = window->findChild<QObject*>(QStringLiteral("zoneInspectorLoader"));
            QVERIFY(toolsLoader);
            QVERIFY(inspectorLoader);
            QCOMPARE(toolsLoader->property("active").toBool(), false);

            // Select zone 0 -> ZoneTools activates.
            const QString z0 = controller.zones().at(0).toMap().value(QStringLiteral("id")).toString();
            const QString z1 = controller.zones().at(1).toMap().value(QStringLiteral("id")).toString();
            controller.setSelectedZoneId(z0);
            QCoreApplication::processEvents();
            QCOMPARE(toolsLoader->property("active").toBool(), true);
            QVERIFY(window->findChild<QObject*>(QStringLiteral("zoneTools")) != nullptr);

            // Open ZoneInspector: Zone tab is visible, test validation and overlay display mode.
            window->setProperty("inspectorOpen", true);
            QCoreApplication::processEvents();
            QCOMPARE(inspectorLoader->property("active").toBool(), true);
            auto* inspector = inspectorLoader->property("item").value<QObject*>();
            QVERIFY(inspector);
            QCOMPARE(inspector->property("many").toBool(), false);
            QCOMPARE(inspector->property("fixed").toBool(), false);
            QCOMPARE(inspector->property("width").toReal(), 348.0);

            // Toggle fixed pixels mode -> inspector widens to 400.
            controller.toggleZoneGeometryMode(z0);
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("fixed").toBool(), true);
            QCOMPARE(inspector->property("width").toReal(), 400.0);

            // Per-zone overlay display mode updates cleanly.
            controller.updateZoneAppearance(z0, QString(PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 1);
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("zoneOverlayMode").toInt(), 1);

            // Invalid zone name triggers validation error banner in inspector.
            controller.updateZoneName(z0, QStringLiteral("Bad<Name>"));
            QCoreApplication::processEvents();
            QVERIFY(!inspector->property("nameError").toString().isEmpty());

            // Switching zones while zoneNameField is editing must commit to the original zone, never the newly selected
            // one.
            auto* nameField = window->findChild<QQuickItem*>(QStringLiteral("zoneNameField"));
            QVERIFY(nameField);
            nameField->forceActiveFocus();
            QCoreApplication::processEvents();
            nameField->setProperty("text", QStringLiteral("RenamedMain"));
            QMetaObject::invokeMethod(nameField, "textEdited");
            controller.setSelectedZoneId(z1);
            QCoreApplication::processEvents();
            QMetaObject::invokeMethod(nameField, "editingFinished");
            QCoreApplication::processEvents();
            QCOMPARE(controller.getZoneById(z0).value(QStringLiteral("name")).toString(),
                     QStringLiteral("RenamedMain"));
            QCOMPARE(controller.getZoneById(z1).value(QStringLiteral("name")).toString(), QStringLiteral("Top"));
            controller.setSelectedZoneId(z0);
            QCoreApplication::processEvents();

            // Switch to Colors tab, enable custom colors, and test beside-card ColorPicker + Escape hierarchy.
            window->setProperty("inspectorTab", QStringLiteral("colors"));
            QCoreApplication::processEvents();
            controller.updateSelectedZonesAppearance(QStringLiteral("useCustomColors"), true);
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("ownColors").toBool(), true);

            inspector->setProperty("picking", 0);
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("colorPickerOpen").toBool(), true);
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("zoneColorPicker")) != nullptr);

            auto* shortcuts = window->findChild<QObject*>(QStringLiteral("editorShortcuts"));
            QVERIFY(shortcuts);
            QMetaObject::invokeMethod(shortcuts, "escapeRequested");
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("colorPickerOpen").toBool(), false);
            QCOMPARE(window->property("inspectorOpen").toBool(), true);

            QMetaObject::invokeMethod(shortcuts, "escapeRequested");
            QCoreApplication::processEvents();
            QCOMPARE(window->property("inspectorOpen").toBool(), false);

            // Re-open inspector and test multi-select Colors-only mode.
            window->setProperty("inspectorOpen", true);
            QCoreApplication::processEvents();
            inspector = inspectorLoader->property("item").value<QObject*>();
            QVERIFY(inspector);
            controller.setSelectedZoneIds({z0, z1});
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("many").toBool(), true);
            QCOMPARE(inspector->property("_tab").toString(), QStringLiteral("colors"));
            QCOMPARE(inspector->property("ownColors").toBool(), false);
            controller.updateSelectedZonesAppearance(QStringLiteral("useCustomColors"), true);
            QCoreApplication::processEvents();
            QCOMPARE(inspector->property("ownColors").toBool(), true);
            QVERIFY(controller.allSelectedUseCustomColors());

            // ZoneContextMenu opens for selected zone and defers duplicate cleanly (duplicates both selected zones).
            auto* ctxMenu = window->findChild<QObject*>(QStringLiteral("zoneContextMenu"));
            QVERIFY(ctxMenu);
            const int zonesBeforeDup = controller.zones().size();
            QMetaObject::invokeMethod(ctxMenu, "openForZone", Q_ARG(QString, z0), Q_ARG(qreal, 400.0),
                                      Q_ARG(qreal, 300.0));
            QCoreApplication::processEvents();
            QCOMPARE(ctxMenu->property("shown").toBool(), true);
            QMetaObject::invokeMethod(ctxMenu, "triggered", Q_ARG(QString, QStringLiteral("duplicate")),
                                      Q_ARG(QVariant, QVariantMap{}));
            QCoreApplication::processEvents();
            QCOMPARE(controller.zones().size(), zonesBeforeDup + 2);
            QMetaObject::invokeMethod(ctxMenu, "close");
            QCoreApplication::processEvents();
            QCOMPARE(ctxMenu->property("shown").toBool(), false);

            window->close();
            QCoreApplication::processEvents();
        }
        QCoreApplication::processEvents();
        const QStringList warnings = trap.snapshot();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    }

    void allSevenPanelsConfirmToastPreviewHiddenBarAndDisconnectedWork()
    {
        ScopedUiWarningTrap trap;
        {
            MullionTest::FakePlacementServer server;
            QVERIFY(server.start());
            const QString layoutId = QUuid::createUuid().toString();
            seedRichServer(server, layoutId);

            Mullion::EditorController controller(server.socketPath);
            QTRY_VERIFY(controller.isConnected());
            QTRY_COMPARE(controller.screenModel().size(), 2);
            QTRY_COMPARE(controller.desktopsModel().size(), 2);
            QTRY_VERIFY(controller.hasActivities());
            QTRY_VERIFY(controller.activitiesAvailable());

            controller.loadLayout(layoutId);
            QTRY_COMPARE(controller.zones().size(), 3);

            QQmlApplicationEngine engine;
            QQuickWindow* window = loadWindow(engine, controller);
            QVERIFY(window);

            // Connected -> disconnected banner is hidden.
            auto* banner = window->findChild<QQuickItem*>(QStringLiteral("disconnectedBanner"));
            QVERIFY(banner);
            QCOMPARE(banner->isVisible(), false);

            // 1. Screens panel
            window->setProperty("openPanel", QStringLiteral("screens"));
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("editorScreenMap")) != nullptr);

            // 2. Templates panel (7 LayoutCards)
            window->setProperty("openPanel", QStringLiteral("templates"));
            QCoreApplication::processEvents();
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("templateCard_0")) != nullptr);
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("templateCard_6")) != nullptr);

            // 3. Snap panel
            window->setProperty("openPanel", QStringLiteral("snap"));
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("edgeSnapSwitch")) != nullptr);
            QVERIFY(window->findChild<QObject*>(QStringLiteral("gridLinesSwitch")) != nullptr);

            // 4. Layout settings panel (with per-side outer gaps toggle)
            window->setProperty("openPanel", QStringLiteral("settings"));
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("layoutSettingsPanel")) != nullptr);
            controller.gaps()->setUsePerSideOuterGap(true);
            QCoreApplication::processEvents();
            auto* topSpin = window->findChild<QQuickItem*>(QStringLiteral("outerGapTopSpin"));
            QVERIFY(topSpin);
            QTRY_VERIFY(topSpin->isVisible());

            // 5. Show panel (Screens, Desktops, Activities)
            window->setProperty("openPanel", QStringLiteral("show"));
            QCoreApplication::processEvents();
            auto* actSection = window->findChild<QQuickItem*>(QStringLiteral("showActivitiesSection"));
            QVERIFY(actSection);
            QTRY_VERIFY(actSection->isVisible());

            // 6. More panel + 7. Keys panel
            window->setProperty("openPanel", QStringLiteral("more"));
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("desktopOpacitySlider")) != nullptr);

            window->setProperty("openPanel", QStringLiteral("keys"));
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("keysPanelHeader")) != nullptr);

            window->setProperty("openPanel", QString());
            QCoreApplication::processEvents();

            // ConfirmDialog for screen switch & launch when dirty.
            QVERIFY(controller.hasUnsavedChanges());
            controller.setTargetScreen(QStringLiteral("DP-2"));
            QCoreApplication::processEvents();
            auto* confirm = window->findChild<QObject*>(QStringLiteral("confirmDialog"));
            QVERIFY(confirm);
            QCOMPARE(confirm->property("shown").toBool(), true);
            QVERIFY(!confirm->property("nextAction").toString().isEmpty());
            controller.cancelPendingTargetScreen();
            window->setProperty("confirmReason", QString());
            QCoreApplication::processEvents();
            QCOMPARE(confirm->property("shown").toBool(), false);

            // Launch confirmation
            controller.requestLaunch(QString(), QString(), true, false);
            QCoreApplication::processEvents();
            QCOMPARE(confirm->property("shown").toBool(), true);
            controller.cancelPendingLaunch();
            window->setProperty("confirmReason", QString());
            QCoreApplication::processEvents();

            // Close confirmation
            QMetaObject::invokeMethod(window, "requestClose");
            QCoreApplication::processEvents();
            QCOMPARE(confirm->property("shown").toBool(), true);
            window->setProperty("confirmReason", QString());
            QCoreApplication::processEvents();

            // Toast on save success and save failure.
            auto* toast = window->findChild<QObject*>(QStringLiteral("editorToast"));
            QVERIFY(toast);
            controller.saveLayout();
            QTRY_VERIFY(toast->property("shown").toBool());
            QCOMPARE(toast->property("text").toString(), QStringLiteral("Layout saved"));

            server.layouts.saveErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::CallFailed);
            server.layouts.saveErrorMessage = QStringLiteral("disk full");
            controller.setLayoutName(QStringLiteral("Priority 2"));
            controller.saveLayout();
            QTRY_VERIFY(toast->property("text").toString().contains(QStringLiteral("disk full")));
            QCOMPARE(toast->property("actionText").toString(), QStringLiteral("Save again"));
            server.layouts.saveErrorCode.clear();
            trap.removeContaining(QStringLiteral("disk full"));

            // Hidden bar pill
            window->setProperty("barHidden", true);
            QCoreApplication::processEvents();
            auto* pill = window->findChild<QQuickItem*>(QStringLiteral("hiddenBarPill"));
            QVERIFY(pill);
            QCOMPARE(pill->isVisible(), true);
            window->setProperty("barHidden", false);
            QCoreApplication::processEvents();
            QCOMPARE(pill->isVisible(), false);

            // Preview mode hides editing tools & shows lock icon.
            controller.setPreviewMode(true);
            QCoreApplication::processEvents();
            auto* lockIcon = window->findChild<QQuickItem*>(QStringLiteral("previewLockIcon"));
            auto* saveBtn = window->findChild<QQuickItem*>(QStringLiteral("barSaveButton"));
            auto* addBtn = window->findChild<QQuickItem*>(QStringLiteral("barAddButton"));
            QVERIFY(lockIcon && saveBtn && addBtn);
            QCOMPARE(lockIcon->isVisible(), true);
            QCOMPARE(saveBtn->isVisible(), false);
            QCOMPARE(addBtn->isVisible(), false);

            window->close();
            QCoreApplication::processEvents();

            // Offline controller shows disconnected banner once settled.
            Mullion::EditorController offline(QString{});
            offline.createNewLayout();
            QVERIFY(offline.isIpcSettled());
            QVERIFY(!offline.isConnected());

            QQmlApplicationEngine offlineEngine;
            QQuickWindow* offlineWin = loadWindow(offlineEngine, offline);
            QVERIFY(offlineWin);
            auto* offlineBanner = offlineWin->findChild<QQuickItem*>(QStringLiteral("disconnectedBanner"));
            QVERIFY(offlineBanner);
            QCOMPARE(offlineBanner->isVisible(), true);
            offlineWin->close();
            QCoreApplication::processEvents();
        }
        QCoreApplication::processEvents();
        const QStringList warnings = trap.snapshot();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    }

    void stripCanvasHorizontalVerticalAndTemplateSettingsWork()
    {
        ScopedUiWarningTrap trap;
        {
            MullionTest::FakePlacementServer server;
            QVERIFY(server.start());
            const QString layoutId = QUuid::createUuid().toString();
            seedRichServer(server, layoutId);

            Mullion::EditorController controller(server.socketPath);
            QTRY_VERIFY(controller.isConnected());
            QTRY_COMPARE(controller.screenModel().size(), 2);

            controller.setTargetScreenDirect(QStringLiteral("DP-1"));
            controller.createNewScrollingTemplate();
            QCOMPARE(controller.editorMode(), Mullion::EditorController::ModeScrollingTemplate);
            QCOMPARE(controller.templatePreviewVertical(), false);

            QQmlApplicationEngine engine;
            QQuickWindow* window = loadWindow(engine, controller);
            QVERIFY(window);

            auto* stripLoader = window->findChild<QObject*>(QStringLiteral("stripCanvasLoader"));
            QVERIFY(stripLoader);
            QCOMPARE(stripLoader->property("active").toBool(), true);
            auto* strip = window->findChild<QObject*>(QStringLiteral("stripCanvas"));
            QVERIFY(strip);
            QCOMPARE(strip->property("vertical").toBool(), false);
            QCOMPARE(strip->property("columnCount").toInt(), 0);

            // Add columns, select, toggle stacked/tabbed, remove.
            controller.scrollingTemplate()->addColumn();
            controller.scrollingTemplate()->addColumn();
            QCoreApplication::processEvents();
            QCOMPARE(strip->property("columnCount").toInt(), 2);

            strip->setProperty("selected", 1);
            QCoreApplication::processEvents();
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("stripSplitHandle")) != nullptr);
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("stripColumnTools")) != nullptr);

            controller.scrollingTemplate()->setColumnDisplay(1, 1);
            QCoreApplication::processEvents();
            QQuickItem* col0 = findQuickItem(window->contentItem(), QStringLiteral("stripColumn_0"));
            QQuickItem* col1 = findQuickItem(window->contentItem(), QStringLiteral("stripColumn_1"));
            QVERIFY(col0 && col1);
            QCOMPARE(col1->property("isTabbed").toBool(), true);
            QVERIFY(col1->z() > col0->z());
            strip->setProperty("selected", 0);
            QCoreApplication::processEvents();
            QVERIFY(col0->z() > col1->z());
            strip->setProperty("selected", 1);
            QCoreApplication::processEvents();

            // Preview mode enforces editable === false on StripCanvas (hides SplitHandle & ZoneTools).
            controller.setPreviewMode(true);
            QCoreApplication::processEvents();
            QCOMPARE(strip->property("editable").toBool(), false);
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("stripSplitHandle")) == nullptr);
            QVERIFY(findQuickItem(window->contentItem(), QStringLiteral("stripColumnTools")) == nullptr);
            controller.setPreviewMode(false);
            QCoreApplication::processEvents();

            // Switch to vertical screen DP-2 -> StripCanvas transposes cleanly.
            controller.setTargetScreenDirect(QStringLiteral("DP-2"));
            QCoreApplication::processEvents();
            QCOMPARE(strip->property("vertical").toBool(), true);

            // Template settings panel: PresetChipRow grows from 0 chips up to 280px and wraps cleanly.
            controller.scrollingTemplate()->setPresetWidths({});
            window->setProperty("openPanel", QStringLiteral("settings"));
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("templateSettingsPanel")) != nullptr);
            auto* widthsRow = findQuickItem(window->contentItem(), QStringLiteral("presetWidthsRow"));
            QVERIFY(widthsRow);
            QTRY_VERIFY(widthsRow->isVisible());
            const qreal emptyWidth = widthsRow->implicitWidth();
            QVERIFY(emptyWidth > 0.0 && emptyWidth < 120.0);

            controller.scrollingTemplate()->setPresetWidths({0.2, 0.25, 0.33, 0.4, 0.5, 0.6, 0.75, 0.85});
            QTRY_VERIFY2(widthsRow->implicitWidth() > emptyWidth && widthsRow->implicitWidth() <= 280.0,
                         qPrintable(QStringLiteral("PresetChipRow implicitWidth=%1 (empty=%2)")
                                        .arg(widthsRow->implicitWidth())
                                        .arg(emptyWidth)));

            controller.scrollingTemplate()->setPresetWidths({});
            controller.scrollingTemplate()->setDefaultWidthKind(3); // Preset
            QCoreApplication::processEvents();
            QVERIFY(window->findChild<QObject*>(QStringLiteral("emptyPresetWarning")) != nullptr);

            // Remove column.
            controller.scrollingTemplate()->removeColumn(1);
            QCoreApplication::processEvents();
            QCOMPARE(strip->property("columnCount").toInt(), 1);

            window->close();
            QCoreApplication::processEvents();
        }
        QCoreApplication::processEvents();
        const QStringList warnings = trap.snapshot();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    }

    void zoneCanvasAppliesUsableAreaInsetsWhenNotFullScreenGeometry()
    {
        ScopedUiWarningTrap trap;
        {
            MullionTest::FakePlacementServer server;
            QVERIFY(server.start());
            const QString layoutId = QUuid::createUuid().toString();
            seedRichServer(server, layoutId);

            Mullion::EditorController controller(server.socketPath);
            QTRY_VERIFY(controller.isConnected());
            QTRY_COMPARE(controller.screenModel().size(), 2);
            controller.setTargetScreenDirect(QStringLiteral("DP-1"));
            controller.loadLayout(layoutId);
            QTRY_COMPARE(controller.zones().size(), 3);
            QTRY_COMPARE(controller.insetBottom(), 40);

            QQmlApplicationEngine engine;
            QQuickWindow* window = loadWindow(engine, controller, QStringLiteral("dark"), false);
            QVERIFY(window);

            auto* canvas = findQuickItem(window->contentItem(), QStringLiteral("zoneCanvas"));
            QVERIFY(canvas);
            QCOMPARE(controller.useFullScreenGeometry(), false);
            QCOMPARE(canvas->height(), window->height() - 40.0);

            controller.setUseFullScreenGeometry(true);
            QCoreApplication::processEvents();
            QCOMPARE(canvas->height(), static_cast<qreal>(window->height()));

            window->close();
            QCoreApplication::processEvents();
        }
        QCoreApplication::processEvents();
        const QStringList warnings = trap.snapshot();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    }

    void headlessShotBinaryCapturesDarkAndLightPngsWithZeroWarnings()
    {
        MullionTest::FakePlacementServer server;
        QVERIFY(server.start());
        const QString layoutId = QUuid::createUuid().toString();
        seedRichServer(server, layoutId);

        QTemporaryDir outDir;
        QVERIFY(outDir.isValid());
        const QString darkPath = outDir.filePath(QStringLiteral("mullion-dark.png"));
        const QString lightPath = outDir.filePath(QStringLiteral("mullion-light.png"));

        const QString binaryPath = QStringLiteral(MULLION_BINARY_PATH);
        QVERIFY2(QFileInfo::exists(binaryPath), qPrintable(binaryPath));

        const auto runShot = [&](const QString& scheme, const QString& outPath) {
            QProcess proc;
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
            env.insert(QStringLiteral("QT_FORCE_STDERR_LOGGING"), QStringLiteral("1"));
            proc.setProcessEnvironment(env);
            proc.start(binaryPath,
                       {
                           QStringLiteral("--socket"),
                           server.socketPath,
                           QStringLiteral("--layout"),
                           layoutId,
                           QStringLiteral("--shot"),
                           outPath,
                           QStringLiteral("--size"),
                           QStringLiteral("1180x664"),
                           QStringLiteral("--scheme"),
                           scheme,
                       });
            QVERIFY2(proc.waitForStarted(5000), qPrintable(proc.errorString()));

            // Pump the test process's event loop so FakePlacementServer responds to Mullion's IPC calls!
            QElapsedTimer timer;
            timer.start();
            while (proc.state() != QProcess::NotRunning && timer.elapsed() < 15000) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            }
            if (proc.state() != QProcess::NotRunning) {
                proc.kill();
                proc.waitForFinished(2000);
                QFAIL("mullion --shot timed out");
            }

            const QString stderrText = QString::fromUtf8(proc.readAllStandardError());
            QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
                     qPrintable(QStringLiteral("exitCode=%1 stderr:\n%2").arg(proc.exitCode()).arg(stderrText)));
            QVERIFY2(!stderrText.contains(QStringLiteral(".qml:")),
                     qPrintable(QStringLiteral("QML runtime warning in stderr:\n%1").arg(stderrText)));
            QVERIFY2(!stderrText.contains(QStringLiteral("ReferenceError")),
                     qPrintable(QStringLiteral("QML ReferenceError in stderr:\n%1").arg(stderrText)));
            QVERIFY2(!stderrText.contains(QStringLiteral("TypeError")),
                     qPrintable(QStringLiteral("QML TypeError in stderr:\n%1").arg(stderrText)));
            QVERIFY2(!stderrText.contains(QStringLiteral("Binding loop")),
                     qPrintable(QStringLiteral("QML binding loop in stderr:\n%1").arg(stderrText)));

            const QFileInfo pngInfo(outPath);
            QVERIFY(pngInfo.exists());
            QVERIFY(pngInfo.size() > 1000);

            const QImage img(outPath);
            QVERIFY(!img.isNull());
            QCOMPARE(img.size(), QSize(1180, 664));
        };

        runShot(QStringLiteral("dark"), darkPath);
        if (QTest::currentTestFailed()) {
            return;
        }
        runShot(QStringLiteral("light"), lightPath);
        if (QTest::currentTestFailed()) {
            return;
        }

        // Verify dark and light captures actually rendered different themes!
        const QImage darkImg(darkPath);
        const QImage lightImg(lightPath);
        QVERIFY(!darkImg.isNull() && !lightImg.isNull());
        const QColor darkBg = darkImg.pixelColor(2, 2);
        const QColor lightBg = lightImg.pixelColor(2, 2);
        QVERIFY2(
            darkBg.lightness() < lightBg.lightness(),
            qPrintable(
                QStringLiteral("Expected dark bg (%1) darker than light bg (%2)").arg(darkBg.name(), lightBg.name())));
    }
};

QTEST_MAIN(TestEditorUi)
#include "test_editor_ui.moc"
