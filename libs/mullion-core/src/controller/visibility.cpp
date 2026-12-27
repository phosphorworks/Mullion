// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include <MullionCore/UndoController.h>
#include <MullionCore/undo/commands/UpdateVisibilityCommand.h>

#include <PhosphorEngine/DesktopRemap.h>
#include <PhosphorScreens/ScreenIdentity.h>
#include <PhosphorZones/LayoutUtils.h>

#include <QGuiApplication>
#include <QScreen>

#include <utility>

namespace Mullion {

QVariantList EditorController::allowedDesktops() const
{
    QVariantList result;
    for (int d : m_allowedDesktopsInt) {
        result.append(d);
    }
    return result;
}

void EditorController::setAllowedScreens(const QStringList& screens)
{
    if (m_allowedScreens != screens) {
        auto* cmd = new UpdateVisibilityCommand(this, m_allowedScreens, screens, m_allowedDesktopsInt,
                                                m_allowedDesktopsInt, m_allowedActivities, m_allowedActivities);
        m_undoController->push(cmd);
    }
}

void EditorController::setAllowedDesktops(const QVariantList& desktops)
{
    QList<int> intList;
    for (const QVariant& v : desktops) {
        intList.append(v.toInt());
    }
    if (m_allowedDesktopsInt != intList) {
        auto* cmd = new UpdateVisibilityCommand(this, m_allowedScreens, m_allowedScreens, m_allowedDesktopsInt, intList,
                                                m_allowedActivities, m_allowedActivities);
        m_undoController->push(cmd);
    }
}

void EditorController::setAllowedActivities(const QStringList& activities)
{
    if (m_allowedActivities != activities) {
        auto* cmd = new UpdateVisibilityCommand(this, m_allowedScreens, m_allowedScreens, m_allowedDesktopsInt,
                                                m_allowedDesktopsInt, m_allowedActivities, activities);
        m_undoController->push(cmd);
    }
}

void EditorController::setAllowedScreensDirect(const QStringList& screens)
{
    if (m_allowedScreens != screens) {
        m_allowedScreens = screens;
        markUnsaved();
        Q_EMIT allowedScreensChanged();
    }
}

void EditorController::onDaemonDesktopIdsChanged(const QStringList& ids)
{
    if (ids.isEmpty()) {
        return;
    }
    if (m_virtualDesktopCount != ids.size()) {
        m_virtualDesktopCount = static_cast<int>(ids.size());
        Q_EMIT virtualDesktopCountChanged();
    }
    if (ids == m_virtualDesktopIds) {
        return;
    }
    const QStringList previous = std::exchange(m_virtualDesktopIds, ids);
    if (previous.isEmpty()) {
        return;
    }
    const PhosphorEngine::DesktopRemap remap = PhosphorEngine::DesktopRemap::fromIds(previous, ids);
    if (remap.isIdentity()) {
        return;
    }
    const auto settingTarget = [&remap](int desktop) {
        return remap.settingTarget(desktop);
    };
    const QList<int> renumbered =
        PhosphorZones::LayoutUtils::renumberAllowedDesktopList(m_allowedDesktopsInt, settingTarget);
    if (renumbered != m_allowedDesktopsInt) {
        m_allowedDesktopsInt = renumbered;
        Q_EMIT allowedDesktopsChanged();
    }
    if (m_undoController) {
        m_undoController->forEachCommand([&settingTarget](QUndoCommand* command) {
            if (auto* visibility = dynamic_cast<UpdateVisibilityCommand*>(command)) {
                visibility->renumberDesktops(settingTarget);
            }
        });
    }
}

void EditorController::onDaemonDesktopNamesChanged(const QStringList& names)
{
    if (m_virtualDesktopNames != names) {
        m_virtualDesktopNames = names;
        Q_EMIT virtualDesktopNamesChanged();
    }
}

void EditorController::setAllowedDesktopsDirect(const QList<int>& desktops)
{
    if (m_allowedDesktopsInt != desktops) {
        m_allowedDesktopsInt = desktops;
        markUnsaved();
        Q_EMIT allowedDesktopsChanged();
    }
}

void EditorController::setAllowedActivitiesDirect(const QStringList& activities)
{
    if (m_allowedActivities != activities) {
        m_allowedActivities = activities;
        markUnsaved();
        Q_EMIT allowedActivitiesChanged();
    }
}

void EditorController::toggleScreenAllowed(const QString& screenName)
{
    QStringList screens = m_allowedScreens;

    if (screens.isEmpty()) {
        for (const QString& s : m_availableScreenIds) {
            if (s != screenName) {
                screens.append(s);
            }
        }
        if (screens.isEmpty()) {
            return;
        }
    } else if (screens.contains(screenName)) {
        screens.removeAll(screenName);
    } else {
        screens.append(screenName);
        if (screens.size() >= m_availableScreenIds.size()) {
            screens.clear();
        }
    }

    setAllowedScreens(screens);
}

QString EditorController::screenDisplayName(const QString& screenIdOrName) const
{
    for (const QVariant& item : m_screenModel) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("id")).toString() == screenIdOrName) {
            const QString label = map.value(QStringLiteral("displayName")).toString();
            if (!label.isEmpty()) {
                return label;
            }
        }
    }

    for (QScreen* screen : QGuiApplication::screens()) {
        if (PhosphorScreens::ScreenIdentity::identifierFor(screen) == screenIdOrName
            || screen->name() == screenIdOrName) {
            const QString connectorName = screen->name();
            const QString mfr = screen->manufacturer();
            const QString mdl = screen->model();
            QString displayInfo;
            if (!mfr.isEmpty() && !mdl.isEmpty()) {
                displayInfo = mfr + QLatin1Char(' ') + mdl;
            } else if (!mfr.isEmpty()) {
                displayInfo = mfr;
            } else if (!mdl.isEmpty()) {
                displayInfo = mdl;
            }
            if (!displayInfo.isEmpty()) {
                return connectorName + QStringLiteral(" — ") + displayInfo;
            }
            return connectorName;
        }
    }

    if (screenIdOrName.contains(QLatin1Char(':'))) {
        const QStringList parts = screenIdOrName.split(QLatin1Char(':'));
        QStringList displayParts;
        for (int i = 0; i < qMin(2, parts.size()); ++i) {
            if (!parts[i].isEmpty()) {
                displayParts.append(parts[i]);
            }
        }
        if (!displayParts.isEmpty()) {
            return displayParts.join(QLatin1Char(' '));
        }
    }
    return screenIdOrName;
}

void EditorController::toggleDesktopAllowed(int desktop)
{
    QList<int> desktops = m_allowedDesktopsInt;

    if (desktops.isEmpty()) {
        for (int i = 1; i <= m_virtualDesktopCount; ++i) {
            if (i != desktop) {
                desktops.append(i);
            }
        }
        if (desktops.isEmpty()) {
            return;
        }
    } else if (desktops.contains(desktop)) {
        desktops.removeAll(desktop);
    } else {
        desktops.append(desktop);
        if (desktops.size() >= m_virtualDesktopCount) {
            desktops.clear();
        }
    }

    QVariantList varList;
    for (int d : desktops) {
        varList.append(d);
    }
    setAllowedDesktops(varList);
}

void EditorController::toggleActivityAllowed(const QString& activityId)
{
    QStringList activities = m_allowedActivities;

    if (activities.isEmpty()) {
        for (const QVariant& v : m_availableActivities) {
            const QVariantMap actMap = v.toMap();
            const QString id = actMap.value(QLatin1String("id")).toString();
            if (id != activityId) {
                activities.append(id);
            }
        }
        if (activities.isEmpty()) {
            return;
        }
    } else if (activities.contains(activityId)) {
        activities.removeAll(activityId);
    } else {
        activities.append(activityId);
        if (activities.size() >= m_availableActivities.size()) {
            activities.clear();
        }
    }

    setAllowedActivities(activities);
}

} // namespace Mullion
