// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/ILayoutService.h>
#include <MullionCore/IpcLayoutService.h>
#include <MullionCore/SnappingService.h>
#include <MullionCore/TemplateService.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/undo/commands/ChangeSelectionCommand.h>
#include <MullionCore/undo/commands/UpdateLayoutNameCommand.h>

#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorProtocol/ServiceConstants.h>
#include <PhosphorScreens/ScreenIdentity.h>
#include <PhosphorZones/ZoneDefaults.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QScreen>
#include <QSet>
#include <QStringList>

#include <utility>

namespace Mullion {

namespace {

const QSet<QString>& gapOverlayKeySet()
{
    static const QSet<QString> keys{
        QString(PhosphorProtocol::Service::SettingProperty::InnerGap),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGap),
        QString(PhosphorProtocol::Service::SettingProperty::UsePerSideOuterGap),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapTop),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapBottom),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapLeft),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapRight),
        QString(EditorSettingKeys::OverlayDisplayMode),
    };
    return keys;
}

const QSet<QString>& editorSettingKeySet()
{
    static const QSet<QString> keys{
        QString(EditorSettingKeys::GridSnappingEnabled),
        QString(EditorSettingKeys::EdgeSnappingEnabled),
        QString(EditorSettingKeys::SnapIntervalX),
        QString(EditorSettingKeys::SnapIntervalY),
        QString(EditorSettingKeys::SnapOverrideModifier),
        QString(EditorSettingKeys::DuplicateShortcut),
        QString(EditorSettingKeys::SplitHorizontalShortcut),
        QString(EditorSettingKeys::SplitVerticalShortcut),
        QString(EditorSettingKeys::FillShortcut),
        QString(EditorSettingKeys::FillOnDropEnabled),
        QString(EditorSettingKeys::FillOnDropModifier),
        QString(EditorSettingKeys::BackgroundOpacity),
    };
    return keys;
}

const QSet<QString>& labelFontKeySet()
{
    static const QSet<QString> keys{
        QString(EditorSettingKeys::LabelFontFamily),    QString(EditorSettingKeys::LabelFontSizeScale),
        QString(EditorSettingKeys::LabelFontWeight),    QString(EditorSettingKeys::LabelFontItalic),
        QString(EditorSettingKeys::LabelFontUnderline), QString(EditorSettingKeys::LabelFontStrikeout),
    };
    return keys;
}

} // namespace

EditorController::EditorController(QObject* parent)
    : EditorController(PhosphorPlacementIpc::roleSocketPath(), parent)
{
}

EditorController::EditorController(QString ipcSocketPath, QObject* parent)
    : QObject(parent)
    , m_ipcClient(new EditorIpcClient(std::move(ipcSocketPath), this))
    , m_layoutService(new IpcLayoutService(m_ipcClient, this))
    , m_zoneManager(new ZoneManager(this))
    , m_snappingService(new SnappingService(this))
    , m_templateService(new TemplateService(this))
    , m_undoController(new UndoController(this))
    , m_gaps(new EditorGapsModel(this, this))
    , m_scrollingTemplate(new EditorTemplateModel(this, this))
{
    connect(this, &EditorController::targetScreenChanged, this, &EditorController::refreshTemplatePreviewVertical);
    connect(this, &EditorController::targetScreenSizeChanged, this, &EditorController::refreshTemplatePreviewVertical);

    m_editorSettingsSaveTimer.setSingleShot(true);
    m_editorSettingsSaveTimer.setInterval(EditorSettingsSaveDebounceMs);
    connect(&m_editorSettingsSaveTimer, &QTimer::timeout, this, &EditorController::flushEditorSettings);

    namespace IpcTarget = PhosphorPlacementIpc::Target;
    namespace IpcEvent = PhosphorPlacementIpc::Event;
    (void)m_ipcClient->subscribe(IpcTarget::Screens, IpcEvent::Changed);
    (void)m_ipcClient->subscribe(IpcTarget::Desktops, IpcEvent::Changed);
    (void)m_ipcClient->subscribe(IpcTarget::Desktops, IpcEvent::ActivitiesChanged);
    (void)m_ipcClient->subscribe(IpcTarget::Settings, IpcEvent::Changed);
    (void)m_ipcClient->subscribe(IpcTarget::Placement, IpcEvent::StatusChanged);
    connect(m_ipcClient, &EditorIpcClient::connectedChanged, this, &EditorController::connectedChanged);
    connect(m_ipcClient, &EditorIpcClient::ready, this, &EditorController::onIpcReady);
    connect(m_ipcClient, &EditorIpcClient::disconnected, this, &EditorController::onIpcDisconnected);
    connect(m_ipcClient, &EditorIpcClient::initialSettled, this, [this]() {
        flushPendingStartupTasks();
        Q_EMIT ipcSettledChanged();
    });
    connect(m_ipcClient, &EditorIpcClient::eventReceived, this, &EditorController::onIpcEvent);

    const auto watchScreen = [this](QScreen* screen) {
        connect(screen, &QScreen::geometryChanged, this, [this, screen]() {
            if (PhosphorScreens::ScreenIdentity::findByIdOrName(m_targetScreen) == screen) {
                refreshTargetScreenGeometry();
            }
        });
        connect(screen, &QScreen::availableGeometryChanged, this, [this, screen]() {
            if (PhosphorScreens::ScreenIdentity::findByIdOrName(m_targetScreen) == screen) {
                refreshUsableAreaInsets();
            }
        });
    };
    const auto screens = QGuiApplication::screens();
    for (QScreen* screen : screens) {
        watchScreen(screen);
    }
    if (qGuiApp) {
        connect(qGuiApp, &QGuiApplication::screenAdded, this, watchScreen);
    }

    connect(m_layoutService, &ILayoutService::errorOccurred, this, &EditorController::serviceErrorOccurred);

    connect(m_zoneManager, &ZoneManager::zonesChanged, this, [this]() {
        if (!m_selectedZoneIds.isEmpty() && m_zoneManager) {
            QStringList validZoneIds;
            for (const QString& zoneId : m_selectedZoneIds) {
                const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
                if (!zone.isEmpty()) {
                    validZoneIds.append(zoneId);
                }
            }
            if (validZoneIds != m_selectedZoneIds) {
                m_selectedZoneIds = validZoneIds;
                const QString newSelectedId = validZoneIds.isEmpty() ? QString() : validZoneIds.first();
                if (m_selectedZoneId != newSelectedId) {
                    m_selectedZoneId = newSelectedId;
                    Q_EMIT selectedZoneIdChanged();
                }
                Q_EMIT selectedZoneIdsChanged();
            }
        }
        ++m_zonesVersion;
        Q_EMIT zonesChanged();
    });
    connect(m_zoneManager, &ZoneManager::zoneAdded, this, &EditorController::zoneAdded);
    connect(m_zoneManager, &ZoneManager::zoneRemoved, this, [this](const QString& zoneId) {
        if (m_selectedZoneIds.contains(zoneId)) {
            m_selectedZoneIds.removeAll(zoneId);
            syncSelectionSignals();
        }
        Q_EMIT zoneRemoved(zoneId);
    });
    connect(m_zoneManager, &ZoneManager::zoneGeometryChanged, this, &EditorController::zoneGeometryChanged);
    connect(m_zoneManager, &ZoneManager::zoneNameChanged, this, &EditorController::zoneNameChanged);
    connect(m_zoneManager, &ZoneManager::zoneNumberChanged, this, &EditorController::zoneNumberChanged);
    connect(m_zoneManager, &ZoneManager::zoneColorChanged, this, &EditorController::zoneColorChanged);
    connect(m_zoneManager, &ZoneManager::zonesModified, this, &EditorController::markUnsaved);

    connect(m_undoController, &UndoController::documentStateStepped, this, [this]() {
        ++m_editRevision;
    });
    connect(m_undoController, &UndoController::cleanStateChanged, this, [this](bool clean) {
        if (m_editorMode != ModeScrollingTemplate || m_isNewLayout) {
            return;
        }
        const bool unsaved = !clean;
        if (m_hasUnsavedChanges == unsaved) {
            return;
        }
        m_hasUnsavedChanges = unsaved;
        Q_EMIT hasUnsavedChangesChanged();
        notifySavedIfChanged();
    });

    m_zoneManager->setReferenceScreenSize(targetScreenSize());
    m_templatePreviewVertical = resolveTemplatePreviewVertical();

    connect(m_snappingService, &SnappingService::gridSnappingEnabledChanged, this,
            &EditorController::gridSnappingEnabledChanged);
    connect(m_snappingService, &SnappingService::edgeSnappingEnabledChanged, this,
            &EditorController::edgeSnappingEnabledChanged);
    connect(m_snappingService, &SnappingService::snapIntervalXChanged, this, &EditorController::snapIntervalXChanged);
    connect(m_snappingService, &SnappingService::snapIntervalYChanged, this, &EditorController::snapIntervalYChanged);

    if (QClipboard* clipboard = QGuiApplication::clipboard()) {
        connect(clipboard, &QClipboard::dataChanged, this, &EditorController::onClipboardChanged);
        m_canPaste = canPaste();
    }

    m_ipcClient->start();
}

EditorController::~EditorController()
{
    flushEditorSettingsForShutdown();
}

int EditorController::zoneBorderWidthMax()
{
    return ::PhosphorZones::ZoneDefaults::BorderWidthMax;
}

int EditorController::zoneBorderRadiusMax()
{
    return ::PhosphorZones::ZoneDefaults::BorderRadiusMax;
}

void EditorController::onIpcReady()
{
    m_editorSettingsRetryCount = 0;
    flushPendingStartupTasks();
    syncPlacementStatus();
    refreshScreensFromIpc();
    syncDaemonDesktops();
    syncDaemonActivities();
    refreshGlobalGapOverlaySettings();
    refreshLabelFontSettings();
    if (!m_pendingEditorSettingKeys.isEmpty()) {
        flushEditorSettings();
    }
    refreshEditorSettings();
}

void EditorController::onIpcDisconnected(const QString& /*reason*/)
{
    flushPendingStartupTasks();
}

void EditorController::onIpcEvent(const QString& target, const QString& signalName, const QJsonArray& args)
{
    namespace IpcTarget = PhosphorPlacementIpc::Target;
    namespace IpcEvent = PhosphorPlacementIpc::Event;
    if (target == IpcTarget::Screens && signalName == IpcEvent::Changed) {
        refreshScreensFromIpc();
    } else if (target == IpcTarget::Desktops && signalName == IpcEvent::Changed) {
        syncDaemonDesktops();
    } else if (target == IpcTarget::Desktops && signalName == IpcEvent::ActivitiesChanged) {
        syncDaemonActivities();
    } else if (target == IpcTarget::Placement && signalName == IpcEvent::StatusChanged) {
        syncPlacementStatus();
    } else if (target == IpcTarget::Settings && signalName == IpcEvent::Changed) {
        const QJsonArray keys =
            args.isEmpty() ? QJsonArray{} : args.first().toObject().value(QLatin1String("keys")).toArray();
        if (keys.isEmpty()) {
            refreshGlobalGapOverlaySettings();
            refreshEditorSettings();
            refreshLabelFontSettings();
            return;
        }
        bool needGaps = false;
        bool needEditor = false;
        bool needFont = false;
        const QSet<QString>& gapKeys = gapOverlayKeySet();
        const QSet<QString>& editorKeys = editorSettingKeySet();
        const QSet<QString>& fontKeys = labelFontKeySet();
        for (const QJsonValue& val : keys) {
            const QString key = val.toString();
            if (gapKeys.contains(key)) {
                needGaps = true;
            }
            if (editorKeys.contains(key)) {
                needEditor = true;
            }
            if (fontKeys.contains(key)) {
                needFont = true;
            }
        }
        if (needGaps) {
            refreshGlobalGapOverlaySettings();
        }
        if (needEditor) {
            refreshEditorSettings();
        }
        if (needFont) {
            refreshLabelFontSettings();
        }
    }
}

void EditorController::flushPendingStartupTasks()
{
    if (m_pendingStartupTasks.empty()) {
        return;
    }
    auto tasks = std::exchange(m_pendingStartupTasks, {});
    for (auto& task : tasks) {
        if (task) {
            task();
        }
    }
}

void EditorController::runWhenIpcSettled(std::function<void()> task)
{
    if (!task) {
        return;
    }
    if (!m_ipcClient || m_ipcClient->hasInitialResult()) {
        task();
        return;
    }
    m_pendingStartupTasks.push_back(std::move(task));
}

bool EditorController::isSaving() const
{
    return m_saving;
}

void EditorController::setSaving(bool saving)
{
    if (m_saving == saving) {
        return;
    }
    m_saving = saving;
    Q_EMIT savingChanged();
}

bool EditorController::isLoading() const
{
    return m_loading;
}

void EditorController::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    Q_EMIT loadingChanged();
}

bool EditorController::isConnected() const
{
    return m_ipcClient && m_ipcClient->isConnected();
}

bool EditorController::isIpcSettled() const
{
    return !m_ipcClient || m_ipcClient->hasInitialResult();
}

bool EditorController::isSaved() const
{
    return !m_isNewLayout && !m_hasUnsavedChanges;
}

void EditorController::notifySavedIfChanged()
{
    const bool current = isSaved();
    if (m_lastSaved != current) {
        m_lastSaved = current;
        Q_EMIT savedChanged();
    }
}

QString EditorController::pendingActionDescription() const
{
    if (m_pendingTargetScreen) {
        if (m_pendingTargetScreen->isEmpty()) {
            return tr("Switch screen");
        }
        return tr("Switch to screen %1").arg(screenDisplayName(*m_pendingTargetScreen));
    }
    if (m_pendingLaunch) {
        if (!m_pendingLaunch->importPath.isEmpty()) {
            return tr("Import layout");
        }
        if (m_pendingLaunch->newTemplate) {
            return tr("Create new scrolling template");
        }
        if (!m_pendingLaunch->templateId.isEmpty()) {
            return tr("Open scrolling template");
        }
        if (m_pendingLaunch->createNew) {
            return tr("Create new layout");
        }
        if (!m_pendingLaunch->layoutId.isEmpty()) {
            return tr("Open layout");
        }
        return tr("Switch screen");
    }
    return QString();
}

void EditorController::notifyPendingActionChanged()
{
    const QString current = pendingActionDescription();
    if (m_lastPendingActionDescription != current) {
        m_lastPendingActionDescription = current;
        Q_EMIT pendingActionDescriptionChanged();
    }
}

void EditorController::cancelInFlightSave()
{
    ++m_saveGen;
    m_postSaveAction = PostSaveAction::None;
    m_saveTargetScreen.reset();
    m_saveTargetEditsLayout = false;
    m_savePendingLaunch.reset();
    setSaving(false);
}

void EditorController::flushEditorSettingsForShutdown()
{
    m_editorSettingsSaveTimer.stop();
    if (m_pendingEditorSettingKeys.isEmpty()) {
        return;
    }
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        qCWarning(lcMullion) << "Editor settings changed this session could not be written before closing";
        m_pendingEditorSettingKeys.clear();
        return;
    }
    flushEditorSettings();
}

bool EditorController::previewMode() const
{
    return m_previewMode;
}

void EditorController::setPreviewMode(bool preview)
{
    if (m_previewMode == preview) {
        return;
    }
    m_previewMode = preview;
    Q_EMIT previewModeChanged();
}

QString EditorController::layoutId() const
{
    return m_layoutId;
}

QString EditorController::layoutName() const
{
    return m_layoutName;
}

QVariantList EditorController::zones() const
{
    return m_zoneManager ? m_zoneManager->zones() : QVariantList();
}

QString EditorController::selectedZoneId() const
{
    return m_selectedZoneId;
}

QStringList EditorController::selectedZoneIds() const
{
    return m_selectedZoneIds;
}

int EditorController::selectionCount() const
{
    return m_selectedZoneIds.count();
}

bool EditorController::hasMultipleSelection() const
{
    return m_selectedZoneIds.count() > 1;
}

bool EditorController::hasUnsavedChanges() const
{
    return m_hasUnsavedChanges;
}

bool EditorController::gridSnappingEnabled() const
{
    return m_snappingService->gridSnappingEnabled();
}

bool EditorController::edgeSnappingEnabled() const
{
    return m_snappingService->edgeSnappingEnabled();
}

qreal EditorController::snapIntervalX() const
{
    return m_snappingService->snapIntervalX();
}

qreal EditorController::snapIntervalY() const
{
    return m_snappingService->snapIntervalY();
}

bool EditorController::gridOverlayVisible() const
{
    return m_gridOverlayVisible;
}

QString EditorController::editorDuplicateShortcut() const
{
    return m_editorDuplicateShortcut;
}

QString EditorController::editorSplitHorizontalShortcut() const
{
    return m_editorSplitHorizontalShortcut;
}

QString EditorController::editorSplitVerticalShortcut() const
{
    return m_editorSplitVerticalShortcut;
}

QString EditorController::editorFillShortcut() const
{
    return m_editorFillShortcut;
}

int EditorController::snapOverrideModifier() const
{
    return m_snapOverrideModifier;
}

bool EditorController::fillOnDropEnabled() const
{
    return m_fillOnDropEnabled;
}

int EditorController::fillOnDropModifier() const
{
    return m_fillOnDropModifier;
}

qreal EditorController::backgroundOpacity() const
{
    return m_backgroundOpacity;
}

qreal EditorController::snapIntervalMin() const
{
    return EditorSettingDefaults::SnapIntervalMin;
}

qreal EditorController::snapIntervalMax() const
{
    return EditorSettingDefaults::SnapIntervalMax;
}

QString EditorController::targetScreen() const
{
    return m_targetScreen;
}

UndoController* EditorController::undoController() const
{
    return m_undoController;
}

void EditorController::setLayoutName(const QString& name)
{
    if (m_layoutName != name) {
        if (!m_undoController) {
            qCWarning(lcMullion) << "setLayoutName: undo controller is null";
            return;
        }
        const QString oldName = m_layoutName;
        auto* command = new UpdateLayoutNameCommand(QPointer<EditorController>(this), oldName, name, QString());
        m_undoController->push(command);
        markUnsaved();
    }
}

void EditorController::setLayoutNameDirect(const QString& name)
{
    if (m_layoutName != name) {
        m_layoutName = name;
        Q_EMIT layoutNameChanged();
    }
}

void EditorController::setSelectedZoneId(const QString& zoneId)
{
    if (m_selectedZoneId != zoneId) {
        m_selectedZoneId = zoneId;
        m_selectedZoneIds.clear();
        if (!zoneId.isEmpty()) {
            m_selectedZoneIds.append(zoneId);
        }
        Q_EMIT selectedZoneIdChanged();
        Q_EMIT selectedZoneIdsChanged();
    }
}

void EditorController::setSelectedZoneIds(const QStringList& zoneIds)
{
    if (m_selectedZoneIds != zoneIds) {
        const QStringList oldSelection = m_selectedZoneIds;
        setSelectedZoneIdsDirect(zoneIds);
        if (m_undoController) {
            auto* command = new ChangeSelectionCommand(QPointer<EditorController>(this), oldSelection, zoneIds);
            m_undoController->push(command);
        }
    }
}

void EditorController::setSelectedZoneIdsDirect(const QStringList& zoneIds)
{
    if (m_selectedZoneIds != zoneIds) {
        m_selectedZoneIds = zoneIds;
        const QString newSelectedId = zoneIds.isEmpty() ? QString() : zoneIds.first();
        if (m_selectedZoneId != newSelectedId) {
            m_selectedZoneId = newSelectedId;
            Q_EMIT selectedZoneIdChanged();
        }
        Q_EMIT selectedZoneIdsChanged();
    }
}

void EditorController::setGridSnappingEnabled(bool enabled)
{
    if (m_snappingService->gridSnappingEnabled() == enabled) {
        return;
    }
    m_snappingService->setGridSnappingEnabled(enabled);
    queueEditorSettingSave(EditorSettingKeys::GridSnappingEnabled);
}

void EditorController::setGridOverlayVisible(bool visible)
{
    if (m_gridOverlayVisible != visible) {
        m_gridOverlayVisible = visible;
        Q_EMIT gridOverlayVisibleChanged();
    }
}

void EditorController::setEdgeSnappingEnabled(bool enabled)
{
    if (m_snappingService->edgeSnappingEnabled() == enabled) {
        return;
    }
    m_snappingService->setEdgeSnappingEnabled(enabled);
    queueEditorSettingSave(EditorSettingKeys::EdgeSnappingEnabled);
}

void EditorController::setSnapIntervalX(qreal interval)
{
    if (!qIsFinite(interval)) {
        return;
    }
    const qreal before = m_snappingService->snapIntervalX();
    m_snappingService->setSnapIntervalX(interval);
    if (!qFuzzyCompare(before, m_snappingService->snapIntervalX())) {
        queueEditorSettingSave(EditorSettingKeys::SnapIntervalX);
    }
}

void EditorController::setSnapIntervalY(qreal interval)
{
    if (!qIsFinite(interval)) {
        return;
    }
    const qreal before = m_snappingService->snapIntervalY();
    m_snappingService->setSnapIntervalY(interval);
    if (!qFuzzyCompare(before, m_snappingService->snapIntervalY())) {
        queueEditorSettingSave(EditorSettingKeys::SnapIntervalY);
    }
}

void EditorController::setEditorDuplicateShortcut(const QString& shortcut)
{
    if (!isValidEditorShortcut(shortcut)) {
        qCWarning(lcMullion) << "Rejecting invalid editorDuplicateShortcut:" << shortcut;
        return;
    }
    if (m_editorDuplicateShortcut != shortcut) {
        m_editorDuplicateShortcut = shortcut;
        Q_EMIT editorDuplicateShortcutChanged();
        queueEditorSettingSave(EditorSettingKeys::DuplicateShortcut);
    }
}

void EditorController::setEditorSplitHorizontalShortcut(const QString& shortcut)
{
    if (!isValidEditorShortcut(shortcut)) {
        qCWarning(lcMullion) << "Rejecting invalid editorSplitHorizontalShortcut:" << shortcut;
        return;
    }
    if (m_editorSplitHorizontalShortcut != shortcut) {
        m_editorSplitHorizontalShortcut = shortcut;
        Q_EMIT editorSplitHorizontalShortcutChanged();
        queueEditorSettingSave(EditorSettingKeys::SplitHorizontalShortcut);
    }
}

void EditorController::setEditorSplitVerticalShortcut(const QString& shortcut)
{
    if (!isValidEditorShortcut(shortcut)) {
        qCWarning(lcMullion) << "Rejecting invalid editorSplitVerticalShortcut:" << shortcut;
        return;
    }
    if (m_editorSplitVerticalShortcut != shortcut) {
        m_editorSplitVerticalShortcut = shortcut;
        Q_EMIT editorSplitVerticalShortcutChanged();
        queueEditorSettingSave(EditorSettingKeys::SplitVerticalShortcut);
    }
}

void EditorController::setEditorFillShortcut(const QString& shortcut)
{
    if (!isValidEditorShortcut(shortcut)) {
        qCWarning(lcMullion) << "Rejecting invalid editorFillShortcut:" << shortcut;
        return;
    }
    if (m_editorFillShortcut != shortcut) {
        m_editorFillShortcut = shortcut;
        Q_EMIT editorFillShortcutChanged();
        queueEditorSettingSave(EditorSettingKeys::FillShortcut);
    }
}

void EditorController::setSnapOverrideModifier(int modifier)
{
    if (!isValidEditorModifierMask(modifier)) {
        qCWarning(lcMullion) << "Rejecting invalid editorSnapOverrideModifier:" << modifier;
        return;
    }
    if (m_snapOverrideModifier != modifier) {
        m_snapOverrideModifier = modifier;
        Q_EMIT snapOverrideModifierChanged();
        queueEditorSettingSave(EditorSettingKeys::SnapOverrideModifier);
    }
}

void EditorController::setFillOnDropEnabled(bool enabled)
{
    if (m_fillOnDropEnabled != enabled) {
        m_fillOnDropEnabled = enabled;
        Q_EMIT fillOnDropEnabledChanged();
        queueEditorSettingSave(EditorSettingKeys::FillOnDropEnabled);
    }
}

void EditorController::setFillOnDropModifier(int modifier)
{
    if (!isValidEditorModifierMask(modifier)) {
        qCWarning(lcMullion) << "Rejecting invalid editorFillOnDropModifier:" << modifier;
        return;
    }
    if (m_fillOnDropModifier != modifier) {
        m_fillOnDropModifier = modifier;
        Q_EMIT fillOnDropModifierChanged();
        queueEditorSettingSave(EditorSettingKeys::FillOnDropModifier);
    }
}

void EditorController::setBackgroundOpacity(qreal opacity)
{
    if (!qIsFinite(opacity)) {
        return;
    }
    const qreal clamped =
        qBound(EditorSettingDefaults::BackgroundOpacityMin, opacity, EditorSettingDefaults::BackgroundOpacityMax);
    if (!qFuzzyCompare(1.0 + m_backgroundOpacity, 1.0 + clamped)) {
        m_backgroundOpacity = clamped;
        Q_EMIT backgroundOpacityChanged();
        queueEditorSettingSave(EditorSettingKeys::BackgroundOpacity);
    }
}

QVariantMap EditorController::snapGeometry(qreal x, qreal y, qreal width, qreal height, const QString& excludeZoneId)
{
    if (!m_snappingService || !m_zoneManager) {
        QVariantMap result;
        result[::PhosphorZones::ZoneJsonKeys::X] = x;
        result[::PhosphorZones::ZoneJsonKeys::Y] = y;
        result[::PhosphorZones::ZoneJsonKeys::Width] = width;
        result[::PhosphorZones::ZoneJsonKeys::Height] = height;
        return result;
    }

    const QVariantList allZones = m_zoneManager->zones();
    return m_snappingService->snapGeometry(x, y, width, height, allZones, excludeZoneId);
}

QVariantMap EditorController::snapGeometrySelective(qreal x, qreal y, qreal width, qreal height,
                                                    const QString& excludeZoneId, bool snapLeft, bool snapRight,
                                                    bool snapTop, bool snapBottom)
{
    if (!m_snappingService || !m_zoneManager) {
        QVariantMap result;
        result[::PhosphorZones::ZoneJsonKeys::X] = x;
        result[::PhosphorZones::ZoneJsonKeys::Y] = y;
        result[::PhosphorZones::ZoneJsonKeys::Width] = width;
        result[::PhosphorZones::ZoneJsonKeys::Height] = height;
        return result;
    }

    const QVariantList allZones = m_zoneManager->zones();
    return m_snappingService->snapGeometrySelective(x, y, width, height, allZones, excludeZoneId, snapLeft, snapRight,
                                                    snapTop, snapBottom);
}

void EditorController::markUnsaved()
{
    ++m_editRevision;
    if (!m_hasUnsavedChanges) {
        m_hasUnsavedChanges = true;
        Q_EMIT hasUnsavedChangesChanged();
        notifySavedIfChanged();
    }
}

bool EditorController::servicesReady(const char* operation) const
{
    if (!m_undoController || !m_zoneManager) {
        qCWarning(lcMullion) << "Cannot" << operation << "- undo controller or zone manager is null";
        return false;
    }
    return true;
}

} // namespace Mullion
