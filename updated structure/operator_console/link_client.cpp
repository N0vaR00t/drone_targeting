#include "link_client.h"
#include "net_codec.h"
#include "scenario_record.h"
#include <QAbstractSocket>
#include <QDebug>
#include <QHostInfo>
#include <QNetworkDatagram>
#include <sstream>
#include <vector>

namespace {

constexpr int kStatusIntervalMs = 1000;
constexpr int kDownloadIntervalMs = 500;
constexpr int kConnectionTimeoutSeconds = 3;
constexpr int kMaxScenarioAttempts = 8;
constexpr int kRetryCooldownTicks = 4;

}

LinkClient::LinkClient(ScenarioModel *model, const QString &host, quint16 port, QObject *parent)

    : QObject(parent),
      model_(model),
      proxyHost_(host),
      proxyAddress_(QHostAddress(host)),
      proxyPort_(port)
{
    connect(&socket_, &QUdpSocket::readyRead, this, &LinkClient::onReadyRead);
    connect(&statusTimer_, &QTimer::timeout, this, &LinkClient::pollStatus);
    connect(&downloadTimer_, &QTimer::timeout, this, &LinkClient::retryPending);
    connect(&connectionTimer_, &QTimer::timeout, this, &LinkClient::updateConnectionState);

    statusTimer_.setInterval(kStatusIntervalMs);
    downloadTimer_.setInterval(kDownloadIntervalMs);
    connectionTimer_.setInterval(1000);
}

bool LinkClient::connected() const
{
    return connected_;
}

int LinkClient::secondsWithoutResponses() const
{
    return secondsWithoutResponses_;
}

void LinkClient::start()
{
    if (statusTimer_.isActive()) {
        return;
    }

    if (socket_.state() != QUdpSocket::BoundState) {

        if (!socket_.bind(QHostAddress::AnyIPv4, 0)) {
            return;
        }
    }

    pollStatus();
    statusTimer_.start();
    downloadTimer_.start();
    connectionTimer_.start();
}

void LinkClient::onReadyRead()
{
    while (socket_.hasPendingDatagrams()) {

        const QNetworkDatagram packet = socket_.receiveDatagram();
        const QByteArray datagram = packet.data();
        const qint64 size = datagram.size();

        if (size <= 0 || static_cast<std::size_t>(size) > net_codec::kMaxDatagram) {
            continue;
        }

        std::string payload;

        if (!net_codec::decode_datagram(
                std::string(datagram.constData(), datagram.size()),
                payload)) {
            continue;
        }

        if (!processResponse(payload)) {
            continue;
        }

        hasReceivedValidResponse_ = true;
        secondsWithoutResponses_ = 0;
        const bool wasConnected = connected_;
        connected_ = true;

        if (!wasConnected) {
            emit connectionChanged();
        }
        startNextScenario();
    }
}

void LinkClient::resolveProxyHost()
{
    if (resolvingProxyHost_ || !proxyAddress_.isNull() ||
        proxyHost_.isEmpty()) {
        return;
    }

    resolvingProxyHost_ = true;
    QHostInfo::lookupHost(

        proxyHost_, this, [this](const QHostInfo &info) {
            resolvingProxyHost_ = false;

            if (info.error() == QHostInfo::NoError) {

                for (const QHostAddress &address : info.addresses()) {

                    if (address.protocol() == QAbstractSocket::IPv4Protocol) {
                        proxyAddress_ = address;
                        pollStatus();
                        return;
                    }
                }
            }

            qWarning().noquote() << QStringLiteral("Помилка IPv4 proxy").arg(proxyHost_, info.errorString());
        });
}

void LinkClient::pollStatus()
{
    if (proxyAddress_.isNull()) {
        resolveProxyHost();
        return;
    }

    sendRequest("STATUS");
}

void LinkClient::sendRequest(const std::string &payload)
{
    if (proxyAddress_.isNull()) {
        return;
    }

    const std::string datagram = net_codec::encode_datagram(payload);
    socket_.writeDatagram(
        QByteArray(datagram.data(), static_cast<int>(datagram.size())),
        proxyAddress_, proxyPort_);
}

void LinkClient::updateConnectionState()
{
    ++secondsWithoutResponses_;
    const bool shouldBeConnected =
        hasReceivedValidResponse_ &&
        secondsWithoutResponses_ < kConnectionTimeoutSeconds;

    if (connected_ != shouldBeConnected) {
        connected_ = shouldBeConnected;
        emit connectionChanged();
    } else if (secondsWithoutResponses_ > 0) {
        emit connectionChanged();
    }
}

void LinkClient::startNextScenario()
{
    if (!connected_ || pending_ || retryCooldownTicks_ > 0 ||
        newestAvailable_ <= 0 || nextId_ > newestAvailable_) {
        return;
    }

    requestScenario(nextId_);
}

void LinkClient::requestScenario(std::int64_t id)
{
    pending_.emplace();
    pending_->id = id;
    pending_->attempts = 1;
    sendRequest("GET " + std::to_string(id) + " -1");
}

void LinkClient::requestMissingParts(PendingScenario &pending)
{
    if (pending.totalParts <= 0) {
        return;
    }

    for (int part = 0; part < pending.totalParts; ++part) {
        if (pending.parts.count(part) != 0) {
            continue;
        }
        sendRequest("GET " + std::to_string(pending.id) + " " + std::to_string(part));
    }
}

void LinkClient::retryPending()
{
    if (!connected_) {
        return;
    }

    if (!pending_) {
        if (retryCooldownTicks_ > 0) {
            --retryCooldownTicks_;
            return;
        }
        startNextScenario();
        return;
    }

    if (pending_->attempts >= kMaxScenarioAttempts) {
        pending_.reset();
        retryCooldownTicks_ = kRetryCooldownTicks;
        return;
    }

    ++pending_->attempts;

    if (pending_->totalParts < 0) {
        sendRequest("GET " + std::to_string(pending_->id) + " -1");
        return;
    }

    requestMissingParts(*pending_);
}

bool LinkClient::processResponse(const std::string &payload)
{
    std::istringstream input(payload);
    std::string tag;
    
    if (!(input >> tag)) {
        return false;
    }

    if (tag == "STATE") {
        return processState(payload);
    }

    if (tag == "DATA") {
        return processData(payload);
    }

    if (tag == "ERR") {
        return processError(payload);
    }

    return false;
}

bool LinkClient::processState(const std::string &payload)
{
    std::istringstream input(payload);
    std::string tag;
    std::string extra;
    std::int64_t oldest = 0;
    std::int64_t newest = 0;

    if (!(input >> tag >> oldest >> newest) || tag != "STATE" ||
        (input >> extra) ||
        oldest < 0 || newest < 0 ||
        ((oldest == 0) != (newest == 0)) ||
        (oldest > 0 && oldest > newest)) {
        return false;
    }

    newestAvailable_ = newest;
    if (oldest == 0 || newest == 0) {
        return true;
    }

    if (nextId_ == 0 || nextId_ < oldest) {
        nextId_ = oldest;
    }

    if (pending_ && pending_->id < oldest) {
        pending_.reset();
        nextId_ = oldest;
    }
    return true;
}

bool LinkClient::processData(const std::string &payload)
{
    std::istringstream input(payload);
    std::string tag;
    std::int64_t id = 0;
    int part = 0;
    int total = 0;
    std::string line;

    if (!(input >> tag >> id >> part >> total) || tag != "DATA" || id <= 0 ||
        part < 0 || total <= 0 || part >= total) {
        return false;
    }

    std::getline(input, line);
    if (!line.empty() && line.front() == ' ') {
        line.erase(line.begin());
    }

    if (line.empty()) {
        return false;
    }

    if (!pending_ || pending_->id != id) {
        return false;
    }

    if (pending_->totalParts < 0) {
        pending_->totalParts = total;
        
    } else if (pending_->totalParts != total) {
        pending_.reset();
        retryCooldownTicks_ = kRetryCooldownTicks;
        return false;
    }

    pending_->parts[part] = line;
    assembleIfComplete(*pending_);
    return true;
}

bool LinkClient::processError(const std::string &payload)
{
    std::istringstream input(payload);
    std::string tag;
    std::int64_t id = 0;
    std::string reason;
    std::string extra;

    if (!(input >> tag >> id >> reason) || tag != "ERR" || id <= 0 || (input >> extra) || (reason != "EXPIRED" && reason != "UNKNOWN")) {
        return false;
    }

    if (!pending_ || pending_->id != id) {
        return false;
    }

    pending_.reset();

    if (nextId_ == id) {
        ++nextId_;
    }
    return true;
}

void LinkClient::assembleIfComplete(PendingScenario &pending)
{
    if (pending.totalParts <= 0 ||
        static_cast<int>(pending.parts.size()) != pending.totalParts) {
        return;
    }

    std::vector<std::string> parts;
    parts.reserve(static_cast<std::size_t>(pending.totalParts));

    for (int i = 0; i < pending.totalParts; ++i) {
        const auto found = pending.parts.find(i);
        if (found == pending.parts.end()) {
            return;
        }
        parts.push_back(found->second);
    }

    ScenarioRecord record;

    if (!ScenarioRecord::fromParts(pending.id, parts, record)) {
        pending_.reset();
        retryCooldownTicks_ = kRetryCooldownTicks;
        return;
    }

    model_->addOrReplace(record);
    pending_.reset();
    ++nextId_;
}
