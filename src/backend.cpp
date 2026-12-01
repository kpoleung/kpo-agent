#include "backend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>
#include <optional>

namespace {
const QString kDefaultProvider = QStringLiteral("ollama-cloud");
const QString kDefaultModel = QStringLiteral("minimax-m3.1-flash");
}

Backend::Backend(QObject *parent)
    : Backend(QDir::homePath() + "/.hermes/ui-preferences.json",
              QDir::homePath() + "/.config/kpo-agent/launch.json", parent) {
    m_legacyChoice = QDir::homePath() + "/.config/omarchy/plugins/kpo.agents/launch.json";
    reload();
}

Backend::Backend(const QString &prefsPath, const QString &choicePath, QObject *parent)
    : QObject(parent), m_prefsPath(prefsPath), m_choicePath(choicePath) {
    reload();
}

QString Backend::placeName(const QString &provider) {
    if (provider == "ollama-cloud")
        return QStringLiteral("Ollama Cloud");
    if (provider == "opencode-free")
        return QStringLiteral("OpenCode Free");
    return provider;
}

std::optional<Backend::Pair> Backend::parsePair(const QString &text) {
    static const QRegularExpression expression(
        QStringLiteral("^([a-z0-9][a-z0-9._-]{0,40})::([A-Za-z0-9][A-Za-z0-9._:/-]{0,80})$"));
    const auto match = expression.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    return Pair{match.captured(1), match.captured(2)};
}

bool Backend::allowed(const QString &provider, const QString &model) const {
    const QString value = provider + "::" + model;
    for (const auto &row : m_rows)
        if (row.value == value)
            return true;
    return false;
}

QList<Backend::Row> Backend::catalog() const {
    QStringList found{kDefaultProvider + "::" + kDefaultModel};
    QFile file(m_prefsPath);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject values = QJsonDocument::fromJson(file.readAll()).object().value("values").toObject();
        for (const char *key : {"hermes.desktop.visible-models", "hermes.desktop.known-models"}) {
            const QJsonValue blob = values.value(QLatin1String(key));
            QJsonArray items;
            if (blob.isString())
                items = QJsonDocument::fromJson(blob.toString().toUtf8()).array();
            else if (blob.isArray())
                items = blob.toArray();
            int seen = 0;
            for (const auto &item : items) {
                if (seen++ >= 80)
                    break;
                if (item.isString() && parsePair(item.toString()))
                    found.append(item.toString());
            }
        }
    }

    QList<Row> rows;
    QSet<QString> seen;
    for (const auto &item : found) {
        if (seen.contains(item))
            continue;
        const auto pair = parsePair(item);
        if (!pair)
            continue;
        seen.insert(item);
        rows.append(Row{item, placeName(pair->provider) + " · " + pair->model, pair->provider, pair->model});
        if (rows.size() >= 40)
            break;
    }
    return rows;
}

bool Backend::readChoice(const QString &path, QString *backend, QString *model) const {
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    const QString name = object.value("backend").toString();
    if (name == "grok" || name == "hermes")
        *backend = name;
    const auto pair = parsePair(object.value("model").toString());
    if (pair && allowed(pair->provider, pair->model))
        *model = pair->provider + "::" + pair->model;
    return true;
}

void Backend::reload() {
    m_rows = catalog();
    QString backend = QStringLiteral("grok");
    QString model = kDefaultProvider + "::" + kDefaultModel;
    if (!readChoice(m_choicePath, &backend, &model))
        readChoice(m_legacyChoice, &backend, &model);
    m_backend = backend;
    m_model = model;
    emit modelsChanged();
    emit choiceChanged();
}

QString Backend::modelLabel() const {
    for (const auto &row : m_rows)
        if (row.value == m_model)
            return row.label;
    return m_model;
}

QVariantList Backend::models() const {
    QVariantList list;
    for (const auto &row : m_rows) {
        QVariantMap map;
        map.insert("value", row.value);
        map.insert("label", row.label);
        list.append(map);
    }
    return list;
}

bool Backend::save() const {
    const auto pair = parsePair(m_model);
    if ((m_backend != "grok" && m_backend != "hermes") || !pair || !allowed(pair->provider, pair->model))
        return false;
    QDir().mkpath(QFileInfo(m_choicePath).absolutePath());
    QSaveFile file(m_choicePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QJsonObject object{{"backend", m_backend}, {"model", m_model}};
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return file.commit();
}

bool Backend::setBackend(const QString &name) {
    if (name != "grok" && name != "hermes")
        return false;
    m_backend = name;
    m_error.clear();
    const bool ok = save();
    emit choiceChanged();
    emit errorChanged();
    return ok;
}

bool Backend::setModel(const QString &value) {
    const auto pair = parsePair(value);
    if (!pair || !allowed(pair->provider, pair->model))
        return false;
    m_model = value;
    m_error.clear();
    const bool ok = save();
    emit choiceChanged();
    emit errorChanged();
    return ok;
}

QString Backend::hermesProgram() const {
    if (!m_hermesProgram.isEmpty())
        return m_hermesProgram;
    const QString local = QDir::homePath() + "/.local/bin/hermes";
    if (QFileInfo(local).isExecutable())
        return local;
    return QStringLiteral("hermes");
}

QStringList Backend::plan() const {
    if (m_backend == "grok") {
        return {m_launchProgram, QStringLiteral("--app-id=org.omarchy.agent"), QStringLiteral("grok"),
                QStringLiteral("--permission-mode"), QStringLiteral("bypassPermissions")};
    }
    const auto pair = parsePair(m_model);
    if (m_backend != "hermes" || !pair || !allowed(pair->provider, pair->model))
        return {};
    return {m_launchProgram, QStringLiteral("--app-id=org.omarchy.agent"), hermesProgram(),
            QStringLiteral("-m"), pair->model, QStringLiteral("--provider"), pair->provider,
            QStringLiteral("--yolo")};
}

QString Backend::grokHome() const {
    if (m_grokHomeProgram.isEmpty())
        return {};
    QProcess process;
    process.start(m_grokHomeProgram, {"grok"});
    if (!process.waitForFinished(5000) || process.exitCode() != 0)
        return {};
    const QString home = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (home.contains('\n') || home.contains('\r'))
        return {};
    return home;
}

QProcessEnvironment Backend::launchEnvironment() const {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (m_backend == "hermes") {
        env.remove("HERMES_SESSION_SOURCE");
        return env;
    }
    env.remove("GROK_HOME");
    const QString home = grokHome();
    env.insert("OMARCHY_AGENT_GROK_HOME", home);
    if (!home.isEmpty())
        env.insert("GROK_HOME", home);
    return env;
}

bool Backend::launch() {
    const QStringList argv = plan();
    if (argv.isEmpty()) {
        m_error = tr("Could not start. The model is not in the Hermes list.");
        emit errorChanged();
        return false;
    }
    QProcess process;
    process.setProgram(argv.first());
    process.setArguments(argv.mid(1));
    process.setProcessEnvironment(launchEnvironment());
    if (!process.startDetached()) {
        m_error = tr("Could not start %1.").arg(argv.first());
        emit errorChanged();
        return false;
    }
    m_error.clear();
    emit errorChanged();
    return true;
}

int Backend::runCli(const QStringList &args) {
    Backend backend;
    const QString action = args.value(0);
    if (action == "show") {
        QJsonArray options;
        for (const auto &row : backend.models()) {
            const QVariantMap map = row.toMap();
            options.append(QJsonObject{{"value", map.value("value").toString()},
                                       {"label", map.value("label").toString()}});
        }
        const QJsonObject object{{"backend", backend.backend()}, {"model", backend.model()}, {"options", options}};
        QTextStream(stdout) << QJsonDocument(object).toJson(QJsonDocument::Compact) << "\n";
        return 0;
    }
    if (action == "save") {
        if (args.size() != 4)
            return 1;
        const QString name = args.at(1);
        const QString value = args.at(2) + "::" + args.at(3);
        if (!backend.setModel(value) || !backend.setBackend(name))
            return 1;
        return 0;
    }
    if (action == "plan" || action == "launch") {
        if (args.size() >= 2) {
            if (args.at(1) == "grok") {
                if (!backend.setBackend("grok"))
                    return 1;
            } else if (args.at(1) == "hermes" && args.size() == 4) {
                if (!backend.setModel(args.at(2) + "::" + args.at(3)) || !backend.setBackend("hermes"))
                    return 1;
            } else {
                return 1;
            }
        }
        const QStringList argv = backend.plan();
        if (argv.isEmpty())
            return 1;
        if (action == "plan") {
            QJsonArray array;
            for (const auto &part : argv)
                array.append(part);
            QTextStream(stdout) << QJsonDocument(array).toJson(QJsonDocument::Compact) << "\n";
            return 0;
        }
        return backend.launch() ? 0 : 1;
    }
    return 1;
}
