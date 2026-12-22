#include "link_client.h"
#include "scenario_model.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Operator Console"));
    app.setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("UDP operator console"));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption proxyHostOption(
        QStringList{QStringLiteral("host")},
        QStringLiteral("Proxy UDP host."),
        QStringLiteral("host"));

    const QCommandLineOption proxyPortOption(
        QStringList{QStringLiteral("port")},
        QStringLiteral("Proxy UDP port."),
        QStringLiteral("port"));

    parser.addOption(proxyHostOption);
    parser.addOption(proxyPortOption);
    parser.process(app);

    if (!parser.isSet(proxyHostOption) || !parser.isSet(proxyPortOption)) {
        QTextStream(stderr) << "Помилка: --host та --port обов'язкові.\n";
        return 1;
    }

    bool portOk = false;
    const quint16 proxyPort = static_cast<quint16>(parser.value(proxyPortOption).toUShort(&portOk));

    if (!portOk || proxyPort == 0) {
        QTextStream(stderr) << "Помилка: невірний UDP порт.\n";
        return 1;
    }

    ScenarioModel scenarioModel;
    LinkClient linkClient(&scenarioModel, parser.value(proxyHostOption), proxyPort);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("scenarioModel", &scenarioModel);
    engine.rootContext()->setContextProperty("linkClient", &linkClient);
    engine.loadFromModule("OperatorConsole", "Main");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    linkClient.start();
    return app.exec();
}