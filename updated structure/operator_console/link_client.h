#pragma once
#include "scenario_model.h"
#include <QHostAddress>
#include <QObject>
#include <QUdpSocket>
#include <QTimer>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

class LinkClient final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectionChanged)
    Q_PROPERTY(int secondsWithoutResponses READ secondsWithoutResponses NOTIFY connectionChanged)

public:
    LinkClient(ScenarioModel *model, const QString &host, quint16 port, QObject *parent = nullptr);

    bool connected() const;
    int secondsWithoutResponses() const;
    Q_INVOKABLE void start();

signals:
    void connectionChanged();

private:

    struct PendingScenario {
        std::int64_t id = 0;
        int totalParts = -1;
        std::map<int, std::string> parts;
        int attempts = 0;
    };

    void onReadyRead();
    void resolveProxyHost();
    void pollStatus();
    void sendRequest(const std::string &payload);
    void updateConnectionState();
    void startNextScenario();
    void requestScenario(std::int64_t id);
    void requestMissingParts(PendingScenario &pending);
    void retryPending();
    bool processResponse(const std::string &payload);
    bool processState(const std::string &payload);
    bool processData(const std::string &payload);
    bool processError(const std::string &payload);
    void assembleIfComplete(PendingScenario &pending);

    ScenarioModel *model_;
    QUdpSocket socket_;
    QString proxyHost_;
    QHostAddress proxyAddress_;
    quint16 proxyPort_;
    QTimer statusTimer_;
    QTimer downloadTimer_;
    QTimer connectionTimer_;

    std::int64_t newestAvailable_ = 0;
    std::int64_t nextId_ = 0;
    bool hasReceivedValidResponse_ = false;
    bool resolvingProxyHost_ = false;
    bool connected_ = false;
    std::optional<PendingScenario> pending_;
    int retryCooldownTicks_ = 0;
    int secondsWithoutResponses_ = 0;
};
