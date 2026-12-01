#pragma once

#include <QObject>
#include <QProcessEnvironment>
#include <QStringList>
#include <QVariantList>

// Chooses Grok Build or a local Hermes model and starts that session.
// Model ids are taken from Hermes' own visible-model list and are never
// passed through a shell.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString backend READ backend NOTIFY choiceChanged)
    Q_PROPERTY(QString model READ model NOTIFY choiceChanged)
    Q_PROPERTY(QString modelLabel READ modelLabel NOTIFY choiceChanged)
    Q_PROPERTY(QVariantList models READ models NOTIFY modelsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    explicit Backend(const QString &prefsPath, const QString &choicePath, QObject *parent = nullptr);

    QString backend() const { return m_backend; }
    QString model() const { return m_model; }
    QString modelLabel() const;
    QVariantList models() const;
    QString error() const { return m_error; }

    Q_INVOKABLE bool setBackend(const QString &name);
    Q_INVOKABLE bool setModel(const QString &value);
    Q_INVOKABLE void reload();
    Q_INVOKABLE QStringList plan() const;
    Q_INVOKABLE bool launch();

    void setHermesProgram(const QString &path) { m_hermesProgram = path; }
    void setLaunchProgram(const QString &path) { m_launchProgram = path; }
    void setGrokHomeProgram(const QString &path) { m_grokHomeProgram = path; }
    void setLegacyChoice(const QString &path) { m_legacyChoice = path; }

    static int runCli(const QStringList &args);

signals:
    void choiceChanged();
    void modelsChanged();
    void errorChanged();

private:
    struct Pair {
        QString provider;
        QString model;
    };
    struct Row {
        QString value;
        QString label;
        QString provider;
        QString model;
    };

    static QString placeName(const QString &provider);
    static std::optional<Pair> parsePair(const QString &text);
    bool allowed(const QString &provider, const QString &model) const;
    QList<Row> catalog() const;
    bool readChoice(const QString &path, QString *backend, QString *model) const;
    bool save() const;
    QString hermesProgram() const;
    QString grokHome() const;
    QProcessEnvironment launchEnvironment() const;

    QString m_prefsPath;
    QString m_choicePath;
    QString m_legacyChoice;
    QString m_hermesProgram;
    QString m_launchProgram = QStringLiteral("omarchy-launch-tui");
    QString m_grokHomeProgram = QStringLiteral("omarchy-agent-account-home");
    QString m_backend = QStringLiteral("grok");
    QString m_model = QStringLiteral("ollama-cloud::minimax-m3.1-flash");
    QString m_error;
    QList<Row> m_rows;
};
