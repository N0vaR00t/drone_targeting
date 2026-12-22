#pragma once
#include "library.h"
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class SceneController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap result READ result NOTIFY resultChanged)
    Q_PROPERTY(QString resultText READ resultText NOTIFY resultChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit SceneController(QObject *parent = nullptr);

    QVariantMap result() const;
    QString resultText() const;
    QString error() const;

    Q_INVOKABLE void calculate(double altitude, double windX, double windY, const QVariantList &targets, const QString &model);
    Q_INVOKABLE void invalidate();

signals:
    void resultChanged();
    void errorChanged();

private:
    void setError(const QString &error);

    QVariantMap result_;
    QString resultText_;
    QString error_;
};
