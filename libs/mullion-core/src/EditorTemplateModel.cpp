// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorTemplateModel.h>

#include "Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/undo/commands/UpdateTemplateCommand.h>

#include <PhosphorZones/ScrollingTemplate.h>

#include <QUuid>
#include <QtMath>

#include <algorithm>

namespace Mullion {

namespace {

constexpr QLatin1String KeyDescription{"description"};
constexpr QLatin1String KeyColumns{"columns"};
constexpr QLatin1String KeyWidth{"width"};
constexpr QLatin1String KeyDisplay{"display"};
constexpr QLatin1String KeyWidthKind{"widthKind"};
constexpr QLatin1String KeyWidthValue{"widthValue"};
constexpr QLatin1String KeyPresetIndex{"presetIndex"};
constexpr QLatin1String KeyDefaultDisplay{"defaultDisplay"};
constexpr QLatin1String KeyPresetWidths{"presetWidths"};
constexpr QLatin1String KeyPresetHeights{"presetHeights"};

bool fuzzyEqual(qreal a, qreal b)
{
    if (qFuzzyIsNull(a) || qFuzzyIsNull(b)) {
        return qFuzzyIsNull(a) && qFuzzyIsNull(b);
    }
    return qFuzzyCompare(a, b);
}

QList<qreal> fractionsFromVariants(const QVariantList& fractions)
{
    QList<qreal> out;
    out.reserve(fractions.size());
    for (const QVariant& value : fractions) {
        out.append(value.toDouble());
    }
    return out;
}

QVariantList fractionsToVariants(const QList<qreal>& fractions)
{
    QVariantList out;
    out.reserve(fractions.size());
    for (qreal value : fractions) {
        out.append(value);
    }
    return out;
}

} // namespace

EditorTemplateModel::EditorTemplateModel(EditorController* controller, QObject* parent)
    : QObject(parent)
    , m_controller(controller)
{
    const PhosphorZones::ScrollingTemplate defaults;
    m_defaultWidthKind = defaults.defaultColumnWidthKind;
    m_defaultWidthValue = defaults.defaultColumnWidthValue;
    m_defaultPresetIndex = defaults.defaultColumnWidthPresetIndex;
    m_defaultDisplay = defaults.defaultColumnDisplay;
}

QVariantMap EditorTemplateModel::snapshot() const
{
    QVariantMap state;
    state[KeyDescription] = m_description;
    state[KeyColumns] = m_columns;
    state[KeyWidthKind] = m_defaultWidthKind;
    state[KeyWidthValue] = m_defaultWidthValue;
    state[KeyPresetIndex] = m_defaultPresetIndex;
    state[KeyDefaultDisplay] = m_defaultDisplay;
    state[KeyPresetWidths] = m_presetWidths;
    state[KeyPresetHeights] = m_presetHeights;
    return state;
}

void EditorTemplateModel::applyState(const QVariantMap& state)
{
    const QString description = state.value(KeyDescription).toString();
    if (m_description != description) {
        m_description = description;
        Q_EMIT descriptionChanged();
    }

    const QVariantList columns = state.value(KeyColumns).toList();
    if (m_columns != columns) {
        m_columns = columns;
        Q_EMIT columnsChanged();
    }

    const int widthKind = state.value(KeyWidthKind).toInt();
    const qreal widthValue = state.value(KeyWidthValue).toDouble();
    const int presetIndex = state.value(KeyPresetIndex).toInt();
    const int defaultDisplay = state.value(KeyDefaultDisplay).toInt();
    if (m_defaultWidthKind != widthKind || !fuzzyEqual(m_defaultWidthValue, widthValue)
        || m_defaultPresetIndex != presetIndex || m_defaultDisplay != defaultDisplay) {
        m_defaultWidthKind = widthKind;
        m_defaultWidthValue = widthValue;
        m_defaultPresetIndex = presetIndex;
        m_defaultDisplay = defaultDisplay;
        Q_EMIT defaultsChanged();
    }

    const QVariantList presetWidths = state.value(KeyPresetWidths).toList();
    const QVariantList presetHeights = state.value(KeyPresetHeights).toList();
    if (m_presetWidths != presetWidths || m_presetHeights != presetHeights) {
        m_presetWidths = presetWidths;
        m_presetHeights = presetHeights;
        Q_EMIT presetsChanged();
    }

    if (m_controller) {
        m_controller->markUnsaved();
    }
}

void EditorTemplateModel::resetState(const QVariantMap& state, bool isSystem)
{
    m_description = state.value(KeyDescription).toString();
    m_columns = state.value(KeyColumns).toList();
    m_defaultWidthKind = state.value(KeyWidthKind).toInt();
    m_defaultWidthValue = state.value(KeyWidthValue).toDouble();
    m_defaultPresetIndex = state.value(KeyPresetIndex).toInt();
    m_defaultDisplay = state.value(KeyDefaultDisplay).toInt();
    m_presetWidths = state.value(KeyPresetWidths).toList();
    m_presetHeights = state.value(KeyPresetHeights).toList();
    if (m_isSystem != isSystem) {
        m_isSystem = isSystem;
        Q_EMIT isSystemChanged();
    }
    Q_EMIT descriptionChanged();
    Q_EMIT columnsChanged();
    Q_EMIT defaultsChanged();
    Q_EMIT presetsChanged();
}

void EditorTemplateModel::clearSystemFlag()
{
    if (m_isSystem) {
        m_isSystem = false;
        Q_EMIT isSystemChanged();
    }
}

QJsonObject EditorTemplateModel::toWirePayload(const QString& id, const QString& name) const
{
    PhosphorZones::ScrollingTemplate templ;
    templ.id = QUuid::fromString(id);
    templ.name = clampName(name.trimmed());
    templ.description = clampName(m_description.trimmed(), MaxTemplateDescriptionLength);
    templ.columns.reserve(m_columns.size());
    for (const QVariant& columnVar : m_columns) {
        const QVariantMap column = columnVar.toMap();
        PhosphorZones::ScrollingTemplateColumn entry;
        entry.width = column.value(KeyWidth).toDouble();
        entry.display = column.value(KeyDisplay).toInt();
        templ.columns.append(entry);
    }
    templ.defaultColumnWidthKind = m_defaultWidthKind;
    templ.defaultColumnWidthValue = m_defaultWidthValue;
    templ.defaultColumnWidthPresetIndex = m_defaultPresetIndex;
    templ.defaultColumnDisplay = m_defaultDisplay;
    templ.presetColumnWidths = fractionsFromVariants(m_presetWidths);
    templ.presetWindowHeights = fractionsFromVariants(m_presetHeights);
    templ.normalize();
    return templ.toJson();
}

QVariantMap EditorTemplateModel::stateFromTemplate(const PhosphorZones::ScrollingTemplate& templ)
{
    QVariantMap state;
    state[KeyDescription] = templ.description;
    QVariantList columns;
    columns.reserve(templ.columns.size());
    for (const PhosphorZones::ScrollingTemplateColumn& column : templ.columns) {
        QVariantMap entry;
        entry[KeyWidth] = column.width;
        entry[KeyDisplay] = column.display;
        columns.append(entry);
    }
    state[KeyColumns] = columns;
    state[KeyWidthKind] = templ.defaultColumnWidthKind;
    state[KeyWidthValue] = templ.defaultColumnWidthValue;
    state[KeyPresetIndex] = templ.defaultColumnWidthPresetIndex;
    state[KeyDefaultDisplay] = templ.defaultColumnDisplay;
    QVariantList presetWidths;
    presetWidths.reserve(templ.presetColumnWidths.size());
    for (qreal value : templ.presetColumnWidths) {
        presetWidths.append(value);
    }
    state[KeyPresetWidths] = presetWidths;
    QVariantList presetHeights;
    presetHeights.reserve(templ.presetWindowHeights.size());
    for (qreal value : templ.presetWindowHeights) {
        presetHeights.append(value);
    }
    state[KeyPresetHeights] = presetHeights;
    return state;
}

void EditorTemplateModel::pushCommand(const QString& label, const QVariantMap& oldState, const QVariantMap& newState,
                                      const QString& mergeKey)
{
    Q_ASSERT(m_controller);
    UndoController* undo = m_controller ? m_controller->undoController() : nullptr;
    Q_ASSERT(undo);
    if (!undo) {
        qCWarning(lcMullion) << "EditorTemplateModel::pushCommand: undo controller is null";
        return;
    }
    if (oldState == newState) {
        return;
    }
    auto* command = new UpdateTemplateCommand(QPointer<EditorTemplateModel>(this), oldState, newState, label, mergeKey);
    undo->push(command);
}

void EditorTemplateModel::setDescription(const QString& description)
{
    const QString clamped = clampName(description, MaxTemplateDescriptionLength);
    if (m_description == clamped) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyDescription] = clamped;
    pushCommand(tr("Change Description"), oldState, state);
}

void EditorTemplateModel::setDefaultWidthKind(int kind)
{
    if (!ScrollingDefaults::isValidWidthKind(kind)) {
        qCWarning(lcMullion) << "setDefaultWidthKind: rejecting unknown kind" << kind;
        return;
    }
    if (m_defaultWidthKind == kind) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyWidthKind] = kind;
    if (kind == ScrollingDefaults::WidthKindFixed && m_defaultWidthValue < ScrollingDefaults::FixedMin) {
        state[KeyWidthValue] = ScrollingDefaults::FixedDefaultPx;
    } else if (kind == ScrollingDefaults::WidthKindProportion
               && (m_defaultWidthValue > ScrollingDefaults::ProportionMax
                   || m_defaultWidthValue < ScrollingDefaults::ProportionMin)) {
        state[KeyWidthValue] = ScrollingDefaults::DefaultColumnWidthValue;
    }
    pushCommand(tr("Change Default Width"), oldState, state);
}

void EditorTemplateModel::setDefaultWidthValue(qreal value)
{
    if (!qIsFinite(value)) {
        qCWarning(lcMullion) << "setDefaultWidthValue: rejecting non-finite value" << value;
        return;
    }
    const qreal clamped = m_defaultWidthKind == ScrollingDefaults::WidthKindFixed
        ? std::clamp<qreal>(value, ScrollingDefaults::FixedMin, ScrollingDefaults::FixedMax)
        : std::clamp<qreal>(value, ScrollingDefaults::ProportionMin, ScrollingDefaults::ProportionMax);
    if (fuzzyEqual(m_defaultWidthValue, clamped)) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyWidthValue] = clamped;
    pushCommand(tr("Change Default Width"), oldState, state, QStringLiteral("defaultWidthValue:%1").arg(m_gesture));
}

void EditorTemplateModel::setDefaultPresetIndex(int index)
{
    const int highest = static_cast<int>(qMax<qsizetype>(0, m_presetWidths.size() - 1));
    index = std::clamp(index, 0, highest);
    if (m_defaultPresetIndex == index) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyPresetIndex] = index;
    pushCommand(tr("Change Default Width"), oldState, state);
}

void EditorTemplateModel::setDefaultDisplay(int display)
{
    if (!ScrollingDefaults::isValidColumnDisplay(display)) {
        qCWarning(lcMullion) << "setDefaultDisplay: rejecting unknown display" << display;
        return;
    }
    if (m_defaultDisplay == display) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyDefaultDisplay] = display;
    pushCommand(tr("Change Default Display"), oldState, state);
}

void EditorTemplateModel::setPresetWidths(const QVariantList& widths)
{
    const QVariantList normalized =
        fractionsToVariants(PhosphorZones::ScrollingTemplate::normalizePresetList(fractionsFromVariants(widths)));
    if (m_presetWidths == normalized) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyPresetWidths] = normalized;
    if (normalized.size() <= m_defaultPresetIndex) {
        state[KeyPresetIndex] = static_cast<int>(qMax<qsizetype>(0, normalized.size() - 1));
    }
    pushCommand(tr("Change Width Presets"), oldState, state);
}

void EditorTemplateModel::setPresetHeights(const QVariantList& heights)
{
    const QVariantList normalized =
        fractionsToVariants(PhosphorZones::ScrollingTemplate::normalizePresetList(fractionsFromVariants(heights)));
    if (m_presetHeights == normalized) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    state[KeyPresetHeights] = normalized;
    pushCommand(tr("Change Height Presets"), oldState, state);
}

void EditorTemplateModel::addColumn()
{
    if (m_columns.size() >= PhosphorZones::MaxTemplateColumns) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    QVariantList columns = state.value(KeyColumns).toList();
    QVariantMap column;
    column[KeyWidth] = std::clamp<qreal>(ScrollingDefaults::DefaultColumnWidthValue, ScrollingDefaults::ProportionMin,
                                         ScrollingDefaults::ProportionMax);
    column[KeyDisplay] = ScrollingDefaults::ColumnDisplayNormal;
    columns.append(column);
    state[KeyColumns] = columns;
    pushCommand(tr("Add Column"), oldState, state);
}

void EditorTemplateModel::removeColumn(int index)
{
    if (index < 0 || index >= m_columns.size()) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    QVariantList columns = state.value(KeyColumns).toList();
    columns.removeAt(index);
    state[KeyColumns] = columns;
    pushCommand(tr("Remove Column"), oldState, state);
}

void EditorTemplateModel::moveColumn(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_columns.size() || to >= m_columns.size()) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    QVariantList columns = state.value(KeyColumns).toList();
    columns.move(from, to);
    state[KeyColumns] = columns;
    pushCommand(tr("Move Column"), oldState, state);
}

void EditorTemplateModel::setColumnWidth(int index, qreal width, bool interactive)
{
    if (index < 0 || index >= m_columns.size() || !qIsFinite(width)) {
        return;
    }
    const qreal clamped = std::clamp<qreal>(width, ScrollingDefaults::ProportionMin, ScrollingDefaults::ProportionMax);
    QVariantMap column = m_columns.at(index).toMap();
    if (qFuzzyCompare(column.value(KeyWidth).toDouble(), clamped)) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    QVariantList columns = state.value(KeyColumns).toList();
    column[KeyWidth] = clamped;
    columns[index] = column;
    state[KeyColumns] = columns;
    const QString mergeKey = interactive ? QStringLiteral("columnWidth:%1:%2").arg(index).arg(m_gesture) : QString();
    pushCommand(tr("Resize Column"), oldState, state, mergeKey);
}

void EditorTemplateModel::setColumnDisplay(int index, int display)
{
    if (index < 0 || index >= m_columns.size()) {
        return;
    }
    if (!ScrollingDefaults::isValidColumnDisplay(display)) {
        qCWarning(lcMullion) << "setColumnDisplay: rejecting unknown display" << display;
        return;
    }
    QVariantMap column = m_columns.at(index).toMap();
    if (column.value(KeyDisplay).toInt() == display) {
        return;
    }
    const QVariantMap oldState = snapshot();
    QVariantMap state = oldState;
    QVariantList columns = state.value(KeyColumns).toList();
    column[KeyDisplay] = display;
    columns[index] = column;
    state[KeyColumns] = columns;
    pushCommand(tr("Change Column Display"), oldState, state);
}

void EditorTemplateModel::beginWidthDrag()
{
    ++m_gesture;
}

QVariantMap EditorTemplateModel::scrollingConstants() const
{
    return {
        {QStringLiteral("kindProportion"), ScrollingDefaults::WidthKindProportion},
        {QStringLiteral("kindFixed"), ScrollingDefaults::WidthKindFixed},
        {QStringLiteral("kindClientDecides"), ScrollingDefaults::WidthKindClientDecides},
        {QStringLiteral("kindPreset"), ScrollingDefaults::WidthKindPreset},
        {QStringLiteral("proportionMin"), ScrollingDefaults::ProportionMin},
        {QStringLiteral("proportionMax"), ScrollingDefaults::ProportionMax},
        {QStringLiteral("fixedMin"), ScrollingDefaults::FixedMin},
        {QStringLiteral("fixedMax"), ScrollingDefaults::FixedMax},
        {QStringLiteral("maxTemplateColumns"), PhosphorZones::MaxTemplateColumns},
        {QStringLiteral("fractionDedupeEpsilon"), PhosphorZones::FractionDedupeEpsilon},
        {QStringLiteral("descriptionMaxLength"), MaxTemplateDescriptionLength},
        {QStringLiteral("keyboardResizeStep"), 0.01},
    };
}

} // namespace Mullion
