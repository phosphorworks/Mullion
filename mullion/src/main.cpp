// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShotController.h"

#include <MullionCore/EditorCommandLine.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/EditorLaunchController.h>
#include <MullionCore/Version.h>

#include <PhosphorDesign/Fonts.h>
#include <PhosphorPaths/QmlRuntime.h>
#include <PhosphorPaths/SuiteDirectories.h>
#include <PhosphorScreens/ScreenIdentity.h>

#include <QCursor>
#include <QEventLoop>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QSize>
#include <QVariantMap>
#include <QtQml/QQmlExtensionPlugin>

#include <cstdio>
#include <cstring>
#include <memory>

Q_IMPORT_QML_PLUGIN(org_phosphor_works_mullionPlugin)
Q_IMPORT_QML_PLUGIN(Phosphor_StylePlugin)
Q_IMPORT_QML_PLUGIN(Phosphor_DesignPlugin)

namespace {

bool hasShotFlag(int argc, char* argv[])
{
    for (int i = 1; i < argc; ++i) {
        if (!argv[i]) {
            continue;
        }
        if (std::strcmp(argv[i], "--") == 0) {
            break;
        }
        if (std::strcmp(argv[i], "--shot") == 0) {
            if (i + 1 < argc && argv[i + 1] && argv[i + 1][0] != '\0') {
                return true;
            }
        } else if (std::strncmp(argv[i], "--shot=", 7) == 0 && argv[i][7] != '\0') {
            return true;
        }
    }
    return false;
}

QString resolveInteractiveScreenId()
{
    if (QScreen* screen = QGuiApplication::screenAt(QCursor::pos())) {
        return PhosphorScreens::ScreenIdentity::identifierFor(screen);
    }
    if (QScreen* primary = QGuiApplication::primaryScreen()) {
        return PhosphorScreens::ScreenIdentity::identifierFor(primary);
    }
    return QString();
}

} // namespace

int main(int argc, char* argv[])
{
    PhosphorPaths::applyQmlRuntimeFixes();
    PhosphorPaths::setAppDirectoryName(QStringLiteral("mullion"));

    if (hasShotFlag(argc, argv)) {
        qputenv("QT_FORCE_STDERR_LOGGING", QByteArrayLiteral("1"));
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
            qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
        }
    }

    QQuickStyle::setStyle(QStringLiteral("Phosphor.Style"));

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("mullion"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Mullion"));
    QGuiApplication::setApplicationVersion(MullionCore::version());
    QGuiApplication::setDesktopFileName(QStringLiteral("org.phosphor_works.Mullion"));

    PhosphorDesign::registerFonts();

    Mullion::EditorCommandLine commandLine;
    commandLine.process(app);
    const Mullion::EditorLaunchOptions opts = commandLine.options();

    if (opts.scheme == QLatin1String("dark") || opts.scheme == QLatin1String("light")) {
        app.setProperty("phosphorFollowDesktop", false);
    }

    const bool standalone = !opts.shotPath.isEmpty() || !opts.socketPath.isEmpty();
    std::unique_ptr<Mullion::EditorLaunchController> launchController;
    if (!standalone) {
        launchController =
            std::make_unique<Mullion::EditorLaunchController>(Mullion::EditorLaunchController::defaultSocketPath());
        const auto acquired =
            launchController->acquireOrForward(app.arguments(), qEnvironmentVariable("XDG_ACTIVATION_TOKEN"));
        if (acquired == Mullion::EditorLaunchController::AcquireResult::Forwarded) {
            return 0;
        }
        if (acquired == Mullion::EditorLaunchController::AcquireResult::Failed) {
            std::fprintf(stderr, "mullion: failed to acquire single-instance socket\n");
            return 1;
        }
    }

    auto controller = opts.socketPath.isEmpty() ? std::make_unique<Mullion::EditorController>()
                                                : std::make_unique<Mullion::EditorController>(opts.socketPath);

    QObject::connect(&app, &QCoreApplication::aboutToQuit, controller.get(), [ctrl = controller.get()] {
        ctrl->flushEditorSettingsForShutdown();
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 100);
    });
    QObject::connect(controller.get(), &Mullion::EditorController::editorClosed, &app, [ctrl = controller.get()] {
        ctrl->flushEditorSettingsForShutdown();
        QCoreApplication::quit();
    });

    if (launchController) {
        launchController->setController(controller.get());
    }

    Mullion::EditorLaunchOptions launchOpts = opts;
    if (!standalone && launchOpts.screenId.isEmpty()) {
        launchOpts.screenId = resolveInteractiveScreenId();
    }
    if (launchController) {
        launchController->applyLaunchOptions(launchOpts);
    } else {
        controller->requestLaunch(launchOpts.screenId, launchOpts.layoutId, launchOpts.createNew, launchOpts.preview,
                                  launchOpts.templateId, launchOpts.newTemplate);
    }

    const bool shotMode = !opts.shotPath.isEmpty();
    const QSize effectiveWindowSize =
        opts.windowSize.isValid() ? opts.windowSize : (shotMode ? QSize(1180, 664) : QSize());

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] {
            QCoreApplication::exit(1);
        },
        Qt::QueuedConnection);

    if (auto* theme = engine.singletonInstance<QObject*>(QStringLiteral("Phosphor.Design"), QStringLiteral("Theme"))) {
        if (opts.scheme == QLatin1String("dark") || opts.scheme == QLatin1String("light")) {
            theme->setProperty("followDesktop", false);
            theme->setProperty("scheme", opts.scheme);
        } else {
            theme->setProperty("scheme", QStringLiteral("system"));
        }
    }

    engine.setInitialProperties(QVariantMap{
        {QStringLiteral("editorController"), QVariant::fromValue(controller.get())},
        {QStringLiteral("initialWindowSize"), effectiveWindowSize},
        {QStringLiteral("initialScheme"), opts.scheme},
        {QStringLiteral("shotMode"), shotMode},
    });
    engine.loadFromModule("org.phosphor_works.mullion", "EditorWindow");

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (!window) {
        return 1;
    }

    std::unique_ptr<Mullion::ShotController> shotController;
    if (shotMode) {
        window->resize(effectiveWindowSize);
        window->show();
        shotController = std::make_unique<Mullion::ShotController>(window, controller.get(), opts.shotPath);
        if (!shotController->start()) {
            return 1;
        }
    } else if (opts.windowSize.isValid()) {
        window->resize(opts.windowSize);
        window->show();
    } else {
        QObject::connect(controller.get(), &Mullion::EditorController::targetScreenChanged, window,
                         [ctrl = controller.get(), window] {
                             ctrl->showFullScreenOnTargetScreen(window);
                         });
        controller->showFullScreenOnTargetScreen(window);
    }

    const int exitCode = QGuiApplication::exec();
    controller->flushEditorSettingsForShutdown();
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 100);
    return exitCode;
}
