#include "scene_controller.h"
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QObject>
#include <QRegularExpression>
#include <QStringList>
#include <QValidator>
#include <cmath>

namespace {

class HeightValidator final : public QValidator

{
public:
    using QValidator::QValidator;

    State validate(QString &input, int &position) const override
    {
        Q_UNUSED(position)

        if (input.isEmpty() || input == QStringLiteral(".")) {
            return Intermediate;
        }

        static const QRegularExpression decimalPattern(
            QStringLiteral(R"(\A(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)\z)"));

        if (!decimalPattern.match(input).hasMatch()) {
            return Invalid;
        }

        bool converted = false;
        const double height = QLocale::c().toDouble(input, &converted);

        if (!converted || !std::isfinite(height)) {
            return Invalid;
        }

        return height > 0.0 ? Acceptable : Intermediate;
    }
};

class WindValidator final : public QValidator

{
public:
    using QValidator::QValidator;

    State validate(QString &input, int &position) const override
    {
        Q_UNUSED(position)

        if (input.isEmpty() || input == QStringLiteral(".") ||
            input == QStringLiteral("+") || input == QStringLiteral("-") ||
            input == QStringLiteral("+.") || input == QStringLiteral("-.")) {
            return Intermediate;
        }

        static const QRegularExpression decimalPattern(QStringLiteral(R"(\A[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)\z)"));

        if (!decimalPattern.match(input).hasMatch()) {
            return Invalid;
        }

        bool converted = false;

        const double wind = QLocale::c().toDouble(input, &converted);
        if (!converted || !std::isfinite(wind)) {
            return Invalid;
        }

        return Acceptable;
    }
};

}

class TargetInputValidator final : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE QString validateStrength(const QString &strengthText) const
    {
        static const QRegularExpression strengthPattern(
            QStringLiteral(R"(\A(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)\z)"));

        if (!strengthPattern.match(strengthText).hasMatch()) {
            return QStringLiteral("HP цілі має бути більше за 0.");
        }

        bool converted = false;
        const double strength = QLocale::c().toDouble(strengthText, &converted);

        if (!converted || !std::isfinite(strength) || strength <= 0.0) {
            return QStringLiteral("HP цілі має бути більше за 0.");
        }
        return {};
    }

    Q_INVOKABLE QString validateTarget(const QString &xText, const QString &yText, const QString &strengthText, const QString &type) const
    {
        static const QRegularExpression coordinatePattern(
            QStringLiteral(R"(\A[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)\z)"));

        static const QStringList allowedTypes{
            QStringLiteral("PERSONNEL"), QStringLiteral("LOGISTICS"),
            QStringLiteral("APC"), QStringLiteral("TANK"), QStringLiteral("RADAR")};

        const auto parseFinite = [](const QString &text, const QRegularExpression &pattern, double &value) {

            if (!pattern.match(text).hasMatch()) {
                return false;
            }

            bool converted = false;
            value = QLocale::c().toDouble(text, &converted);
            return converted && std::isfinite(value);
        };

        double x = 0.0;
        double y = 0.0;

        if (!parseFinite(xText, coordinatePattern, x) ||
            !parseFinite(yText, coordinatePattern, y)) {
            return QStringLiteral("Введіть координати X та Y.");
        }

        const QString strengthError = validateStrength(strengthText);

        if (!strengthError.isEmpty())
            return strengthError;
        if (!allowedTypes.contains(type)) {
            return QStringLiteral("Оберіть тип цілі.");
        }

        return {};
    }
};

int main(int argc, char *argv[])

{
    QGuiApplication app(argc, argv);
    HeightValidator heightValidator;
    WindValidator windValidator;
    TargetInputValidator targetInputValidator;
    SceneController sceneController;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("heightValidator", &heightValidator);
    engine.rootContext()->setContextProperty("windValidator", &windValidator);
    engine.rootContext()->setContextProperty("targetInputValidator", &targetInputValidator);
    engine.rootContext()->setContextProperty("sceneController", &sceneController);
    engine.loadFromModule("DropTestApp", "Main");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

#include "main.moc"