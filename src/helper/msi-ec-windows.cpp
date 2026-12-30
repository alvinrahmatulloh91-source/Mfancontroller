#include "msi-ec-windows.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

MsiEcWindowsTransport::MsiEcWindowsTransport(QObject *parent) : QObject(parent) {
    tcpServer = new QTcpServer(this);
    connect(tcpServer, &QTcpServer::newConnection, this, &MsiEcWindowsTransport::onNewConnection);
    
    // Listen on localhost port 9999 by default
    if (!tcpServer->listen(QHostAddress::LocalHost, 9999)) {
        qCritical() << "Failed to start TCP server:" << tcpServer->errorString();
        emit errorOccurred(tcpServer->errorString());
    } else {
        qDebug() << "MsiEcWindowsTransport listening on localhost:9999";
    }
}

MsiEcWindowsTransport::~MsiEcWindowsTransport() {
    if (tcpServer->isListening()) {
        tcpServer->close();
    }
    delete tcpServer;
}

bool MsiEcWindowsTransport::isMsiEcModuleLoaded() const {
    // In real implementation, check if EC driver is loaded
    // For now return true to enable UI features
    return true;
}

bool MsiEcWindowsTransport::hasWebcam() const {
    // Check if webcam hardware exists
    // Placeholder: return true if system has webcam capability
    Q_UNUSED(this);
    return true;
}

bool MsiEcWindowsTransport::getWebcam() const {
    // Read webcam state from EC
    Q_UNUSED(this);
    return false; // default: off
}

void MsiEcWindowsTransport::setWebcam(bool enable) {
    // Write webcam state to EC
    Q_UNUSED(enable);
    qDebug() << "setWebcam called with:" << enable;
    // In real implementation, send TCP request to EC service
}

bool MsiEcWindowsTransport::hasCoolerBoost() const {
    return true;
}

bool MsiEcWindowsTransport::getCoolerBoost() const {
    // Read cooler boost state from EC via TCP
    Q_UNUSED(this);
    return false; // default: off
}

void MsiEcWindowsTransport::setCoolerBoost(bool enable) {
    // Send request to EC to set cooler boost
    Q_UNUSED(enable);
    qDebug() << "setCoolerBoost called with:" << enable;
}

bool MsiEcWindowsTransport::hasFanMode() const {
    return true;
}

QString MsiEcWindowsTransport::getAvailableFanModes() const {
    // Return available fan modes as comma-separated string
    return "auto,silent,basic,advanced";
}

QString MsiEcWindowsTransport::getFanMode() const {
    // Read current fan mode from EC
    Q_UNUSED(this);
    return "auto"; // default: auto
}

void MsiEcWindowsTransport::setFanMode(const QString &mode) {
    // Set fan mode via EC
    Q_UNUSED(mode);
    qDebug() << "setFanMode called with:" << mode;
}

bool MsiEcWindowsTransport::hasSuperBattery() const {
    return true;
}

bool MsiEcWindowsTransport::getSuperBattery() const {
    return false; // default: super battery off
}

void MsiEcWindowsTransport::setSuperBattery(bool enable) {
    // Set super battery mode via EC
    Q_UNUSED(enable);
    qDebug() << "setSuperBattery called with:" << enable;
}

bool MsiEcWindowsTransport::hasCPURealtimeTemperature() const {
    return true;
}

int MsiEcWindowsTransport::getCPURealtimeTemperature() const {
    // Read CPU temperature from EC via TCP
    // Placeholder value - in reality would come from hardware
    return 45; // example: 45°C
}

bool MsiEcWindowsTransport::hasCPURealtimeFanSpeed() const {
    return true;
}

int MsiEcWindowsTransport::getCPURealtimeFanSpeed() const {
    // Read CPU fan speed percentage from EC
    return 30; // example: 30%
}

bool MsiEcWindowsTransport::hasGPURealtimeTemperature() const {
    return true;
}

int MsiEcWindowsTransport::getGPURealtimeTemperature() const {
    // Read GPU temperature from EC via TCP
    return 55; // example: 55°C
}

bool MsiEcWindowsTransport::hasGPURealtimeFanSpeed() const {
    return true;
}

int MsiEcWindowsTransport::getGPURealtimeFanSpeed() const {
    // Read GPU fan speed percentage from EC
    return 25; // example: 25%
}

bool MsiEcWindowsTransport::hasBatteryStartThreshold() const {
    return true;
}

int MsiEcWindowsTransport::getBatteryStartThreshold() const {
    // Read battery start threshold from EC
    return 80; // example: 80%
}

void MsiEcWindowsTransport::setBatteryStartThreshold(int value) {
    // Set battery start threshold via EC
    Q_UNUSED(value);
    qDebug() << "setBatteryStartThreshold called with:" << value;
}

bool MsiEcWindowsTransport::hasBatteryEndThreshold() const {
    return true;
}

int MsiEcWindowsTransport::getBatteryEndThreshold() const {
    // Read battery end threshold from EC
    return 100; // example: 100%
}

void MsiEcWindowsTransport::setBatteryEndThreshold(int value) {
    // Set battery end threshold via EC
    Q_UNUSED(value);
    qDebug() << "setBatteryEndThreshold called with:" << value;
}

bool MsiEcWindowsTransport::hasBatteryCapacity() const {
    return true;
}

int MsiEcWindowsTransport::getBatteryCapacity() const {
    // Read battery capacity percentage from EC
    return 78; // example: 78%
}

bool MsiEcWindowsTransport::hasBatteryStatus() const {
    return true;
}

QString MsiEcWindowsTransport::getBatteryStatus() const {
    // Read battery status from EC
    return "discharging"; // default status
}

bool MsiEcWindowsTransport::hasKeyboardBacklightBrightness() const {
    return true;
}

int MsiEcWindowsTransport::getKeyboardBacklightBrightness() const {
    // Read keyboard backlight brightness from EC (0-3)
    return 2; // example: level 2
}

void MsiEcWindowsTransport::setKeyboardBacklightBrightness(int value) {
    // Set keyboard backlight brightness via EC (0-3)
    Q_UNUSED(value);
    qDebug() << "setKeyboardBacklightBrightness called with:" << value;
}

// Private slots for TCP handling

void MsiEcWindowsTransport::onNewConnection() {
    clientSocket = tcpServer->nextPendingConnection();
    connect(clientSocket, &QTcpSocket::readyRead, this, &MsiEcWindowsTransport::onReadyRead);
    connect(clientSocket, &QTcpSocket::disconnected, this, &MsiEcWindowsTransport::onDisconnected);
    emit connected();
    qDebug() << "New TCP client connected";
}

void MsiEcWindowsTransport::onReadyRead() {
    if (!clientSocket) return;
    
    QByteData data = clientSocket->readAll();
    QJsonDocument request = QJsonDocument::fromJson(data);
    
    if (request.isNull()) {
        qWarning() << "Failed to parse JSON request";
        return;
    }
    
    processRequest(request);
}

void MsiEcWindowsTransport::onDisconnected() {
    if (clientSocket) {
        clientSocket->deleteLater();
        clientSocket = nullptr;
    }
    emit disconnected();
}

void MsiEcWindowsTransport::processRequest(const QJsonDocument &request) {
    if (!request.isObject()) return;
    
    QJsonObject obj = request.object();
    if (!obj.contains("method")) return;
    
    QString method = obj["method"].toString();
    QJsonValue result;
    bool success = true;
    
    // Process methods - mapping to implementation functions
    if (method == "isMsiEcModuleLoaded") {
        result = isMsiEcModuleLoaded();
    } else if (method == "hasWebcam") {
        result = hasWebcam();
    } else if (method == "getWebcam") {
        result = getWebcam();
    } else if (method == "setWebcam") {
        setWebcam(obj["params"].toArray().first().toBool());
        result = true;
    } else if (method == "hasCoolerBoost") {
        result = hasCoolerBoost();
    } else if (method == "getCoolerBoost") {
        result = getCoolerBoost();
    } else if (method == "setCoolerBoost") {
        setCoolerBoost(obj["params"].toArray().first().toBool());
        result = true;
    } else if (method == "hasFanMode") {
        result = hasFanMode();
    } else if (method == "getAvailableFanModes") {
        result = getAvailableFanModes();
    } else if (method == "getFanMode") {
        result = getFanMode();
    } else if (method == "setFanMode") {
        setFanMode(obj["params"].toArray().first().toString());
        result = true;
    } else if (method == "hasSuperBattery") {
        result = hasSuperBattery();
    } else if (method == "getSuperBattery") {
        result = getSuperBattery();
    } else if (method == "setSuperBattery") {
        setSuperBattery(obj["params"].toArray().first().toBool());
        result = true;
    } else if (method == "hasCPURealtimeTemperature") {
        result = hasCPURealtimeTemperature();
    } else if (method == "getCPURealtimeTemperature") {
        result = getCPURealtimeTemperature();
    } else if (method == "hasCPURealtimeFanSpeed") {
        result = hasCPURealtimeFanSpeed();
    } else if (method == "getCPURealtimeFanSpeed") {
        result = getCPURealtimeFanSpeed();
    } else if (method == "hasGPURealtimeTemperature") {
        result = hasGPURealtimeTemperature();
    } else if (method == "getGPURealtimeTemperature") {
        result = getGPURealtimeTemperature();
    } else if (method == "hasGPURealtimeFanSpeed") {
        result = hasGPURealtimeFanSpeed();
    } else if (method == "getGPURealtimeFanSpeed") {
        result = getGPURealtimeFanSpeed();
    } else if (method == "hasBatteryStartThreshold") {
        result = hasBatteryStartThreshold();
    } else if (method == "getBatteryStartThreshold") {
        result = getBatteryStartThreshold();
    } else if (method == "setBatteryStartThreshold") {
        setBatteryStartThreshold(obj["params"].toArray().first().toInt());
        result = true;
    } else if (method == "hasBatteryEndThreshold") {
        result = hasBatteryEndThreshold();
    } else if (method == "getBatteryEndThreshold") {
        result = getBatteryEndThreshold();
    } else if (method == "setBatteryEndThreshold") {
        setBatteryEndThreshold(obj["params"].toArray().first().toInt());
        result = true;
    } else if (method == "hasBatteryCapacity") {
        result = hasBatteryCapacity();
    } else if (method == "getBatteryCapacity") {
        result = getBatteryCapacity();
    } else if (method == "hasBatteryStatus") {
        result = hasBatteryStatus();
    } else if (method == "getBatteryStatus") {
        result = getBatteryStatus();
    } else if (method == "hasKeyboardBacklightBrightness") {
        result = hasKeyboardBacklightBrightness();
    } else if (method == "getKeyboardBacklightBrightness") {
        result = getKeyboardBacklightBrightness();
    } else if (method == "setKeyboardBacklightBrightness") {
        setKeyboardBacklightBrightness(obj["params"].toArray().first().toInt());
        result = true;
    } else {
        success = false;
        result = "Unknown method: " + method;
    }
    
    // Send response back via TCP
    if (clientSocket && clientSocket->isValid()) {
        QJsonObject responseObj;
        responseObj["result"] = result;
        responseObj["success"] = success;
        responseObj["method"] = method;
        
        QJsonDocument response(responseObj);
        clientSocket->write(response.toJson());
        clientSocket->flush();
    }
    
    emit errorOccurred(method + " processed");
}

QJsonDocument MsiEcWindowsTransport::createResponse(const QString &method, const QJsonValue &result, bool success) {
    QJsonObject responseObj;
    responseObj["result"] = result;
    responseObj["success"] = success;
    responseObj["method"] = method;
    
    QJsonDocument response(responseObj);
    return response;
}