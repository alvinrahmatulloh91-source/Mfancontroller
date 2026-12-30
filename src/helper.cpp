/* Copyright (C) 2022  Dmitry Serov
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

#include "helper/service.h"
#include "helper.h"
#include "mainwindow.h"

#include <QCoreApplication>

#include <cstdio>

#ifndef Q_OS_WINDOWS
#include <QDBusReply>
#else
#include "helper/msi-ec-windows.h"
#endif

#define EC_SPACE_SIZE 256

QByteArray ecData;

Helper::Helper() {
#ifdef Q_OS_WINDOWS
    ecData = QByteArray(EC_SPACE_SIZE, '\0');
#else
    if (!QDBusConnection::systemBus().isConnected()) {
        fprintf(stderr, "Cannot connect to the D-Bus system bus");
        return;
    }
    iface = new QDBusInterface(SERVICE_NAME, "/", INTERFACE_NAME, QDBusConnection::systemBus());
#endif
}

bool Helper::isEcSysModuleLoaded() {
#ifdef Q_OS_WINDOWS
    // On Windows the "ec_sys equivalent" is the MsiEcDrv kernel driver.
    return msiEcDriverPresent();
#else
    if (iface && QDBusReply<bool> reply = iface->call("isEcSysModuleLoaded"); reply.isValid())
        return reply.value();
    printError(iface->lastError());
    return false;
#endif
}

bool Helper::loadEcSysModule() {
#ifdef Q_OS_WINDOWS
    // The driver is a Windows service installed by driver\install.ps1;
    // from here we can only report whether it is available.
    return msiEcDriverPresent();
#else
    if (iface && QDBusReply<bool> reply = iface->call("loadEcSysModule"); reply.isValid())
        return reply.value();
    printError(iface->lastError());
    return false;
#endif
}

bool Helper::updateData() {
#ifdef Q_OS_WINDOWS
    if (ecData.size() != EC_SPACE_SIZE)
        ecData = QByteArray(EC_SPACE_SIZE, '\0');
    // Refresh the raw EC cache (256 bytes) through MsiEcDrv.
    return msiEcReadBlock(0, reinterpret_cast<unsigned char *>(ecData.data()), EC_SPACE_SIZE);
#else
    if (iface && QDBusReply<QByteArray> reply = iface->call("getData"); reply.isValid() &&
                                                               reply.value().size() == EC_SPACE_SIZE) {
        ecData = reply.value();
        return true;
    }
    printError(iface->lastError());
    return false;
#endif
}

void Helper::updateDataAsync() {
#ifdef Q_OS_WINDOWS
    // No D-Bus: read synchronously (one block IOCTL) on the caller thread.
    updateData();
    return;
#else
    QDBusPendingCall async = iface->asyncCall("getData");
    QDBusPendingCallWatcher const *watcher = new QDBusPendingCallWatcher(async, this);

    QObject::connect(watcher, SIGNAL(finished(QDBusPendingCallWatcher*)),this, SLOT(callFinishedSlot(QDBusPendingCallWatcher*)));
#endif
}

#ifndef Q_OS_WINDOWS
void Helper::callFinishedSlot(QDBusPendingCallWatcher *call) {
    QDBusPendingReply<QByteArray> reply = *call;
    if (reply.isError()) {
        printError(reply.error());
        MainWindow::setUpdateDataError(true);
    } else {
        ecData = reply.value();
        MainWindow::setUpdateDataError(false);
    }
    call->deleteLater();
}
#endif

std::optional<int> Helper::getOptionalValue(int address) const {
    if (address < 0 || address >= ecData.size())
        return std::nullopt;
    if (!ecData.isEmpty())
        return static_cast<BYTE>(ecData[address]);
    return std::nullopt;
}

int Helper::getValue(int address) const {
    return getOptionalValue(address).value_or(-1);
}

QByteArray Helper::getValues(int startAddress, int size) const {
    return ecData.mid(startAddress, size);
}

void Helper::putValue(int address, int value) {
    if (getValue(address) == value)
        return;
#ifdef Q_OS_WINDOWS
    if (msiEcWriteByte(address, static_cast<unsigned char>(value)) &&
        address >= 0 && address < ecData.size())
        ecData[address] = static_cast<char>(value);
#else
    if (iface) {
        iface->call("putValue", address, value);
        printError(iface->lastError());
    }
#endif
}

void Helper::quit() {
#ifdef Q_OS_WINDOWS
    return;
#else
    if (iface)
        iface->call("quit");
    printError(iface->lastError());
#endif
}

#ifndef Q_OS_WINDOWS
void Helper::printError(QDBusError const & error) const {
    if (error.isValid())
        fprintf(stderr, "Call failed: %s\n", qPrintable(error.message()));
}
#endif
