// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/ILayoutService.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>

#include <PhosphorIdentity/VirtualScreenId.h>
#include <PhosphorIpc/IpcProtocol.h>
#include <PhosphorLayoutApi/AspectRatioClass.h>
#include <PhosphorLayoutApi/LayoutId.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>
#include <PhosphorScreens/ScreenIdentity.h>
#include <PhosphorZones/LayoutUtils.h>
#include <PhosphorZones/ScrollingTemplate.h>
#include <PhosphorZones/ZoneDefaults.h>
#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QByteArray>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QScreen>
#include <QSignalBlocker>
#include <QTimer>
#include <QUuid>
#include <QWindow>

#include <utility>

namespace Mullion {

namespace {

qreal scaleFromScreenGeometry(const QRect& geometry, const QSize& pixelSize)
{
    if (!pixelSize.isValid() || pixelSize.width() <= 0 || pixelSize.height() <= 0 || geometry.width() <= 0) {
        return 0.0;
    }
    const qreal scale = static_cast<qreal>(pixelSize.width()) / static_cast<qreal>(geometry.width());
    if (!qIsFinite(scale) || scale < MinPlausibleScreenScale || scale > MaxPlausibleScreenScale) {
        return 0.0;
    }
    return scale;
}

struct EditorWindowPlan
{
    QPointer<QScreen> screen;
    QRect geometry;
    bool fullScreen = false;
    bool frameless = false;

    [[nodiscard]] bool isValid() const
    {
        return !screen.isNull();
    }
};

void applyEditorWindowPlan(QWindow* win, const EditorWindowPlan& plan)
{
    if (!win || !plan.screen) {
        return;
    }
    win->setFlag(Qt::FramelessWindowHint, plan.frameless);
    win->setScreen(plan.screen.data());
    win->setGeometry(plan.geometry);
    if (plan.fullScreen) {
        win->showFullScreen();
    } else {
        win->show();
    }
}

void raiseWindowWithActivationToken(QWindow* win, const QString& activationToken)
{
    const QByteArray token = activationToken.toUtf8();
    if (!token.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", token);
    }
    win->raise();
    win->requestActivate();
    if (!token.isEmpty()) {
        qunsetenv("XDG_ACTIVATION_TOKEN");
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Group 1 - Screen targeting and host context
// ---------------------------------------------------------------------------

void EditorController::cacheVirtualScreenGeometry(const QString& screenName)
{
    m_virtualScreenSize = QSize();
    m_virtualScreenRect = QRect();
    if (!PhosphorIdentity::VirtualScreenId::isVirtual(screenName)) {
        return;
    }
    for (const CachedScreen& info : std::as_const(m_cachedScreens)) {
        for (const CachedScreenPart& part : info.parts) {
            if (part.screen == screenName && part.geometry.isValid()) {
                m_virtualScreenSize = part.geometry.size();
                const QString physId = PhosphorIdentity::VirtualScreenId::extractPhysicalId(screenName);
                QScreen* physScreen = PhosphorScreens::ScreenIdentity::findByIdOrName(physId);
                const QPoint physOrigin = physScreen ? physScreen->geometry().topLeft() : info.geometry.topLeft();
                m_virtualScreenRect = QRect(part.geometry.topLeft() - physOrigin, part.geometry.size());
                return;
            }
        }
    }
}

void EditorController::ensureTargetScreenScale()
{
    if (m_targetScreenScale > 0.0) {
        return;
    }
    QString screenId = m_targetScreen;
    if (screenId.isEmpty()) {
        if (QScreen* primary = QGuiApplication::primaryScreen()) {
            screenId = PhosphorScreens::ScreenIdentity::identifierFor(primary);
        }
    }
    if (screenId.isEmpty()) {
        return;
    }
    const bool isVirtual = PhosphorIdentity::VirtualScreenId::isVirtual(screenId);
    const QStringList variants =
        isVirtual ? QStringList{screenId} : PhosphorScreens::ScreenIdentity::variantsFor(screenId);
    for (const CachedScreen& info : std::as_const(m_cachedScreens)) {
        if (!isVirtual
            && (variants.contains(info.screen) || (!info.output.isEmpty() && variants.contains(info.output)))) {
            const qreal scale = scaleFromScreenGeometry(info.geometry, info.pixelSize);
            if (scale > 0.0) {
                m_targetScreenScale = scale;
                m_targetScreenPixelSize = info.pixelSize;
            }
            return;
        }
        for (const CachedScreenPart& part : info.parts) {
            if (part.screen == screenId) {
                const qreal scale = scaleFromScreenGeometry(part.geometry, part.pixelSize);
                if (scale > 0.0) {
                    m_targetScreenScale = scale;
                    m_targetScreenPixelSize = part.pixelSize;
                }
                return;
            }
        }
    }
}

void EditorController::applyCachedScreenGeometryForTarget()
{
    const QSize previous = targetScreenSize();
    const QRect previousVirtualRect = m_virtualScreenRect;
    cacheVirtualScreenGeometry(m_targetScreen);
    m_targetScreenScale = 0.0;
    m_targetScreenPixelSize = QSize();
    if (m_fixedGeometryInDevicePixels) {
        ensureTargetScreenScale();
    }

    QString screenId = m_targetScreen;
    const bool isVirtual = PhosphorIdentity::VirtualScreenId::isVirtual(screenId);
    if (!isVirtual) {
        QScreen* screen = m_targetScreen.isEmpty() ? QGuiApplication::primaryScreen()
                                                   : PhosphorScreens::ScreenIdentity::findByIdOrName(m_targetScreen);
        if (screen) {
            screenId = PhosphorScreens::ScreenIdentity::identifierFor(screen);
        }
    }
    const QStringList variants =
        isVirtual ? QStringList{screenId} : PhosphorScreens::ScreenIdentity::variantsFor(screenId);
    bool matchedScreen = false;
    for (const CachedScreen& info : std::as_const(m_cachedScreens)) {
        if (!isVirtual && (variants.contains(info.screen) || (!info.output.isEmpty() && variants.contains(info.output)))
            && info.geometry.isValid()) {
            const QRect ag = info.availableGeometry.isValid() ? info.availableGeometry : info.geometry;
            applyUsableAreaInsets(info.geometry, ag, m_targetScreen, /*republishSize*/ false);
            matchedScreen = true;
            break;
        }
        if (isVirtual) {
            for (const CachedScreenPart& part : info.parts) {
                if (part.screen == screenId && part.geometry.isValid()) {
                    const QRect ag = part.availableGeometry.isValid() ? part.availableGeometry : part.geometry;
                    applyUsableAreaInsets(part.geometry, ag, m_targetScreen, /*republishSize*/ false);
                    matchedScreen = true;
                    break;
                }
            }
            if (matchedScreen) {
                break;
            }
        }
    }
    republishTargetScreenSize(previous);
    if (m_virtualScreenRect != previousVirtualRect) {
        Q_EMIT targetScreenChanged();
    }
}

QVariantList EditorController::screenModel() const
{
    if (!m_availableScreenIds.isEmpty()) {
        return m_screenModel;
    }

    QVariantList model;
    QScreen* primary = QGuiApplication::primaryScreen();
    for (QScreen* screen : QGuiApplication::screens()) {
        const QString id = PhosphorScreens::ScreenIdentity::identifierFor(screen);
        const QRect g = screen->geometry();
        QVariantMap entry;
        entry[QStringLiteral("id")] = id;
        entry[QStringLiteral("name")] = screen->name();
        entry[QStringLiteral("displayName")] = screen->name();
        entry[QStringLiteral("x")] = g.x();
        entry[QStringLiteral("y")] = g.y();
        entry[QStringLiteral("width")] = g.width();
        entry[QStringLiteral("height")] = g.height();
        entry[QStringLiteral("primary")] = (screen == primary);
        entry[QStringLiteral("stripAxis")] = QString();
        entry[QStringLiteral("isVirtual")] = false;
        model.append(entry);
    }
    return model;
}

void EditorController::refreshScreensFromIpc()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }
    const quint64 gen = ++m_screensRequestGen;
    m_ipcClient->call(
        PhosphorPlacementIpc::Target::Screens, QLatin1StringView("list"), QJsonArray{}, this,
        [this, gen](const PhosphorIpc::IpcReply& reply) {
            if (gen != m_screensRequestGen || reply.isError() || !reply.result.isArray()) {
                return;
            }
            const QList<PhosphorPlacementIpc::ScreenInfo> screens =
                PhosphorPlacementIpc::listFromJson<PhosphorPlacementIpc::ScreenInfo>(reply.result.toArray());
            QList<CachedScreen> cached;
            cached.reserve(screens.size());
            for (const PhosphorPlacementIpc::ScreenInfo& info : screens) {
                CachedScreen entry;
                entry.screen = info.screen;
                entry.output = info.output;
                entry.geometry = info.geometry;
                entry.availableGeometry = info.availableGeometry;
                entry.primary = info.primary;
                entry.pixelSize = info.pixelSize;
                entry.stripAxis = info.stripAxis;
                entry.parts.reserve(info.parts.size());
                for (const PhosphorPlacementIpc::ScreenPart& part : info.parts) {
                    entry.parts.append(CachedScreenPart{
                        .screen = part.screen,
                        .index = part.index,
                        .name = part.name,
                        .geometry = part.geometry,
                        .availableGeometry = part.availableGeometry,
                        .pixelSize = part.pixelSize,
                        .stripAxis = part.stripAxis,
                    });
                }
                cached.append(std::move(entry));
            }
            m_cachedScreens = std::move(cached);

            QStringList screenIds;
            QVariantList model;
            for (const PhosphorPlacementIpc::ScreenInfo& info : screens) {
                if (!info.parts.isEmpty()) {
                    for (const PhosphorPlacementIpc::ScreenPart& part : info.parts) {
                        screenIds.append(part.screen);
                        const QString label = part.name.isEmpty() ? tr("VS%1").arg(part.index + 1) : part.name;
                        const QString axis = part.stripAxis.isEmpty() ? info.stripAxis : part.stripAxis;
                        QVariantMap entry;
                        entry[QStringLiteral("id")] = part.screen;
                        entry[QStringLiteral("name")] = label;
                        entry[QStringLiteral("displayName")] = label;
                        entry[QStringLiteral("x")] = part.geometry.x();
                        entry[QStringLiteral("y")] = part.geometry.y();
                        entry[QStringLiteral("width")] = part.geometry.width();
                        entry[QStringLiteral("height")] = part.geometry.height();
                        entry[QStringLiteral("primary")] = info.primary;
                        entry[QStringLiteral("stripAxis")] = axis;
                        entry[QStringLiteral("isVirtual")] = true;
                        model.append(entry);
                    }
                } else {
                    screenIds.append(info.screen);
                    QScreen* qscreen = PhosphorScreens::ScreenIdentity::findByIdOrName(info.screen);
                    const QString label = !info.output.isEmpty() ? info.output
                        : qscreen                                ? qscreen->name()
                                                                 : info.screen;
                    QVariantMap entry;
                    entry[QStringLiteral("id")] = info.screen;
                    entry[QStringLiteral("name")] = label;
                    entry[QStringLiteral("displayName")] = label;
                    entry[QStringLiteral("x")] = info.geometry.x();
                    entry[QStringLiteral("y")] = info.geometry.y();
                    entry[QStringLiteral("width")] = info.geometry.width();
                    entry[QStringLiteral("height")] = info.geometry.height();
                    entry[QStringLiteral("primary")] = info.primary;
                    entry[QStringLiteral("stripAxis")] = info.stripAxis;
                    entry[QStringLiteral("isVirtual")] = false;
                    model.append(entry);
                }
            }

            if (screenIds != m_availableScreenIds || model != m_screenModel) {
                m_availableScreenIds = screenIds;
                m_screenModel = model;
                Q_EMIT availableScreenIdsChanged();
            }

            applyCachedScreenGeometryForTarget();
            refreshTemplatePreviewVertical();
        });
}

void EditorController::refreshAvailableScreens()
{
    refreshScreensFromIpc();
}

void EditorController::syncPlacementStatus()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }
    const quint64 gen = ++m_statusRequestGen;
    m_ipcClient->call(PhosphorPlacementIpc::Target::Placement, QLatin1StringView("status"), QJsonArray{}, this,
                      [this, gen](const PhosphorIpc::IpcReply& reply) {
                          if (gen != m_statusRequestGen || reply.isError() || !reply.result.isObject()) {
                              return;
                          }
                          const auto status = PhosphorPlacementIpc::PlacementStatus::fromJson(reply.result.toObject());
                          if (!status) {
                              return;
                          }
                          const bool activitiesCap =
                              status->capabilities.contains(QString(PhosphorPlacementIpc::Capability::Activities));
                          if (m_hasActivities != activitiesCap) {
                              m_hasActivities = activitiesCap;
                              Q_EMIT hasActivitiesChanged();
                          }
                      });
}

void EditorController::applyTargetScreen(const QString& screenName, bool forceLayoutMode)
{
    if (forceLayoutMode) {
        setEditorModeInternal(ModeLayout);
        setPreviewMode(false);
    } else if (m_editorMode == ModeScrollingTemplate) {
        setTargetScreenDirect(screenName);
        return;
    }

    const QSize sizeBeforeSwitch = targetScreenSize();
    const QString previousLayout = m_layoutId;
    m_targetScreen = screenName;

    cacheVirtualScreenGeometry(screenName);
    m_targetScreenScale = 0.0;
    m_targetScreenPixelSize = QSize();
    if (m_fixedGeometryInDevicePixels) {
        ensureTargetScreenScale();
    }

    Q_EMIT targetScreenChanged();
    refreshUsableAreaInsetsInternal(/*republishSync*/ false);
    republishTargetScreenSize(sizeBeforeSwitch);

    if (!screenName.isEmpty() && m_layoutService) {
        const quint64 loadGen = ++m_loadGen;
        ++m_launchCheckGen;
        setLoading(true);
        runWhenIpcSettled([this, loadGen, screenName, previousLayout]() {
            if (loadGen != m_loadGen || !m_layoutService) {
                return;
            }
            m_layoutService->getLayoutIdForScreen(
                screenName, this, [this, loadGen, screenName, previousLayout](const QString& layoutId) {
                    if (loadGen != m_loadGen) {
                        return;
                    }
                    qCDebug(lcMullion) << "applyTargetScreen:" << screenName << "host returned layoutId:" << layoutId
                                       << "current layoutId:" << previousLayout;
                    if (!layoutId.isEmpty()) {
                        loadLayoutInternal(layoutId, [this, layoutId](bool ok) {
                            if (!ok) {
                                qCWarning(lcMullion) << "applyTargetScreen: assigned layout" << layoutId
                                                     << "failed to load - creating new layout";
                                createNewLayout();
                            }
                        });
                    } else {
                        qCInfo(lcMullion) << "No layout assigned to screen" << screenName << "- creating new layout";
                        createNewLayout();
                    }
                });
        });
    }
}

void EditorController::setTargetScreen(const QString& screenName)
{
    if (m_targetScreen == screenName) {
        return;
    }

    if (m_hasUnsavedChanges) {
        m_pendingTargetScreen = screenName;
        m_pendingTargetEditsLayout = false;
        notifyPendingActionChanged();
        Q_EMIT targetScreenChangeRequiresConfirmation(screenName);
        return;
    }

    applyTargetScreen(screenName);
}

void EditorController::confirmPendingTargetScreen()
{
    if (!m_pendingTargetScreen) {
        return;
    }

    const QString screenName = *std::exchange(m_pendingTargetScreen, std::nullopt);
    const bool editsLayout = std::exchange(m_pendingTargetEditsLayout, false);
    notifyPendingActionChanged();
    if (screenName == m_targetScreen && !editsLayout) {
        return;
    }
    applyTargetScreen(screenName, editsLayout);
}

void EditorController::cancelPendingTargetScreen()
{
    m_pendingTargetScreen.reset();
    m_pendingTargetEditsLayout = false;
    notifyPendingActionChanged();
}

void EditorController::dropPendingTargetScreen()
{
    const bool wasParked = m_pendingTargetScreen.has_value();
    m_pendingTargetScreen.reset();
    m_pendingTargetEditsLayout = false;
    notifyPendingActionChanged();
    if (wasParked) {
        Q_EMIT pendingTargetScreenDropped();
    }
}

void EditorController::applyLaunch(const PendingLaunch& launch)
{
    if (!launch.importPath.isEmpty()) {
        importLayoutNow(launch.importPath);
        return;
    }

    auto switchScreen = [this](const QString& id, bool loadAssignedLayout) {
        if (id.isEmpty() || m_targetScreen == id) {
            return;
        }
        if (loadAssignedLayout) {
            setTargetScreen(id);
        } else {
            setTargetScreenDirect(id);
        }
    };

    const auto restoreScreenOnFailure = [this](const QString& prevScreen) {
        if (m_targetScreen == prevScreen) {
            return;
        }
        setTargetScreenDirect(prevScreen);
    };

    if (launch.newTemplate) {
        setPreviewMode(false);
        switchScreen(launch.screenId, /*loadAssignedLayout*/ false);
        createNewScrollingTemplate();
    } else if (!launch.templateId.isEmpty()) {
        const QString prevScreen = m_targetScreen;
        switchScreen(launch.screenId, /*loadAssignedLayout*/ false);
        loadScrollingTemplateInternal(launch.templateId, [this, prevScreen, restoreScreenOnFailure](bool ok) {
            if (ok) {
                setPreviewMode(false);
            } else if (m_layoutId.isEmpty()) {
                if (!m_targetScreen.isEmpty()) {
                    applyTargetScreen(m_targetScreen, /*forceLayoutMode*/ true);
                } else {
                    createNewLayout();
                }
            } else {
                restoreScreenOnFailure(prevScreen);
            }
        });
    } else if (launch.createNew) {
        setPreviewMode(false);
        switchScreen(launch.screenId, /*loadAssignedLayout*/ false);
        createNewLayout();
    } else if (!launch.layoutId.isEmpty()) {
        const QString prevScreen = m_targetScreen;
        const bool preview = launch.preview || PhosphorLayout::LayoutId::isAutotile(launch.layoutId);
        switchScreen(launch.screenId, /*loadAssignedLayout*/ false);
        loadLayoutInternal(launch.layoutId, [this, prevScreen, preview, restoreScreenOnFailure](bool ok) {
            if (ok) {
                setPreviewMode(preview);
            } else if (m_layoutId.isEmpty()) {
                if (!m_targetScreen.isEmpty()) {
                    applyTargetScreen(m_targetScreen, /*forceLayoutMode*/ true);
                } else {
                    createNewLayout();
                }
            } else {
                restoreScreenOnFailure(prevScreen);
            }
        });
    } else {
        const QString target = launch.screenId.isEmpty() ? m_targetScreen : launch.screenId;
        if (target.isEmpty()) {
            if (m_layoutId.isEmpty() && !m_previewMode && m_editorMode != ModeScrollingTemplate) {
                createNewLayout();
            }
            return;
        }
        const auto continuePlainScreen = [this, target]() {
            if (m_hasUnsavedChanges) {
                m_pendingTargetScreen = target;
                m_pendingTargetEditsLayout = true;
                notifyPendingActionChanged();
                Q_EMIT targetScreenChangeRequiresConfirmation(target);
                return;
            }
            applyTargetScreen(target, /*forceLayoutMode*/ true);
        };
        const bool leavesSpecialMode = m_editorMode == ModeScrollingTemplate || m_previewMode;
        if (target == m_targetScreen && !leavesSpecialMode) {
            const quint64 checkGen = ++m_launchCheckGen;
            if (!m_layoutService) {
                if (m_isNewLayout) {
                    return;
                }
                continuePlainScreen();
                return;
            }
            runWhenIpcSettled([this, checkGen, target, continuePlainScreen]() {
                if (checkGen != m_launchCheckGen || !m_layoutService) {
                    return;
                }
                m_layoutService->getLayoutIdForScreen(
                    target, this, [this, checkGen, continuePlainScreen](const QString& assigned) {
                        if (checkGen != m_launchCheckGen) {
                            return;
                        }
                        const bool editingAssigned = assigned.isEmpty()
                            ? m_isNewLayout
                            : (assigned == m_layoutId
                               || (!QUuid::fromString(assigned).isNull()
                                   && QUuid::fromString(assigned) == QUuid::fromString(m_layoutId)));
                        if (editingAssigned) {
                            return;
                        }
                        continuePlainScreen();
                    });
            });
            return;
        }
        continuePlainScreen();
    }
}

void EditorController::requestLaunch(const QString& screenId, const QString& layoutId, bool createNew, bool preview,
                                     const QString& templateId, bool newTemplate)
{
    const PendingLaunch launch{screenId, layoutId, createNew, preview, templateId, newTemplate, {}};

    const bool replacesLayoutOutright = createNew || !layoutId.isEmpty() || newTemplate || !templateId.isEmpty();
    if (m_hasUnsavedChanges && replacesLayoutOutright) {
        m_pendingLaunch = launch;
        notifyPendingActionChanged();
        Q_EMIT launchRequestRequiresConfirmation();
        return;
    }

    applyLaunch(launch);
}

void EditorController::confirmPendingLaunch()
{
    if (!m_pendingLaunch) {
        return;
    }

    const PendingLaunch launch = *std::exchange(m_pendingLaunch, std::nullopt);
    notifyPendingActionChanged();
    applyLaunch(launch);
}

void EditorController::cancelPendingLaunch()
{
    m_pendingLaunch.reset();
    notifyPendingActionChanged();
}

void EditorController::showFullScreenOnTargetScreen(QWindow* window)
{
    if (!window) {
        return;
    }

    const quint64 generation = ++m_windowPlanGeneration;
    m_pendingWindowRemap = false;

    if (m_targetScreen.isEmpty()) {
        const QString token = std::exchange(m_pendingActivationToken, QString());
        window->showFullScreen();
        if (!token.isEmpty()) {
            raiseWindowWithActivationToken(window, token);
        }
        return;
    }

    EditorWindowPlan plan;
    if (m_virtualScreenRect.isValid()) {
        const QString physId = PhosphorIdentity::VirtualScreenId::extractPhysicalId(m_targetScreen);
        if (QScreen* physScreen = PhosphorScreens::ScreenIdentity::findByIdOrName(physId)) {
            plan.screen = physScreen;
            plan.geometry =
                QRect(physScreen->geometry().topLeft() + m_virtualScreenRect.topLeft(), m_virtualScreenRect.size());
            plan.fullScreen = false;
            plan.frameless = true;
        }
    }
    if (!plan.isValid()) {
        if (QScreen* screen = PhosphorScreens::ScreenIdentity::findByIdOrName(m_targetScreen)) {
            plan.screen = screen;
            plan.geometry = screen->geometry();
            plan.fullScreen = true;
            plan.frameless = false;
        }
    }
    if (!plan.isValid()) {
        const QString token = std::exchange(m_pendingActivationToken, QString());
        window->setFlag(Qt::FramelessWindowHint, false);
        window->showFullScreen();
        if (!token.isEmpty()) {
            raiseWindowWithActivationToken(window, token);
        }
        return;
    }

    qCDebug(lcMullion) << "Editor window plan - screen:" << plan.screen->name() << "geometry:" << plan.geometry
                       << "fullScreen:" << plan.fullScreen << "frameless:" << plan.frameless;

    const bool shownAsPlanned = plan.fullScreen
        ? window->visibility() == QWindow::FullScreen
        : (window->visibility() != QWindow::FullScreen && window->geometry() == plan.geometry
           && window->flags().testFlag(Qt::FramelessWindowHint) == plan.frameless);
    if (window->screen() == plan.screen && shownAsPlanned && window->isVisible() && window->isExposed()) {
        const QString token = std::exchange(m_pendingActivationToken, QString());
        if (!token.isEmpty()) {
            raiseWindowWithActivationToken(window, token);
        }
        return;
    }

    if (window->isVisible()) {
        m_pendingWindowRemap = true;
        QPointer<QWindow> safeWindow(window);
        QPointer<EditorController> self(this);
        QTimer::singleShot(0, this, [safeWindow, self, plan, generation]() {
            if (!self || generation != self->m_windowPlanGeneration) {
                return;
            }
            self->m_pendingWindowRemap = false;
            const QString token = std::exchange(self->m_pendingActivationToken, QString());
            if (!safeWindow || !plan.screen) {
                return;
            }
            safeWindow->destroy();
            const QByteArray tokenBytes = token.toUtf8();
            if (!tokenBytes.isEmpty()) {
                qputenv("XDG_ACTIVATION_TOKEN", tokenBytes);
            }
            applyEditorWindowPlan(safeWindow.data(), plan);
            safeWindow->raise();
            safeWindow->requestActivate();
            if (!tokenBytes.isEmpty()) {
                qunsetenv("XDG_ACTIVATION_TOKEN");
            }
        });
        return;
    }

    const QString token = std::exchange(m_pendingActivationToken, QString());
    const QByteArray tokenBytes = token.toUtf8();
    if (!tokenBytes.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", tokenBytes);
    }
    applyEditorWindowPlan(window, plan);
    if (!tokenBytes.isEmpty()) {
        window->raise();
        window->requestActivate();
        qunsetenv("XDG_ACTIVATION_TOKEN");
    }
}

void EditorController::setTargetScreenDirect(const QString& screenName)
{
    if (m_targetScreen == screenName) {
        return;
    }
    const QSize previous = targetScreenSize();
    m_targetScreen = screenName;

    cacheVirtualScreenGeometry(screenName);
    m_targetScreenScale = 0.0;
    m_targetScreenPixelSize = QSize();
    if (m_fixedGeometryInDevicePixels) {
        ensureTargetScreenScale();
    }

    Q_EMIT targetScreenChanged();
    refreshUsableAreaInsetsInternal(/*republishSync*/ false);
    republishTargetScreenSize(previous);
}

void EditorController::refreshTargetScreenGeometry()
{
    const QSize previous = targetScreenSize();
    cacheVirtualScreenGeometry(m_targetScreen);
    m_targetScreenScale = 0.0;
    m_targetScreenPixelSize = QSize();
    if (m_fixedGeometryInDevicePixels) {
        ensureTargetScreenScale();
    }
    refreshUsableAreaInsetsInternal(/*republishSync*/ false);
    republishTargetScreenSize(previous);
    refreshScreensFromIpc();
}

// ---------------------------------------------------------------------------
// Group 2 - Layout lifecycle
// ---------------------------------------------------------------------------

void EditorController::createNewLayout()
{
    cancelInFlightSave();
    setLoading(false);
    ++m_loadGen;
    ++m_launchCheckGen;
    ++m_editRevision;
    setEditorModeInternal(ModeLayout);
    dropPendingTargetScreen();

    if (m_undoController) {
        m_undoController->clear();
    }

    const QSize prevSize = targetScreenSize();
    const QString oldLayoutName = m_layoutName;
    const QString oldSelectedZoneId = m_selectedZoneId;
    const QStringList oldSelectedZoneIds = m_selectedZoneIds;
    const bool oldUnsaved = m_hasUnsavedChanges;
    const int oldOverlayDisplayMode = m_overlayDisplayMode;
    const bool oldUseFullScreen = m_useFullScreenGeometry;
    const bool oldFixedUnit = std::exchange(m_fixedGeometryInDevicePixels, false);
    const int oldAspectRatioClass = m_aspectRatioClass;
    const QStringList oldAllowedScreens = m_allowedScreens;
    const QList<int> oldAllowedDesktops = m_allowedDesktopsInt;
    const QStringList oldAllowedActivities = m_allowedActivities;

    m_layoutId = QUuid::createUuid().toString();
    m_layoutName = tr("New Layout");
    if (m_zoneManager) {
        const QSignalBlocker blocker(m_zoneManager);
        m_zoneManager->clearAllZones();
    }
    m_selectedZoneId.clear();
    m_selectedZoneIds.clear();
    m_isNewLayout = true;
    m_hasUnsavedChanges = true;

    m_overlayDisplayMode = -1;
    m_useFullScreenGeometry = false;
    m_aspectRatioClass = 0;

    const QSize newSize = targetScreenSize();
    if (newSize != prevSize) {
        Q_EMIT targetScreenSizeChanged();
    }
    m_zoneManager->setReferenceScreenSize(newSize);

    m_allowedScreens.clear();
    m_allowedDesktopsInt.clear();
    m_allowedActivities.clear();

    ++m_zonesVersion;
    Q_EMIT layoutIdChanged();
    if (m_layoutName != oldLayoutName) {
        Q_EMIT layoutNameChanged();
    }
    Q_EMIT zonesChanged();
    if (m_selectedZoneId != oldSelectedZoneId) {
        Q_EMIT selectedZoneIdChanged();
    }
    if (m_selectedZoneIds != oldSelectedZoneIds) {
        Q_EMIT selectedZoneIdsChanged();
    }
    if (m_hasUnsavedChanges != oldUnsaved) {
        Q_EMIT hasUnsavedChangesChanged();
    }
    notifySavedIfChanged();
    m_gaps->resetOverrides();
    if (m_overlayDisplayMode != oldOverlayDisplayMode) {
        Q_EMIT overlayDisplayModeChanged();
    }
    if (m_useFullScreenGeometry != oldUseFullScreen) {
        Q_EMIT useFullScreenGeometryChanged();
    }
    if (oldFixedUnit) {
        Q_EMIT fixedGeometryInDevicePixelsChanged();
    }
    if (m_aspectRatioClass != oldAspectRatioClass) {
        Q_EMIT aspectRatioClassChanged();
    }
    if (m_allowedScreens != oldAllowedScreens) {
        Q_EMIT allowedScreensChanged();
    }
    if (m_allowedDesktopsInt != oldAllowedDesktops) {
        Q_EMIT allowedDesktopsChanged();
    }
    if (m_allowedActivities != oldAllowedActivities) {
        Q_EMIT allowedActivitiesChanged();
    }
}

void EditorController::syncDaemonDesktops()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }
    const quint64 gen = ++m_desktopsRequestGen;
    m_ipcClient->call(PhosphorPlacementIpc::Target::Desktops, QLatin1StringView("list"), QJsonArray{}, this,
                      [this, gen](const PhosphorIpc::IpcReply& reply) {
                          if (gen != m_desktopsRequestGen || reply.isError() || !reply.result.isArray()) {
                              return;
                          }
                          const QList<PhosphorPlacementIpc::DesktopInfo> desktops =
                              PhosphorPlacementIpc::listFromJson<PhosphorPlacementIpc::DesktopInfo>(
                                  reply.result.toArray());
                          QStringList names;
                          QStringList ids;
                          QVariantList model;
                          names.reserve(desktops.size());
                          ids.reserve(desktops.size());
                          model.reserve(desktops.size());
                          bool hasIds = false;
                          int index = 1;
                          for (const PhosphorPlacementIpc::DesktopInfo& info : desktops) {
                              const int number = info.number > 0 ? info.number : index;
                              names.append(info.name);
                              ids.append(info.id);
                              if (!info.id.isEmpty()) {
                                  hasIds = true;
                              }
                              model.append(QVariantMap{
                                  {QStringLiteral("number"), number},
                                  {QStringLiteral("id"), info.id},
                                  {QStringLiteral("name"), info.name},
                              });
                              ++index;
                          }
                          const int count = desktops.isEmpty() ? 1 : static_cast<int>(desktops.size());
                          if (m_virtualDesktopCount != count) {
                              m_virtualDesktopCount = count;
                              Q_EMIT virtualDesktopCountChanged();
                          }
                          if (m_desktopsModel != model) {
                              m_desktopsModel = model;
                              Q_EMIT desktopsModelChanged();
                          }
                          onDaemonDesktopNamesChanged(names);
                          if (hasIds) {
                              onDaemonDesktopIdsChanged(ids);
                          }
                      });
}

void EditorController::syncDaemonActivities()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }
    const quint64 gen = ++m_activitiesRequestGen;
    m_ipcClient->call(PhosphorPlacementIpc::Target::Desktops, QLatin1StringView("activities"), QJsonArray{}, this,
                      [this, gen](const PhosphorIpc::IpcReply& reply) {
                          if (gen != m_activitiesRequestGen || reply.isError() || !reply.result.isObject()) {
                              return;
                          }
                          const auto list = PhosphorPlacementIpc::ActivityList::fromJson(reply.result.toObject());
                          if (!list) {
                              return;
                          }
                          QVariantList activities;
                          activities.reserve(list->activities.size());
                          for (const PhosphorPlacementIpc::ActivityInfo& info : list->activities) {
                              activities.append(QVariantMap{
                                  {QStringLiteral("id"), info.id},
                                  {QStringLiteral("name"), info.name},
                                  {QStringLiteral("icon"), info.icon},
                              });
                          }
                          if (m_activitiesAvailable != list->available) {
                              m_activitiesAvailable = list->available;
                              Q_EMIT activitiesAvailableChanged();
                          }
                          if (m_availableActivities != activities) {
                              m_availableActivities = activities;
                              Q_EMIT availableActivitiesChanged();
                          }
                      });
}

void EditorController::loadLayout(const QString& layoutId)
{
    loadLayoutInternal(layoutId, {});
}

void EditorController::loadLayoutInternal(const QString& layoutId, std::function<void(bool)> onComplete)
{
    if (layoutId.isEmpty()) {
        Q_EMIT layoutLoadFailed(tr("Layout ID cannot be empty"));
        if (onComplete) {
            onComplete(false);
        }
        return;
    }

    if (!m_layoutService) {
        Q_EMIT layoutLoadFailed(tr("Layout service not initialized"));
        if (onComplete) {
            onComplete(false);
        }
        return;
    }

    const quint64 loadGen = ++m_loadGen;
    ++m_launchCheckGen;
    setLoading(true);
    runWhenIpcSettled([this, loadGen, layoutId, onComplete = std::move(onComplete)]() mutable {
        if (loadGen != m_loadGen || !m_layoutService) {
            return;
        }
        m_layoutService->loadLayout(
            layoutId, this,
            [this, loadGen, layoutId, onComplete = std::move(onComplete)](std::expected<QString, QString> result) {
                if (loadGen != m_loadGen) {
                    return;
                }
                setLoading(false);
                if (!result) {
                    Q_EMIT layoutLoadFailed(result.error());
                    if (onComplete) {
                        onComplete(false);
                    }
                    return;
                }
                const bool ok = applyLoadedLayoutJson(*result, layoutId);
                if (onComplete) {
                    onComplete(ok);
                }
            });
    });
}

bool EditorController::applyLoadedLayoutJson(const QString& jsonLayout, const QString& layoutId)
{
    const QJsonDocument doc = QJsonDocument::fromJson(jsonLayout.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        Q_EMIT layoutLoadFailed(tr("Invalid layout data format"));
        qCWarning(lcMullion) << "Invalid JSON for layout" << layoutId;
        return false;
    }

    cancelInFlightSave();
    setLoading(false);
    ++m_loadGen;
    ++m_launchCheckGen;
    ++m_editRevision;

    setEditorModeInternal(ModeLayout);
    dropPendingTargetScreen();

    const QString oldLayoutId = m_layoutId;
    const QString oldLayoutName = m_layoutName;
    const QString oldSelectedZoneId = m_selectedZoneId;
    const QStringList oldSelectedZoneIds = m_selectedZoneIds;
    const bool oldUnsaved = m_hasUnsavedChanges;
    const QStringList oldAllowedScreens = m_allowedScreens;
    const QList<int> oldAllowedDesktops = m_allowedDesktopsInt;
    const QStringList oldAllowedActivities = m_allowedActivities;

    const QJsonObject layoutObj = doc.object();
    m_layoutId = layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Id)].toString();
    m_layoutName = layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Name)].toString();

    const QSize prevSize = targetScreenSize();
    const bool oldFixedUnit = m_fixedGeometryInDevicePixels;
    m_fixedGeometryInDevicePixels =
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::FixedGeometryInDevicePixels)].toBool(false);
    if (m_fixedGeometryInDevicePixels) {
        ensureTargetScreenScale();
    }
    const bool oldUseFullScreen = m_useFullScreenGeometry;
    m_useFullScreenGeometry =
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::UseFullScreenGeometry)].toBool(false);
    const QSize newSize = targetScreenSize();
    if (newSize != prevSize) {
        Q_EMIT targetScreenSizeChanged();
    }
    m_zoneManager->setReferenceScreenSize(newSize);

    QVariantList zones;
    const QJsonArray zonesArray = layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Zones)].toArray();
    for (const QJsonValue& zoneVal : zonesArray) {
        const QJsonObject zoneObj = zoneVal.toObject();
        QVariantMap zone;

        zone[::PhosphorZones::ZoneJsonKeys::Id] = zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Id)].toString();
        zone[::PhosphorZones::ZoneJsonKeys::Name] =
            zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Name)].toString();
        zone[::PhosphorZones::ZoneJsonKeys::ZoneNumber] =
            zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::ZoneNumber)].toInt();

        const QJsonObject relGeo = zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::RelativeGeometry)].toObject();
        zone[::PhosphorZones::ZoneJsonKeys::X] = relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::X)].toDouble();
        zone[::PhosphorZones::ZoneJsonKeys::Y] = relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Y)].toDouble();
        zone[::PhosphorZones::ZoneJsonKeys::Width] =
            relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Width)].toDouble();
        zone[::PhosphorZones::ZoneJsonKeys::Height] =
            relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Height)].toDouble();

        const int geoMode = zoneObj.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::GeometryMode))
            ? zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::GeometryMode)].toInt()
            : 0;
        zone[::PhosphorZones::ZoneJsonKeys::GeometryMode] = geoMode;

        if (geoMode == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed)
            && zoneObj.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::FixedGeometry))) {
            const QJsonObject fixedGeo =
                zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::FixedGeometry)].toObject();
            zone[::PhosphorZones::ZoneJsonKeys::FixedX] =
                fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::X)].toDouble();
            zone[::PhosphorZones::ZoneJsonKeys::FixedY] =
                fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Y)].toDouble();
            zone[::PhosphorZones::ZoneJsonKeys::FixedWidth] =
                fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Width)].toDouble();
            zone[::PhosphorZones::ZoneJsonKeys::FixedHeight] =
                fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Height)].toDouble();
            m_zoneManager->syncRelativeFromFixed(zone);
        }

        const QJsonObject appearance = zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Appearance)].toObject();
        zone[::PhosphorZones::ZoneJsonKeys::HighlightColor] =
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::HighlightColor)].toString();
        zone[::PhosphorZones::ZoneJsonKeys::InactiveColor] =
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::InactiveColor)].toString();
        zone[::PhosphorZones::ZoneJsonKeys::BorderColor] =
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderColor)].toString();
        zone[::PhosphorZones::ZoneJsonKeys::ActiveOpacity] =
            appearance.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::ActiveOpacity))
            ? appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::ActiveOpacity)].toDouble()
            : ::PhosphorZones::ZoneDefaults::Opacity;
        zone[::PhosphorZones::ZoneJsonKeys::InactiveOpacity] =
            appearance.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::InactiveOpacity))
            ? appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::InactiveOpacity)].toDouble()
            : ::PhosphorZones::ZoneDefaults::InactiveOpacity;
        zone[::PhosphorZones::ZoneJsonKeys::BorderWidth] =
            appearance.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderWidth))
            ? appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderWidth)].toInt()
            : ::PhosphorZones::ZoneDefaults::BorderWidth;
        zone[::PhosphorZones::ZoneJsonKeys::BorderRadius] =
            appearance.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderRadius))
            ? appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderRadius)].toInt()
            : ::PhosphorZones::ZoneDefaults::BorderRadius;
        const bool useCustomColorsValue =
            appearance.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::UseCustomColors))
            ? appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::UseCustomColors)].toBool()
            : false;
        zone[QLatin1String(::PhosphorZones::ZoneJsonKeys::UseCustomColors)] = useCustomColorsValue;
        zone[::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode] =
            appearance.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode))
            ? EditorGapsModel::clampOverride(
                  appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)].toInt(-1),
                  GapDefaults::OverlayDisplayModeMax)
            : -1;

        zones.append(zone);
    }

    {
        const QSignalBlocker blocker(m_zoneManager);
        m_zoneManager->setZones(zones);
    }

    PhosphorZones::LayoutUtils::deserializeAllowLists(layoutObj, m_allowedScreens, m_allowedDesktopsInt,
                                                      m_allowedActivities);

    syncDaemonDesktops();
    syncDaemonActivities();
    refreshAvailableScreens();

    m_gaps->loadFromJson(layoutObj);
    const int oldAspectRatioClass = m_aspectRatioClass;
    m_aspectRatioClass = static_cast<int>(PhosphorLayout::ScreenClassification::fromJsonValue(
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::AspectRatioClassKey)]));
    const int oldOverlayDisplayMode = m_overlayDisplayMode;
    m_overlayDisplayMode = layoutObj.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode))
        ? EditorGapsModel::clampOverride(
              layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)].toInt(-1),
              GapDefaults::OverlayDisplayModeMax)
        : -1;

    m_selectedZoneId.clear();
    m_selectedZoneIds.clear();
    m_isNewLayout = false;
    m_hasUnsavedChanges = false;

    if (m_undoController) {
        m_undoController->clear();
    }

    ++m_zonesVersion;
    if (m_layoutId != oldLayoutId) {
        Q_EMIT layoutIdChanged();
    }
    if (m_layoutName != oldLayoutName) {
        Q_EMIT layoutNameChanged();
    }
    Q_EMIT zonesChanged();
    if (m_selectedZoneId != oldSelectedZoneId) {
        Q_EMIT selectedZoneIdChanged();
    }
    if (m_selectedZoneIds != oldSelectedZoneIds) {
        Q_EMIT selectedZoneIdsChanged();
    }
    if (m_hasUnsavedChanges != oldUnsaved) {
        Q_EMIT hasUnsavedChangesChanged();
    }
    notifySavedIfChanged();

    if (m_useFullScreenGeometry != oldUseFullScreen) {
        Q_EMIT useFullScreenGeometryChanged();
    }
    if (m_fixedGeometryInDevicePixels != oldFixedUnit) {
        Q_EMIT fixedGeometryInDevicePixelsChanged();
    }
    if (m_aspectRatioClass != oldAspectRatioClass) {
        Q_EMIT aspectRatioClassChanged();
    }
    if (m_overlayDisplayMode != oldOverlayDisplayMode) {
        Q_EMIT overlayDisplayModeChanged();
    }

    if (m_allowedScreens != oldAllowedScreens) {
        Q_EMIT allowedScreensChanged();
    }
    if (m_allowedDesktopsInt != oldAllowedDesktops) {
        Q_EMIT allowedDesktopsChanged();
    }
    if (m_allowedActivities != oldAllowedActivities) {
        Q_EMIT allowedActivitiesChanged();
    }
    return true;
}

QJsonObject EditorController::currentLayoutJson() const
{
    if (PhosphorLayout::LayoutId::isAutotile(m_layoutId)) {
        QJsonObject layoutObj;
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Id)] = m_layoutId;
        m_gaps->writeToJson(layoutObj);
        if (m_overlayDisplayMode >= 0) {
            layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)] = m_overlayDisplayMode;
        }
        PhosphorZones::LayoutUtils::serializeAllowLists(layoutObj, m_allowedScreens, m_allowedDesktopsInt,
                                                        m_allowedActivities);
        return layoutObj;
    }

    QJsonObject layoutObj;
    layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Id)] = m_layoutId;
    layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Name)] = clampName(m_layoutName.trimmed());

    QJsonArray zonesArray;
    const QVariantList zones = m_zoneManager->zones();
    for (const QVariant& zoneVar : zones) {
        const QVariantMap zone = zoneVar.toMap();
        QJsonObject zoneObj;

        zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Id)] = zone[::PhosphorZones::ZoneJsonKeys::Id].toString();
        zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Name)] =
            clampName(zone[::PhosphorZones::ZoneJsonKeys::Name].toString());
        zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::ZoneNumber)] =
            zone[::PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt();

        QJsonObject relGeo;
        relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::X)] =
            qBound(0.0, zone[::PhosphorZones::ZoneJsonKeys::X].toDouble(), 1.0);
        relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Y)] =
            qBound(0.0, zone[::PhosphorZones::ZoneJsonKeys::Y].toDouble(), 1.0);
        relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Width)] =
            qBound(0.0, zone[::PhosphorZones::ZoneJsonKeys::Width].toDouble(), 1.0);
        relGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Height)] =
            qBound(0.0, zone[::PhosphorZones::ZoneJsonKeys::Height].toDouble(), 1.0);
        zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::RelativeGeometry)] = relGeo;

        const int geoMode = zone.value(::PhosphorZones::ZoneJsonKeys::GeometryMode, 0).toInt();
        if (geoMode == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed)) {
            zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::GeometryMode)] = geoMode;
            QJsonObject fixedGeo;
            fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::X)] =
                zone.value(::PhosphorZones::ZoneJsonKeys::FixedX, 0.0).toDouble();
            fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Y)] =
                zone.value(::PhosphorZones::ZoneJsonKeys::FixedY, 0.0).toDouble();
            fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Width)] =
                zone.value(::PhosphorZones::ZoneJsonKeys::FixedWidth, 0.0).toDouble();
            fixedGeo[QLatin1String(::PhosphorZones::ZoneJsonKeys::Height)] =
                zone.value(::PhosphorZones::ZoneJsonKeys::FixedHeight, 0.0).toDouble();
            zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::FixedGeometry)] = fixedGeo;
        }

        QJsonObject appearance;
        const QString highlightColor = zone[::PhosphorZones::ZoneJsonKeys::HighlightColor].toString();
        if (!highlightColor.isEmpty()) {
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::HighlightColor)] = highlightColor;
        }
        const QString inactiveColor = zone[::PhosphorZones::ZoneJsonKeys::InactiveColor].toString();
        if (!inactiveColor.isEmpty()) {
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::InactiveColor)] = inactiveColor;
        }
        const QString borderColor = zone[::PhosphorZones::ZoneJsonKeys::BorderColor].toString();
        if (!borderColor.isEmpty()) {
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderColor)] = borderColor;
        }
        appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::ActiveOpacity)] =
            zone.contains(::PhosphorZones::ZoneJsonKeys::ActiveOpacity)
            ? zone[::PhosphorZones::ZoneJsonKeys::ActiveOpacity].toDouble()
            : ::PhosphorZones::ZoneDefaults::Opacity;
        appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::InactiveOpacity)] =
            zone.contains(::PhosphorZones::ZoneJsonKeys::InactiveOpacity)
            ? zone[::PhosphorZones::ZoneJsonKeys::InactiveOpacity].toDouble()
            : ::PhosphorZones::ZoneDefaults::InactiveOpacity;
        appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderWidth)] =
            zone.contains(::PhosphorZones::ZoneJsonKeys::BorderWidth)
            ? zone[::PhosphorZones::ZoneJsonKeys::BorderWidth].toInt()
            : ::PhosphorZones::ZoneDefaults::BorderWidth;
        appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::BorderRadius)] =
            zone.contains(::PhosphorZones::ZoneJsonKeys::BorderRadius)
            ? zone[::PhosphorZones::ZoneJsonKeys::BorderRadius].toInt()
            : ::PhosphorZones::ZoneDefaults::BorderRadius;
        appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::UseCustomColors)] =
            zone.contains(QLatin1String(::PhosphorZones::ZoneJsonKeys::UseCustomColors))
            ? zone[QLatin1String(::PhosphorZones::ZoneJsonKeys::UseCustomColors)].toBool()
            : false;
        const int zoneOverlayMode = zone.value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode, -1).toInt();
        if (zoneOverlayMode >= 0) {
            appearance[QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)] = zoneOverlayMode;
        }
        zoneObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Appearance)] = appearance;

        zonesArray.append(zoneObj);
    }
    layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::Zones)] = zonesArray;

    m_gaps->writeToJson(layoutObj);

    if (m_overlayDisplayMode >= 0) {
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)] = m_overlayDisplayMode;
    }
    if (m_useFullScreenGeometry) {
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::UseFullScreenGeometry)] = true;
    }
    if (m_fixedGeometryInDevicePixels) {
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::FixedGeometryInDevicePixels)] = true;
    }
    if (m_aspectRatioClass != 0) {
        layoutObj[QLatin1String(::PhosphorZones::ZoneJsonKeys::AspectRatioClassKey)] = m_aspectRatioClass;
    }

    PhosphorZones::LayoutUtils::serializeAllowLists(layoutObj, m_allowedScreens, m_allowedDesktopsInt,
                                                    m_allowedActivities);
    return layoutObj;
}

void EditorController::republishTargetScreenSize(const QSize& previous)
{
    const QSize current = targetScreenSize();
    if (current != previous) {
        Q_EMIT targetScreenSizeChanged();
    }
    if (m_zoneManager->referenceScreenSize() != current) {
        m_zoneManager->setReferenceScreenSize(current);
        m_zoneManager->resyncFixedZones();
    }
}

void EditorController::saveLayout()
{
    startSave(PostSaveAction::None);
}

void EditorController::saveAndClose()
{
    startSave(PostSaveAction::Close);
}

void EditorController::saveAndConfirmPendingTargetScreen()
{
    if (m_saving) {
        return;
    }
    m_saveTargetScreen = std::exchange(m_pendingTargetScreen, std::nullopt);
    m_saveTargetEditsLayout = std::exchange(m_pendingTargetEditsLayout, false);
    notifyPendingActionChanged();
    startSave(PostSaveAction::ConfirmTargetScreen);
}

void EditorController::saveAndConfirmPendingLaunch()
{
    if (m_saving) {
        return;
    }
    m_savePendingLaunch = std::exchange(m_pendingLaunch, std::nullopt);
    notifyPendingActionChanged();
    startSave(PostSaveAction::ConfirmLaunch);
}

void EditorController::finishSave(bool success)
{
    setSaving(false);
    const PostSaveAction action = std::exchange(m_postSaveAction, PostSaveAction::None);
    const std::optional<QString> targetScreen = std::exchange(m_saveTargetScreen, std::nullopt);
    const bool targetEditsLayout = std::exchange(m_saveTargetEditsLayout, false);
    const std::optional<PendingLaunch> pendingLaunch = std::exchange(m_savePendingLaunch, std::nullopt);
    if (!success) {
        return;
    }
    switch (action) {
    case PostSaveAction::None:
        break;
    case PostSaveAction::Close:
        Q_EMIT editorClosed();
        break;
    case PostSaveAction::ConfirmTargetScreen:
        if (targetScreen && (*targetScreen != m_targetScreen || targetEditsLayout)) {
            applyTargetScreen(*targetScreen, targetEditsLayout);
        }
        break;
    case PostSaveAction::ConfirmLaunch:
        if (pendingLaunch) {
            applyLaunch(*pendingLaunch);
        }
        break;
    }
}

void EditorController::startSave(PostSaveAction action)
{
    if (m_saving) {
        return;
    }
    m_postSaveAction = action;
    setSaving(true);
    const quint64 saveGen = ++m_saveGen;
    const quint64 editRevision = m_editRevision;

    if (m_editorMode == ModeScrollingTemplate) {
        saveScrollingTemplateNow(saveGen, editRevision);
        return;
    }

    if (!m_layoutService || !m_zoneManager) {
        Q_EMIT layoutSaveFailed(tr("Services not initialized"));
        finishSave(false);
        return;
    }

    const QString saveName = clampName(m_layoutName.trimmed());
    const bool isAlgorithm = PhosphorLayout::LayoutId::isAutotile(m_layoutId);
    const QJsonObject layoutObj = currentLayoutJson();
    const QString jsonStr = QString::fromUtf8(QJsonDocument(layoutObj).toJson(QJsonDocument::Compact));

    const auto completeLayoutSave = [this, saveGen, editRevision, saveName, isAlgorithm](const QString& savedId,
                                                                                         bool created) {
        if (saveGen != m_saveGen) {
            return;
        }
        if (created) {
            if (m_layoutId != savedId) {
                m_layoutId = savedId;
                Q_EMIT layoutIdChanged();
            }
            m_isNewLayout = false;
        }
        const bool editedWhileSaving = (m_editRevision != editRevision);
        if (!editedWhileSaving) {
            if (!isAlgorithm && m_layoutName != saveName) {
                m_layoutName = saveName;
                Q_EMIT layoutNameChanged();
            }
            const bool unsavedCleared = m_hasUnsavedChanges;
            m_hasUnsavedChanges = false;
            if (m_undoController) {
                m_undoController->setClean();
            }
            if (unsavedCleared) {
                Q_EMIT hasUnsavedChangesChanged();
            }
            notifySavedIfChanged();
            Q_EMIT layoutSaved();
            finishSave(true);
            return;
        }
        if (!m_hasUnsavedChanges) {
            m_hasUnsavedChanges = true;
            Q_EMIT hasUnsavedChangesChanged();
        }
        notifySavedIfChanged();
        Q_EMIT layoutSaved();
        finishSave(false);
    };

    if (m_isNewLayout) {
        m_layoutService->createLayout(jsonStr, this,
                                      [this, saveGen, completeLayoutSave](std::expected<QString, QString> result) {
                                          if (saveGen != m_saveGen) {
                                              return;
                                          }
                                          if (!result) {
                                              Q_EMIT layoutSaveFailed(result.error());
                                              finishSave(false);
                                              return;
                                          }
                                          completeLayoutSave(*result, /*created*/ true);
                                      });
    } else {
        m_layoutService->updateLayout(jsonStr, this,
                                      [this, saveGen, completeLayoutSave](std::expected<void, QString> result) {
                                          if (saveGen != m_saveGen) {
                                              return;
                                          }
                                          if (!result) {
                                              Q_EMIT layoutSaveFailed(result.error());
                                              finishSave(false);
                                              return;
                                          }
                                          completeLayoutSave(m_layoutId, /*created*/ false);
                                      });
    }
}

void EditorController::discardChanges()
{
    cancelInFlightSave();
    if (!m_isNewLayout && !m_layoutId.isEmpty()) {
        if (m_editorMode == ModeScrollingTemplate) {
            loadScrollingTemplate(m_layoutId);
        } else {
            loadLayout(m_layoutId);
        }
    }
    Q_EMIT editorClosed();
}

// ---------------------------------------------------------------------------
// Group 3 - Import/Export
// ---------------------------------------------------------------------------

void EditorController::importLayout(const QString& filePath)
{
    if (filePath.isEmpty()) {
        Q_EMIT layoutLoadFailed(tr("File path cannot be empty"));
        return;
    }

    if (m_hasUnsavedChanges) {
        PendingLaunch launch;
        launch.importPath = filePath;
        m_pendingLaunch = launch;
        notifyPendingActionChanged();
        Q_EMIT launchRequestRequiresConfirmation();
        return;
    }

    importLayoutNow(filePath);
}

void EditorController::importLayoutNow(const QString& filePath)
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        Q_EMIT layoutLoadFailed(tr("Failed to import layout: %1").arg(tr("placement host is offline")));
        return;
    }
    const quint64 loadGen = ++m_loadGen;
    ++m_launchCheckGen;
    setLoading(true);
    m_ipcClient->call(
        PhosphorPlacementIpc::Target::Layouts, QLatin1StringView("importFile"), QJsonArray{filePath}, this,
        [this, loadGen, filePath](const PhosphorIpc::IpcReply& reply) {
            if (loadGen != m_loadGen) {
                return;
            }
            setLoading(false);
            if (reply.isError()) {
                if (!reply.fromClient
                    && (reply.errorCode == PhosphorPlacementIpc::Error::FileError
                        || reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::InvalidArg))) {
                    const QString error = tr("That file is not a layout this app can read.");
                    qCWarning(lcMullion) << "importLayout: host rejected" << filePath << reply.errorCode
                                         << reply.errorMessage;
                    Q_EMIT layoutLoadFailed(error);
                } else {
                    const QString err = reply.errorMessage.isEmpty() ? reply.errorCode : reply.errorMessage;
                    const QString error = tr("Failed to import layout: %1").arg(err);
                    qCWarning(lcMullion) << error;
                    Q_EMIT layoutLoadFailed(error);
                }
                return;
            }

            const QJsonObject importedObj = reply.result.toObject();
            const QString newLayoutId = importedObj.value(QLatin1String("id")).toString();
            if (!reply.result.isObject() || newLayoutId.isEmpty()) {
                const QString error = tr("That file is not a layout this app can read.");
                qCWarning(lcMullion) << "importLayout: host returned empty layout for" << filePath;
                Q_EMIT layoutLoadFailed(error);
                return;
            }

            const QString kind = importedObj.value(QLatin1String("kind")).toString();
            if (kind == PhosphorPlacementIpc::LayoutKind::Template) {
                PhosphorZones::ScrollingTemplate templ = PhosphorZones::ScrollingTemplate::fromJson(importedObj);
                templ.isSystem = importedObj.value(PhosphorZones::TemplateJsonKeys::IsSystem).toBool();
                if (templ.isValid()) {
                    beginTemplateSession(templ.id.toString(), templ.name, /*isNew*/ false,
                                         EditorTemplateModel::stateFromTemplate(templ), templ.isSystem);
                } else {
                    loadScrollingTemplate(newLayoutId);
                }
                return;
            }
            applyLoadedLayoutJson(QString::fromUtf8(QJsonDocument(importedObj).toJson(QJsonDocument::Compact)),
                                  newLayoutId);
        });
}

void EditorController::exportLayout(const QString& filePath)
{
    if (filePath.isEmpty()) {
        Q_EMIT layoutExportFailed(tr("File path cannot be empty"));
        return;
    }

    if (m_layoutId.isEmpty()) {
        Q_EMIT layoutExportFailed(tr("No layout loaded to export"));
        return;
    }

    if (m_isNewLayout || m_hasUnsavedChanges) {
        Q_EMIT layoutExportFailed(tr("Save the layout before exporting it."));
        return;
    }

    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        Q_EMIT layoutExportFailed(tr("Failed to export layout: %1").arg(tr("placement host is offline")));
        return;
    }

    const quint64 exportGen = ++m_exportGen;
    m_ipcClient->call(
        PhosphorPlacementIpc::Target::Layouts, QLatin1StringView("exportFile"), QJsonArray{m_layoutId, filePath}, this,
        [this, exportGen, filePath](const PhosphorIpc::IpcReply& reply) {
            if (exportGen != m_exportGen) {
                return;
            }
            if (reply.isError()) {
                if (!reply.fromClient
                    && (reply.errorCode == PhosphorPlacementIpc::Error::FileError
                        || reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::NoLayout)
                        || reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::InvalidArg))) {
                    const QString error = tr("Could not write the export. Check that the folder is writable.");
                    qCWarning(lcMullion) << "exportLayout: host could not write" << filePath << reply.errorCode
                                         << reply.errorMessage;
                    Q_EMIT layoutExportFailed(error);
                } else {
                    const QString err = reply.errorMessage.isEmpty() ? reply.errorCode : reply.errorMessage;
                    const QString error = tr("Failed to export layout: %1").arg(err);
                    qCWarning(lcMullion) << error;
                    Q_EMIT layoutExportFailed(error);
                }
                return;
            }
            Q_EMIT layoutExported();
        });
}

} // namespace Mullion
