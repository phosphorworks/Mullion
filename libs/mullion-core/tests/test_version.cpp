// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/BatchOperationScope.h>
#include <MullionCore/EditorCommandLine.h>
#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/EditorLaunchController.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/ILayoutService.h>
#include <MullionCore/IpcLayoutService.h>
#include <MullionCore/SnappingService.h>
#include <MullionCore/TemplateService.h>
#include <MullionCore/TemplateStrategy.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/Version.h>
#include <MullionCore/ZoneAutoFiller.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/ZoneSerialization.h>
#include <MullionCore/undo/commands/AddZoneCommand.h>
#include <MullionCore/undo/commands/ApplyTemplateCommand.h>
#include <MullionCore/undo/commands/BaseZoneCommand.h>
#include <MullionCore/undo/commands/BatchUpdateAppearanceCommand.h>
#include <MullionCore/undo/commands/ChangeSelectionCommand.h>
#include <MullionCore/undo/commands/ChangeZOrderCommand.h>
#include <MullionCore/undo/commands/ClearAllZonesCommand.h>
#include <MullionCore/undo/commands/CommandId.h>
#include <MullionCore/undo/commands/DeleteZoneCommand.h>
#include <MullionCore/undo/commands/DeleteZoneWithFillCommand.h>
#include <MullionCore/undo/commands/DividerResizeCommand.h>
#include <MullionCore/undo/commands/DuplicateZoneCommand.h>
#include <MullionCore/undo/commands/FillZoneCommand.h>
#include <MullionCore/undo/commands/PasteZonesCommand.h>
#include <MullionCore/undo/commands/SplitZoneCommand.h>
#include <MullionCore/undo/commands/ToggleGeometryModeCommand.h>
#include <MullionCore/undo/commands/UpdateFixedGeometryCommand.h>
#include <MullionCore/undo/commands/UpdateFixedGeometryUnitCommand.h>
#include <MullionCore/undo/commands/UpdateFullScreenGeometryCommand.h>
#include <MullionCore/undo/commands/UpdateGapOverrideCommand.h>
#include <MullionCore/undo/commands/UpdateLayoutNameCommand.h>
#include <MullionCore/undo/commands/UpdateTemplateCommand.h>
#include <MullionCore/undo/commands/UpdateVisibilityCommand.h>
#include <MullionCore/undo/commands/UpdateZoneAppearanceCommand.h>
#include <MullionCore/undo/commands/UpdateZoneGeometryCommand.h>
#include <MullionCore/undo/commands/UpdateZoneNameCommand.h>
#include <MullionCore/undo/commands/UpdateZoneNumberCommand.h>

#include <QTest>

class TestVersion : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void versionIsTheProjectVersion()
    {
        QCOMPARE(MullionCore::version(), QStringLiteral("0.1.0"));
    }

    void publicHeadersCompileWithoutPrivateDependencies()
    {
        QVERIFY(Mullion::EditorController::zoneBorderWidthMax() > 0);
        QVERIFY(Mullion::EditorController::zoneBorderRadiusMax() > 0);
        QVERIFY(Mullion::EditorController::maxLayoutNameLength() > 0);
    }
};

QTEST_GUILESS_MAIN(TestVersion)
#include "test_version.moc"
