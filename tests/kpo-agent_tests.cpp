#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

class KpoAgentTests : public QObject {
    Q_OBJECT

private slots:
    void defaultModelIsFirst()
    {
        QTemporaryDir dir;
        write(dir.filePath("prefs.json"),
              "{\"values\":{\"hermes.desktop.visible-models\":\"[\\\"opencode-free::big-model\\\",\\\"ollama-cloud::gemma4:31b\\\"]\"}}");
        Backend backend(dir.filePath("prefs.json"), dir.filePath("choice.json"));
        QCOMPARE(backend.model(), QString("ollama-cloud::minimax-m3.1-flash"));
        const QString label = backend.models().first().toMap().value("label").toString();
        QVERIFY(label.startsWith("Ollama Cloud"));
        QVERIFY(label.endsWith("minimax-m3.1-flash"));
        QVERIFY(backend.models().size() >= 3);
    }

    void rejectsModelOutsideTheCatalog()
    {
        QTemporaryDir dir;
        write(dir.filePath("prefs.json"), "{}");
        const QString evil = "ollama-cloud::minimax;touch /tmp/kpo-agent-pwned";
        Backend backend(dir.filePath("prefs.json"), dir.filePath("choice.json"));
        QVERIFY(!backend.setModel(evil));
        QVERIFY(!backend.plan().join(" ").contains("touch"));
        write(dir.filePath("choice.json"),
              QByteArray("{\"backend\":\"hermes\",\"model\":\"") + evil.toUtf8() + "\"}\n");
        backend.reload();
        QCOMPARE(backend.model(), QString("ollama-cloud::minimax-m3.1-flash"));
        QVERIFY(!QFile::exists("/tmp/kpo-agent-pwned"));
    }

    void hermesPlanUsesArgv()
    {
        QTemporaryDir dir;
        write(dir.filePath("prefs.json"), "{}");
        Backend backend(dir.filePath("prefs.json"), dir.filePath("choice.json"));
        backend.setHermesProgram(dir.filePath("hermes"));
        backend.setLaunchProgram(dir.filePath("launch"));
        QVERIFY(backend.setBackend("hermes"));
        const QStringList plan = backend.plan();
        QCOMPARE(plan.at(0), dir.filePath("launch"));
        QCOMPARE(plan.at(2), dir.filePath("hermes"));
        QCOMPARE(plan.mid(3), QStringList({"-m", "minimax-m3.1-flash", "--provider", "ollama-cloud", "--yolo"}));
    }

    void launchWritesArgvAndDoesNotUseAShell()
    {
        QTemporaryDir dir;
        write(dir.filePath("prefs.json"), "{}");
        const QString argsFile = dir.filePath("args");
        const QString script = dir.filePath("launch");
        write(script, "#!/bin/sh\nprintf '%s\\n' \"$0\" \"$@\" > '" + argsFile.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(script, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));

        Backend backend(dir.filePath("prefs.json"), dir.filePath("choice.json"));
        backend.setLaunchProgram(script);
        backend.setGrokHomeProgram(QString());
        QVERIFY(backend.setBackend("grok"));
        QVERIFY(backend.launch());
        QTRY_VERIFY(QFile::exists(argsFile));
        const QString text = QString::fromUtf8(read(argsFile));
        QVERIFY(text.contains("grok"));
        QVERIFY(text.contains("--permission-mode"));
        QVERIFY(!text.contains("bash"));
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.filePath("theme/colors.toml"), "accent = \"#112233\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.filePath("language"), dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.filePath("language"), "da\n");
        write(dir.filePath("da.json"), "{\"Model\": \"Model\", \"Shortcuts\": \"Genveje\"}");

        Translator translator(dir.filePath("language"), dir.path());
        QCOMPARE(translator.language(), QString("da"));
        QCOMPARE(translator.translate("Main", "Shortcuts"), QString("Genveje"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }

    static QByteArray read(const QString &path)
    {
        QFile file(path);
        file.open(QIODevice::ReadOnly);
        return file.readAll();
    }
};

QTEST_MAIN(KpoAgentTests)
#include "kpo-agent_tests.moc"
