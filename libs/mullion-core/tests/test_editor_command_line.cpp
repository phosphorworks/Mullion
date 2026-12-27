// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorCommandLine.h>

#include <QCoreApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTest>

using namespace Mullion;

class TestEditorCommandLine : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parsesStandardAndShotFlags()
    {
        EditorCommandLine cli;
        QVERIFY(cli.parse({QStringLiteral("mullion"), QStringLiteral("-s"), QStringLiteral("DP-2"),
                           QStringLiteral("-l"), QStringLiteral("layout-1"), QStringLiteral("--preview"),
                           QStringLiteral("--socket"), QStringLiteral("/tmp/custom.sock"), QStringLiteral("--shot"),
                           QStringLiteral("/tmp/out.png"), QStringLiteral("--size"), QStringLiteral("1280x720"),
                           QStringLiteral("--scheme"), QStringLiteral("dark")}));

        const EditorLaunchOptions opts = cli.options();
        QCOMPARE(opts.screenId, QStringLiteral("DP-2"));
        QCOMPARE(opts.layoutId, QStringLiteral("layout-1"));
        QVERIFY(!opts.createNew);
        QVERIFY(opts.preview);
        QVERIFY(opts.templateId.isEmpty());
        QVERIFY(!opts.newTemplate);
        QCOMPARE(opts.socketPath, QStringLiteral("/tmp/custom.sock"));
        QCOMPARE(opts.shotPath, QStringLiteral("/tmp/out.png"));
        QCOMPARE(opts.windowSize, QSize(1280, 720));
        QCOMPARE(opts.scheme, QStringLiteral("dark"));
    }

    void emptyArgumentsProduceDefaults()
    {
        EditorCommandLine cli;
        QVERIFY(cli.parse({}));
        QCOMPARE(cli.options(), EditorLaunchOptions{});
    }

    void rejectsUnknownFlagsAndMalformedSize()
    {
        {
            EditorCommandLine cli;
            QVERIFY(!cli.parse({QStringLiteral("mullion"), QStringLiteral("--not-a-flag")}));
            QVERIFY(!cli.errorText().isEmpty());
        }

        {
            EditorCommandLine cli;
            QVERIFY(!cli.parse({QStringLiteral("mullion"), QStringLiteral("--size"), QStringLiteral("badsize")}));
            QVERIFY(!cli.errorText().isEmpty());
        }

        {
            EditorCommandLine cli;
            QVERIFY(!cli.parse({QStringLiteral("mullion"), QStringLiteral("--size"), QStringLiteral("0x720")}));
            QVERIFY(!cli.errorText().isEmpty());
        }
    }

    void validatesAndNormalizesScheme()
    {
        for (const auto& pair : QList<QPair<QString, QString>>{
                 {QStringLiteral("auto"), QStringLiteral("auto")},
                 {QStringLiteral("DARK"), QStringLiteral("dark")},
                 {QStringLiteral("  Light  "), QStringLiteral("light")},
             }) {
            EditorCommandLine cli;
            QVERIFY(cli.parse({QStringLiteral("mullion"), QStringLiteral("--scheme"), pair.first}));
            QCOMPARE(cli.options().scheme, pair.second);
        }

        for (const QString& invalid : {QStringLiteral("sepia"), QStringLiteral(""), QStringLiteral("   ")}) {
            EditorCommandLine cli;
            QVERIFY(!cli.parse({QStringLiteral("mullion"), QStringLiteral("--scheme"), invalid}));
            QVERIFY(!cli.errorText().isEmpty());
        }
    }

    void processRejectsInvalidSizeAndScheme()
    {
        const QString exe = QCoreApplication::applicationFilePath();
        const auto runChild = [&](const QStringList& args) -> std::pair<int, QString> {
            QProcess proc;
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("MULLION_TEST_PROCESS_CLI"), QStringLiteral("1"));
            proc.setProcessEnvironment(env);
            proc.start(exe, args);
            if (!proc.waitForFinished(5000)) {
                proc.kill();
                proc.waitForFinished();
                return {-1, QStringLiteral("process timed out")};
            }
            if (proc.exitStatus() != QProcess::NormalExit) {
                return {-2, QStringLiteral("process exited abnormally")};
            }
            return {proc.exitCode(), QString::fromLocal8Bit(proc.readAllStandardError())};
        };

        {
            const auto [code, err] = runChild({QStringLiteral("--size"), QStringLiteral("1280x720"),
                                               QStringLiteral("--scheme"), QStringLiteral("Dark")});
            QCOMPARE(code, 0);
            QVERIFY(err.trimmed().isEmpty());
        }
        {
            const auto [code, err] = runChild({QStringLiteral("--size"), QStringLiteral("badsize")});
            QVERIFY(code > 0);
            QVERIFY(err.contains(QStringLiteral("--size")));
        }
        {
            const auto [code, err] = runChild({QStringLiteral("--scheme"), QStringLiteral("sepia")});
            QVERIFY(code > 0);
            QVERIFY(err.contains(QStringLiteral("--scheme")));
        }
    }

    void normalizesConflictingFlagsByPrecedence()
    {
        // --new overrides --layout and --preview
        {
            EditorCommandLine cli;
            QVERIFY(cli.parse({QStringLiteral("mullion"), QStringLiteral("--new"), QStringLiteral("--layout"),
                               QStringLiteral("layout-1"), QStringLiteral("--preview")}));
            QTest::ignoreMessage(QtWarningMsg,
                                 QRegularExpression(QStringLiteral("--preview and --new are mutually exclusive")));
            QTest::ignoreMessage(QtWarningMsg,
                                 QRegularExpression(QStringLiteral("--new and --layout are mutually exclusive")));
            const EditorLaunchOptions opts = cli.options();
            QVERIFY(opts.createNew);
            QVERIFY(opts.layoutId.isEmpty());
            QVERIFY(!opts.preview);
        }

        // --new-scrolling-template overrides --scrolling-template, --layout, --new, --preview
        {
            EditorCommandLine cli;
            QVERIFY(cli.parse({QStringLiteral("mullion"), QStringLiteral("--new-scrolling-template"),
                               QStringLiteral("-t"), QStringLiteral("tpl-1"), QStringLiteral("--layout"),
                               QStringLiteral("layout-1"), QStringLiteral("--preview")}));
            QTest::ignoreMessage(
                QtWarningMsg,
                QRegularExpression(QStringLiteral("--preview does not apply to scrolling-template launches")));
            QTest::ignoreMessage(QtWarningMsg,
                                 QRegularExpression(QStringLiteral("scrolling-template flags are mutually exclusive")));
            QTest::ignoreMessage(QtWarningMsg,
                                 QRegularExpression(QStringLiteral(
                                     "--new-scrolling-template and --scrolling-template are mutually exclusive")));
            const EditorLaunchOptions opts = cli.options();
            QVERIFY(opts.newTemplate);
            QVERIFY(opts.templateId.isEmpty());
            QVERIFY(!opts.createNew);
            QVERIFY(opts.layoutId.isEmpty());
            QVERIFY(!opts.preview);
        }
    }
};

int main(int argc, char** argv)
{
    if (qEnvironmentVariableIsSet("MULLION_TEST_PROCESS_CLI")) {
        QCoreApplication app(argc, argv);
        EditorCommandLine cli;
        cli.process(app);
        return 0;
    }
    QCoreApplication app(argc, argv);
    TestEditorCommandLine tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "test_editor_command_line.moc"
