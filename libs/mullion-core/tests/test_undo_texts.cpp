// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

// The texts of the undo steps that change more than one zone.

#include "PluralForms.h"

#include <MullionCore/EditorController.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/undo/commands/BatchUpdateAppearanceCommand.h>
#include <MullionCore/undo/commands/PasteZonesCommand.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QTest>

using namespace Mullion;
namespace Keys = PhosphorZones::ZoneJsonKeys;

namespace {

/// A controller with @p count zones, all selected.
void fill(EditorController& controller, int count)
{
    controller.createNewLayout();
    QStringList ids;
    for (int i = 0; i < count; ++i) {
        ids.append(controller.addZone(0.1 * i, 0.3, 0.1, 0.3));
    }
    controller.setSelectedZoneIds(ids);
    QCOMPARE(controller.selectedZoneIds().size(), count);
}

QStringList ids(int count)
{
    QStringList list;
    for (int i = 0; i < count; ++i) {
        list.append(QString::number(i));
    }
    return list;
}

QVariantList zones(int count)
{
    QVariantList list;
    for (const QString& id : ids(count)) {
        list.append(QVariantMap{{QString::fromLatin1(Keys::Id), id}});
    }
    return list;
}

} // namespace

class TestUndoTexts : public QObject
{
    Q_OBJECT

private:
    /// The text of the undo step that @p step adds to a layout with @p count selected zones.
    template<typename Step>
    static QString textOf(int count, Step step)
    {
        EditorController controller(QString{});
        fill(controller, count);
        step(controller);
        return controller.undoController()->undoText();
    }

    static QString cut(int count)
    {
        return textOf(count, [](EditorController& c) {
            c.cutZones(c.selectedZoneIds());
        });
    }

    static QString paste(int count)
    {
        return textOf(count, [](EditorController& c) {
            c.copyZones(c.selectedZoneIds());
            c.pasteZones(true);
        });
    }

    static QString remove(int count)
    {
        return textOf(count, [](EditorController& c) {
            c.deleteSelectedZones();
        });
    }

    static QString drag(int count)
    {
        return textOf(count, [](EditorController& c) {
            const QString first = c.selectedZoneIds().constFirst();
            c.startMultiZoneDrag(first, 0.0, 0.3);
            c.updateZoneGeometry(first, 0.0, 0.5, 0.1, 0.3);
            c.endMultiZoneDrag(true);
        });
    }

private Q_SLOTS:
    void englishTexts()
    {
        QCOMPARE(cut(1), QStringLiteral("Cut Zone"));
        QCOMPARE(cut(3), QStringLiteral("Cut 3 Zones"));
        QCOMPARE(paste(1), QStringLiteral("Paste Zone"));
        QCOMPARE(paste(3), QStringLiteral("Paste 3 Zones"));
        QCOMPARE(remove(1), QStringLiteral("Delete Zone"));
        QCOMPARE(remove(3), QStringLiteral("Delete 3 Zones"));
    }

    void eachNumberHasItsForm_data()
    {
        QTest::addColumn<int>("count");
        QTest::addColumn<QString>("form");
        QTest::newRow("few") << 3 << QStringLiteral("few: ");
        QTest::newRow("many") << 5 << QStringLiteral("many: ");
    }

    void eachNumberHasItsForm()
    {
        QFETCH(int, count);
        QFETCH(QString, form);
        const PluralForms forms("Mullion::EditorController");
        const auto zonesText = [&](const char* verb) {
            return QStringLiteral("%1%2 %3 Zones").arg(form, QLatin1String(verb)).arg(count);
        };
        QCOMPARE(cut(count), zonesText("Cut"));
        QCOMPARE(paste(count), zonesText("Paste"));
        QCOMPARE(remove(count), zonesText("Delete"));
        QCOMPARE(drag(count), zonesText("Move"));
        QCOMPARE(textOf(count,
                        [](EditorController& c) {
                            c.duplicateSelectedZones();
                        }),
                 zonesText("Duplicate"));
        QCOMPARE(textOf(count,
                        [](EditorController& c) {
                            QVERIFY(c.moveSelectedZones(3, 0.05));
                        }),
                 zonesText("Move"));
        QCOMPARE(textOf(count,
                        [](EditorController& c) {
                            QVERIFY(c.resizeSelectedZones(3, 0.05));
                        }),
                 zonesText("Resize"));
        QCOMPARE(textOf(count,
                        [](EditorController& c) {
                            c.updateSelectedZonesAppearance(QString::fromLatin1(Keys::BorderWidth), 7);
                        }),
                 zonesText("Update Appearance for"));
    }

    void aCommandWithoutATextCountsItsZones()
    {
        const auto paste = [](int count) {
            return PasteZonesCommand(nullptr, zones(count), QString()).text();
        };
        const auto appearance = [](int count) {
            return BatchUpdateAppearanceCommand(nullptr, ids(count), QString(), {}, {}, QString()).text();
        };
        const auto color = [](int count) {
            return BatchUpdateColorCommand(nullptr, ids(count), QString(), {}, QString()).text();
        };
        QCOMPARE(paste(1), QStringLiteral("Paste Zone"));
        QCOMPARE(paste(3), QStringLiteral("Paste 3 Zones"));
        QCOMPARE(appearance(1), QStringLiteral("Update Appearance for 1 Zone"));
        QCOMPARE(appearance(3), QStringLiteral("Update Appearance for 3 Zones"));
        QCOMPARE(color(1), QStringLiteral("Update Color for 1 Zone"));
        QCOMPARE(color(3), QStringLiteral("Update Color for 3 Zones"));

        const PluralForms forms("Mullion::Undo");
        QCOMPARE(paste(3), QStringLiteral("few: Paste 3 Zones"));
        QCOMPARE(paste(5), QStringLiteral("many: Paste 5 Zones"));
        QCOMPARE(appearance(3), QStringLiteral("few: Update Appearance for 3 Zones"));
        QCOMPARE(appearance(5), QStringLiteral("many: Update Appearance for 5 Zones"));
        QCOMPARE(color(3), QStringLiteral("few: Update Color for 3 Zones"));
        QCOMPARE(color(5), QStringLiteral("many: Update Color for 5 Zones"));
    }
};

QTEST_MAIN(TestUndoTexts)
#include "test_undo_texts.moc"
