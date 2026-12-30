#include "msi-ec-windows.h"

#include <windows.h>
#include <QFile>
#include <QDebug>

MsiEcWindowsTransport::MsiEcWindowsTransport(QObject *parent) : QObject(parent), ecDump() {
    // EC dump loading is deferred; call loadECDump() explicitly or set EC_DUMP_PATH env var
    Q_UNUSED(parent)
}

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

bool MsiEcWindowsTransport::loadECDump(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Helper: Cannot open EC dump file:" << filePath;
        return false;
    }
    QByteArray data = file.readAll();
    if (data.size() < 256) {
        qWarning() << "Helper: EC dump too small (expected 256 bytes, got)" << data.size();
        return false;
    }
    // Store only the first 256 bytes (EC space)
    ecDump = data.left(256);
    file.close();
    qInfo() << "Helper: EC dump loaded successfully from" << filePath;
    return true;
}

int MsiEcWindowsTransport::getECValue(int address) const {
    if (!ecDump.isEmpty() && address >= 0 && address < 256)
        return static_cast<BYTE>(ecDump[address]);
    return -1;
}

// Apply EC dump values to internal state (battery thresholds, backlight)
    // Other values (temp/fan) are read on-demand by the getter methods below
void MsiEcWindowsTransport::applyECDumpPlaceholders() {
    if (ecDump.isEmpty()) return;

    // Battery start threshold from EC dump (address 0x30)
    int startThr = getECValue(0x30);
    if (startThr >= 0) setBatteryStartThreshold(startThr);

    // Battery end threshold from EC dump (address 0x31)
    int endThr = getECValue(0x31);
    if (endThr >= 0) setBatteryEndThreshold(endThr);

    // Keyboard backlight brightness from EC dump (address 0x40, range 0-3)
    int backlight = getECValue(0x40);
    if (backlight >= 0 && backlight <= 3) setKeyboardBacklightBrightness(backlight);
}

// TODO (Windows EC driver): replace these placeholders with real EC reads.
bool MsiEcWindowsTransport::hasCPURealtimeTemperature() const { return true; }
int MsiEcWindowsTransport::getCPURealtimeTemperature() const {
    // Return EC dump value if available and valid, else placeholder 45°C
    if (!ecDump.isEmpty()) {
        int val = getECValue(0);
        if (val >= 0) return val;
    }
    return 45;
}
bool MsiEcWindowsTransport::hasCPURealtimeFanSpeed() const { return true; }
int MsiEcWindowsTransport::getCPURealtimeFanSpeed() const {
    // Return EC dump value if available, else placeholder 30%
    if (!ecDump.isEmpty()) {
        int val = getECValue(0x20);
        if (val >= 0) return val;
    }
    return 30;
}
bool MsiEcWindowsTransport::hasCPUBasicFanSpeed() const { return true; }
int MsiEcWindowsTransport::getCPUBasicFanSpeed() const { return cpuBasicFanSpeed; }
void MsiEcWindowsTransport::setCPUBasicFanSpeed(int value) { cpuBasicFanSpeed = value; }
bool MsiEcWindowsTransport::hasGPURealtimeTemperature() const { return true; }
int MsiEcWindowsTransport::getGPURealtimeTemperature() const {
    // Return EC dump value if available, else placeholder 55°C
    if (!ecDump.isEmpty()) {
        int val = getECValue(0x10);
        if (val >= 0) return val;
    }
    return 55;
}
bool MsiEcWindowsTransport::hasGPURealtimeFanSpeed() const { return true; }
int MsiEcWindowsTransport::getGPURealtimeFanSpeed() const {
    // Return EC dump value if available, else placeholder 25%
    if (!ecDump.isEmpty()) {
        int val = getECValue(0x21);
        if (val >= 0) return val;
    }
    return 25;
}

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
