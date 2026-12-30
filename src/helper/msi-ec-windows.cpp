#include "msi-ec-windows.h"
#include "msiec_ioctl.h"

#include <windows.h>
#include <QDebug>
#include <QMutex>

#include <algorithm>
#include <cstring>

namespace {

// EC register map for CONF_G1_7 (GF63/GF65 Thin, 16R3EMS1 family).
// See the table in msi-ec-windows.h.
constexpr int REG_CHARGE_CONTROL = 0xEF;
constexpr int REG_WEBCAM = 0x2E;
constexpr int REG_WEBCAM_BLOCK = 0x2F;
constexpr int REG_FN_WIN_SWAP = 0xBF;
constexpr int REG_COOLER_BOOST = 0x98;
constexpr int REG_SHIFT_MODE = 0xF2;
constexpr int REG_FAN_MODE = 0xF4;
constexpr int REG_CPU_RT_TEMP = 0x68;
constexpr int REG_CPU_RT_FAN = 0xCC;
constexpr int REG_GPU_RT_TEMP = 0x80;
constexpr int REG_GPU_RT_FAN = 0xCA;
constexpr int REG_KBD_BACKLIGHT = 0xF3;
constexpr int REG_FW_VERSION = 0xA0;
constexpr int FW_VERSION_LENGTH = 12;
constexpr int REG_FW_DATE = 0xAC;
constexpr int FW_DATE_LENGTH = 8;

QMutex g_ecMutex;
HANDLE g_handle = INVALID_HANDLE_VALUE;
bool g_writeHandle = false;

void closeDriverLocked() {
    if (g_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(g_handle);
        g_handle = INVALID_HANDLE_VALUE;
        g_writeHandle = false;
    }
}

HANDLE openDriverLocked(bool wantWrite) {
    if (g_handle != INVALID_HANDLE_VALUE && (!wantWrite || g_writeHandle)) {
        return g_handle;
    }
    closeDriverLocked();
    g_handle = CreateFileW(MSIEC_WIN32_DEVICE_NAME,
                           wantWrite ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    g_writeHandle = wantWrite && g_handle != INVALID_HANDLE_VALUE;
    if (g_handle == INVALID_HANDLE_VALUE && wantWrite) {
        // Fall back to a read-only handle so readings still work unelevated.
        g_handle = CreateFileW(MSIEC_WIN32_DEVICE_NAME, GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        g_writeHandle = false;
    }
    return g_handle;
}

bool ioctlLocked(DWORD code, void *inBuffer, DWORD inSize,
                 void *outBuffer, DWORD outSize) {
    const bool wantWrite = code == IOCTL_MSIEC_WRITE_BYTE;
    HANDLE handle = openDriverLocked(wantWrite);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(handle, code, inBuffer, inSize,
                                    outBuffer, outSize, &returned, nullptr);
    if (!ok) {
        // Handle may be stale (driver stopped/restarted): drop it so the
        // next call reopens the device.
        closeDriverLocked();
        return false;
    }
    return true;
}

QString asciiString(const unsigned char *data, int length) {
    int size = 0;
    while (size < length && data[size] != '\0') {
        ++size;
    }
    return QString::fromLatin1(reinterpret_cast<const char *>(data), size).trimmed();
}

} // namespace

bool msiEcDriverPresent() {
    QMutexLocker locker(&g_ecMutex);
    return openDriverLocked(false) != INVALID_HANDLE_VALUE;
}

bool msiEcReadByte(int address, unsigned char &value) {
    if (address < 0 || address > 0xFF) {
        return false;
    }
    QMutexLocker locker(&g_ecMutex);
    MSIEC_BYTE_IO io{};
    io.Address = static_cast<unsigned char>(address);
    if (!ioctlLocked(IOCTL_MSIEC_READ_BYTE, &io, sizeof(io), &io, sizeof(io))) {
        return false;
    }
    value = io.Value;
    return true;
}

bool msiEcWriteByte(int address, unsigned char value) {
    if (address < 0 || address > 0xFF) {
        return false;
    }
    QMutexLocker locker(&g_ecMutex);
    MSIEC_BYTE_IO io{};
    io.Address = static_cast<unsigned char>(address);
    io.Value = value;
    return ioctlLocked(IOCTL_MSIEC_WRITE_BYTE, &io, sizeof(io), &io, sizeof(io));
}

bool msiEcReadBlock(int address, unsigned char *buffer, int length) {
    if (buffer == nullptr || length <= 0 || address < 0 ||
        address + length > 256) {
        return false;
    }
    QMutexLocker locker(&g_ecMutex);
    MSIEC_BLOCK_IO header{};
    header.Address = static_cast<unsigned char>(address);
    header.Count = static_cast<unsigned char>(length);
    return ioctlLocked(IOCTL_MSIEC_READ_BLOCK, &header, sizeof(header),
                       buffer, static_cast<DWORD>(length));
}

MsiEcWindowsTransport::MsiEcWindowsTransport(QObject *parent)
    : QObject(parent) {
}

bool MsiEcWindowsTransport::isMsiEcModuleLoaded() const {
    return msiEcDriverPresent();
}

bool MsiEcWindowsTransport::readRegister(int address, unsigned char &value) const {
    return msiEcReadByte(address, value);
}

bool MsiEcWindowsTransport::writeRegister(int address, unsigned char value) const {
    return msiEcWriteByte(address, value);
}

bool MsiEcWindowsTransport::readBit(int address, int bit, bool &value) const {
    unsigned char reg = 0;
    if (!readRegister(address, reg)) {
        return false;
    }
    value = (reg & (1u << bit)) != 0;
    return true;
}

bool MsiEcWindowsTransport::writeBit(int address, int bit, bool value) const {
    unsigned char reg = 0;
    if (!readRegister(address, reg)) {
        return false;
    }
    if (value) {
        reg = static_cast<unsigned char>(reg | (1u << bit));
    } else {
        reg = static_cast<unsigned char>(reg & ~(1u << bit));
    }
    return writeRegister(address, reg);
}

bool MsiEcWindowsTransport::hasWebcam() const { return isMsiEcModuleLoaded(); }
bool MsiEcWindowsTransport::getWebcam() const {
    bool value = false;
    return readBit(REG_WEBCAM, 1, value) && value;
}
void MsiEcWindowsTransport::setWebcam(bool enable) { writeBit(REG_WEBCAM, 1, enable); }

bool MsiEcWindowsTransport::hasWebcamBlock() const { return isMsiEcModuleLoaded(); }
bool MsiEcWindowsTransport::getWebcamBlock() const {
    bool bit = false;
    // The block register is inverted upstream: bit set means "not blocked".
    return readBit(REG_WEBCAM_BLOCK, 1, bit) && !bit;
}
void MsiEcWindowsTransport::setWebcamBlock(bool enable) { writeBit(REG_WEBCAM_BLOCK, 1, !enable); }

bool MsiEcWindowsTransport::hasFnWinSwap() const { return isMsiEcModuleLoaded(); }
bool MsiEcWindowsTransport::getFnWinSwap() const {
    // Upstream (bit 4 of 0xBF, inverted): Fn key on the left <=> raw bit set.
    bool value = false;
    return readBit(REG_FN_WIN_SWAP, 4, value) && value;
}
void MsiEcWindowsTransport::setFnWinSwap(bool swap) { writeBit(REG_FN_WIN_SWAP, 4, swap); }

bool MsiEcWindowsTransport::hasCoolerBoost() const { return isMsiEcModuleLoaded(); }
bool MsiEcWindowsTransport::getCoolerBoost() const {
    bool value = false;
    return readBit(REG_COOLER_BOOST, 7, value) && value;
}
void MsiEcWindowsTransport::setCoolerBoost(bool enable) { writeBit(REG_COOLER_BOOST, 7, enable); }

bool MsiEcWindowsTransport::hasShiftMode() const { return isMsiEcModuleLoaded(); }
QStringList MsiEcWindowsTransport::getAvailableShiftModes() const {
    return {QStringLiteral("eco"), QStringLiteral("comfort"),
            QStringLiteral("sport"), QStringLiteral("turbo")};
}
QString MsiEcWindowsTransport::getShiftMode() const {
    unsigned char reg = 0;
    if (!readRegister(REG_SHIFT_MODE, reg)) {
        return {};
    }
    switch (reg) {
        case 0xC4: return QStringLiteral("turbo");
        case 0xC2: return QStringLiteral("eco");
        case 0xC1: return QStringLiteral("comfort");
        case 0xC0: return QStringLiteral("sport");
        default: return {};
    }
}
void MsiEcWindowsTransport::setShiftMode(const QString &mode) {
    unsigned char value = 0;
    if (mode == QStringLiteral("turbo")) value = 0xC4;
    else if (mode == QStringLiteral("eco")) value = 0xC2;
    else if (mode == QStringLiteral("comfort")) value = 0xC1;
    else if (mode == QStringLiteral("sport")) value = 0xC0;
    else return;
    writeRegister(REG_SHIFT_MODE, value);
}

bool MsiEcWindowsTransport::hasSuperBattery() const { return false; }
bool MsiEcWindowsTransport::getSuperBattery() const { return false; }
void MsiEcWindowsTransport::setSuperBattery(bool) {}

bool MsiEcWindowsTransport::hasFanMode() const { return isMsiEcModuleLoaded(); }
QStringList MsiEcWindowsTransport::getAvailableFanModes() const {
    return {QStringLiteral("auto"), QStringLiteral("silent"),
            QStringLiteral("basic"), QStringLiteral("advanced")};
}
QString MsiEcWindowsTransport::getFanMode() const {
    unsigned char reg = 0;
    if (!readRegister(REG_FAN_MODE, reg)) {
        return {};
    }
    switch (reg) {
        case 0x0D: return QStringLiteral("auto");
        case 0x1D: return QStringLiteral("silent");
        case 0x4D: return QStringLiteral("basic");
        case 0x8D: return QStringLiteral("advanced");
        default: return {};
    }
}
void MsiEcWindowsTransport::setFanMode(const QString &mode) {
    unsigned char value = 0;
    if (mode == QStringLiteral("auto")) value = 0x0D;
    else if (mode == QStringLiteral("silent")) value = 0x1D;
    else if (mode == QStringLiteral("basic")) value = 0x4D;
    else if (mode == QStringLiteral("advanced")) value = 0x8D;
    else return;
    writeRegister(REG_FAN_MODE, value);
}

QString MsiEcWindowsTransport::getFWVersion() const {
    unsigned char buffer[FW_VERSION_LENGTH] = {};
    if (!msiEcReadBlock(REG_FW_VERSION, buffer, FW_VERSION_LENGTH)) {
        return {};
    }
    return asciiString(buffer, FW_VERSION_LENGTH);
}

QString MsiEcWindowsTransport::getFWReleaseDate() const {
    unsigned char buffer[FW_DATE_LENGTH] = {};
    if (!msiEcReadBlock(REG_FW_DATE, buffer, FW_DATE_LENGTH)) {
        return {};
    }
    const QString digits = asciiString(buffer, FW_DATE_LENGTH);
    // EC stores "MMDDYYYY"; present it like the Linux driver does.
    if (digits.size() == FW_DATE_LENGTH) {
        bool ok = false;
        digits.toInt(&ok);
        if (ok) {
            return digits.left(2) + QStringLiteral("/") + digits.mid(2, 2) +
                   QStringLiteral("/") + digits.mid(4, 4);
        }
    }
    return digits;
}

bool MsiEcWindowsTransport::hasCPURealtimeTemperature() const { return isMsiEcModuleLoaded(); }
int MsiEcWindowsTransport::getCPURealtimeTemperature() const {
    unsigned char value = 0;
    return readRegister(REG_CPU_RT_TEMP, value) ? static_cast<int>(value) : -1;
}

bool MsiEcWindowsTransport::readFanRpm(int address, int &rpm) const {
    unsigned char buffer[2] = {};
    if (!msiEcReadBlock(address, buffer, 2)) {
        return false;
    }
    const int value = (buffer[0] << 8) | buffer[1];
    rpm = value != 0 ? 480000 / value : 0;
    return true;
}

bool MsiEcWindowsTransport::hasCPURealtimeFanSpeed() const { return isMsiEcModuleLoaded(); }
int MsiEcWindowsTransport::getCPURealtimeFanSpeed() const {
    int rpm = 0;
    return readFanRpm(REG_CPU_RT_FAN, rpm) ? rpm : -1;
}

bool MsiEcWindowsTransport::hasCPUBasicFanSpeed() const { return false; }
int MsiEcWindowsTransport::getCPUBasicFanSpeed() const { return 0; }
void MsiEcWindowsTransport::setCPUBasicFanSpeed(int) {}

bool MsiEcWindowsTransport::hasGPURealtimeTemperature() const { return isMsiEcModuleLoaded(); }
int MsiEcWindowsTransport::getGPURealtimeTemperature() const {
    unsigned char value = 0;
    return readRegister(REG_GPU_RT_TEMP, value) ? static_cast<int>(value) : -1;
}

bool MsiEcWindowsTransport::hasGPURealtimeFanSpeed() const { return isMsiEcModuleLoaded(); }
int MsiEcWindowsTransport::getGPURealtimeFanSpeed() const {
    int rpm = 0;
    return readFanRpm(REG_GPU_RT_FAN, rpm) ? rpm : -1;
}

bool MsiEcWindowsTransport::readChargeControlEndThreshold(int &value) const {
    unsigned char reg = 0;
    if (!readRegister(REG_CHARGE_CONTROL, reg)) {
        return false;
    }
    const int threshold = reg & 0x7F;
    if ((reg & 0x80) == 0 || threshold < 10 || threshold > 100) {
        return false;
    }
    value = threshold;
    return true;
}

bool MsiEcWindowsTransport::hasBatteryStartThreshold() const {
    int value = 0;
    return readChargeControlEndThreshold(value);
}
int MsiEcWindowsTransport::getBatteryStartThreshold() const {
    int end = 0;
    // Upstream derives the start threshold as end - 10.
    return readChargeControlEndThreshold(end) ? end - 10 : 0;
}
void MsiEcWindowsTransport::setBatteryStartThreshold(int value) {
    const int end = std::clamp(value + 10, 10, 100);
    writeRegister(REG_CHARGE_CONTROL, static_cast<unsigned char>(end | 0x80));
}

bool MsiEcWindowsTransport::hasBatteryEndThreshold() const {
    return hasBatteryStartThreshold();
}
int MsiEcWindowsTransport::getBatteryEndThreshold() const {
    int value = 0;
    return readChargeControlEndThreshold(value) ? value : 0;
}
void MsiEcWindowsTransport::setBatteryEndThreshold(int value) {
    const int end = std::clamp(value, 10, 100);
    writeRegister(REG_CHARGE_CONTROL, static_cast<unsigned char>(end | 0x80));
}

bool MsiEcWindowsTransport::hasBatteryCapacity() const { return true; }
int MsiEcWindowsTransport::getBatteryCapacity() const {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status) && status.BatteryLifePercent != 255) {
        return static_cast<int>(status.BatteryLifePercent);
    }
    return -1;
}

bool MsiEcWindowsTransport::hasBatteryStatus() const { return true; }
QString MsiEcWindowsTransport::getBatteryStatus() const {
    SYSTEM_POWER_STATUS status{};
    if (!GetSystemPowerStatus(&status) || status.ACLineStatus == 0) {
        return QStringLiteral("Discharging");
    }
    if (status.BatteryFlag & 8) {
        return QStringLiteral("Full");
    }
    if (status.BatteryFlag & 1) {
        return QStringLiteral("Charging");
    }
    return QStringLiteral("Not charging");
}

bool MsiEcWindowsTransport::hasKeyboardBacklightBrightness() const { return isMsiEcModuleLoaded(); }
int MsiEcWindowsTransport::getKeyboardBacklightBrightness() const {
    unsigned char value = 0;
    return readRegister(REG_KBD_BACKLIGHT, value) ? (value & 0x03) : -1;
}
void MsiEcWindowsTransport::setKeyboardBacklightBrightness(int value) {
    const int level = std::clamp(value, 0, 3);
    writeRegister(REG_KBD_BACKLIGHT, static_cast<unsigned char>(0x80 | level));
}
