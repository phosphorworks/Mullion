// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QSize>
#include <QString>
#include <QStringList>

namespace Mullion {

/// Parsed launch options for Mullion, shared by initial CLI startup and
/// forwarded single-instance activations.
struct MULLIONCORE_EXPORT EditorLaunchOptions
{
    QString screenId;
    QString layoutId;
    bool createNew = false;
    bool preview = false;
    QString templateId;
    bool newTemplate = false;
    QString socketPath;
    QString shotPath;
    QSize windowSize;
    QString scheme;

    bool operator==(const EditorLaunchOptions& other) const = default;
};

/// Resolves conflicting flag combinations with the editor's documented
/// precedence: newTemplate, then templateId, then createNew, then layoutId.
/// Preview applies only to layout launches.
[[nodiscard]] MULLIONCORE_EXPORT EditorLaunchOptions normalizeEditorLaunchOptions(const EditorLaunchOptions& raw);

/// Command-line parser for Mullion. Initial startup calls process() so --help,
/// --version, and unknown options exit as QCommandLineParser defines.
/// Forwarded activations call parse() so invalid arguments are logged and
/// ignored without stopping the running editor.
class MULLIONCORE_EXPORT EditorCommandLine
{
    Q_DECLARE_TR_FUNCTIONS(Mullion::EditorCommandLine)

public:
    EditorCommandLine();

    EditorCommandLine(const EditorCommandLine&) = delete;
    EditorCommandLine& operator=(const EditorCommandLine&) = delete;

    /// Parses the arguments of @p app. Exits on --help, --version, an unknown
    /// option, or an invalid --size or --scheme value.
    void process(const QCoreApplication& app);

    /// Parses @p arguments without exiting. Returns false when an option is
    /// unknown or malformed. An empty list parses with no options.
    [[nodiscard]] bool parse(const QStringList& arguments);

    /// Describes the parse error from the last parse() call.
    [[nodiscard]] QString errorText() const;

    /// Returns true when the parsed arguments include --help, -h, --version,
    /// or -v.
    [[nodiscard]] bool isHelpOrVersion() const;

    /// Returns the normalized launch options from the parsed arguments and
    /// logs warnings for mutually exclusive flags.
    [[nodiscard]] EditorLaunchOptions options() const;

private:
    [[nodiscard]] bool validateParsedOptions();

    QCommandLineParser m_parser;
    QCommandLineOption m_helpOption;
    QCommandLineOption m_versionOption;
    QCommandLineOption m_layoutIdOption;
    QCommandLineOption m_screenOption;
    QCommandLineOption m_newLayoutOption;
    QCommandLineOption m_previewOption;
    QCommandLineOption m_templateIdOption;
    QCommandLineOption m_newTemplateOption;
    QCommandLineOption m_socketOption;
    QCommandLineOption m_shotOption;
    QCommandLineOption m_sizeOption;
    QCommandLineOption m_schemeOption;
    QString m_errorText;
};

} // namespace Mullion
