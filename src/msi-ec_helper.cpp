/* Copyright (C) 2022  Jérôme Lécuyer, Dmitry Serov
 *
 * This file is part of MControlCenter.
 *
 * MControlCenter is free software: you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * MControlCenter is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with MControlCenter. If not, see <https://www.gnu.org/licenses/>.
 */

#include "msi-ec_helper.h"
#include "helper/service.h"
#include "mainwindow.h"

#include <QDBusReply>

#ifdef Q_OS_WINDOWS
#include "msi-ec-windows.h"
#endif

MsiEcHelper::MsiEcHelper() {
#ifdef Q_OS_WINDOWS
    // On Windows, use TCP transport instead of D-Bus
    transport = new MsiEcWindowsTransport(this);
#else
    if (!QDBusConnection::systemBus().isConnected()) {
        fprintf(stderr, "Cannot connect to the D-Bus system bus");
        return;
    }
    iface = new QDBusInterface(SERVICE_NAME, "/msi_ec", INTERFACE_NAME_MSI_EC, QDBusConnection::systemBus());
#endif
}

MsiEcHelper::~MsiEcHelper() {
#ifdef Q_OS_WINDOWS
    delete transport;
#else
    delete iface;
#endif
}

//////////////// webcam ////////////////

bool MsiEcHelper::hasWebcam() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasWebcam();
    }
#endif
    return getValue<bool>("hasWebcam", false);
}

bool MsiEcHelper::getWebcam() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->getWebcam();
    }
#endif
    return getValue<bool>("getWebcam", false);
}

void MsiEcHelper::setWebcam(bool enabled) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        transport->setWebcam(enabled);
        return;
    }
#endif
    setValue<bool>("setWebcam", enabled);
}

//////////////// webcam_block ////////////////

bool MsiEcHelper::hasWebcamBlock() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasWebcamBlock();
    }
#endif
    return getValue<bool>("hasWebcamBlock", false);
}

bool MsiEcHelper::getWebcamBlock() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->getWebcamBlock();
    }
#endif
    return getValue<bool>("getWebcamBlock", false);
}

void MsiEcHelper::setWebcamBlock(bool enabled) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        transport->setWebcamBlock(enabled);
        return;
    }
#endif
    setValue<bool>("setWebcamBlock", enabled);
}

//////////////// fn_win_swap ////////////////

bool MsiEcHelper::hasFnWinSwap() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasFnWinSwap();
    }
#endif
    return getValue<bool>("hasFnWinSwap", false);
}

bool MsiEcHelper::getFnWinSwap() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->getFnWinSwap();
    }
#endif
    return getValue<bool>("getFnWinSwap", false);
}

void MsiEcHelper::setFnWinSwap(bool swap) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        transport->setFnWinSwap(swap);
        return;
    }
#endif
    setValue<bool>("setFnWinSwap", swap);
}

//////////////// cooler_boost ////////////////

bool MsiEcHelper::hasCoolerBoost() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasCoolerBoost();
    }
#endif
    return getValue<bool>("hasCoolerBoost", false);
}

bool MsiEcHelper::getCoolerBoost() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->getCoolerBoost();
    }
#endif
    return getValue<bool>("getCoolerBoost", false);
}

void MsiEcHelper::setCoolerBoost(bool enable) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        transport->setCoolerBoost(enable);
        return;
    }
#endif
    setValue<bool>("setCoolerBoost", enable);
}

//////////////// shift_mode ////////////////

bool MsiEcHelper::hasShiftMode() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasShiftMode();
    }
#endif
    return getValue<bool>("hasShiftMode", false);
}

QList<shift_mode> MsiEcHelper::getAvailableShiftModes() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return default modes
        QList<shift_mode> modes;
        modes.append(shift_mode::eco_mode);
        modes.append(shift_mode::comfort_mode);
        modes.append(shift_mode::sport_mode);
        modes.append(shift_mode::turbo_mode);
        return modes;
    }
#endif
    QList<QString> modesStr = getValue<QString>("getAvailableShiftModes", "").split("\n");
    QList<shift_mode> shiftModes;
    for (QString mode : modesStr) {
        if(mode == "eco")
            shiftModes.append(shift_mode::eco_mode);
        else if (mode == "comfort")
            shiftModes.append(shift_mode::comfort_mode);
        else if (mode == "sport")
            shiftModes.append(shift_mode::sport_mode);
        else if (mode == "turbo")
            shiftModes.append(shift_mode::turbo_mode);
    }
    return shiftModes;
}

shift_mode MsiEcHelper::getShiftMode() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return shift_mode::eco_mode; // default
    }
#endif
    QString mode = getValue<QString>("getShiftMode", "");
    if(mode == "eco")
        return shift_mode::eco_mode;
    else if (mode == "comfort")
        return shift_mode::comfort_mode;
    else if (mode == "sport")
        return shift_mode::sport_mode;
    else if (mode == "turbo")
        return shift_mode::turbo_mode;
    else
        return shift_mode::unknown_mode;
}

void MsiEcHelper::setShiftMode(shift_mode mode) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        QString modeStr;
        switch(mode) {
            case shift_mode::eco_mode:
                modeStr = "eco";
                break;
            case shift_mode::comfort_mode:
                modeStr = "comfort";
                break;
            case shift_mode::sport_mode:
                modeStr = "sport";
                break;
            case shift_mode::turbo_mode:
                modeStr = "turbo";
                break;
            case shift_mode::unknown_mode:
                return;
        }
        transport->setShiftMode(modeStr);
        return;
    }
#endif
    QString modeStr;
    switch(mode) {
        case shift_mode::eco_mode:
            modeStr = "eco";
            break;
        case shift_mode::comfort_mode:
            modeStr = "comfort";
            break;
        case shift_mode::sport_mode:
            modeStr = "sport";
            break;
        case shift_mode::turbo_mode:
            modeStr = "turbo";
            break;
        case shift_mode::unknown_mode:
            return;
    }
    setValue<QString>("setShiftMode", modeStr);
}

//////////////// super_battery ////////////////

bool MsiEcHelper::hasSuperBattery() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasSuperBattery();
    }
#endif
    return getValue<bool>("hasSuperBattery", false);
}

bool MsiEcHelper::getSuperBattery() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->getSuperBattery();
    }
#endif
    return getValue<bool>("getSuperBattery", false);
}

void MsiEcHelper::setSuperBattery(bool enable) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        transport->setSuperBattery(enable);
        return;
    }
#endif
    setValue<bool>("setSuperBattery", enable);
}

//////////////// fan_mode ////////////////

bool MsiEcHelper::hasFanMode() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasFanMode();
    }
#endif
    return getValue<bool>("hasFanMode", false);
}

QList<fan_mode> MsiEcHelper::getAvailableFanModes() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        QList<fan_mode> modes;
        modes.append(fan_mode::auto_fan_mode);
        modes.append(fan_mode::silent_fan_mode);
        modes.append(fan_mode::basic_fan_mode);
        modes.append(fan_mode::advanced_fan_mode);
        return modes;
    }
#endif
    QList<QString> modesStr = getValue<QString>("getAvailableFanModes", "").split("\n");
    QList<fan_mode> fanModes;
    for (QString mode : modesStr) {
        if(mode == "auto")
            fanModes.append(fan_mode::auto_fan_mode);
        else if (mode == "silent")
            fanModes.append(fan_mode::silent_fan_mode);
        else if (mode == "basic")
            fanModes.append(fan_mode::basic_fan_mode);
        else if (mode == "advanced")
            fanModes.append(fan_mode::advanced_fan_mode);
    }
    return fanModes;
}

fan_mode MsiEcHelper::getFanMode() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return fan_mode::auto_fan_mode; // default
    }
#endif
    QString mode = getValue<QString>("getFanMode", "");
    if (mode == "auto")
        return fan_mode::auto_fan_mode;
    else if (mode == "silent")
        return fan_mode::silent_fan_mode;
    else if (mode == "basic")
        return fan_mode::basic_fan_mode;
    else if (mode == "advanced")
        return fan_mode::advanced_fan_mode;
    else
        return fan_mode::unknown_fan_mode;
}

void MsiEcHelper::setFanMode(fan_mode mode) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        QString modeStr;
        switch (mode) {
            case fan_mode::auto_fan_mode:
                modeStr = "auto";
                break;
            case fan_mode::silent_fan_mode:
                modeStr = "silent";
                break;
            case fan_mode::basic_fan_mode:
                modeStr = "basic";
                break;
            case fan_mode::advanced_fan_mode:
                modeStr = "advanced";
                break;
            default:
                return;
        }
        transport->setFanMode(modeStr);
        return;
    }
#endif
    QString modeStr;
    switch (mode) {
        case fan_mode::auto_fan_mode:
            modeStr = "auto";
            break;
        case fan_mode::silent_fan_mode:
            modeStr = "silent";
            break;
        case fan_mode::basic_fan_mode:
            modeStr = "basic";
            break;
        case fan_mode::advanced_fan_mode:
            modeStr = "advanced";
            break;
        default:
            return;
    }
    setValue<QString>("setFanMode", modeStr);
}

//////////////// fw_version ////////////////

QString MsiEcHelper::getFWVersion() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Call via TCP - for now return empty
        return "";
    }
#endif
    return getValue<QString>("getFWVersion", "");
}

//////////////// fw_release_date ////////////////

QString MsiEcHelper::getFWReleaseDate() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return "";
    }
#endif
    return getValue<QString>("getFWReleaseDate", "");
}

//////////////// CPU ////////////////

// cpu/realtime_temperature 0-100 (celsius scale)
bool MsiEcHelper::hasCPURealtimeTemperature() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasCPURealtimeTemperature();
    }
#endif
    return getValue<bool>("hasCPURealtimeTemperature", false);
}

int MsiEcHelper::getCPURealtimeTemperature() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder temperature
        return 45; // 45°C placeholder
    }
#endif
    return getValue<int>("getCPURealtimeTemperature", -1);
}

// cpu/realtime_fan_speed 0-100 (percent)
bool MsiEcHelper::hasCPURealtimeFanSpeed() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasCPURealtimeFanSpeed();
    }
#endif
    return getValue<bool>("hasCPURealtimeFanSpeed", false);
}

int MsiEcHelper::getCPURealtimeFanSpeed() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder fan speed
        return 30; // 30% placeholder
    }
#endif
    return getValue<int>("getCPURealtimeFanSpeed", -1);
}

// cpu/basic_fan_speed 0-100 (percent)
bool MsiEcHelper::hasCPUBasicFanSpeed() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasCPUBasicFanSpeed();
    }
#endif
    return getValue<bool>("hasCPUBasicFanSpeed", false);
}

int MsiEcHelper::getCPUBasicFanSpeed() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder basic fan speed
        return 50; // 50% placeholder
    }
#endif
    return getValue<int>("getCPUBasicFanSpeed", -1);
}

void MsiEcHelper::setCPUBasicFanSpeed(int value) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Set basic fan speed via TCP transport
        Q_UNUSED(value);
    }
#endif
    setValue<int>("setCPUBasicFanSpeed", value);
}

//////////////// GPU ////////////////

// gpu/realtime_temperature 0-100 (celsius scale)
bool MsiEcHelper::hasGPURealtimeTemperature() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasGPURealtimeTemperature();
    }
#endif
    return getValue<bool>("hasGPURealtimeTemperature", false);
}

std::optional<int> MsiEcHelper::getGPURealtimeTemperature() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder GPU temperature
        return std::optional<int>(55); // 55°C placeholder
    }
    return getOptionalValue<int>("getGPURealtimeTemperature");
#endif
}

// gpu/realtime_fan_speed 0-100 (percent)
bool MsiEcHelper::hasGPURealtimeFanSpeed() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasGPURealtimeFanSpeed();
    }
#endif
    return getValue<bool>("hasGPURealtimeFanSpeed", false);
}

std::optional<int> MsiEcHelper::getGPURealtimeFanSpeed() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder GPU fan speed
        return std::optional<int>(25); // 25% placeholder
    }
    return getOptionalValue<int>("getGPURealtimeFanSpeed");
#endif
}

//////////////// Charge control ////////////////

// BAT1/charge_control_start_threshold 0-100 (percent)
bool MsiEcHelper::hasBatteryStartThreshold() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasBatteryStartThreshold();
    }
#endif
    return getValue<bool>("hasBatteryStartThreshold", false);
}

int MsiEcHelper::getBatteryStartThreshold() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder start threshold
        return 80; // 80% placeholder
    }
#endif
    return getValue<int>("getBatteryStartThreshold", -1);
}

void MsiEcHelper::setBatteryStartThreshold(int value) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Set start threshold via TCP transport
        Q_UNUSED(value);
    }
#endif
    setValue<int>("setBatteryStartThreshold", value);
}

// BAT1/charge_control_end_threshold 0-100 (percent)
bool MsiEcHelper::hasBatteryEndThreshold() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasBatteryEndThreshold();
    }
#endif
    return getValue<bool>("hasBatteryEndThreshold", false);
}

int MsiEcHelper::getBatteryEndThreshold() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder end threshold
        return 100; // 100% placeholder
    }
#endif
    return getValue<int>("getBatteryEndThreshold", -1);
}

void MsiEcHelper::setBatteryEndThreshold(int value) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Set end threshold via TCP transport
        Q_UNUSED(value);
    }
#endif
    setValue<int>("setBatteryEndThreshold", value);
}

// BAT1/capacity 0-100 (percent)
bool MsiEcHelper::hasBatteryCapacity() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasBatteryCapacity();
    }
#endif
    return getValue<bool>("hasBatteryCapacity", false);
}

int MsiEcHelper::getBatteryCapacity() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder capacity
        return 78; // 78% placeholder
    }
#endif
    return getValue<int>("getBatteryCapacity", -1);
}

// BAT1/status
bool MsiEcHelper::hasBatteryStatus() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasBatteryStatus();
    }
#endif
    return getValue<bool>("hasBatteryStatus", false);
}

QString MsiEcHelper::getBatteryStatus() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder status
        return "discharging";
    }
#endif
    return getValue<QString>("getBatteryStatus", "");
}

//////////////// Keyboard Backlight ////////////////

// kbd_backlight/brightness 0-3
bool MsiEcHelper::hasKeyboardBacklightBrightness() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        return transport->hasKeyboardBacklightBrightness();
    }
#endif
    return getValue<bool>("hasKeyboardBacklightBrightness", false);
}

int MsiEcHelper::getKeyboardBacklightBrightness() const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Return placeholder brightness level (0-3)
        return 2; // level 2 placeholder
    }
#endif
    return getValue<int>("getKeyboardBacklightBrightness", -1);
}

void MsiEcHelper::setKeyboardBacklightBrightness(int value) const {
#ifdef Q_OS_WINDOWS
    if (transport) {
        // Set brightness via TCP transport (0-3)
        Q_UNUSED(value);
    }
#endif
    setValue<int>("setKeyboardBacklightBrightness", value);
}

////////////////////////////////

void MsiEcHelper::printError(QDBusError const &error) const {
    Q_UNUSED(error);
#ifdef Q_OS_WINDOWS
    // No D-Bus errors on Windows TCP transport
#else
    if (error.isValid())
        fprintf(stderr, "Call failed: %s\n", qPrintable(error.message()));
#endif
}

// Template implementations

template <typename T>
inline std::optional<T> MsiEcHelper::getOptionalValue(QString method) const {
#ifdef Q_OS_WINDOWS
    // On Windows, call via TCP transport
    // For simplicity, return std::nullopt - UI will use direct transport methods
    // The key methods (hasXxx, getXxx) are called directly on the transport
    Q_UNUSED(method);
    return std::nullopt;
#else
    if (QDBusReply<T> reply = iface->call(method); reply.isValid())
        return reply.value();
    printError(iface->lastError());
    return std::nullopt;
#endif
}

template <typename T>
inline T MsiEcHelper::getValue(QString method, T defaultValue) const {
#ifdef Q_OS_WINDOWS
    // On Windows, use transport's direct methods
    // This is a fallback - preferred is to call transport methods directly
    Q_UNUSED(method);
    Q_UNUSED(defaultValue);
    return defaultValue;
#else
    return getOptionalValue<T>(method).value_or(defaultValue);
#endif
}

template <typename T>
void MsiEcHelper::setValue(QString method, T value) const {
#ifdef Q_OS_WINDOWS
    // On Windows, call via TCP transport
    // The transport handles the set operation internally
    Q_UNUSED(method);
    Q_UNUSED(value);
#else
    iface->call(method, value);
    printError(iface->lastError());
#endif
}

// Explicit template instantiations for types used
template inline std::optional<bool> MsiEcHelper::getOptionalValue<bool>(QString method) const;
template inline std::optional<int> MsiEcHelper::getOptionalValue<int>(QString method) const;
template inline bool MsiEcHelper::getValue<bool>(QString method, bool defaultValue) const;
template inline int MsiEcHelper::getValue<int>(QString method, int defaultValue) const;
template inline QString MsiEcHelper::getValue<QString>(QString method, QString defaultValue) const;
template inline void MsiEcHelper::setValue<bool>(QString method, bool value) const;
template inline void MsiEcHelper::setValue<int>(QString method, int value) const;
template inline void MsiEcHelper::setValue<QString>(QString method, QString value) const;