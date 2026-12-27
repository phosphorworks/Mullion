// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/undo/commands/UpdateTemplateCommand.h>

#include <PhosphorZones/ScrollingTemplate.h>

#include <QSignalSpy>
#include <QTest>
#include <QUndoStack>
#include <QUuid>

using Mullion::EditorController;
using Mullion::EditorTemplateModel;
using Mullion::UpdateTemplateCommand;

namespace {

PhosphorZones::ScrollingTemplate makeTemplate()
{
    PhosphorZones::ScrollingTemplate templ;
    templ.id = QUuid::createUuid();
    templ.name = QStringLiteral("Test Template");
    templ.description = QStringLiteral("desc");
    PhosphorZones::ScrollingTemplateColumn a;
    a.width = 0.25;
    a.display = 0;
    PhosphorZones::ScrollingTemplateColumn b;
    b.width = 0.5;
    b.display = 1;
    templ.columns = {a, b};
    templ.defaultColumnWidthKind = PhosphorZones::DefaultWidthKindProportion;
    templ.defaultColumnWidthValue = 0.4;
    templ.defaultColumnWidthPresetIndex = 1;
    templ.defaultColumnDisplay = 0;
    templ.presetColumnWidths = {1.0 / 3.0, 0.5, 2.0 / 3.0};
    templ.presetWindowHeights = {0.5};
    return templ;
}

} // namespace

class TestEditorTemplateModel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void snapshotApplyRoundTrip()
    {
        EditorTemplateModel model(nullptr, nullptr);
        model.resetState(EditorTemplateModel::stateFromTemplate(makeTemplate()), /*isSystem*/ false);
        const QVariantMap snap = model.snapshot();

        EditorTemplateModel other(nullptr, nullptr);
        other.applyState(snap);
        QCOMPARE(other.snapshot(), snap);
        QCOMPARE(other.columns().size(), 2);
        QCOMPARE(other.description(), QStringLiteral("desc"));
        QCOMPARE(other.defaultWidthKind(), PhosphorZones::DefaultWidthKindProportion);
        QCOMPARE(other.presetWidths().size(), 3);
        QCOMPARE(other.presetHeights().size(), 1);
    }

    void applyStateEmitsOnlyChanges()
    {
        EditorTemplateModel model(nullptr, nullptr);
        model.resetState(EditorTemplateModel::stateFromTemplate(makeTemplate()), false);

        QSignalSpy descSpy(&model, &EditorTemplateModel::descriptionChanged);
        QSignalSpy columnsSpy(&model, &EditorTemplateModel::columnsChanged);
        QSignalSpy defaultsSpy(&model, &EditorTemplateModel::defaultsChanged);
        QSignalSpy presetsSpy(&model, &EditorTemplateModel::presetsChanged);

        model.applyState(model.snapshot());
        QCOMPARE(descSpy.count(), 0);
        QCOMPARE(columnsSpy.count(), 0);
        QCOMPARE(defaultsSpy.count(), 0);
        QCOMPARE(presetsSpy.count(), 0);

        QVariantMap changed = model.snapshot();
        changed[QLatin1String("description")] = QStringLiteral("new text");
        model.applyState(changed);
        QCOMPARE(descSpy.count(), 1);
        QCOMPARE(columnsSpy.count(), 0);
        QCOMPARE(defaultsSpy.count(), 0);
        QCOMPARE(presetsSpy.count(), 0);
    }

    void resetStateEmitsUnconditionally()
    {
        EditorTemplateModel model(nullptr, nullptr);
        model.resetState(EditorTemplateModel::stateFromTemplate(makeTemplate()), false);

        QSignalSpy descSpy(&model, &EditorTemplateModel::descriptionChanged);
        QSignalSpy columnsSpy(&model, &EditorTemplateModel::columnsChanged);
        QSignalSpy defaultsSpy(&model, &EditorTemplateModel::defaultsChanged);
        QSignalSpy presetsSpy(&model, &EditorTemplateModel::presetsChanged);

        model.resetState(model.snapshot(), false);
        QCOMPARE(descSpy.count(), 1);
        QCOMPARE(columnsSpy.count(), 1);
        QCOMPARE(defaultsSpy.count(), 1);
        QCOMPARE(presetsSpy.count(), 1);
    }

    void wirePayloadRoundTrip()
    {
        const PhosphorZones::ScrollingTemplate source = makeTemplate();
        EditorTemplateModel model(nullptr, nullptr);
        model.resetState(EditorTemplateModel::stateFromTemplate(source), false);

        const QJsonObject payload = model.toWirePayload(source.id.toString(), QStringLiteral("  Wire Name  "));
        const PhosphorZones::ScrollingTemplate parsed = PhosphorZones::ScrollingTemplate::fromJson(payload);

        QVERIFY(parsed.isValid());
        QCOMPARE(parsed.id, source.id);
        QCOMPARE(parsed.name, QStringLiteral("Wire Name"));
        QCOMPARE(parsed.description, source.description);
        QCOMPARE(parsed.columns.size(), source.columns.size());
        QCOMPARE(parsed.columns[1].display, 1);
        QCOMPARE(parsed.defaultColumnWidthKind, source.defaultColumnWidthKind);
        QCOMPARE(parsed.defaultColumnWidthValue, source.defaultColumnWidthValue);
        QCOMPARE(parsed.defaultColumnWidthPresetIndex, source.defaultColumnWidthPresetIndex);
        QCOMPARE(parsed.presetColumnWidths, source.presetColumnWidths);
        QCOMPARE(parsed.presetWindowHeights, source.presetWindowHeights);
    }

    void columnEditsAndUndoThroughController()
    {
        EditorController controller(QString{});
        controller.createNewScrollingTemplate();
        EditorTemplateModel* model = controller.scrollingTemplate();
        QVERIFY(model != nullptr);
        QCOMPARE(model->columns().size(), 0);

        model->addColumn();
        model->addColumn();
        QCOMPARE(model->columns().size(), 2);

        model->setColumnWidth(0, 0.75);
        model->setColumnDisplay(1, 1);
        QVERIFY(qFuzzyCompare(model->columns().at(0).toMap().value(QStringLiteral("width")).toDouble(), 0.75));
        QCOMPARE(model->columns().at(1).toMap().value(QStringLiteral("display")).toInt(), 1);

        model->moveColumn(0, 1);
        QCOMPARE(model->columns().at(0).toMap().value(QStringLiteral("display")).toInt(), 1);
        QVERIFY(qFuzzyCompare(model->columns().at(1).toMap().value(QStringLiteral("width")).toDouble(), 0.75));

        controller.undoController()->undo();
        QVERIFY(qFuzzyCompare(model->columns().at(0).toMap().value(QStringLiteral("width")).toDouble(), 0.75));

        model->removeColumn(0);
        QCOMPARE(model->columns().size(), 1);
        controller.undoController()->undo();
        QCOMPARE(model->columns().size(), 2);
    }

    void gestureScopedMergingAndObsoleteCollapse()
    {
        EditorTemplateModel model(nullptr, nullptr);
        model.resetState(EditorTemplateModel::stateFromTemplate(makeTemplate()), false);
        const QVariantMap origin = model.snapshot();

        auto withDescription = [&origin](const QString& text) {
            QVariantMap s = origin;
            s[QLatin1String("description")] = text;
            return s;
        };

        QUndoStack stack;
        const QString gestureA = QStringLiteral("field:1");
        stack.push(new UpdateTemplateCommand(&model, origin, withDescription(QStringLiteral("a")),
                                             QStringLiteral("edit"), gestureA));
        stack.push(new UpdateTemplateCommand(&model, withDescription(QStringLiteral("a")),
                                             withDescription(QStringLiteral("ab")), QStringLiteral("edit"), gestureA));
        QCOMPARE(stack.count(), 1);

        // Returning to origin collapses the merged command as obsolete.
        stack.push(new UpdateTemplateCommand(&model, withDescription(QStringLiteral("ab")), origin,
                                             QStringLiteral("edit"), gestureA));
        QCOMPARE(stack.count(), 0);
        QCOMPARE(model.snapshot(), origin);
        QVERIFY(!stack.canUndo());

        // Distinct gesture tokens do not merge.
        stack.push(new UpdateTemplateCommand(&model, origin, withDescription(QStringLiteral("x")),
                                             QStringLiteral("edit"), QStringLiteral("g:1")));
        stack.push(new UpdateTemplateCommand(&model, withDescription(QStringLiteral("x")),
                                             withDescription(QStringLiteral("xy")), QStringLiteral("edit"),
                                             QStringLiteral("g:2")));
        QCOMPARE(stack.count(), 2);
    }

    void normalizePresetListContract()
    {
        const QList<qreal> raw{0.5, 0.01, 1.5, 0.5 + PhosphorZones::FractionDedupeEpsilon / 2.0, 0.25};
        const QList<qreal> out = PhosphorZones::ScrollingTemplate::normalizePresetList(raw);
        QCOMPARE(out, (QList<qreal>{0.25, 0.5, 1.0}));

        QList<qreal> overflow;
        for (int i = 0; i < PhosphorZones::MaxTemplateColumns + 4; ++i) {
            overflow.append(0.05 + i * 0.02);
        }
        QCOMPARE(PhosphorZones::ScrollingTemplate::normalizePresetList(overflow).size(),
                 PhosphorZones::MaxTemplateColumns);
    }
};

QTEST_MAIN(TestEditorTemplateModel)
#include "test_editor_template_model.moc"
