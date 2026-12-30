#include "msi-ec-windows.h"

#include <windows.h>

MsiEcWindowsTransport::MsiEcWindowsTransport(QObject *parent) : QObject(parent) {}

bool MsiEcWindowsTransport::isMsiEcModuleLoaded() const { return true; }

bool MsiEcWindowsTransport::hasWebcam() const { return true; }
bool MsiEcWindowsTransport::getWebcam() const { return webcam; }
void MsiEcWindowsTransport::setWebcam(bool enable) { webcam = enable; }

bool MsiEcWindowsTransport::hasWebcamBlock() const { return true; }
bool MsiEcWindowsTransport::getWebcamBlock() const { return webcamBlock; }
void MsiEcWindowsTransport::setWebcamBlock(bool enable) { webcamBlock = enable; }

bool MsiEcWindowsTransport::hasFnWinSwap() const { return true; }
bool MsiEcWindowsTransport::getFnWinSwap() const { return fnWinSwap; }
void MsiEcWindowsTransport::setFnWinSwap(bool swap) { fnWinSwap = swap; }

bool MsiEcWindowsTransport::hasCoolerBoost() const { return true; }
bool MsiEcWindowsTransport::getCoolerBoost() const { return coolerBoost; }
void MsiEcWindowsTransport::setCoolerBoost(bool enable) { coolerBoost = enable; }

bool MsiEcWindowsTransport::hasShiftMode() const { return true; }
void MsiEcWindowsTransport::setShiftMode(const QString &) {}

bool MsiEcWindowsTransport::hasSuperBattery() const { return true; }
bool MsiEcWindowsTransport::getSuperBattery() const { return superBattery; }
void MsiEcWindowsTransport::setSuperBattery(bool enable) { superBattery = enable; }

bool MsiEcWindowsTransport::hasFanMode() const { return true; }
QString MsiEcWindowsTransport::getFanMode() const { return fanMode; }
void MsiEcWindowsTransport::setFanMode(const QString &mode) { fanMode = mode; }

// TODO (Windows EC driver): replace these placeholders with real EC reads.
bool MsiEcWindowsTransport::hasCPURealtimeTemperature() const { return true; }
int MsiEcWindowsTransport::getCPURealtimeTemperature() const { return 45; }
bool MsiEcWindowsTransport::hasCPURealtimeFanSpeed() const { return true; }
int MsiEcWindowsTransport::getCPURealtimeFanSpeed() const { return 30; }
bool MsiEcWindowsTransport::hasCPUBasicFanSpeed() const { return true; }
int MsiEcWindowsTransport::getCPUBasicFanSpeed() const { return cpuBasicFanSpeed; }
void MsiEcWindowsTransport::setCPUBasicFanSpeed(int value) { cpuBasicFanSpeed = value; }
bool MsiEcWindowsTransport::hasGPURealtimeTemperature() const { return true; }
int MsiEcWindowsTransport::getGPURealtimeTemperature() const { return 55; }
bool MsiEcWindowsTransport::hasGPURealtimeFanSpeed() const { return true; }
int MsiEcWindowsTransport::getGPURealtimeFanSpeed() const { return 25; }

bool MsiEcWindowsTransport::hasBatteryStartThreshold() const { return true; }
int MsiEcWindowsTransport::getBatteryStartThreshold() const { return batteryStartThreshold; }
void MsiEcWindowsTransport::setBatteryStartThreshold(int value) { batteryStartThreshold = value; }
bool MsiEcWindowsTransport::hasBatteryEndThreshold() const { return true; }
int MsiEcWindowsTransport::getBatteryEndThreshold() const { return batteryEndThreshold; }
void MsiEcWindowsTransport::setBatteryEndThreshold(int value) { batteryEndThreshold = value; }

bool MsiEcWindowsTransport::hasBatteryCapacity() const { return true; }
int MsiEcWindowsTransport::getBatteryCapacity() const {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status) && status.BatteryLifePercent != 255)
        return static_cast<int>(status.BatteryLifePercent);
    return 78;
}

bool MsiEcWindowsTransport::hasBatteryStatus() const { return true; }
QString MsiEcWindowsTransport::getBatteryStatus() const {
    SYSTEM_POWER_STATUS status{};
    if (!GetSystemPowerStatus(&status))
        return QStringLiteral("Discharging");
    if (status.ACLineStatus == 0)
        return QStringLiteral("Discharging");
    if (status.BatteryFlag & 8)
        return QStringLiteral("Full");
    if (status.BatteryFlag & 1)
        return QStringLiteral("Charging");
    return QStringLiteral("Not charging");
}

bool MsiEcWindowsTransport::hasKeyboardBacklightBrightness() const { return true; }
int MsiEcWindowsTransport::getKeyboardBacklightBrightness() const { return keyboardBrightness; }
void MsiEcWindowsTransport::setKeyboardBacklightBrightness(int value) { keyboardBrightness = value; }
