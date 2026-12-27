// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShotController.h"

#include <MullionCore/EditorController.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QQuickWindow>

#include <cstdio>
#include <utility>

namespace Mullion {

ShotController::ShotController(QQuickWindow* window, EditorController* controller, QString outputPath, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_controller(controller)
    , m_outputPath(std::move(outputPath))
{
    m_overallTimer.setSingleShot(true);
    m_overallTimer.setInterval(OverallTimeoutMs);
    connect(&m_overallTimer, &QTimer::timeout, this, &ShotController::onOverallTimeout);

    m_frameFallbackTimer.setSingleShot(true);
    m_frameFallbackTimer.setInterval(FrameFallbackTimeoutMs);
    connect(&m_frameFallbackTimer, &QTimer::timeout, this, &ShotController::captureAndExit);
}

bool ShotController::start()
{
    if (!m_window || !m_controller || m_outputPath.isEmpty()) {
        std::fprintf(stderr, "mullion --shot: missing window, controller, or output path\n");
        return false;
    }

    connect(m_controller, &EditorController::ipcSettledChanged, this, &ShotController::checkReady,
            Qt::QueuedConnection);
    connect(m_controller, &EditorController::loadingChanged, this, &ShotController::checkReady, Qt::QueuedConnection);

    m_overallTimer.start();
    checkReady();
    return true;
}

void ShotController::checkReady()
{
    if (m_captured || m_waitingForFrames || !m_controller) {
        return;
    }
    if (!m_controller->isIpcSettled() || m_controller->isLoading()) {
        return;
    }
    armFrameWait();
}

void ShotController::armFrameWait()
{
    if (m_captured || m_waitingForFrames || !m_window) {
        return;
    }
    m_waitingForFrames = true;
    m_framesSwapped = 0;

    connect(m_window, &QQuickWindow::afterRendering, this, &ShotController::onFrameSwapped, Qt::QueuedConnection);
    m_frameFallbackTimer.start();
    m_window->update();
}

void ShotController::onFrameSwapped()
{
    if (m_captured || !m_window) {
        return;
    }
    ++m_framesSwapped;
    if (m_framesSwapped < RequiredFrames) {
        m_window->update();
        return;
    }
    captureAndExit();
}

void ShotController::onOverallTimeout()
{
    if (m_captured) {
        return;
    }
    if (!m_waitingForFrames) {
        m_captured = true;
        m_overallTimer.stop();
        m_frameFallbackTimer.stop();
        if (m_window) {
            disconnect(m_window, nullptr, this, nullptr);
        }
        if (m_controller) {
            disconnect(m_controller, nullptr, this, nullptr);
        }
        std::fprintf(stderr, "mullion --shot: timed out waiting for IPC and layout readiness\n");
        QCoreApplication::exit(1);
        return;
    }
    captureAndExit();
}

void ShotController::captureAndExit()
{
    if (m_captured) {
        return;
    }
    m_captured = true;
    m_overallTimer.stop();
    m_frameFallbackTimer.stop();
    if (m_window) {
        disconnect(m_window, nullptr, this, nullptr);
    }
    if (m_controller) {
        disconnect(m_controller, nullptr, this, nullptr);
    }

    if (!m_window) {
        std::fprintf(stderr, "mullion --shot: window closed before capture\n");
        QCoreApplication::exit(1);
        return;
    }

    const QFileInfo outInfo(m_outputPath);
    const QDir parentDir = outInfo.dir();
    if (!parentDir.exists() && !parentDir.mkpath(QStringLiteral("."))) {
        const QByteArray dirBytes = parentDir.path().toLocal8Bit();
        std::fprintf(stderr, "mullion --shot: failed to create directory %s\n", dirBytes.constData());
        QCoreApplication::exit(1);
        return;
    }

    const QImage image = m_window->grabWindow();
    if (image.isNull() || !image.save(m_outputPath)) {
        const QByteArray pathBytes = m_outputPath.toLocal8Bit();
        std::fprintf(stderr, "mullion --shot: failed to save screenshot to %s\n", pathBytes.constData());
        QCoreApplication::exit(1);
        return;
    }

    QCoreApplication::exit(0);
}

} // namespace Mullion
