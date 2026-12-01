// kpo-agent — start Grok Build, or local Hermes with a chosen model.

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QFile>
#include <QDir>
#include <memory>

#include "backend.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    const bool preview = !args.isEmpty() && args.first() == "preview";
    const bool open = args.isEmpty() || args.first() == "open" || preview;
    if (!open) {
        QCoreApplication app(argc, argv);
        app.setApplicationName("kpo-agent");
        return Backend::runCli(args);
    }
    if (preview)
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName("kpo-agent");
    app.setApplicationVersion("0.1.0");
    app.setDesktopFileName("kpo-agent");
    app.setWindowIcon(QIcon::fromTheme("kpo-agent"));

    QQuickStyle::setStyle("Material");

    // Preview shots use a fixed accent and language so the picture does not
    // depend on this machine's theme.
    QTemporaryDir previewDir;
    QString languageFile;
    if (preview && previewDir.isValid()) {
        QDir(previewDir.path()).mkpath("theme");
        QFile colors(previewDir.path() + "/theme/colors.toml");
        if (colors.open(QIODevice::WriteOnly))
            colors.write("accent = \"#FFD60A\"\n");
        languageFile = previewDir.path() + "/language";
        QFile language(languageFile);
        if (language.open(QIODevice::WriteOnly))
            language.write(args.value(2, "en").toUtf8() + "\n");
    }

    Translator translator(languageFile);
    app.installTranslator(&translator);

    Theme theme(preview ? previewDir.path() : QString());
    // Preview uses an empty catalog so the picture is not this machine's model list.
    std::unique_ptr<Backend> backend = preview
        ? std::make_unique<Backend>(previewDir.filePath("prefs.json"), previewDir.filePath("choice.json"))
        : std::make_unique<Backend>();
    if (preview && args.contains(QStringLiteral("hermes")))
        backend->setBackend(QStringLiteral("hermes"));

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", backend.get());
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (preview) {
        const QString path = args.value(1);
        if (path.isEmpty())
            return 1;
        QTimer::singleShot(150, &app, [&app, &engine, path] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            if (!window || !window->grabWindow().save(path))
                QCoreApplication::exit(1);
            else
                QCoreApplication::quit();
        });
    }

    return app.exec();
}
