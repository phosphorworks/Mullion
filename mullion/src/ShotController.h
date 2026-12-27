// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

class QQuickWindow;

namespace Mullion {

class EditorController;

/// Drives deterministic offscreen screenshot capture for `--shot`.
///
/// Waits until EditorController reports `ipcSettled && !loading`, then waits
/// two rendered frames (with a bounded timer fallback) before grabbing the
/// window to disk and exiting the application.
class ShotController : public QObject
{
    Q_OBJECT

public:
    explicit ShotController(QQuickWindow* window, EditorController* controller, QString outputPath,
                            QObject* parent = nullptr);

    [[nodiscard]] bool start();

private:
    void checkReady();
    void armFrameWait();
    void onFrameSwapped();
    void onOverallTimeout();
    void captureAndExit();

    static constexpr int OverallTimeoutMs = 5000;
    static constexpr int FrameFallbackTimeoutMs = 500;
    static constexpr int RequiredFrames = 2;

    QPointer<QQuickWindow> m_window;
    QPointer<EditorController> m_controller;
    QString m_outputPath;
    QTimer m_overallTimer;
    QTimer m_frameFallbackTimer;
    int m_framesSwapped = 0;
    bool m_waitingForFrames = false;
    bool m_captured = false;
};

} // namespace Mullion
