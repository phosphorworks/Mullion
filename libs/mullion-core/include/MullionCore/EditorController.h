// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "EditorConstants.h"
#include "EditorGapsModel.h"
#include "EditorTemplateModel.h"
#include "UndoController.h"
#include "mullioncore_export.h"

#include <QFont>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QWindow>

#include <functional>
#include <optional>
#include <vector>

class QJsonArray;
class QJsonObject;

namespace Mullion {

class EditorIpcClient;
class ILayoutService;
class SnappingService;
class TemplateService;
class ZoneManager;

/**
 * @brief Pure-IPC controller for the Mullion layout and template editor.
 *
 * Manages zone editing, undo/redo, selection, clipboard, and scrolling
 * template state while communicating asynchronously with the placement host
 * over PhosphorPlacementIpc.
 */
class MULLIONCORE_EXPORT EditorController : public QObject
{
    Q_OBJECT

    friend class EditorGapsModel;
    friend class EditorTemplateModel;

    // Layout properties
    Q_PROPERTY(QString layoutId READ layoutId NOTIFY layoutIdChanged)
    Q_PROPERTY(QString layoutName READ layoutName WRITE setLayoutName NOTIFY layoutNameChanged)
    Q_PROPERTY(QVariantList zones READ zones NOTIFY zonesChanged)
    Q_PROPERTY(int zonesVersion READ zonesVersion NOTIFY zonesChanged)
    Q_PROPERTY(QString selectedZoneId READ selectedZoneId WRITE setSelectedZoneId NOTIFY selectedZoneIdChanged)
    Q_PROPERTY(QStringList selectedZoneIds READ selectedZoneIds WRITE setSelectedZoneIds NOTIFY selectedZoneIdsChanged)
    Q_PROPERTY(int selectionCount READ selectionCount NOTIFY selectedZoneIdsChanged)
    Q_PROPERTY(bool hasMultipleSelection READ hasMultipleSelection NOTIFY selectedZoneIdsChanged)
    Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY hasUnsavedChangesChanged)
    Q_PROPERTY(bool saved READ isSaved NOTIFY savedChanged)
    Q_PROPERTY(bool saving READ isSaving NOTIFY savingChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(bool ipcSettled READ isIpcSettled NOTIFY ipcSettledChanged)

    // Snapping settings
    Q_PROPERTY(bool gridSnappingEnabled READ gridSnappingEnabled WRITE setGridSnappingEnabled NOTIFY
                   gridSnappingEnabledChanged)
    Q_PROPERTY(bool edgeSnappingEnabled READ edgeSnappingEnabled WRITE setEdgeSnappingEnabled NOTIFY
                   edgeSnappingEnabledChanged)
    Q_PROPERTY(qreal snapIntervalX READ snapIntervalX WRITE setSnapIntervalX NOTIFY snapIntervalXChanged)
    Q_PROPERTY(qreal snapIntervalY READ snapIntervalY WRITE setSnapIntervalY NOTIFY snapIntervalYChanged)
    Q_PROPERTY(
        bool gridOverlayVisible READ gridOverlayVisible WRITE setGridOverlayVisible NOTIFY gridOverlayVisibleChanged)

    // Keyboard shortcuts
    Q_PROPERTY(QString editorDuplicateShortcut READ editorDuplicateShortcut WRITE setEditorDuplicateShortcut NOTIFY
                   editorDuplicateShortcutChanged)
    Q_PROPERTY(QString editorSplitHorizontalShortcut READ editorSplitHorizontalShortcut WRITE
                   setEditorSplitHorizontalShortcut NOTIFY editorSplitHorizontalShortcutChanged)
    Q_PROPERTY(QString editorSplitVerticalShortcut READ editorSplitVerticalShortcut WRITE setEditorSplitVerticalShortcut
                   NOTIFY editorSplitVerticalShortcutChanged)
    Q_PROPERTY(
        QString editorFillShortcut READ editorFillShortcut WRITE setEditorFillShortcut NOTIFY editorFillShortcutChanged)
    Q_PROPERTY(int snapOverrideModifier READ snapOverrideModifier WRITE setSnapOverrideModifier NOTIFY
                   snapOverrideModifierChanged)

    // Fill on drop settings
    Q_PROPERTY(bool fillOnDropEnabled READ fillOnDropEnabled WRITE setFillOnDropEnabled NOTIFY fillOnDropEnabledChanged)
    Q_PROPERTY(
        int fillOnDropModifier READ fillOnDropModifier WRITE setFillOnDropModifier NOTIFY fillOnDropModifierChanged)

    // Canvas background veil opacity
    Q_PROPERTY(
        qreal backgroundOpacity READ backgroundOpacity WRITE setBackgroundOpacity NOTIFY backgroundOpacityChanged)

    // Grid interval slider bounds
    Q_PROPERTY(qreal snapIntervalMin READ snapIntervalMin CONSTANT)
    Q_PROPERTY(qreal snapIntervalMax READ snapIntervalMax CONSTANT)

    // Screen
    Q_PROPERTY(QString targetScreen READ targetScreen WRITE setTargetScreen NOTIFY targetScreenChanged)
    Q_PROPERTY(bool templatePreviewVertical READ templatePreviewVertical NOTIFY templatePreviewVerticalChanged)
    Q_PROPERTY(QString pendingActionDescription READ pendingActionDescription NOTIFY pendingActionDescriptionChanged)

    // Gap settings sub-model (both names exposed for QML convenience)
    Q_PROPERTY(Mullion::EditorGapsModel* gaps READ gaps CONSTANT)
    Q_PROPERTY(Mullion::EditorGapsModel* gapsModel READ gaps CONSTANT)

    // Overlay display mode override
    Q_PROPERTY(
        int overlayDisplayMode READ overlayDisplayMode WRITE setOverlayDisplayMode NOTIFY overlayDisplayModeChanged)
    Q_PROPERTY(bool hasOverlayDisplayModeOverride READ hasOverlayDisplayModeOverride NOTIFY overlayDisplayModeChanged)
    Q_PROPERTY(int globalOverlayDisplayMode READ globalOverlayDisplayMode NOTIFY globalOverlayDisplayModeChanged)

    // Geometry flags
    Q_PROPERTY(bool useFullScreenGeometry READ useFullScreenGeometry WRITE setUseFullScreenGeometry NOTIFY
                   useFullScreenGeometryChanged)
    Q_PROPERTY(bool fixedGeometryInDevicePixels READ fixedGeometryInDevicePixels WRITE setFixedGeometryInDevicePixels
                   NOTIFY fixedGeometryInDevicePixelsChanged)
    Q_PROPERTY(int aspectRatioClass READ aspectRatioClass WRITE setAspectRatioClass NOTIFY aspectRatioClassChanged)

    // Target screen metrics
    Q_PROPERTY(QSize targetScreenSize READ targetScreenSize NOTIFY targetScreenSizeChanged)
    Q_PROPERTY(int insetLeft READ insetLeft NOTIFY usableAreaInsetsChanged)
    Q_PROPERTY(int insetTop READ insetTop NOTIFY usableAreaInsetsChanged)
    Q_PROPERTY(int insetRight READ insetRight NOTIFY usableAreaInsetsChanged)
    Q_PROPERTY(int insetBottom READ insetBottom NOTIFY usableAreaInsetsChanged)

    // Label font settings (read-only from placement host settings.get)
    Q_PROPERTY(QString labelFontFamily READ labelFontFamily NOTIFY labelFontChanged)
    Q_PROPERTY(qreal labelFontSizeScale READ labelFontSizeScale NOTIFY labelFontChanged)
    Q_PROPERTY(int labelFontWeight READ labelFontWeight NOTIFY labelFontChanged)
    Q_PROPERTY(bool labelFontItalic READ labelFontItalic NOTIFY labelFontChanged)
    Q_PROPERTY(bool labelFontUnderline READ labelFontUnderline NOTIFY labelFontChanged)
    Q_PROPERTY(bool labelFontStrikeout READ labelFontStrikeout NOTIFY labelFontChanged)

    // Zone-overlay border ceilings
    Q_PROPERTY(int zoneBorderWidthMax READ zoneBorderWidthMax CONSTANT)
    Q_PROPERTY(int zoneBorderRadiusMax READ zoneBorderRadiusMax CONSTANT)

    // Visibility filtering allow-lists
    Q_PROPERTY(QStringList allowedScreens READ allowedScreens WRITE setAllowedScreens NOTIFY allowedScreensChanged)
    Q_PROPERTY(QVariantList allowedDesktops READ allowedDesktops WRITE setAllowedDesktops NOTIFY allowedDesktopsChanged)
    Q_PROPERTY(
        QStringList allowedActivities READ allowedActivities WRITE setAllowedActivities NOTIFY allowedActivitiesChanged)

    // Context models from placement IPC
    Q_PROPERTY(QVariantList screenModel READ screenModel NOTIFY availableScreenIdsChanged)
    Q_PROPERTY(QStringList availableScreenIds READ availableScreenIds NOTIFY availableScreenIdsChanged)
    Q_PROPERTY(int virtualDesktopCount READ virtualDesktopCount NOTIFY virtualDesktopCountChanged)
    Q_PROPERTY(QStringList virtualDesktopNames READ virtualDesktopNames NOTIFY virtualDesktopNamesChanged)
    Q_PROPERTY(QVariantList desktopsModel READ desktopsModel NOTIFY desktopsModelChanged)
    Q_PROPERTY(bool hasActivities READ hasActivities NOTIFY hasActivitiesChanged)
    Q_PROPERTY(bool activitiesAvailable READ activitiesAvailable NOTIFY activitiesAvailableChanged)
    Q_PROPERTY(QVariantList availableActivities READ availableActivities NOTIFY availableActivitiesChanged)
    Q_PROPERTY(QVariantList activitiesModel READ availableActivities NOTIFY availableActivitiesChanged)

    // Preview / read-only mode
    Q_PROPERTY(bool previewMode READ previewMode NOTIFY previewModeChanged)
    Q_PROPERTY(bool readOnly READ previewMode NOTIFY previewModeChanged)

    // Editing mode: 0 = ModeLayout, 1 = ModeScrollingTemplate
    Q_PROPERTY(int editorMode READ editorMode NOTIFY editorModeChanged)
    Q_PROPERTY(Mullion::EditorTemplateModel* scrollingTemplate READ scrollingTemplate CONSTANT)
    Q_PROPERTY(Mullion::EditorTemplateModel* templateModel READ scrollingTemplate CONSTANT)

    // Clipboard and undo
    Q_PROPERTY(bool canPaste READ canPaste NOTIFY canPasteChanged)
    Q_PROPERTY(Mullion::UndoController* undoController READ undoController CONSTANT)
    Q_PROPERTY(int maxLayoutNameLength READ maxLayoutNameLength CONSTANT)
    Q_PROPERTY(qreal minZoneSize READ minZoneSize CONSTANT)
    Q_PROPERTY(int minFixedZoneSize READ minFixedZoneSize CONSTANT)

public:
    explicit EditorController(QObject* parent = nullptr);
    /// Connects to @p ipcSocketPath. An empty path leaves the IPC client
    /// disconnected (useful for pure unit tests).
    explicit EditorController(QString ipcSocketPath, QObject* parent = nullptr);
    ~EditorController() override;

    /// Flush any debounced editor-settings patch before process exit.
    ///
    /// PhosphorIpc::IpcClient writes over QLocalSocket on the Qt event loop
    /// and exposes no synchronous flush. Call this while the event loop runs
    /// (for example on editorClosed and QCoreApplication::aboutToQuit).
    /// Then run a brief bounded QCoreApplication::processEvents() pass before
    /// ~EditorController() closes the socket so queued frames transmit first.
    /// Calling this while the controller stays alive tracks in-flight keys and
    /// errors identically to timer-driven flushes.
    void flushEditorSettingsForShutdown();

    [[nodiscard]] bool previewMode() const;
    void setPreviewMode(bool preview);

    static constexpr int ModeLayout = 0;
    static constexpr int ModeScrollingTemplate = 1;

    [[nodiscard]] int editorMode() const
    {
        return m_editorMode;
    }

    [[nodiscard]] EditorTemplateModel* scrollingTemplate() const
    {
        return m_scrollingTemplate;
    }

    // Property getters
    [[nodiscard]] QString layoutId() const;
    [[nodiscard]] QString layoutName() const;
    [[nodiscard]] QVariantList zones() const;
    [[nodiscard]] int zonesVersion() const
    {
        return m_zonesVersion;
    }
    [[nodiscard]] QString selectedZoneId() const;
    [[nodiscard]] QStringList selectedZoneIds() const;
    [[nodiscard]] int selectionCount() const;
    [[nodiscard]] bool hasMultipleSelection() const;
    [[nodiscard]] bool hasUnsavedChanges() const;
    [[nodiscard]] bool isSaved() const;
    [[nodiscard]] bool isSaving() const;
    [[nodiscard]] bool isLoading() const;
    [[nodiscard]] bool isConnected() const;
    [[nodiscard]] bool isIpcSettled() const;
    [[nodiscard]] bool gridSnappingEnabled() const;
    [[nodiscard]] bool edgeSnappingEnabled() const;
    [[nodiscard]] qreal snapIntervalX() const;
    [[nodiscard]] qreal snapIntervalY() const;
    [[nodiscard]] bool gridOverlayVisible() const;
    [[nodiscard]] QString editorDuplicateShortcut() const;
    [[nodiscard]] QString editorSplitHorizontalShortcut() const;
    [[nodiscard]] QString editorSplitVerticalShortcut() const;
    [[nodiscard]] QString editorFillShortcut() const;
    [[nodiscard]] int snapOverrideModifier() const;
    [[nodiscard]] bool fillOnDropEnabled() const;
    [[nodiscard]] int fillOnDropModifier() const;
    [[nodiscard]] qreal backgroundOpacity() const;
    [[nodiscard]] qreal snapIntervalMin() const;
    [[nodiscard]] qreal snapIntervalMax() const;
    [[nodiscard]] QString targetScreen() const;
    [[nodiscard]] bool templatePreviewVertical() const;
    [[nodiscard]] QString pendingActionDescription() const;
    [[nodiscard]] EditorGapsModel* gaps() const
    {
        return m_gaps;
    }
    [[nodiscard]] int overlayDisplayMode() const;
    [[nodiscard]] bool hasOverlayDisplayModeOverride() const;
    [[nodiscard]] int globalOverlayDisplayMode() const;
    [[nodiscard]] bool useFullScreenGeometry() const;
    [[nodiscard]] bool fixedGeometryInDevicePixels() const;
    [[nodiscard]] int aspectRatioClass() const;
    [[nodiscard]] QSize targetScreenSize() const;
    [[nodiscard]] int insetLeft() const;
    [[nodiscard]] int insetTop() const;
    [[nodiscard]] int insetRight() const;
    [[nodiscard]] int insetBottom() const;
    void refreshUsableAreaInsets();
    [[nodiscard]] bool canPaste() const;
    [[nodiscard]] UndoController* undoController() const;
    [[nodiscard]] static constexpr int maxLayoutNameLength()
    {
        return MaxLayoutNameLength;
    }

    [[nodiscard]] static constexpr qreal minZoneSize()
    {
        return EditorConstants::MinZoneSize;
    }

    [[nodiscard]] static constexpr int minFixedZoneSize()
    {
        return EditorConstants::MinFixedZoneSize;
    }

    // Label font getters
    [[nodiscard]] QString labelFontFamily() const
    {
        return m_labelFontFamily;
    }
    [[nodiscard]] qreal labelFontSizeScale() const
    {
        return m_labelFontSizeScale;
    }
    [[nodiscard]] int labelFontWeight() const
    {
        return m_labelFontWeight;
    }
    [[nodiscard]] static int zoneBorderWidthMax();
    [[nodiscard]] static int zoneBorderRadiusMax();
    [[nodiscard]] static bool isValidEditorShortcut(const QString& value);
    [[nodiscard]] static bool isValidEditorModifierMask(int value);
    [[nodiscard]] bool labelFontItalic() const
    {
        return m_labelFontItalic;
    }
    [[nodiscard]] bool labelFontUnderline() const
    {
        return m_labelFontUnderline;
    }
    [[nodiscard]] bool labelFontStrikeout() const
    {
        return m_labelFontStrikeout;
    }

    // Visibility and context getters
    [[nodiscard]] QStringList allowedScreens() const
    {
        return m_allowedScreens;
    }
    [[nodiscard]] QVariantList allowedDesktops() const;
    [[nodiscard]] QStringList allowedActivities() const
    {
        return m_allowedActivities;
    }
    [[nodiscard]] QStringList availableScreenIds() const
    {
        return m_availableScreenIds;
    }
    [[nodiscard]] QVariantList screenModel() const;
    [[nodiscard]] int virtualDesktopCount() const
    {
        return m_virtualDesktopCount;
    }
    [[nodiscard]] QStringList virtualDesktopNames() const
    {
        return m_virtualDesktopNames;
    }
    [[nodiscard]] QVariantList desktopsModel() const
    {
        return m_desktopsModel;
    }
    [[nodiscard]] bool hasActivities() const
    {
        return m_hasActivities;
    }
    [[nodiscard]] bool activitiesAvailable() const
    {
        return m_activitiesAvailable;
    }
    [[nodiscard]] QVariantList availableActivities() const
    {
        return m_availableActivities;
    }

    // Visibility setters
    void setAllowedScreens(const QStringList& screens);
    void setAllowedDesktops(const QVariantList& desktops);
    void setAllowedActivities(const QStringList& activities);

    // Property setters
    void setLayoutName(const QString& name);
    void setLayoutNameDirect(const QString& name);
    void setSelectedZoneId(const QString& zoneId);
    Q_INVOKABLE void setSelectedZoneIds(const QStringList& zoneIds);
    void setSelectedZoneIdsDirect(const QStringList& zoneIds);
    void setGridSnappingEnabled(bool enabled);
    void setEdgeSnappingEnabled(bool enabled);
    void setSnapIntervalX(qreal interval);
    void setSnapIntervalY(qreal interval);
    void setGridOverlayVisible(bool visible);
    void setEditorDuplicateShortcut(const QString& shortcut);
    void setEditorSplitHorizontalShortcut(const QString& shortcut);
    void setEditorSplitVerticalShortcut(const QString& shortcut);
    void setEditorFillShortcut(const QString& shortcut);
    void setSnapOverrideModifier(int modifier);
    void setFillOnDropEnabled(bool enabled);
    void setFillOnDropModifier(int modifier);
    void setBackgroundOpacity(qreal opacity);

    void setTargetScreen(const QString& screenName);
    Q_INVOKABLE void confirmPendingTargetScreen();
    Q_INVOKABLE void cancelPendingTargetScreen();

    void requestLaunch(const QString& screenId, const QString& layoutId, bool createNew, bool preview,
                       const QString& templateId = QString(), bool newTemplate = false);
    Q_INVOKABLE void confirmPendingLaunch();
    Q_INVOKABLE void cancelPendingLaunch();

    Q_INVOKABLE void showFullScreenOnTargetScreen(QWindow* window);

    [[nodiscard]] bool hasPendingWindowRemap() const
    {
        return m_pendingWindowRemap;
    }

    void setPendingActivationToken(const QString& token)
    {
        m_pendingActivationToken = token;
    }

    void setTargetScreenDirect(const QString& screenName);
    Q_INVOKABLE void clearOverlayDisplayModeOverride();

    void refreshGlobalGapOverlaySettings();
    void refreshEditorSettings();
    void refreshLabelFontSettings();
    void setOverlayDisplayMode(int mode);
    void setUseFullScreenGeometry(bool enabled);
    void setFixedGeometryInDevicePixels(bool enabled);
    void setAspectRatioClass(int cls);

    // Direct setters for undo/redo
    void setOverlayDisplayModeDirect(int mode);
    void setUseFullScreenGeometryDirect(bool enabled);
    void setFixedGeometryInDevicePixelsDirect(bool enabled);
    void setAspectRatioClassDirect(int cls);

    void setAllowedScreensDirect(const QStringList& screens);
    void setAllowedDesktopsDirect(const QList<int>& desktops);
    void setAllowedActivitiesDirect(const QStringList& activities);

public Q_SLOTS:
    void createNewLayout();
    void loadLayout(const QString& layoutId);

    void loadScrollingTemplate(const QString& templateId);
    void createNewScrollingTemplate();

    void saveLayout();
    void saveAndClose();
    void saveAndConfirmPendingTargetScreen();
    void saveAndConfirmPendingLaunch();
    void discardChanges();

    // Zone CRUD
    QString addZone(qreal x, qreal y, qreal width, qreal height);
    void updateZoneGeometry(const QString& zoneId, qreal x, qreal y, qreal width, qreal height,
                            bool skipSnapping = false);
    void updateZoneName(const QString& zoneId, const QString& name);
    void updateZoneNumber(const QString& zoneId, int number);
    void updateZoneColor(const QString& zoneId, const QString& colorType, const QString& color);
    Q_INVOKABLE void updateZoneAppearance(const QString& zoneId, const QString& propertyName, const QVariant& value);
    void deleteZone(const QString& zoneId);
    QString duplicateZone(const QString& zoneId);

    Q_INVOKABLE QString splitZone(const QString& zoneId, bool horizontal);
    [[nodiscard]] int zoneIndexById(const QString& zoneId) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap getZoneById(const QString& zoneId) const;

    // Divider resizing
    Q_INVOKABLE QVariantList getZonesSharingEdge(const QString& zoneId, qreal edgeX, qreal edgeY,
                                                 qreal threshold = 0.01);
    Q_INVOKABLE void resizeZonesAtDivider(const QString& zoneId1, const QString& zoneId2, qreal newDividerX,
                                          qreal newDividerY, bool isVertical);

    // Auto-fill
    Q_INVOKABLE QVariantMap findAdjacentZones(const QString& zoneId);
    Q_INVOKABLE bool expandToFillSpace(const QString& zoneId, qreal mouseX = -1, qreal mouseY = -1);
    Q_INVOKABLE QVariantMap calculateFillRegion(const QString& zoneId, qreal mouseX, qreal mouseY);
    Q_INVOKABLE void deleteZoneWithFill(const QString& zoneId, bool autoFill = true);

    // Z-order
    Q_INVOKABLE void bringToFront(const QString& zoneId);
    Q_INVOKABLE void sendToBack(const QString& zoneId);
    Q_INVOKABLE void bringForward(const QString& zoneId);
    Q_INVOKABLE void sendBackward(const QString& zoneId);

    // Templates
    void applyTemplate(const QString& templateType, int columns = 2, int rows = 2);
    void clearAllZones();

    // Snapping
    QVariantMap snapGeometry(qreal x, qreal y, qreal width, qreal height, const QString& excludeZoneId = QString());
    Q_INVOKABLE QVariantMap snapGeometrySelective(qreal x, qreal y, qreal width, qreal height,
                                                  const QString& excludeZoneId, bool snapLeft, bool snapRight,
                                                  bool snapTop, bool snapBottom);

    // Keyboard navigation
    Q_INVOKABLE QString selectNextZone();
    Q_INVOKABLE QString selectPreviousZone();
    Q_INVOKABLE bool moveSelectedZone(int direction, qreal step = 0.01);
    Q_INVOKABLE bool resizeSelectedZone(int direction, qreal step = 0.01);

    // Multi-selection
    Q_INVOKABLE void addToSelection(const QString& zoneId);
    Q_INVOKABLE void removeFromSelection(const QString& zoneId);
    Q_INVOKABLE void toggleSelection(const QString& zoneId);
    Q_INVOKABLE void selectRange(const QString& fromId, const QString& toId);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    [[nodiscard]] Q_INVOKABLE bool isSelected(const QString& zoneId) const;
    [[nodiscard]] Q_INVOKABLE bool allSelectedUseCustomColors() const;
    Q_INVOKABLE QStringList selectZonesInRect(qreal x, qreal y, qreal width, qreal height, bool additive);

    // Batch multi-selection operations
    Q_INVOKABLE void deleteSelectedZones();
    Q_INVOKABLE QStringList duplicateSelectedZones();
    Q_INVOKABLE bool moveSelectedZones(int direction, qreal step = 0.01);
    Q_INVOKABLE bool resizeSelectedZones(int direction, qreal step = 0.01);

    // Multi-zone drag
    Q_INVOKABLE void startMultiZoneDrag(const QString& primaryZoneId, qreal startX, qreal startY);
    Q_INVOKABLE void updateMultiZoneDrag(const QString& primaryZoneId, qreal newX, qreal newY);
    Q_INVOKABLE void endMultiZoneDrag(bool commit);
    [[nodiscard]] Q_INVOKABLE bool isMultiZoneDragActive() const;

    // Batch appearance
    Q_INVOKABLE void updateSelectedZonesAppearance(const QString& propertyName, const QVariant& value);
    Q_INVOKABLE void updateSelectedZonesColor(const QString& colorType, const QString& color);

    // Per-zone geometry mode
    Q_INVOKABLE void toggleZoneGeometryMode(const QString& zoneId);
    Q_INVOKABLE void updateZoneFixedGeometry(const QString& zoneId, qreal x, qreal y, qreal w, qreal h);
    void applyZoneGeometryMode(const QString& zoneId, int mode, const QRectF& relativeGeo, const QRectF& fixedGeo);

    // Validation
    Q_INVOKABLE QString validateZoneName(const QString& zoneId, const QString& name);
    Q_INVOKABLE QString validateZoneNumber(const QString& zoneId, int number);

    // Theme default colors
    Q_INVOKABLE void setDefaultZoneColors(const QString& highlightColor, const QString& inactiveColor,
                                          const QString& borderColor);

    // Visibility toggles
    Q_INVOKABLE void toggleScreenAllowed(const QString& screenName);
    [[nodiscard]] Q_INVOKABLE QString screenDisplayName(const QString& screenIdOrName) const;
    Q_INVOKABLE void toggleDesktopAllowed(int desktop);
    Q_INVOKABLE void toggleActivityAllowed(const QString& activityId);

    // Import/Export
    Q_INVOKABLE void importLayout(const QString& filePath);
    Q_INVOKABLE void exportLayout(const QString& filePath);

    // Clipboard
    Q_INVOKABLE void copyZones(const QStringList& zoneIds);
    Q_INVOKABLE void cutZones(const QStringList& zoneIds);
    Q_INVOKABLE QStringList pasteZones(bool withOffset = false);

Q_SIGNALS:
    void layoutIdChanged();
    void layoutNameChanged();
    void zonesChanged();
    void selectedZoneIdChanged();
    void selectedZoneIdsChanged();
    void hasUnsavedChangesChanged();
    void savedChanged();
    void savingChanged();
    void loadingChanged();
    void connectedChanged();
    void ipcSettledChanged();
    void gridSnappingEnabledChanged();
    void edgeSnappingEnabledChanged();
    void snapIntervalXChanged();
    void snapIntervalYChanged();
    void gridOverlayVisibleChanged();
    void editorDuplicateShortcutChanged();
    void editorSplitHorizontalShortcutChanged();
    void editorSplitVerticalShortcutChanged();
    void editorFillShortcutChanged();
    void snapOverrideModifierChanged();
    void fillOnDropEnabledChanged();
    void fillOnDropModifierChanged();
    void backgroundOpacityChanged();
    void targetScreenChanged();
    void templatePreviewVerticalChanged();
    void pendingActionDescriptionChanged();
    void labelFontChanged();

    void targetScreenChangeRequiresConfirmation(const QString& screenName);
    void pendingTargetScreenDropped();
    void launchRequestRequiresConfirmation();

    void usableAreaInsetsChanged();
    void overlayDisplayModeChanged();
    void globalOverlayDisplayModeChanged();
    void useFullScreenGeometryChanged();
    void fixedGeometryInDevicePixelsChanged();
    void aspectRatioClassChanged();
    void targetScreenSizeChanged();

    void allowedScreensChanged();
    void allowedDesktopsChanged();
    void allowedActivitiesChanged();
    void availableScreenIdsChanged();
    void virtualDesktopCountChanged();
    void virtualDesktopNamesChanged();
    void desktopsModelChanged();
    void hasActivitiesChanged();
    void activitiesAvailableChanged();
    void availableActivitiesChanged();

    void zoneGeometryChanged(const QString& zoneId);
    void zoneNameChanged(const QString& zoneId);
    void zoneNumberChanged(const QString& zoneId);
    void zoneColorChanged(const QString& zoneId);
    void zoneAdded(const QString& zoneId);
    void zoneRemoved(const QString& zoneId);

    void layoutSaved();
    void layoutExported();
    void layoutExportFailed(const QString& error);
    void layoutLoadFailed(const QString& error);
    void layoutSaveFailed(const QString& error);
    void serviceErrorOccurred(const QString& error);
    void editorClosed();

    void zoneNameValidationError(const QString& zoneId, const QString& error);
    void zoneNumberValidationError(const QString& zoneId, const QString& error);

    void previewModeChanged();
    void editorModeChanged();

    void canPasteChanged();
    void clipboardOperationFailed(const QString& error);

private Q_SLOTS:
    void onIpcReady();
    void onIpcDisconnected(const QString& reason);
    void onIpcEvent(const QString& target, const QString& signalName, const QJsonArray& args);
    void onDaemonDesktopIdsChanged(const QStringList& ids);
    void onDaemonDesktopNamesChanged(const QStringList& names);

private:
    enum class PostSaveAction {
        None,
        Close,
        ConfirmTargetScreen,
        ConfirmLaunch,
    };

    void flushPendingStartupTasks();
    void runWhenIpcSettled(std::function<void()> task);
    void setSaving(bool saving);
    void setLoading(bool loading);
    void notifySavedIfChanged();
    void notifyPendingActionChanged();
    void cancelInFlightSave();
    void startSave(PostSaveAction action);
    void finishSave(bool success);

    void syncPlacementStatus();
    void syncDaemonDesktops();
    void syncDaemonActivities();
    void refreshScreensFromIpc();
    void applyCachedScreenGeometryForTarget();
    void applyGlobalGapOverlayValues(const QVariantMap& values);
    void applyLabelFontValues(const QVariantMap& values);
    void applyEditorSettingValues(const QVariantMap& values);
    void queueEditorSettingSave(QLatin1StringView key);
    void flushEditorSettings();
    [[nodiscard]] QJsonObject buildEditorSettingsPatch(const QSet<QString>& keys) const;

    bool applyLoadedLayoutJson(const QString& jsonLayout, const QString& layoutId);
    void loadLayoutInternal(const QString& layoutId, std::function<void(bool)> onComplete);
    void loadScrollingTemplateInternal(const QString& templateId, std::function<void(bool)> onComplete);

    void markUnsaved();
    void cacheVirtualScreenGeometry(const QString& screenName);
    void ensureTargetScreenScale();
    [[nodiscard]] QSize targetFullLogicalScreenSize() const;
    [[nodiscard]] QSize targetLogicalScreenSize() const;
    [[nodiscard]] QJsonObject currentLayoutJson() const;
    void republishTargetScreenSize(const QSize& previous);
    void refreshTargetScreenGeometry();
    void applyTargetScreen(const QString& screenName, bool forceLayoutMode = false);
    void refreshUsableAreaInsetsInternal(bool republishSync);
    void applyUsableAreaInsets(const QRect& fullGeom, const QRect& availGeom, const QString& requestedScreen,
                               bool republishSize = true);
    void setInsets(int left, int top, int right, int bottom, bool republishSize = true);
    void dropPendingTargetScreen();
    void importLayoutNow(const QString& filePath);
    void seedCustomColors(const QStringList& zoneIds);
    void refreshAvailableScreens();

    enum class ZOrderOp {
        BringToFront,
        SendToBack,
        BringForward,
        SendBackward
    };

    void changeZOrderImpl(const QString& zoneId, ZOrderOp op, const QString& actionName);
    [[nodiscard]] bool servicesReady(const char* operation) const;
    void syncSelectionSignals();
    void onClipboardChanged();

    [[nodiscard]] bool resolveTemplatePreviewVertical() const;
    void refreshTemplatePreviewVertical();

    struct PendingLaunch
    {
        QString screenId;
        QString layoutId;
        bool createNew = false;
        bool preview = false;
        QString templateId;
        bool newTemplate = false;
        QString importPath;
    };

    void applyLaunch(const PendingLaunch& launch);
    void beginTemplateSession(const QString& id, const QString& name, bool isNew, const QVariantMap& state,
                              bool isSystem);
    void setEditorModeInternal(int mode);
    void saveScrollingTemplateNow(quint64 saveGen, quint64 editRevision);

    // Layout state
    QString m_layoutId;
    QString m_layoutName;
    int m_zonesVersion = 0;
    QString m_selectedZoneId;
    QStringList m_selectedZoneIds;
    bool m_hasUnsavedChanges = false;
    bool m_isNewLayout = false;
    bool m_lastSaved = true;
    bool m_previewMode = false;
    int m_editorMode = ModeLayout;

    // Owned child services
    EditorIpcClient* m_ipcClient = nullptr;
    ILayoutService* m_layoutService = nullptr;
    ZoneManager* m_zoneManager = nullptr;
    SnappingService* m_snappingService = nullptr;
    TemplateService* m_templateService = nullptr;
    UndoController* m_undoController = nullptr;
    EditorGapsModel* m_gaps = nullptr;
    EditorTemplateModel* m_scrollingTemplate = nullptr;

    // Debounced editor settings write over settings.set
    QTimer m_editorSettingsSaveTimer;
    static constexpr int EditorSettingsSaveDebounceMs = 250;
    static constexpr int MaxEditorSettingsWriteRetries = 5;
    QSet<QString> m_pendingEditorSettingKeys;
    QHash<QString, int> m_inFlightEditorSettingCounts;
    int m_editorSettingsRetryCount = 0;
    quint64 m_editorSettingsRequestGen = 0;
    quint64 m_labelFontRequestGen = 0;

    bool m_gridOverlayVisible = true;
    QString m_editorDuplicateShortcut{EditorSettingDefaults::DuplicateShortcut};
    QString m_editorSplitHorizontalShortcut{EditorSettingDefaults::SplitHorizontalShortcut};
    QString m_editorSplitVerticalShortcut{EditorSettingDefaults::SplitVerticalShortcut};
    QString m_editorFillShortcut{EditorSettingDefaults::FillShortcut};
    int m_snapOverrideModifier = EditorSettingDefaults::SnapOverrideModifier;
    bool m_fillOnDropEnabled = EditorSettingDefaults::FillOnDropEnabled;
    int m_fillOnDropModifier = EditorSettingDefaults::FillOnDropModifier;
    qreal m_backgroundOpacity = EditorSettingDefaults::BackgroundOpacity;

    // Screen and preview state
    QString m_targetScreen;
    bool m_templatePreviewVertical = false;
    std::optional<PendingLaunch> m_pendingLaunch;
    std::optional<QString> m_pendingTargetScreen;
    bool m_pendingTargetEditsLayout = false;
    QString m_lastPendingActionDescription;

    QSize m_virtualScreenSize;
    qreal m_targetScreenScale = 0.0;
    QSize m_targetScreenPixelSize;
    QRect m_virtualScreenRect;
    int m_insetLeft = 0;
    int m_insetTop = 0;
    int m_insetRight = 0;
    int m_insetBottom = 0;

    quint64 m_insetsRequestGeneration = 0;
    quint64 m_screensRequestGen = 0;
    quint64 m_desktopsRequestGen = 0;
    quint64 m_activitiesRequestGen = 0;
    quint64 m_statusRequestGen = 0;
    quint64 m_gapSettingsRequestGen = 0;
    quint64 m_loadGen = 0;
    quint64 m_launchCheckGen = 0;
    quint64 m_saveGen = 0;
    quint64 m_editRevision = 0;
    quint64 m_exportGen = 0;

    bool m_saving = false;
    bool m_loading = false;
    PostSaveAction m_postSaveAction = PostSaveAction::None;
    std::optional<QString> m_saveTargetScreen;
    bool m_saveTargetEditsLayout = false;
    std::optional<PendingLaunch> m_savePendingLaunch;
    std::vector<std::function<void()>> m_pendingStartupTasks;

    struct CachedScreenPart
    {
        QString screen;
        int index = 0;
        QString name;
        QRect geometry;
        QRect availableGeometry;
        QSize pixelSize;
        QString stripAxis;
    };
    struct CachedScreen
    {
        QString screen;
        QString output;
        QRect geometry;
        QRect availableGeometry;
        bool primary = false;
        QSize pixelSize;
        QString stripAxis;
        QList<CachedScreenPart> parts;
    };
    QList<CachedScreen> m_cachedScreens;

    quint64 m_windowPlanGeneration = 0;
    bool m_pendingWindowRemap = false;
    QString m_pendingActivationToken;
    QVariantList m_screenModel;

    // Theme default colors
    QString m_defaultHighlightColor;
    QString m_defaultInactiveColor;
    QString m_defaultBorderColor;

    // Per-layout flags
    int m_overlayDisplayMode = -1;
    bool m_useFullScreenGeometry = false;
    bool m_fixedGeometryInDevicePixels = false;
    int m_aspectRatioClass = 0;
    int m_cachedGlobalOverlayDisplayMode = GapDefaults::OverlayDisplayMode;

    // Clipboard
    bool m_canPaste = false;

    // Visibility and context state
    QStringList m_allowedScreens;
    QList<int> m_allowedDesktopsInt;
    QStringList m_allowedActivities;
    QStringList m_availableScreenIds;
    int m_virtualDesktopCount = 1;
    QStringList m_virtualDesktopNames;
    QStringList m_virtualDesktopIds;
    QVariantList m_desktopsModel;
    bool m_hasActivities = false;
    bool m_activitiesAvailable = false;
    QVariantList m_availableActivities;

    // Label font settings
    QString m_labelFontFamily;
    qreal m_labelFontSizeScale = EditorSettingDefaults::LabelFontSizeScale;
    int m_labelFontWeight = EditorSettingDefaults::LabelFontWeight;
    bool m_labelFontItalic = false;
    bool m_labelFontUnderline = false;
    bool m_labelFontStrikeout = false;

    // Multi-zone drag state
    bool m_multiZoneDragActive = false;
    QString m_dragPrimaryZoneId;
    qreal m_dragStartX = 0.0;
    qreal m_dragStartY = 0.0;
    QMap<QString, QPointF> m_dragInitialPositions;
};

} // namespace Mullion
