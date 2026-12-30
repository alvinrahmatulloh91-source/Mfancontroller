#ifndef MSI_EC_WINDOWS_H
#define MSI_EC_WINDOWS_H

#include <QObject>
#include <QString>
#include <QStringList>

// Windows backend for the MSI EC, talking to the MsiEcDrv kernel driver
// (see driver/msiec_ioctl.h). Register addresses and encodings below are
// ported from the upstream msi-ec driver configuration CONF_G1_7, which
// covers the GF63/GF65 Thin family (EC firmware prefix 16R3EMS1, e.g.
// GF63 Thin 9SC / 9RCX with BIOS E16R3IMS.*):
//
//   charge control      0xEF  (low 7 bits: end threshold, bit7: supported/enabled;
//                              start threshold is always end - 10)
//   webcam / block      0x2E / 0x2F, bit 1 (block is inverted)
//   fn/win swap         0xBF, bit 4 (raw bit: 1 = Fn on the left = swapped)
//   cooler boost        0x98, bit 7
//   shift mode          0xF2  (eco 0xC2, comfort 0xC1, sport 0xC0, turbo 0xC4)
//   fan mode            0xF4  (auto 0x0D, silent 0x1D, basic 0x4D, advanced 0x8D)
//   CPU temperature     0x68  (Celsius)
//   CPU fan speed       0xCC  (2 bytes, big-endian: rpm = 480000 / value)
//   GPU temperature     0x80  (Celsius)
//   GPU fan speed       0xCA  (2 bytes, big-endian: rpm = 480000 / value)
//   keyboard backlight  0xF3  (write 0x80 | level 0..3, read level & 0x03)
//   EC firmware version 0xA0  (12 ASCII bytes, e.g. "16R3EMS1.309")
//   EC build date       0xAC  (8 ASCII bytes "MMDDYYYY", then time at 0xB4)
//
// Battery capacity/status do not need the driver: they come from the real
// Win32 GetSystemPowerStatus() API. Super battery has no separate register
// on this family (it is the "eco" shift mode), and the fixed basic fan
// speed percent has no register in the upstream driver either; manual fan
// control is the "advanced" fan curve, written through the raw EC access
// in Helper (see src/helper.cpp).
//
// If the driver is not installed/running, every EC-backed has*() returns
// false so the UI disables those controls instead of showing fake values.

// Raw EC access through MsiEcDrv, shared with Helper (src/helper.cpp).
bool msiEcDriverPresent();
bool msiEcReadByte(int address, unsigned char &value);
bool msiEcWriteByte(int address, unsigned char value);
bool msiEcReadBlock(int address, unsigned char *buffer, int length);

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
    [[nodiscard]] QStringList getAvailableShiftModes() const;
    [[nodiscard]] QString getShiftMode() const;
    void setShiftMode(const QString &mode);
    [[nodiscard]] bool hasSuperBattery() const;
    [[nodiscard]] bool getSuperBattery() const;
    void setSuperBattery(bool enable);
    [[nodiscard]] bool hasFanMode() const;
    [[nodiscard]] QStringList getAvailableFanModes() const;
    [[nodiscard]] QString getFanMode() const;
    void setFanMode(const QString &mode);
    [[nodiscard]] QString getFWVersion() const;
    [[nodiscard]] QString getFWReleaseDate() const;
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

private:
    [[nodiscard]] bool readRegister(int address, unsigned char &value) const;
    bool writeRegister(int address, unsigned char value) const;
    [[nodiscard]] bool readBit(int address, int bit, bool &value) const;
    bool writeBit(int address, int bit, bool value) const;
    [[nodiscard]] bool readChargeControlEndThreshold(int &value) const;
    [[nodiscard]] bool readFanRpm(int address, int &rpm) const;
};

#endif // MSI_EC_WINDOWS_H
