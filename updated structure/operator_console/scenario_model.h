#pragma once

#include "scenario_record.h"

#include <QAbstractListModel>
#include <deque>

class ScenarioModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        ModelRole,
        AltitudeRole,
        WindXRole,
        WindYRole,
        ImpactXRole,
        ImpactYRole,
        ReleaseXRole,
        ReleaseYRole,
        WeaponRole,
        RadiusRole,
        DestroyedRole,
        ValueSumRole,
        WeaponPriceRole,
        NetRole,
        TargetsRole
    };
    Q_ENUM(Roles)

    explicit ScenarioModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE QVariantMap scenarioAt(int index) const;
    Q_INVOKABLE bool containsId(std::int64_t id) const;
    void addOrReplace(const ScenarioRecord &record);

private:
    std::deque<ScenarioRecord> records_;
};
