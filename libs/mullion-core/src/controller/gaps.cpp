// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"
#include "../helpers/VariantParsing.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/undo/commands/ToggleGeometryModeCommand.h>
#include <MullionCore/undo/commands/UpdateFixedGeometryCommand.h>
#include <MullionCore/undo/commands/UpdateFixedGeometryUnitCommand.h>
#include <MullionCore/undo/commands/UpdateFullScreenGeometryCommand.h>
#include <MullionCore/undo/commands/UpdateGapOverrideCommand.h>

#include <PhosphorIdentity/VirtualScreenId.h>
#include <PhosphorLayoutApi/AspectRatioClass.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>
#include <PhosphorProtocol/ServiceConstants.h>
#include <PhosphorScreens/ScreenIdentity.h>
#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QScreen>
#include <QtMath>

#include <utility>

namespace Mullion {

namespace {

QScreen* findTargetScreen(const QString& targetScreen)
{
    if (QScreen* screen = PhosphorScreens::ScreenIdentity::findByIdOrName(targetScreen)) {
        return screen;
    }
    return QGuiApplication::primaryScreen();
}

} // namespace

int EditorController::overlayDisplayMode() const
{
    return m_overlayDisplayMode;
}

bool EditorController::hasOverlayDisplayModeOverride() const
{
    return m_overlayDisplayMode >= 0;
}

int EditorController::globalOverlayDisplayMode() const
{
    return m_cachedGlobalOverlayDisplayMode;
}

void EditorController::setOverlayDisplayMode(int mode)
{
    mode = qBound(-1, mode, GapDefaults::OverlayDisplayModeMax);
    if (m_overlayDisplayMode != mode) {
        auto* cmd = new UpdateGapOverrideCommand(this, UpdateGapOverrideCommand::GapType::OverlayDisplayMode,
                                                 m_overlayDisplayMode, mode);
        m_undoController->push(cmd);
    }
}

void EditorController::setOverlayDisplayModeDirect(int mode)
{
    mode = qBound(-1, mode, GapDefaults::OverlayDisplayModeMax);
    if (m_overlayDisplayMode != mode) {
        m_overlayDisplayMode = mode;
        markUnsaved();
        Q_EMIT overlayDisplayModeChanged();
    }
}

void EditorController::clearOverlayDisplayModeOverride()
{
    setOverlayDisplayMode(-1);
}

bool EditorController::useFullScreenGeometry() const
{
    return m_useFullScreenGeometry;
}

void EditorController::setUseFullScreenGeometry(bool enabled)
{
    if (m_useFullScreenGeometry != enabled) {
        auto* cmd = new UpdateFullScreenGeometryCommand(this, m_useFullScreenGeometry, enabled);
        m_undoController->push(cmd);
    }
}

void EditorController::setUseFullScreenGeometryDirect(bool enabled)
{
    if (m_useFullScreenGeometry == enabled) {
        return;
    }
    const QSize previous = targetScreenSize();
    m_useFullScreenGeometry = enabled;
    markUnsaved();
    Q_EMIT useFullScreenGeometryChanged();
    republishTargetScreenSize(previous);
}

bool EditorController::fixedGeometryInDevicePixels() const
{
    return m_fixedGeometryInDevicePixels;
}

void EditorController::setFixedGeometryInDevicePixels(bool enabled)
{
    if (m_fixedGeometryInDevicePixels != enabled) {
        auto* cmd = new UpdateFixedGeometryUnitCommand(this, m_fixedGeometryInDevicePixels, enabled);
        m_undoController->push(cmd);
    }
}

void EditorController::setFixedGeometryInDevicePixelsDirect(bool enabled)
{
    if (m_fixedGeometryInDevicePixels == enabled) {
        return;
    }
    const QSize previous = targetScreenSize();
    m_fixedGeometryInDevicePixels = enabled;
    if (enabled) {
        ensureTargetScreenScale();
    }
    markUnsaved();
    Q_EMIT fixedGeometryInDevicePixelsChanged();
    republishTargetScreenSize(previous);
}

int EditorController::aspectRatioClass() const
{
    return m_aspectRatioClass;
}

void EditorController::setAspectRatioClass(int cls)
{
    if (cls < 0 || cls > static_cast<int>(PhosphorLayout::AspectRatioClass::Portrait)) {
        return;
    }
    if (m_aspectRatioClass != cls) {
        auto* cmd = new UpdateGapOverrideCommand(this, UpdateGapOverrideCommand::GapType::AspectRatioClass,
                                                 m_aspectRatioClass, cls);
        m_undoController->push(cmd);
    }
}

void EditorController::setAspectRatioClassDirect(int cls)
{
    if (cls < 0 || cls > static_cast<int>(PhosphorLayout::AspectRatioClass::Portrait)) {
        return;
    }
    if (m_aspectRatioClass != cls) {
        m_aspectRatioClass = cls;
        markUnsaved();
        Q_EMIT aspectRatioClassChanged();
    }
}

QSize EditorController::targetScreenSize() const
{
    const QSize logical = targetLogicalScreenSize();
    if (!m_fixedGeometryInDevicePixels || m_targetScreenScale <= 0.0) {
        return logical;
    }
    qreal ratioX = m_targetScreenScale;
    qreal ratioY = m_targetScreenScale;
    const QSize full = targetFullLogicalScreenSize();
    if (pixelSizeMatchesLogicalSize(m_targetScreenPixelSize, full, m_targetScreenScale)) {
        ratioX = static_cast<qreal>(m_targetScreenPixelSize.width()) / full.width();
        ratioY = static_cast<qreal>(m_targetScreenPixelSize.height()) / full.height();
    }
    return QSize(qRound(logical.width() * ratioX), qRound(logical.height() * ratioY));
}

QSize EditorController::targetFullLogicalScreenSize() const
{
    if (m_virtualScreenSize.isValid()) {
        return m_virtualScreenSize;
    }
    QScreen* screen = findTargetScreen(m_targetScreen);
    return screen ? screen->geometry().size() : QSize(1920, 1080);
}

QSize EditorController::targetLogicalScreenSize() const
{
    const QSize full = targetFullLogicalScreenSize();
    if (m_useFullScreenGeometry) {
        return full;
    }
    const int width = full.width() - m_insetLeft - m_insetRight;
    const int height = full.height() - m_insetTop - m_insetBottom;
    return (width > 0 && height > 0) ? QSize(width, height) : full;
}

int EditorController::insetLeft() const
{
    return m_insetLeft;
}

int EditorController::insetTop() const
{
    return m_insetTop;
}

int EditorController::insetRight() const
{
    return m_insetRight;
}

int EditorController::insetBottom() const
{
    return m_insetBottom;
}

void EditorController::setInsets(int left, int top, int right, int bottom, bool republishSize)
{
    if (m_insetLeft == left && m_insetTop == top && m_insetRight == right && m_insetBottom == bottom) {
        return;
    }
    const QSize previous = targetScreenSize();
    m_insetLeft = left;
    m_insetTop = top;
    m_insetRight = right;
    m_insetBottom = bottom;
    Q_EMIT usableAreaInsetsChanged();
    if (republishSize && !m_useFullScreenGeometry) {
        republishTargetScreenSize(previous);
    }
}

void EditorController::refreshUsableAreaInsets()
{
    refreshUsableAreaInsetsInternal(/*republishSync*/ true);
}

void EditorController::refreshUsableAreaInsetsInternal(bool republishSync)
{
    const QString requestedScreen = m_targetScreen;
    const quint64 generation = ++m_insetsRequestGeneration;
    QString screenId = m_targetScreen;
    const bool isVirtual = PhosphorIdentity::VirtualScreenId::isVirtual(screenId);

    QRect fullGeom;
    if (!isVirtual) {
        QScreen* screen = m_targetScreen.isEmpty() ? QGuiApplication::primaryScreen()
                                                   : PhosphorScreens::ScreenIdentity::findByIdOrName(m_targetScreen);
        if (screen) {
            fullGeom = screen->geometry();
            if (screenId.isEmpty()) {
                screenId = PhosphorScreens::ScreenIdentity::identifierFor(screen);
            }
        }
    }

    const QStringList variants =
        isVirtual ? QStringList{screenId} : PhosphorScreens::ScreenIdentity::variantsFor(screenId);

    bool appliedFromCache = false;
    for (const CachedScreen& info : std::as_const(m_cachedScreens)) {
        if (!isVirtual && (variants.contains(info.screen) || (!info.output.isEmpty() && variants.contains(info.output)))
            && info.geometry.isValid()) {
            const QRect ag = info.availableGeometry.isValid() ? info.availableGeometry : info.geometry;
            applyUsableAreaInsets(info.geometry, ag, requestedScreen, republishSync);
            appliedFromCache = true;
            break;
        }
        if (isVirtual) {
            for (const CachedScreenPart& part : info.parts) {
                if (part.screen == screenId && part.geometry.isValid()) {
                    const QRect ag = part.availableGeometry.isValid() ? part.availableGeometry : part.geometry;
                    applyUsableAreaInsets(part.geometry, ag, requestedScreen, republishSync);
                    appliedFromCache = true;
                    break;
                }
            }
            if (appliedFromCache) {
                break;
            }
        }
    }

    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        if (!appliedFromCache) {
            if (fullGeom.isValid()) {
                applyUsableAreaInsets(fullGeom, fullGeom, requestedScreen, republishSync);
            } else {
                setInsets(0, 0, 0, 0, republishSync);
            }
        }
        return;
    }

    m_ipcClient->call(
        PhosphorPlacementIpc::Target::Screens, QLatin1StringView("get"), QJsonArray{screenId}, this,
        [this, generation, requestedScreen, fullGeom, appliedFromCache](const PhosphorIpc::IpcReply& reply) {
            if (generation != m_insetsRequestGeneration) {
                return;
            }
            if (!reply.isError() && reply.result.isObject()) {
                if (const auto info = PhosphorPlacementIpc::ScreenInfo::fromJson(reply.result.toObject());
                    info && info->geometry.isValid()) {
                    const QRect ag = info->availableGeometry.isValid() ? info->availableGeometry : info->geometry;
                    applyUsableAreaInsets(info->geometry, ag, requestedScreen);
                    return;
                }
            }
            if (appliedFromCache) {
                return;
            }
            if (fullGeom.isValid()) {
                applyUsableAreaInsets(fullGeom, fullGeom, requestedScreen);
            } else {
                setInsets(0, 0, 0, 0);
            }
        });
}

void EditorController::applyUsableAreaInsets(const QRect& fullGeom, const QRect& hostAvailGeom,
                                             const QString& requestedScreen, bool republishSize)
{
    QRect availGeom = hostAvailGeom;

    if (availGeom == fullGeom && !PhosphorIdentity::VirtualScreenId::isVirtual(requestedScreen)) {
        QScreen* screen = requestedScreen.isEmpty() ? QGuiApplication::primaryScreen()
                                                    : PhosphorScreens::ScreenIdentity::findByIdOrName(requestedScreen);
        if (screen && screen->geometry() == fullGeom) {
            const QRect qtAvail = screen->availableGeometry();
            if (qtAvail != fullGeom && qtAvail.isValid()) {
                availGeom = qtAvail;
            }
        }
    }

    const int left = qMax(0, availGeom.left() - fullGeom.left());
    const int top = qMax(0, availGeom.top() - fullGeom.top());
    const int right = qMax(0, fullGeom.right() - availGeom.right());
    const int bottom = qMax(0, fullGeom.bottom() - availGeom.bottom());

    setInsets(left, top, right, bottom, republishSize);
}

void EditorController::toggleZoneGeometryMode(const QString& zoneId)
{
    if (!servicesReady("toggleZoneGeometryMode")) {
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for geometry mode toggle:" << zoneId;
        return;
    }

    const int oldMode = zone.value(::PhosphorZones::ZoneJsonKeys::GeometryMode, 0).toInt();
    const int newMode = (oldMode == 0) ? 1 : 0;

    const QSize screenSize = targetScreenSize();
    const qreal sw = screenSize.width();
    const qreal sh = screenSize.height();

    const QRectF oldRelGeo = m_zoneManager->extractZoneGeometry(zone);

    QRectF oldFixedGeo;
    if (zone.contains(::PhosphorZones::ZoneJsonKeys::FixedX)) {
        oldFixedGeo = m_zoneManager->extractFixedGeometry(zone);
    }

    QRectF newRelGeo = oldRelGeo;
    QRectF newFixedGeo = oldFixedGeo;

    if (newMode == 1) {
        newFixedGeo = QRectF(oldRelGeo.x() * sw, oldRelGeo.y() * sh, oldRelGeo.width() * sw, oldRelGeo.height() * sh);
    } else if (oldFixedGeo.isValid() && sw > 0 && sh > 0) {
        newRelGeo =
            QRectF(oldFixedGeo.x() / sw, oldFixedGeo.y() / sh, oldFixedGeo.width() / sw, oldFixedGeo.height() / sh);
    }

    auto* cmd =
        new ToggleGeometryModeCommand(this, zoneId, oldMode, newMode, oldRelGeo, newRelGeo, oldFixedGeo, newFixedGeo);
    m_undoController->push(cmd);
    markUnsaved();
}

void EditorController::updateZoneFixedGeometry(const QString& zoneId, qreal x, qreal y, qreal w, qreal h)
{
    if (!servicesReady("updateZoneFixedGeometry")) {
        return;
    }

    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(w) || !qIsFinite(h)) {
        qCWarning(lcMullion) << "Non-finite fixed zone geometry rejected:" << x << y << w << h;
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        return;
    }

    const QRectF oldFixed = m_zoneManager->extractFixedGeometry(zone);
    const QRectF oldRelative = m_zoneManager->extractZoneGeometry(zone);

    if (x != oldFixed.x()) {
        x = qMax(0.0, x);
    }
    if (y != oldFixed.y()) {
        y = qMax(0.0, y);
    }
    if (w != oldFixed.width()) {
        w = qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), w);
    }
    if (h != oldFixed.height()) {
        h = qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), h);
    }
    const QRectF newFixed(x, y, w, h);

    const QSizeF ss = m_zoneManager->effectiveScreenSizeF();
    const QRectF newRelative(x / ss.width(), y / ss.height(), w / ss.width(), h / ss.height());

    constexpr qreal tolerance = 0.5;
    if (qAbs(oldFixed.x() - newFixed.x()) < tolerance && qAbs(oldFixed.y() - newFixed.y()) < tolerance
        && qAbs(oldFixed.width() - newFixed.width()) < tolerance
        && qAbs(oldFixed.height() - newFixed.height()) < tolerance) {
        return;
    }

    auto* cmd = new UpdateFixedGeometryCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, oldFixed, newFixed,
                                               oldRelative, newRelative);
    m_undoController->push(cmd);
    markUnsaved();
}

void EditorController::applyZoneGeometryMode(const QString& zoneId, int mode, const QRectF& relativeGeo,
                                             const QRectF& fixedGeo)
{
    if (!m_zoneManager) {
        return;
    }

    if (m_zoneManager->findZoneIndex(zoneId) < 0) {
        return;
    }

    QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        return;
    }

    zone[::PhosphorZones::ZoneJsonKeys::GeometryMode] = mode;
    zone[::PhosphorZones::ZoneJsonKeys::X] = relativeGeo.x();
    zone[::PhosphorZones::ZoneJsonKeys::Y] = relativeGeo.y();
    zone[::PhosphorZones::ZoneJsonKeys::Width] = relativeGeo.width();
    zone[::PhosphorZones::ZoneJsonKeys::Height] = relativeGeo.height();

    if (mode == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed)) {
        if (fixedGeo.isValid()) {
            zone[::PhosphorZones::ZoneJsonKeys::FixedX] = fixedGeo.x();
            zone[::PhosphorZones::ZoneJsonKeys::FixedY] = fixedGeo.y();
            zone[::PhosphorZones::ZoneJsonKeys::FixedWidth] = fixedGeo.width();
            zone[::PhosphorZones::ZoneJsonKeys::FixedHeight] = fixedGeo.height();
        } else {
            const QSizeF ss = m_zoneManager->effectiveScreenSizeF();
            zone[::PhosphorZones::ZoneJsonKeys::FixedX] = relativeGeo.x() * ss.width();
            zone[::PhosphorZones::ZoneJsonKeys::FixedY] = relativeGeo.y() * ss.height();
            zone[::PhosphorZones::ZoneJsonKeys::FixedWidth] = relativeGeo.width() * ss.width();
            zone[::PhosphorZones::ZoneJsonKeys::FixedHeight] = relativeGeo.height() * ss.height();
        }
    } else {
        zone.remove(QString::fromLatin1(::PhosphorZones::ZoneJsonKeys::FixedX));
        zone.remove(QString::fromLatin1(::PhosphorZones::ZoneJsonKeys::FixedY));
        zone.remove(QString::fromLatin1(::PhosphorZones::ZoneJsonKeys::FixedWidth));
        zone.remove(QString::fromLatin1(::PhosphorZones::ZoneJsonKeys::FixedHeight));
    }

    m_zoneManager->setZoneData(zoneId, zone);
}

void EditorController::applyGlobalGapOverlayValues(const QVariantMap& values)
{
    m_gaps->applyGlobalSettings(values);

    const auto it = values.constFind(QString(EditorSettingKeys::OverlayDisplayMode));
    int newOverlay = GapDefaults::OverlayDisplayMode;
    if (it != values.constEnd()) {
        if (const auto parsed = VariantParsing::readExactInt(it.value());
            parsed && *parsed >= GapDefaults::OverlayDisplayModeMin && *parsed <= GapDefaults::OverlayDisplayModeMax) {
            newOverlay = *parsed;
        }
    }
    if (m_cachedGlobalOverlayDisplayMode != newOverlay) {
        m_cachedGlobalOverlayDisplayMode = newOverlay;
        Q_EMIT globalOverlayDisplayModeChanged();
    }
}

void EditorController::refreshGlobalGapOverlaySettings()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }
    static const QJsonArray kGapOverlayKeys = {
        QString(PhosphorProtocol::Service::SettingProperty::InnerGap),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGap),
        QString(PhosphorProtocol::Service::SettingProperty::UsePerSideOuterGap),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapTop),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapBottom),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapLeft),
        QString(PhosphorProtocol::Service::SettingProperty::OuterGapRight),
        QString(EditorSettingKeys::OverlayDisplayMode),
    };
    const quint64 gen = ++m_gapSettingsRequestGen;
    m_ipcClient->call(PhosphorPlacementIpc::Target::Settings, QLatin1StringView("get"), QJsonArray{kGapOverlayKeys},
                      this, [this, gen](const PhosphorIpc::IpcReply& reply) {
                          if (gen != m_gapSettingsRequestGen) {
                              return;
                          }
                          if (reply.isError() || !reply.result.isObject()) {
                              return;
                          }
                          applyGlobalGapOverlayValues(reply.result.toObject().toVariantMap());
                      });
}

} // namespace Mullion
