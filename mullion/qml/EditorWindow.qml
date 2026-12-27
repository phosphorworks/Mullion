// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Mullion layout and scrolling-template editor window, built 100% with Phosphor.Design + Phosphor.Style
// matching design-language 08-Editor (01-Layout, 02-Panels, 03-States, 04-Template).
ApplicationWindow {
    id: root

    property var editorController: null
    property size initialWindowSize: Qt.size(0, 0)
    property string initialScheme: ""
    property bool shotMode: false

    property string openPanel: ""
    property bool inspectorOpen: false
    property string inspectorTab: "zone"
    property bool barHidden: false
    property string confirmReason: "" // "", "close", "screen", "launch"
    property string toastActionKind: ""

    readonly property bool editable: editorController ? !editorController.previewMode : true
    readonly property bool isTemplate: editorController ? editorController.editorMode === 1 : false
    readonly property var undoController: editorController ? editorController.undoController : null
    readonly property var templateModel: editorController ? editorController.scrollingTemplate : null
    readonly property int selectionCount: editorController ? editorController.selectionCount : 0
    readonly property string selectedZoneId: editorController ? editorController.selectedZoneId : ""
    readonly property bool dirty: editorController ? editorController.hasUnsavedChanges : false
    readonly property bool canSave: editorController !== null && editable && dirty && editorController.layoutName.trim() !== "" && !editorController.saving
    readonly property bool disconnected: editorController !== null && editorController.ipcSettled && !editorController.connected
    readonly property bool _applyInsets: !root.shotMode && editorController !== null && !editorController.useFullScreenGeometry
    readonly property int _insetLeft: _applyInsets ? editorController.insetLeft : 0
    readonly property int _insetTop: _applyInsets ? editorController.insetTop : 0
    readonly property int _insetRight: _applyInsets ? editorController.insetRight : 0
    readonly property int _insetBottom: _applyInsets ? editorController.insetBottom : 0
    readonly property rect _selectionBoxInWindow: Qt.rect(zoneCanvas.x + zoneCanvas.selectionBox.x, zoneCanvas.y + zoneCanvas.selectionBox.y, zoneCanvas.selectionBox.width, zoneCanvas.selectionBox.height)
    readonly property string screenLabel: {
        if (!editorController)
            return "";
        const list = editorController.screenModel;
        const target = editorController.targetScreen;
        if (target && target !== "")
            return editorController.screenDisplayName(target);
        if (list && list.length > 0)
            return list[0].displayName || list[0].name || "";
        return "";
    }

    objectName: "editorWindow"
    title: Qt.application.displayName || qsTr("Mullion")
    width: initialWindowSize.width > 0 ? initialWindowSize.width : 1180
    height: initialWindowSize.height > 0 ? initialWindowSize.height : 664
    visible: false
    flags: Qt.FramelessWindowHint | Qt.WindowFullScreenButtonHint
    color: shotMode ? Theme.desktop : "transparent"

    function syncDefaultZoneColors() {
        if (!editorController)
            return;
        editorController.setDefaultZoneColors(EditorGeometry.colorToHexArgb(Theme.tint(Theme.accent, 0.3)), EditorGeometry.colorToHexArgb(Theme.tint(Theme.surface, 0.45)), EditorGeometry.colorToHexArgb(Theme.tint(Theme.text, 0.28)));
    }

    function togglePanel(id: string) {
        openPanel = openPanel === id ? "" : id;
    }

    function showToast(message: string, actionLabel: string, actionKind: string) {
        toast.actionText = actionLabel || "";
        toastActionKind = actionKind || "";
        toast.show(message);
    }

    function requestClose() {
        if (!editorController) {
            close();
            return;
        }
        if (editorController.saving)
            return;
        if (editorController.hasUnsavedChanges && editable) {
            openPanel = "";
            confirmReason = "close";
        } else {
            editorController.discardChanges();
        }
    }

    function urlToLocalPath(fileUrl): string {
        if (!fileUrl)
            return "";
        let str = String(fileUrl);
        if (str.startsWith("file://"))
            str = decodeURIComponent(str.slice(7));
        return str;
    }

    function performZoneTool(id: string) {
        if (!editorController || !editable)
            return;
        if (id === "properties") {
            inspectorOpen = !inspectorOpen;
        } else if (id === "delete") {
            editorController.deleteSelectedZones();
            inspectorOpen = false;
        } else if (id === "splitRight" && selectedZoneId !== "") {
            editorController.splitZone(selectedZoneId, false);
        } else if (id === "splitDown" && selectedZoneId !== "") {
            editorController.splitZone(selectedZoneId, true);
        } else if (id === "fill" && selectedZoneId !== "") {
            editorController.expandToFillSpace(selectedZoneId);
        } else if (id === "duplicate") {
            editorController.duplicateSelectedZones();
        }
    }

    Component.onCompleted: {
        if (initialScheme === "dark" || initialScheme === "light") {
            if (Theme.followDesktop || Theme.scheme !== initialScheme) {
                Theme.followDesktop = false;
                Theme.scheme = initialScheme;
            }
        } else if (initialScheme === "auto" || initialScheme === "") {
            if (Theme.scheme !== "system")
                Theme.scheme = "system";
        }
        syncDefaultZoneColors();
    }

    onClosing: closeEvent => {
        if (shotMode || !editorController || !editable)
            return;
        if (editorController.saving) {
            closeEvent.accepted = false;
            return;
        }
        if (editorController.hasUnsavedChanges && confirmReason !== "discarding") {
            closeEvent.accepted = false;
            openPanel = "";
            confirmReason = "close";
        }
    }

    onSelectionCountChanged: {
        if (selectionCount === 0)
            inspectorOpen = false;
    }

    onIsTemplateChanged: {
        contextMenu.close();
        inspectorOpen = false;
        if (isTemplate && (openPanel === "screens" || openPanel === "templates" || openPanel === "snap" || openPanel === "show"))
            openPanel = "";
    }

    onEditableChanged: {
        if (!editable) {
            contextMenu.close();
            inspectorOpen = false;
            if (openPanel === "templates" || openPanel === "snap")
                openPanel = "";
        }
    }

    Connections {
        target: Theme

        function onDarkChanged() {
            root.syncDefaultZoneColors();
        }
        function onAccentChanged() {
            root.syncDefaultZoneColors();
        }
        function onSurfaceChanged() {
            root.syncDefaultZoneColors();
        }
    }

    Connections {
        target: root.editorController
        enabled: root.editorController !== null

        function onLayoutSaved() {
            root.showToast(root.isTemplate ? qsTr("Template saved") : qsTr("Layout saved"), "", "");
        }
        function onLayoutExported() {
            root.showToast(qsTr("Layout exported"), "", "");
        }
        function onLayoutSaveFailed(error) {
            const msg = root.isTemplate ? qsTr("The template is not saved: %1").arg(error) : qsTr("The layout is not saved: %1").arg(error);
            root.showToast(msg, qsTr("Save again"), "retrySave");
        }
        function onLayoutLoadFailed(error) {
            root.showToast(error, "", "");
        }
        function onLayoutExportFailed(error) {
            root.showToast(error, "", "");
        }
        function onServiceErrorOccurred(error) {
            root.showToast(error, "", "");
        }
        function onClipboardOperationFailed(error) {
            root.showToast(error, "", "");
        }
        function onTargetScreenChangeRequiresConfirmation(screenName) {
            root.openPanel = "";
            root.confirmReason = "screen";
        }
        function onPendingTargetScreenDropped() {
            if (root.confirmReason === "screen")
                root.confirmReason = "";
        }
        function onLaunchRequestRequiresConfirmation() {
            root.openPanel = "";
            root.confirmReason = "launch";
        }
        function onEditorClosed() {
            root.confirmReason = "discarding";
            root.close();
        }
    }

    // Background veil over the desktop.
    Rectangle {
        id: backdrop

        objectName: "editorBackdrop"
        anchors.fill: parent
        color: root.shotMode ? Theme.desktop : Theme.tint(Theme.desktop, root.editorController ? root.editorController.backgroundOpacity : 0.7)
    }

    // Focusable canvas surface hosting either ZoneCanvas or StripCanvas.
    Item {
        id: canvasHost

        objectName: "canvasHost"
        anchors.fill: parent
        focus: true

        Keys.onPressed: event => {
            if (root.confirmReason !== "" || contextMenu.shown)
                return;
            if (root.isTemplate) {
                if (stripCanvasLoader.item)
                    stripCanvasLoader.item.handleKeyPress(event);
            } else {
                keyboardNav.handleKeyPress(event);
            }
        }

        ZoneCanvas {
            id: zoneCanvas

            objectName: "zoneCanvas"
            anchors.fill: parent
            anchors.leftMargin: root._insetLeft
            anchors.topMargin: root._insetTop
            anchors.rightMargin: root._insetRight
            anchors.bottomMargin: root._insetBottom
            visible: !root.isTemplate
            editorController: root.editorController
            editable: root.editable
            onCanvasInteracted: {
                root.openPanel = "";
                canvasHost.forceActiveFocus();
            }
            onContextMenuRequested: (zoneId, canvasPos) => {
                root.openPanel = "";
                contextMenu.openForZone(zoneId, zoneCanvas.x + canvasPos.x, zoneCanvas.y + canvasPos.y);
            }
        }

        Loader {
            id: stripCanvasLoader

            objectName: "stripCanvasLoader"
            anchors.fill: parent
            active: root.isTemplate

            sourceComponent: StripCanvas {
                editorController: root.editorController
                editable: root.editable
                onCanvasInteracted: {
                    root.openPanel = "";
                    canvasHost.forceActiveFocus();
                }
            }
        }
    }

    // Floating selection tools pill bar (layout mode).
    Loader {
        id: toolsLoader

        readonly property rect box: root._selectionBoxInWindow

        objectName: "zoneToolsLoader"
        z: 40
        active: root.editable && !root.isTemplate && root.selectionCount > 0 && zoneCanvas.readout === "" && !contextMenu.shown
        x: Math.round(EditorGeometry.clamp(box.x + (box.width - width) / 2, Metrics.space8, Math.max(Metrics.space8, root.width - width - Metrics.space8)))
        y: Math.round(EditorGeometry.clamp(box.y + box.height - height - Metrics.space12, Metrics.space8, Math.max(Metrics.space8, root.height - height - Metrics.space8)))

        sourceComponent: ZoneTools {
            objectName: "zoneTools"
            count: root.selectionCount
            current: root.inspectorOpen ? "properties" : ""
            tools: root.selectionCount > 1 ? [
                {
                    "id": "properties",
                    "icon": "palette",
                    "text": qsTr("Colors of the selected zones")
                },
                {
                    "id": "delete",
                    "icon": "trash",
                    "text": qsTr("Delete the selected zones")
                }
            ] : [
                {
                    "id": "splitRight",
                    "icon": "splitRight",
                    "text": qsTr("Split into a left and a right zone")
                },
                {
                    "id": "splitDown",
                    "icon": "splitDown",
                    "text": qsTr("Split into a top and a bottom zone")
                },
                {
                    "id": "fill",
                    "icon": "expand",
                    "text": qsTr("Fill free space")
                },
                {
                    "id": "duplicate",
                    "icon": "copy",
                    "text": qsTr("Duplicate zone")
                },
                {
                    "line": true
                },
                {
                    "id": "properties",
                    "icon": "tune",
                    "text": qsTr("Properties of the zone")
                },
                {
                    "id": "delete",
                    "icon": "trash",
                    "text": qsTr("Delete the zone")
                }
            ]
            onPicked: id => root.performZoneTool(id)
        }
    }

    // Floating ZoneInspector card beside the selected zone (or above ZoneTools when tight).
    Loader {
        id: inspectorLoader

        readonly property rect box: root._selectionBoxInWindow
        readonly property real after: root.width - box.x - box.width
        readonly property real before: box.x
        readonly property bool beside: Math.max(after, before) >= width + 2 * Metrics.space8
        readonly property real least: root.barHidden ? Metrics.space20 : (shellBody.bar.y + shellBody.bar.height + Metrics.space8)

        objectName: "zoneInspectorLoader"
        z: 45
        active: toolsLoader.active && root.inspectorOpen
        x: Math.round(!beside ? EditorGeometry.clamp(toolsLoader.x + (toolsLoader.width - width) / 2, Metrics.space8, Math.max(Metrics.space8, root.width - width - Metrics.space8)) : (after >= before ? box.x + box.width + Metrics.space8 : box.x - width - Metrics.space8))
        y: Math.round(EditorGeometry.clamp(beside ? (box.y + box.height - height) : (toolsLoader.y - height - Metrics.space8), least, Math.max(least, root.height - height - Metrics.space8)))

        sourceComponent: ZoneInspector {
            editorController: root.editorController
            tab: root.inspectorTab
            pickerLeft: inspectorLoader.x + inspectorLoader.width + 290 > root.width
            windowHeight: root.height
            cardY: inspectorLoader.y
            minTopY: inspectorLoader.least
            onTabChanged: root.inspectorTab = tab
        }
    }

    // Non-blocking disconnected notice (shown only after initial IPC settles offline).
    InlineMessage {
        objectName: "disconnectedBanner"
        z: 55
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.barHidden ? Metrics.space20 : (Metrics.barHeight + Metrics.space20)
        width: Math.min(540, root.width - 2 * Metrics.space20)
        visible: root.disconnected
        kind: "warning"
        text: qsTr("The placement host is not running. Changes cannot be saved until it reconnects.")
    }

    // Top ShellBody bar and fused EditorPanels drawer matching 08-Editor.
    ShellBody {
        id: shellBody

        objectName: "editorShellBody"
        z: 60
        anchors.fill: parent
        visible: !root.barHidden
        bar: Qt.rect(Math.round((width - barRow.width) / 2) - Metrics.space8, 10, barRow.width + 2 * Metrics.space8, Metrics.barHeight)
        open: root.openPanel !== ""
        source: root.openPanel === "screens" ? screenChip : root.openPanel === "templates" ? templatesChip : root.openPanel === "snap" ? snapChip : root.openPanel === "settings" ? settingsChip : root.openPanel === "show" ? showChip : moreChip
        contentWidth: panels.width
        contentHeight: panels.implicitHeight

        barContent: Row {
            id: barRow

            x: Metrics.space8
            height: parent.height
            spacing: Metrics.space4

            // Keep clicks between bar items inside the bar.
            TapHandler {
                gesturePolicy: TapHandler.WithinBounds
            }

            BarChip {
                id: screenChip

                objectName: "barScreenChip"
                anchors.verticalCenter: parent.verticalCenter
                visible: !root.isTemplate
                text: qsTr("Screen of the editor")
                icons: ["screen"]
                label: root.screenLabel
                active: root.openPanel === "screens"
                onClicked: root.togglePanel("screens")
            }

            Icon {
                objectName: "previewLockIcon"
                anchors.verticalCenter: parent.verticalCenter
                visible: !root.editable
                name: "lock"
                size: Metrics.iconSmall
                color: Theme.muted
            }

            TextField {
                id: nameField

                objectName: "layoutNameField"
                anchors.verticalCenter: parent.verticalCenter
                width: 170
                readOnly: !root.editable
                maximumLength: root.editorController ? root.editorController.maxLayoutNameLength : 40
                placeholderText: root.isTemplate ? qsTr("Name of the template") : qsTr("Name of the layout")
                Accessible.name: placeholderText
                onTextEdited: {
                    if (root.editorController)
                        root.editorController.layoutName = text;
                }

                Binding {
                    target: nameField
                    property: "text"
                    value: root.editorController ? root.editorController.layoutName : ""
                    when: !nameField.activeFocus
                }
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable
                width: Metrics.lineWidth
                height: Metrics.space16
                color: Theme.line
            }

            IconButton {
                objectName: "barAddButton"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable
                iconName: "plus"
                text: root.isTemplate ? qsTr("Add a column") : qsTr("Add a zone")
                enabled: !root.isTemplate || (root.templateModel !== null && root.templateModel.columns.length < (root.templateModel.scrollingConstants().maxTemplateColumns ?? 16))
                onClicked: {
                    if (root.isTemplate && root.templateModel) {
                        root.templateModel.addColumn();
                        if (stripCanvasLoader.item)
                            stripCanvasLoader.item.selected = root.templateModel.columns.length - 1;
                    } else if (root.editorController) {
                        root.editorController.addZone(0.375, 0.375, 0.25, 0.25);
                    }
                }
            }

            BarChip {
                id: templatesChip

                objectName: "barTemplatesChip"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable && !root.isTemplate
                text: qsTr("Start from a set of zones")
                icons: ["zones"]
                active: root.openPanel === "templates"
                onClicked: root.togglePanel("templates")
            }

            BarChip {
                id: snapChip

                objectName: "barSnapChip"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable && !root.isTemplate
                text: qsTr("Positions that a zone stops at")
                icons: ["magnet"]
                active: root.openPanel === "snap"
                onClicked: root.togglePanel("snap")
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable
                width: Metrics.lineWidth
                height: Metrics.space16
                color: Theme.line
            }

            IconButton {
                objectName: "barUndoButton"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable
                enabled: root.undoController ? root.undoController.canUndo : false
                iconName: "undo"
                text: qsTr("Undo")
                onClicked: {
                    if (root.undoController)
                        root.undoController.undo();
                }
            }

            IconButton {
                objectName: "barRedoButton"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable
                enabled: root.undoController ? root.undoController.canRedo : false
                iconName: "redo"
                text: qsTr("Redo")
                onClicked: {
                    if (root.undoController)
                        root.undoController.redo();
                }
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Metrics.lineWidth
                height: Metrics.space16
                color: Theme.line
            }

            BarChip {
                id: settingsChip

                objectName: "barSettingsChip"
                anchors.verticalCenter: parent.verticalCenter
                text: root.isTemplate ? qsTr("Settings of the template") : qsTr("Settings of the layout")
                icons: ["tune"]
                active: root.openPanel === "settings"
                onClicked: root.togglePanel("settings")
            }

            BarChip {
                id: showChip

                objectName: "barShowChip"
                anchors.verticalCenter: parent.verticalCenter
                visible: !root.isTemplate
                text: qsTr("Places that show the layout")
                icons: ["eye"]
                active: root.openPanel === "show"
                onClicked: root.togglePanel("show")
            }

            BarChip {
                id: moreChip

                objectName: "barMoreChip"
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("More actions")
                icons: ["more"]
                active: root.openPanel === "more" || root.openPanel === "keys"
                onClicked: root.togglePanel("more")
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Metrics.lineWidth
                height: Metrics.space16
                color: Theme.line
            }

            Button {
                objectName: "barCancelButton"
                anchors.verticalCenter: parent.verticalCenter
                flat: true
                text: root.editable ? qsTr("Cancel") : qsTr("Close")
                onClicked: root.requestClose()
            }

            Button {
                objectName: "barSaveButton"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.editable
                enabled: root.canSave
                highlighted: enabled
                text: qsTr("Save")
                onClicked: {
                    if (root.editorController)
                        root.editorController.saveAndClose();
                }
            }
        }

        EditorPanels {
            id: panels

            editorController: root.editorController
            panel: root.openPanel
            isTemplate: root.isTemplate
            editable: root.editable
            onOpened: panelName => root.openPanel = panelName
            onClosed: root.openPanel = ""
            onActionRequested: actionId => {
                root.openPanel = "";
                if (actionId === "hide")
                    root.barHidden = true;
                else if (actionId === "import")
                    importDialog.open();
                else if (actionId === "export")
                    exportDialog.open();
            }
        }
    }

    // Hidden-bar pill handle (56 x 6 centered at top) matching 08-Editor 03-States.qml.
    Rectangle {
        id: hiddenBarPill

        objectName: "hiddenBarPill"
        z: 65
        anchors.horizontalCenter: parent.horizontalCenter
        y: Metrics.space6
        visible: root.barHidden
        width: 56
        height: Metrics.space6
        radius: height / 2
        color: pillHover.hovered ? Theme.text : Theme.muted

        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Show the bar")

        HoverHandler {
            id: pillHover

            margin: Metrics.space8
        }

        TapHandler {
            margin: Metrics.space8
            onTapped: root.barHidden = false
        }
    }

    // Toast notification near bottom edge.
    Toast {
        id: toast

        objectName: "editorToast"
        z: 75
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Metrics.space20
        onAction: {
            if (root.toastActionKind === "retrySave" && root.editorController)
                root.editorController.saveLayout();
        }
    }

    // Window-level zone context menu.
    ZoneContextMenu {
        id: contextMenu

        objectName: "zoneContextMenu"
        z: 80
        editorController: root.editorController
        onClosed: canvasHost.forceActiveFocus()
    }

    // Unsaved-changes confirmation dialog (close, screen switch, or forwarded launch).
    ConfirmDialog {
        id: confirmDialog

        objectName: "confirmDialog"
        z: 90
        shown: root.confirmReason === "close" || root.confirmReason === "screen" || root.confirmReason === "launch"
        layoutName: root.editorController ? root.editorController.layoutName : ""
        canSave: root.editorController !== null && root.editorController.layoutName.trim() !== ""
        nextAction: {
            if (root.confirmReason === "close")
                return "";
            return root.editorController ? root.editorController.pendingActionDescription : "";
        }

        onSaveRequested: {
            const reason = root.confirmReason;
            root.confirmReason = "";
            if (!root.editorController)
                return;
            if (reason === "close") {
                root.editorController.saveAndClose();
            } else if (reason === "screen") {
                root.editorController.saveAndConfirmPendingTargetScreen();
                canvasHost.forceActiveFocus();
            } else if (reason === "launch") {
                root.editorController.saveAndConfirmPendingLaunch();
                canvasHost.forceActiveFocus();
            }
        }

        onDiscardRequested: {
            const reason = root.confirmReason;
            root.confirmReason = "";
            if (!root.editorController)
                return;
            if (reason === "close") {
                root.editorController.discardChanges();
            } else if (reason === "screen") {
                root.editorController.confirmPendingTargetScreen();
                canvasHost.forceActiveFocus();
            } else if (reason === "launch") {
                root.editorController.confirmPendingLaunch();
                canvasHost.forceActiveFocus();
            }
        }

        onCancelled: {
            const reason = root.confirmReason;
            root.confirmReason = "";
            if (!root.editorController)
                return;
            if (reason === "screen")
                root.editorController.cancelPendingTargetScreen();
            else if (reason === "launch")
                root.editorController.cancelPendingLaunch();
            canvasHost.forceActiveFocus();
        }
    }

    // Import / Export FileDialogs (QtQuick.Dialogs).
    FileDialog {
        id: importDialog

        title: qsTr("Import layout")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Layout files (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            if (root.editorController)
                root.editorController.importLayout(root.urlToLocalPath(selectedFile));
        }
    }

    FileDialog {
        id: exportDialog

        title: qsTr("Export layout")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Layout files (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            if (root.editorController)
                root.editorController.exportLayout(root.urlToLocalPath(selectedFile));
        }
    }

    // Keyboard navigation and global shortcuts.
    KeyboardNavigation {
        id: keyboardNav

        editorController: root.editorController
        editable: root.editable
    }

    EditorShortcuts {
        id: shortcuts

        objectName: "editorShortcuts"
        editorController: root.editorController
        editable: root.editable
        isTemplate: root.isTemplate
        confirmOpen: confirmDialog.shown
        menuOpen: contextMenu.shown

        onToggleBarRequested: {
            root.barHidden = !root.barHidden;
            if (root.barHidden)
                root.openPanel = "";
        }

        onShortcutsPanelRequested: {
            root.barHidden = false;
            root.openPanel = root.openPanel === "keys" ? "" : "keys";
        }

        onEscapeRequested: {
            if (root.openPanel !== "") {
                root.openPanel = "";
                return;
            }
            if (inspectorLoader.item && inspectorLoader.item.colorPickerOpen) {
                inspectorLoader.item.closeColorPicker();
                return;
            }
            if (root.inspectorOpen) {
                root.inspectorOpen = false;
                return;
            }
            if (root.barHidden) {
                root.barHidden = false;
                return;
            }
            root.requestClose();
        }
    }
}
