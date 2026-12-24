#include "scenario_model.h"
#include <QVariantList>
#include <QVariantMap>

namespace {
    
constexpr int kCapacity = 16;
}

ScenarioModel::ScenarioModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int ScenarioModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(records_.size());
}

QVariant ScenarioModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() ||
        index.row() < 0 ||
        index.row() >= static_cast<int>(records_.size())) {
        return {};
    }

    const ScenarioRecord &record = records_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case IdRole:
        return QVariant::fromValue(record.id);
    case ModelRole:
        return QString::fromStdString(record.model);
    case AltitudeRole:
        return record.altitude;
    case WindXRole:
        return record.windX;
    case WindYRole:
        return record.windY;
    case ImpactXRole:
        return record.impactX;
    case ImpactYRole:
        return record.impactY;
    case ReleaseXRole:
        return record.releaseX;
    case ReleaseYRole:
        return record.releaseY;
    case WeaponRole:
        return QString::fromStdString(record.weapon);
    case RadiusRole:
        return record.radius;
    case DestroyedRole:
        return record.destroyed;
    case ValueSumRole:
        return record.valueSum;
    case WeaponPriceRole:
        return record.weaponPrice;
    case NetRole:
        return record.net;
    case TargetsRole:
        return scenarioAt(index.row()).value(QStringLiteral("targets"));
    default:
        return {};
    }
}

QHash<int, QByteArray> ScenarioModel::roleNames() const
{
    return {

        {IdRole, "scenarioId"},
        {ModelRole, "trajectoryModel"},
        {AltitudeRole, "altitude"},
        {WindXRole, "windX"},
        {WindYRole, "windY"},
        {ImpactXRole, "impactX"},
        {ImpactYRole, "impactY"},
        {ReleaseXRole, "releaseX"},
        {ReleaseYRole, "releaseY"},
        {WeaponRole, "weapon"},
        {RadiusRole, "radius"},
        {DestroyedRole, "destroyed"},
        {ValueSumRole, "valueSum"},
        {WeaponPriceRole, "weaponPrice"},
        {NetRole, "net"},
        {TargetsRole, "targets"}
    };
}

QVariantMap ScenarioModel::scenarioAt(int index) const
{

    if (index < 0 || index >= static_cast<int>(records_.size())) {
        return {};
    }

    const ScenarioRecord &record = records_[static_cast<std::size_t>(index)];
    QVariantList targets;

    for (const ScenarioTarget &target : record.targets) {
        targets.append(QVariantMap{

            {QStringLiteral("type"), QString::fromStdString(target.type)},
            {QStringLiteral("x"), target.x},
            {QStringLiteral("y"), target.y},
            {QStringLiteral("hp"), target.hp}
        });
    }

    return {

        {QStringLiteral("id"), QVariant::fromValue(record.id)},
        {QStringLiteral("model"), QString::fromStdString(record.model)},
        {QStringLiteral("altitude"), record.altitude},
        {QStringLiteral("windX"), record.windX},
        {QStringLiteral("windY"), record.windY},
        {QStringLiteral("impactX"), record.impactX},
        {QStringLiteral("impactY"), record.impactY},
        {QStringLiteral("releaseX"), record.releaseX},
        {QStringLiteral("releaseY"), record.releaseY},
        {QStringLiteral("weapon"), QString::fromStdString(record.weapon)},
        {QStringLiteral("radius"), record.radius},
        {QStringLiteral("destroyed"), record.destroyed},
        {QStringLiteral("valueSum"), record.valueSum},
        {QStringLiteral("weaponPrice"), record.weaponPrice},
        {QStringLiteral("net"), record.net},
        {QStringLiteral("targets"), targets}
    };
}

bool ScenarioModel::containsId(std::int64_t id) const
{
    for (const ScenarioRecord &record : records_) {
        if (record.id == id) {
            return true;
        }
    }
    return false;
}

void ScenarioModel::addOrReplace(const ScenarioRecord &record)
{
    for (std::size_t i = 0; i < records_.size(); ++i) {
        if (records_[i].id == record.id) {
            records_[i] = record;
            const QModelIndex changed = index(static_cast<int>(i), 0);
            emit dataChanged(changed, changed);
            return;
        }
    }

    beginInsertRows({}, 0, 0);
    records_.push_front(record);
    endInsertRows();

    if (records_.size() > kCapacity) {
        const int lastRow = static_cast<int>(records_.size()) - 1;
        beginRemoveRows({}, lastRow, lastRow);
        records_.pop_back();
        endRemoveRows();
    }
}
