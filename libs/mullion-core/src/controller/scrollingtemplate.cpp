// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/UndoController.h>

#include <PhosphorIpc/IpcProtocol.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorZones/ScrollingTemplate.h>

#include <QJsonArray>
#include <QJsonObject>
#include <QUuid>

#include <utility>

namespace Mullion {

void EditorController::setEditorModeInternal(int mode)
{
    if (m_editorMode == mode) {
        return;
    }
    m_editorMode = mode;
    setSelectedZoneIdsDirect({});
    if (m_multiZoneDragActive) {
        endMultiZoneDrag(/*commit*/ false);
    }
    dropPendingTargetScreen();
    Q_EMIT editorModeChanged();
}

void EditorController::beginTemplateSession(const QString& id, const QString& name, bool isNew,
                                            const QVariantMap& state, bool isSystem)
{
    cancelInFlightSave();
    setLoading(false);
    ++m_loadGen;
    ++m_launchCheckGen;
    ++m_editRevision;
    setEditorModeInternal(ModeScrollingTemplate);
    dropPendingTargetScreen();

    const QSize previousSize = targetScreenSize();
    const bool oldFixedUnit = std::exchange(m_fixedGeometryInDevicePixels, false);
    if (oldFixedUnit) {
        Q_EMIT fixedGeometryInDevicePixelsChanged();
    }
    if (targetScreenSize() != previousSize) {
        Q_EMIT targetScreenSizeChanged();
    }

    const QString oldLayoutId = m_layoutId;
    const QString oldLayoutName = m_layoutName;
    const bool oldUnsaved = m_hasUnsavedChanges;

    m_layoutId = id;
    m_layoutName = name;
    m_isNewLayout = isNew;
    m_hasUnsavedChanges = isNew;

    if (m_layoutId != oldLayoutId) {
        Q_EMIT layoutIdChanged();
    }
    if (m_layoutName != oldLayoutName) {
        Q_EMIT layoutNameChanged();
    }
    if (m_hasUnsavedChanges != oldUnsaved) {
        Q_EMIT hasUnsavedChangesChanged();
    }
    notifySavedIfChanged();

    m_scrollingTemplate->resetState(state, isSystem);

    if (m_undoController) {
        m_undoController->clear();
    }
}

void EditorController::createNewScrollingTemplate()
{
    PhosphorZones::ScrollingTemplate templ;
    templ.presetColumnWidths = {1.0 / 3.0, 0.5, 2.0 / 3.0, 0.75, 1.0};
    templ.presetWindowHeights = {1.0 / 3.0, 0.5, 2.0 / 3.0, 0.75, 1.0};
    beginTemplateSession(QUuid::createUuid().toString(), tr("New Template"), /*isNew*/ true,
                         EditorTemplateModel::stateFromTemplate(templ), /*isSystem*/ false);
}

void EditorController::loadScrollingTemplate(const QString& templateId)
{
    loadScrollingTemplateInternal(templateId, {});
}

void EditorController::loadScrollingTemplateInternal(const QString& templateId, std::function<void(bool)> onComplete)
{
    const QUuid id = QUuid::fromString(templateId);
    if (id.isNull()) {
        Q_EMIT layoutLoadFailed(tr("That template is no longer available."));
        if (onComplete) {
            onComplete(false);
        }
        return;
    }

    const quint64 loadGen = ++m_loadGen;
    ++m_launchCheckGen;
    setLoading(true);
    runWhenIpcSettled([this, loadGen, templateId, onComplete = std::move(onComplete)]() mutable {
        if (loadGen != m_loadGen) {
            return;
        }
        if (!m_ipcClient || !m_ipcClient->isConnected()) {
            setLoading(false);
            qCWarning(lcMullion) << "loadScrollingTemplate: placement host offline for" << templateId;
            Q_EMIT layoutLoadFailed(tr("Could not load template: placement host is offline."));
            if (onComplete) {
                onComplete(false);
            }
            return;
        }
        m_ipcClient->call(
            PhosphorPlacementIpc::Target::Layouts, QLatin1StringView("get"), QJsonArray{templateId}, this,
            [this, loadGen, templateId, onComplete = std::move(onComplete)](const PhosphorIpc::IpcReply& reply) {
                if (loadGen != m_loadGen) {
                    return;
                }
                setLoading(false);
                if (!reply.isError() && reply.result.isObject()) {
                    const QJsonObject obj = reply.result.toObject();
                    const QString kind = obj.value(QLatin1String("kind")).toString();
                    if (kind.isEmpty() || kind == PhosphorPlacementIpc::LayoutKind::Template) {
                        PhosphorZones::ScrollingTemplate templ = PhosphorZones::ScrollingTemplate::fromJson(obj);
                        templ.isSystem = obj.value(PhosphorZones::TemplateJsonKeys::IsSystem).toBool();
                        if (templ.isValid()) {
                            beginTemplateSession(templ.id.toString(), templ.name, /*isNew*/ false,
                                                 EditorTemplateModel::stateFromTemplate(templ), templ.isSystem);
                            if (onComplete) {
                                onComplete(true);
                            }
                            return;
                        }
                    }
                }
                qCWarning(lcMullion) << "loadScrollingTemplate: unknown template" << templateId;
                Q_EMIT layoutLoadFailed(tr("That template is no longer available."));
                if (onComplete) {
                    onComplete(false);
                }
            });
    });
}

void EditorController::saveScrollingTemplateNow(quint64 saveGen, quint64 editRevision)
{
    const QString saveName = clampName(m_layoutName.trimmed());
    const QJsonObject payload = m_scrollingTemplate->toWirePayload(m_layoutId, saveName);

    const auto finalizeSaved = [this, saveGen, editRevision, saveName, payload](const QString& savedId) {
        if (saveGen != m_saveGen) {
            return;
        }
        if (m_layoutId != savedId) {
            m_layoutId = savedId;
            Q_EMIT layoutIdChanged();
        }
        m_isNewLayout = false;
        m_scrollingTemplate->clearSystemFlag();
        const bool editedWhileSaving = (m_editRevision != editRevision);
        if (!editedWhileSaving) {
            if (m_layoutName != saveName) {
                m_layoutName = saveName;
                Q_EMIT layoutNameChanged();
            }
            const bool unsavedCleared = m_hasUnsavedChanges;
            m_hasUnsavedChanges = false;
            const PhosphorZones::ScrollingTemplate stored = PhosphorZones::ScrollingTemplate::fromJson(payload);
            m_scrollingTemplate->resetState(EditorTemplateModel::stateFromTemplate(stored), /*isSystem*/ false);
            if (m_undoController) {
                m_undoController->setClean();
            }
            if (unsavedCleared) {
                Q_EMIT hasUnsavedChangesChanged();
            }
            notifySavedIfChanged();
            Q_EMIT layoutSaved();
            finishSave(true);
            return;
        }
        if (!m_hasUnsavedChanges) {
            m_hasUnsavedChanges = true;
            Q_EMIT hasUnsavedChangesChanged();
        }
        notifySavedIfChanged();
        Q_EMIT layoutSaved();
        finishSave(false);
    };

    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        Q_EMIT layoutSaveFailed(tr("Could not save the template: placement host is offline."));
        finishSave(false);
        return;
    }

    QJsonObject wirePayload = payload;
    wirePayload.insert(QLatin1String("kind"), QString(PhosphorPlacementIpc::LayoutKind::Template));
    if (m_isNewLayout) {
        wirePayload.remove(QLatin1String("id"));
    }

    const bool wasExisting = !m_isNewLayout;
    m_ipcClient->call(
        PhosphorPlacementIpc::Target::Layouts, QLatin1StringView("save"), QJsonArray{wirePayload}, this,
        [this, saveGen, wirePayload, wasExisting, finalizeSaved](const PhosphorIpc::IpcReply& reply) {
            if (saveGen != m_saveGen) {
                return;
            }
            if (!reply.isError()) {
                const QString savedId = reply.result.toObject().value(QLatin1String("id")).toString();
                if (savedId.isEmpty()) {
                    Q_EMIT layoutSaveFailed(tr("The placement host refused the template. Check that it has a name."));
                    finishSave(false);
                    return;
                }
                finalizeSaved(savedId);
                return;
            }

            if (wasExisting && !reply.fromClient
                && reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::InvalidArg)
                && reply.errorDetail.value(QLatin1String(PhosphorIpc::ErrorDetail::Path)).toString()
                    == QLatin1String("id")) {
                QJsonObject recreated = wirePayload;
                recreated.remove(QLatin1String("id"));
                m_ipcClient->call(
                    PhosphorPlacementIpc::Target::Layouts, QLatin1StringView("save"), QJsonArray{recreated}, this,
                    [this, saveGen, finalizeSaved](const PhosphorIpc::IpcReply& retryReply) {
                        if (saveGen != m_saveGen) {
                            return;
                        }
                        if (!retryReply.isError()) {
                            const QString savedId = retryReply.result.toObject().value(QLatin1String("id")).toString();
                            if (!savedId.isEmpty()) {
                                finalizeSaved(savedId);
                                return;
                            }
                        }
                        qCWarning(lcMullion) << "saveScrollingTemplate: recreate failed" << retryReply.errorCode
                                             << retryReply.errorMessage;
                        Q_EMIT layoutSaveFailed(tr("Could not save the template."));
                        finishSave(false);
                    });
                return;
            }

            qCWarning(lcMullion) << "saveScrollingTemplate: host error" << reply.errorCode << reply.errorMessage;
            if (!reply.fromClient && reply.errorCode == QLatin1StringView(PhosphorIpc::ErrorCode::InvalidArg)) {
                Q_EMIT layoutSaveFailed(tr("The placement host refused the template. Check that it has a name."));
            } else {
                Q_EMIT layoutSaveFailed(tr("Could not save the template."));
            }
            finishSave(false);
        });
}

} // namespace Mullion
