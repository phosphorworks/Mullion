// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/undo/commands/UpdateVisibilityCommand.h>

#include <PhosphorEngine/DesktopRemap.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QJsonObject>
#include <QTest>

using Mullion::EditorController;
using Mullion::EditorGapsModel;
using Mullion::UndoController;
using Mullion::UpdateVisibilityCommand;

namespace {

UpdateVisibilityCommand* command(const QList<int>& oldDesktops, const QList<int>& newDesktops)
{
    return new UpdateVisibilityCommand(nullptr, {}, {}, oldDesktops, newDesktops, {}, {});
}

} // namespace

class TestEditorVisibilityRenumber : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void renumberMovesEveryVisibilityCommand()
    {
        UndoController undo;
        auto* top = command({3}, {3, 4});
        undo.push(top);
        undo.beginMacro(QStringLiteral("macro"));
        auto* child = command({1, 4}, {});
        undo.push(child);
        undo.endMacro();

        const PhosphorEngine::DesktopRemap remap = PhosphorEngine::DesktopRemap::removal(1, 4);
        const auto settingTarget = [&remap](int desktop) {
            return remap.settingTarget(desktop);
        };
        undo.forEachCommand([&settingTarget](QUndoCommand* entry) {
            if (auto* visibility = dynamic_cast<UpdateVisibilityCommand*>(entry)) {
                visibility->renumberDesktops(settingTarget);
            }
        });

        QCOMPARE(top->oldDesktops(), QList<int>{2});
        QCOMPARE(top->newDesktops(), (QList<int>{2, 3}));
        QCOMPARE(child->oldDesktops(), QList<int>{3});
        QVERIFY(child->newDesktops().isEmpty());
    }

    void visibilityAssignmentsUndoAndRedo()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        controller.setAllowedScreens({QStringLiteral("DP-1")});
        controller.setAllowedDesktops({1, 3});
        controller.setAllowedActivities({QStringLiteral("act-work")});

        QCOMPARE(controller.allowedScreens(), QStringList{QStringLiteral("DP-1")});
        QCOMPARE(controller.allowedDesktops(), (QVariantList{1, 3}));
        QCOMPARE(controller.allowedActivities(), QStringList{QStringLiteral("act-work")});

        controller.undoController()->undo();
        QVERIFY(controller.allowedActivities().isEmpty());
        controller.undoController()->undo();
        QVERIFY(controller.allowedDesktops().isEmpty());
        controller.undoController()->undo();
        QVERIFY(controller.allowedScreens().isEmpty());

        controller.undoController()->redo();
        QCOMPARE(controller.allowedScreens(), QStringList{QStringLiteral("DP-1")});
    }

    void gapsModelClampsSerializesAndUndoes()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        EditorGapsModel* gaps = controller.gaps();
        QVERIFY(gaps != nullptr);
        QVERIFY(!gaps->hasZonePaddingOverride());
        QVERIFY(!gaps->hasOuterGapOverride());

        gaps->setZonePadding(9999);
        QCOMPARE(gaps->zonePadding(), EditorGapsModel::zonePaddingMax());
        QVERIFY(gaps->hasZonePaddingOverride());

        gaps->setOuterGap(16);
        QCOMPARE(gaps->outerGap(), 16);
        QVERIFY(gaps->hasOuterGapOverride());

        gaps->setUsePerSideOuterGap(true);
        gaps->setOuterGapTop(12);
        gaps->setOuterGapBottom(24);
        gaps->setOuterGapLeft(8);
        gaps->setOuterGapRight(10);

        QJsonObject json;
        gaps->writeToJson(json);

        EditorController other(QString{});
        other.gaps()->loadFromJson(json);
        QCOMPARE(other.gaps()->zonePadding(), EditorGapsModel::zonePaddingMax());
        QCOMPARE(other.gaps()->outerGap(), 16);
        QVERIFY(other.gaps()->usePerSideOuterGap());
        QCOMPARE(other.gaps()->outerGapTop(), 12);
        QCOMPARE(other.gaps()->outerGapBottom(), 24);
        QCOMPARE(other.gaps()->outerGapLeft(), 8);
        QCOMPARE(other.gaps()->outerGapRight(), 10);

        gaps->clearOuterGapOverride();
        QVERIFY(!gaps->hasOuterGapOverride());
        controller.undoController()->undo();
        QVERIFY(gaps->hasOuterGapOverride());
        QCOMPARE(gaps->outerGap(), 16);
    }
};

QTEST_MAIN(TestEditorVisibilityRenumber)
#include "test_editor_visibility_renumber.moc"
