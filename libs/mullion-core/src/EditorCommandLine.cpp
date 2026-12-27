// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorCommandLine.h>

#include "Logging.h"

#include <QCoreApplication>

#include <cstdio>
#include <cstdlib>

namespace Mullion {

namespace {

QSize parseWindowSize(const QString& spec)
{
    const QString trimmed = spec.trimmed();
    qsizetype sep = trimmed.indexOf(QLatin1Char('x'));
    if (sep < 0) {
        sep = trimmed.indexOf(QLatin1Char('X'));
    }
    if (sep <= 0 || sep >= trimmed.size() - 1) {
        return {};
    }
    bool wOk = false;
    bool hOk = false;
    const int width = trimmed.left(sep).toInt(&wOk);
    const int height = trimmed.mid(sep + 1).toInt(&hOk);
    if (!wOk || !hOk || width <= 0 || height <= 0) {
        return {};
    }
    return QSize(width, height);
}

QString normalizeScheme(const QString& spec)
{
    const QString lowered = spec.trimmed().toLower();
    if (lowered == QLatin1String("auto") || lowered == QLatin1String("dark") || lowered == QLatin1String("light")) {
        return lowered;
    }
    return {};
}

} // namespace

EditorLaunchOptions normalizeEditorLaunchOptions(const EditorLaunchOptions& raw)
{
    EditorLaunchOptions result;
    result.screenId = raw.screenId;
    result.newTemplate = raw.newTemplate;
    result.templateId = result.newTemplate ? QString() : raw.templateId;
    const bool templateLaunch = result.newTemplate || !result.templateId.isEmpty();
    result.createNew = !templateLaunch && raw.createNew;
    result.layoutId = (templateLaunch || result.createNew) ? QString() : raw.layoutId;
    result.preview = raw.preview && !result.createNew && !templateLaunch;
    result.socketPath = raw.socketPath;
    result.shotPath = raw.shotPath;
    result.windowSize = raw.windowSize;
    result.scheme = raw.scheme;
    return result;
}

EditorCommandLine::EditorCommandLine()
    : m_helpOption(m_parser.addHelpOption())
    , m_versionOption(m_parser.addVersionOption())
    , m_layoutIdOption(QStringList{QStringLiteral("l"), QStringLiteral("layout")}, tr("Layout ID to edit"),
                       QStringLiteral("uuid"))
    , m_screenOption(QStringList{QStringLiteral("s"), QStringLiteral("screen")}, tr("Target screen name"),
                     QStringLiteral("name"))
    , m_newLayoutOption(QStringList{QStringLiteral("n"), QStringLiteral("new")}, tr("Create new layout"))
    , m_previewOption(QStringLiteral("preview"), tr("Open in read-only preview mode"))
    , m_templateIdOption(QStringList{QStringLiteral("t"), QStringLiteral("scrolling-template")},
                         tr("Scrolling template ID to edit"), QStringLiteral("uuid"))
    , m_newTemplateOption(QStringLiteral("new-scrolling-template"), tr("Create new scrolling template"))
    , m_socketOption(QStringLiteral("socket"), tr("Placement IPC socket path override"), QStringLiteral("path"))
    , m_shotOption(QStringLiteral("shot"), tr("Save a screenshot to path and exit"), QStringLiteral("path"))
    , m_sizeOption(QStringLiteral("size"), tr("Window size as WxH"), QStringLiteral("WxH"))
    , m_schemeOption(QStringLiteral("scheme"), tr("Color scheme override (auto, dark, light)"), QStringLiteral("name"))
{
    m_parser.setApplicationDescription(tr("Visual layout editor for PlasmaZones and Phosphor"));
    m_parser.addOptions({m_layoutIdOption, m_screenOption, m_newLayoutOption, m_previewOption, m_templateIdOption,
                         m_newTemplateOption, m_socketOption, m_shotOption, m_sizeOption, m_schemeOption});
}

void EditorCommandLine::process(const QCoreApplication& app)
{
    m_errorText.clear();
    m_parser.process(app);
    if (!validateParsedOptions()) {
        const QByteArray message = m_errorText.toLocal8Bit();
        std::fprintf(stderr, "%s\n", message.constData());
        std::exit(EXIT_FAILURE);
    }
}

bool EditorCommandLine::parse(const QStringList& arguments)
{
    m_errorText.clear();
    const bool ok = arguments.isEmpty() ? m_parser.parse({QStringLiteral("mullion")}) : m_parser.parse(arguments);
    if (!ok) {
        return false;
    }
    return validateParsedOptions();
}

bool EditorCommandLine::validateParsedOptions()
{
    if (m_parser.isSet(m_sizeOption)) {
        const QString sizeSpec = m_parser.value(m_sizeOption);
        if (!parseWindowSize(sizeSpec).isValid()) {
            m_errorText = tr("Invalid --size value (expected WxH with positive integers): %1").arg(sizeSpec);
            return false;
        }
    }
    if (m_parser.isSet(m_schemeOption)) {
        const QString schemeSpec = m_parser.value(m_schemeOption);
        if (normalizeScheme(schemeSpec).isEmpty()) {
            m_errorText = tr("Invalid --scheme value (expected auto, dark, or light): %1").arg(schemeSpec);
            return false;
        }
    }
    return true;
}

QString EditorCommandLine::errorText() const
{
    return !m_errorText.isEmpty() ? m_errorText : m_parser.errorText();
}

bool EditorCommandLine::isHelpOrVersion() const
{
    return m_parser.isSet(m_helpOption) || m_parser.isSet(m_versionOption);
}

EditorLaunchOptions EditorCommandLine::options() const
{
    const bool hasPreview = m_parser.isSet(m_previewOption);
    const bool hasNewLayout = m_parser.isSet(m_newLayoutOption);
    const bool hasLayoutId = m_parser.isSet(m_layoutIdOption);
    const bool hasTemplateId = m_parser.isSet(m_templateIdOption);
    const bool hasNewTemplate = m_parser.isSet(m_newTemplateOption);

    if (hasPreview && hasNewLayout) {
        qCWarning(lcMullion) << "--preview and --new are mutually exclusive. Ignoring --preview.";
    }
    if (hasPreview && (hasTemplateId || hasNewTemplate)) {
        qCWarning(lcMullion) << "--preview does not apply to scrolling-template launches. Ignoring --preview.";
    }
    if (hasNewLayout && hasLayoutId) {
        qCWarning(lcMullion) << "--new and --layout are mutually exclusive. Ignoring --layout.";
    }
    if ((hasTemplateId || hasNewTemplate) && (hasLayoutId || hasNewLayout)) {
        qCWarning(lcMullion) << "The scrolling-template flags are mutually exclusive with --layout and --new. Ignoring "
                                "the layout flags.";
    }
    if (hasNewTemplate && hasTemplateId) {
        qCWarning(lcMullion) << "--new-scrolling-template and --scrolling-template are mutually exclusive. Ignoring "
                                "--scrolling-template.";
    }

    EditorLaunchOptions raw;
    if (m_parser.isSet(m_screenOption)) {
        raw.screenId = m_parser.value(m_screenOption);
    }
    if (hasLayoutId) {
        raw.layoutId = m_parser.value(m_layoutIdOption);
    }
    raw.createNew = hasNewLayout;
    raw.preview = hasPreview;
    if (hasTemplateId) {
        raw.templateId = m_parser.value(m_templateIdOption);
    }
    raw.newTemplate = hasNewTemplate;
    if (m_parser.isSet(m_socketOption)) {
        raw.socketPath = m_parser.value(m_socketOption);
    }
    if (m_parser.isSet(m_shotOption)) {
        raw.shotPath = m_parser.value(m_shotOption);
    }
    if (m_parser.isSet(m_sizeOption)) {
        const QString sizeSpec = m_parser.value(m_sizeOption);
        raw.windowSize = parseWindowSize(sizeSpec);
        if (!raw.windowSize.isValid()) {
            qCWarning(lcMullion) << "Ignoring invalid --size value:" << sizeSpec;
        }
    }
    if (m_parser.isSet(m_schemeOption)) {
        const QString schemeSpec = m_parser.value(m_schemeOption);
        raw.scheme = normalizeScheme(schemeSpec);
        if (raw.scheme.isEmpty()) {
            qCWarning(lcMullion) << "Ignoring invalid --scheme value:" << schemeSpec;
        }
    }
    return normalizeEditorLaunchOptions(raw);
}

} // namespace Mullion
