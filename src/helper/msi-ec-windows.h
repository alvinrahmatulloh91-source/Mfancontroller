#ifndef MSI_EC_WINDOWS_H
#define MSI_EC_WINDOWS_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonDocument>
#include <QJsonObject>

/**
 * Windows-compatible transport layer replacing QDBusInterface.
 * Communicates with an EC via TCP socket instead of D-Bus.
 * Mimics the org.beardooverflow.msi_ec D-Bus interface methods.
 */
class MsiEcWindowsTransport : public QObject {
    Q_OBJECT
public:
    explicit MsiEcWindowsTransport(QObject *parent = nullptr);
    ~MsiEcWindowsTransport();

    // Q_INVOKABLE methods that mimic the D-Bus interface
    Q_INVOKABLE bool isMsiEcModuleLoaded() const;
    Q_INVOKABLE bool hasWebcam() const;
    Q_INVOKABLE bool getWebcam() const;
    Q_INVOKABLE void setWebcam(bool enable);
    Q_INVOKABLE bool hasCoolerBoost() const;
    Q_INVOKABLE bool getCoolerBoost() const;
    Q_INVOKABLE void setCoolerBoost(bool enable);
    Q_INVOKABLE bool hasFanMode() const;
    Q_INVOKABLE QString getAvailableFanModes() const;
    Q_INVOKABLE QString getFanMode() const;
    Q_INVOKABLE void setFanMode(const QString &mode);
    Q_INVOKABLE bool hasSuperBattery() const;
    Q_INVOKABLE bool getSuperBattery() const;
    Q_INVOKABLE void setSuperBattery(bool enable);
    Q_INVOKABLE bool hasCPURealtimeTemperature() const;
    Q_INVOKABLE int getCPURealtimeTemperature() const;
    Q_INVOKABLE bool hasCPURealtimeFanSpeed() const;
    Q_INVOKABLE int getCPURealtimeFanSpeed() const;
    Q_INVOKABLE bool hasGPURealtimeTemperature() const;
    Q_INVOKABLE int getGPURealtimeTemperature() const;
    Q_INVOKABLE bool hasGPURealtimeFanSpeed() const;
    Q_INVOKABLE int getGPURealtimeFanSpeed() const;
    Q_INVOKABLE bool hasBatteryStartThreshold() const;
    Q_INVOKABLE int getBatteryStartThreshold() const;
    Q_INVOKABLE void setBatteryStartThreshold(int value);
    Q_INVOKABLE bool hasBatteryEndThreshold() const;
    Q_INVOKABLE int getBatteryEndThreshold() const;
    Q_INVOKABLE void setBatteryEndThreshold(int value);
    Q_INVOKABLE bool hasBatteryCapacity() const;
    Q_INVOKABLE int getBatteryCapacity() const;
    Q_INVOKABLE bool hasBatteryStatus() const;
    Q_INVOKABLE QString getBatteryStatus() const;
    Q_INVOKABLE bool hasKeyboardBacklightBrightness() const;
    Q_INVOKABLE int getKeyboardBacklightBrightness() const;
    Q_INVOKABLE void setKeyboardBacklightBrightness(int value);

signals:
    void connected();
    void disconnected();
    void errorOccurred(QString message);
    Q_SLOT void onNewConnection();
    Q_SLOT void onReadyRead();

private:
    QTcpServer *tcpServer;
    QTcpSocket *clientSocket;
    void processRequest(const QJsonDocument &request);
    QJsonDocument createResponse(const QString &method, const QJsonValue &result, bool success);
};

#endif // MSI_EC_WINDOWS_H