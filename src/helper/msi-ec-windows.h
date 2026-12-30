#ifndef MSI_EC_WINDOWS_H
#define MSI_EC_WINDOWS_H

#include <QObject>
#include <QString>
#include <QByteArray>

// In-process Windows backend replacing the Linux D-Bus /msi-ec interface.
// Battery capacity/status use the real Win32 API (GetSystemPowerStatus).
// EC-only values (temperatures, fan speeds, thresholds, backlight) currently
// return stateful placeholders, because writing to the MSI EC on Windows
// requires a signed kernel driver / IO-port driver, which does not exist yet.
// Setters store the value so the UI reflects the user's choice.
// EC dump loading is supported for per-laptop model-specific initial values.
class MsiEcWindowsTransport : public QObject {
    Q_OBJECT
public:
    explicit MsiEcWindowsTransport(QObject *parent = nullptr);

    [[nodiscard]] bool isMsiEcModuleLoaded() const;
    [[nodiscard]] bool hasWebcam() const;
    [[nodiscard]] bool getWebcam() const;
    void setWebcam(bool enable);
    [[nodiscard]] bool hasWebcamBlock() const;
    [[nodiscard]] bool getWebcamBlock() const;
    void setWebcamBlock(bool enable);
    [[nodiscard]] bool hasFnWinSwap() const;
    [[nodiscard]] bool getFnWinSwap() const;
    void setFnWinSwap(bool swap);
    [[nodiscard]] bool hasCoolerBoost() const;
    [[nodiscard]] bool getCoolerBoost() const;
    void setCoolerBoost(bool enable);
    [[nodiscard]] bool hasShiftMode() const;
    void setShiftMode(const QString &mode);
    [[nodiscard]] bool hasSuperBattery() const;
    [[nodiscard]] bool getSuperBattery() const;
    void setSuperBattery(bool enable);
    [[nodiscard]] bool hasFanMode() const;
    [[nodiscard]] QString getFanMode() const;
    void setFanMode(const QString &mode);
    [[nodiscard]] bool hasCPURealtimeTemperature() const;
    [[nodiscard]] int getCPURealtimeTemperature() const;
    [[nodiscard]] bool hasCPURealtimeFanSpeed() const;
    [[nodiscard]] int getCPURealtimeFanSpeed() const;
    [[nodiscard]] bool hasCPUBasicFanSpeed() const;
    [[nodiscard]] int getCPUBasicFanSpeed() const;
    void setCPUBasicFanSpeed(int value);
    [[nodiscard]] bool hasGPURealtimeTemperature() const;
    [[nodiscard]] int getGPURealtimeTemperature() const;
    [[nodiscard]] bool hasGPURealtimeFanSpeed() const;
    [[nodiscard]] int getGPURealtimeFanSpeed() const;
    [[nodiscard]] bool hasBatteryStartThreshold() const;
    [[nodiscard]] int getBatteryStartThreshold() const;
    void setBatteryStartThreshold(int value);
    [[nodiscard]] bool hasBatteryEndThreshold() const;
    [[nodiscard]] int getBatteryEndThreshold() const;
    void setBatteryEndThreshold(int value);
    [[nodiscard]] bool hasBatteryCapacity() const;
    [[nodiscard]] int getBatteryCapacity() const;
    [[nodiscard]] bool hasBatteryStatus() const;
    [[nodiscard]] QString getBatteryStatus() const;
    [[nodiscard]] bool hasKeyboardBacklightBrightness() const;
    [[nodiscard]] int getKeyboardBacklightBrightness() const;
    void setKeyboardBacklightBrightness(int value);

    // Load a 256-byte EC space dump from a binary file.
    // Returns true if the dump was loaded successfully.
    bool loadECDump(const QString &filePath);

    // Save the currently loaded EC dump to a file path (for debugging).
    bool saveECDump(const QString &filePath) const;

    // Read a byte from the EC dump at the given address (0-255), or -1 if not available
    int getECValue(int address) const;

    // Apply placeholders from loaded EC dump to internal state
    void applyECDumpPlaceholders();

private:
    bool webcam = false;
    bool webcamBlock = false;
    bool fnWinSwap = false;
    bool coolerBoost = false;
    bool superBattery = false;
    QString fanMode = QStringLiteral("auto");
    int cpuBasicFanSpeed = 50;
    int batteryStartThreshold = 80;
    int batteryEndThreshold = 100;
    int keyboardBrightness = 2;
    // 256-byte EC space dump loaded from file (model-specific initial values)
    QByteArray ecDump;
};

#endif // MSI_EC_WINDOWS_H
