#include "scene_controller.h"
#include <cmath>
#include <sstream>

namespace {

bool parseTargetType(const QString &name, TargetType &type)
{
    if (name == QStringLiteral("PERSONNEL")) {
        type = TargetType::PERSONNEL;
    } else if (name == QStringLiteral("LOGISTICS")) {
        type = TargetType::LOGISTICS;
    } else if (name == QStringLiteral("APC")) {
        type = TargetType::APC;
    } else if (name == QStringLiteral("TANK")) {
        type = TargetType::TANK;
    } else if (name == QStringLiteral("RADAR")) {
        type = TargetType::RADAR;
    } else {
        return false;
    }
    return true;
}

}

SceneController::SceneController(QObject *parent) : QObject(parent)
{
}

QVariantMap SceneController::result() const
{
    return result_;
}

QString SceneController::resultText() const
{
    return resultText_;
}

QString SceneController::error() const
{
    return error_;
}

void SceneController::calculate(double altitude, double windX, double windY, const QVariantList &targetRecords, const QString &model)
{
    invalidate();

    if (!std::isfinite(altitude) || altitude <= 0.0) {
        setError(QStringLiteral("Висота має бути більше за 0."));
        return;
    }

    if (!std::isfinite(windX) || !std::isfinite(windY)) {
        setError(QStringLiteral("Введіть значення вітру."));
        return;
    }

    TrajectoryType trajectory;
    if (model == QStringLiteral("hover")) {
        trajectory = TrajectoryType::Hover;
    } else if (model == QStringLiteral("forward")) {
        trajectory = TrajectoryType::Forward;
    } else {
        setError(QStringLiteral("Оберіть модель."));
        return;
    }

    Scenario scenario{altitude, Vector2D(windX, windY), {}};

    for (const QVariant &recordValue : targetRecords) {
        const QVariantMap record = recordValue.toMap();

        bool xOk = false;
        bool yOk = false;
        bool hpOk = false;

        const double x = record.value(QStringLiteral("x")).toDouble(&xOk);
        const double y = record.value(QStringLiteral("y")).toDouble(&yOk);
        const double hp = record.value(QStringLiteral("hp")).toDouble(&hpOk);
        TargetType type;

        if (!xOk || !yOk || !hpOk || !std::isfinite(x) || !std::isfinite(y) ||
            !std::isfinite(hp) || hp < 1.0 ||
            !parseTargetType(record.value(QStringLiteral("type")).toString(), type)) {
            setError(QStringLiteral("Перевірте дані цілей."));
            return;
        }
        scenario.targets.push_back({type, Vector2D(x, y), hp});
    }

    if (scenario.targets.empty()) {
        setError(QStringLiteral("Додайте хоча б одну ціль."));
        return;
    }

    const CalculationResult calculation = ::calculate(scenario, trajectory);
    std::ostringstream output;

    if (!writeResult(output, calculation)) {
        setError(QStringLiteral("Не вдалося сформувати результат."));
        return;
    }

    result_ = {
        {QStringLiteral("impactX"), calculation.impact.getX()},
        {QStringLiteral("impactY"), calculation.impact.getY()},
        {QStringLiteral("releaseX"), calculation.release.getX()},
        {QStringLiteral("releaseY"), calculation.release.getY()},
        {QStringLiteral("weapon"), QString::fromStdString(calculation.weapon_name)},
        {QStringLiteral("radius"), calculation.weapon_radius}
    };
    resultText_ = QString::fromStdString(output.str()).trimmed();
    emit resultChanged();
}

void SceneController::invalidate()
{
    setError({});
    if (result_.isEmpty() && resultText_.isEmpty())
        return;
    result_.clear();
    resultText_.clear();
    emit resultChanged();
}

void SceneController::setError(const QString &error)
{
    if (error_ == error)
        return;
    error_ = error;
    emit errorChanged();
}
