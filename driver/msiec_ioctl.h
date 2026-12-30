#pragma once

// Shared user/kernel interface for MsiEcDrv, the small KMDF-free WDM driver
// that gives MControlCenter access to the MSI Embedded Controller (EC)
// RAM through the standard EC IO ports 0x62 (data) / 0x66 (command).
//
// The installer must be run elevated. EC writes can hang the machine if
// misused, so callers should validate register maps before writing.
//
// Register addresses/semantics are NOT in here; they live in the Qt
// transport (src/helper/msi-ec-windows.cpp), ported from the upstream
// msi-ec driver configuration CONF_G1_7 (GF63/GF65 Thin, 16R3EMS1 family).

#ifndef CTL_CODE
#define CTL_CODE(DeviceType, Function, Method, Access) \
    (((DeviceType) << 16) | ((Access) << 14) | ((Function) << 2) | (Method))
#endif
#ifndef FILE_DEVICE_UNKNOWN
#define FILE_DEVICE_UNKNOWN 0x00000022
#endif
#ifndef METHOD_BUFFERED
#define METHOD_BUFFERED 0
#endif
#ifndef FILE_READ_ACCESS
#define FILE_READ_ACCESS 0x0001
#endif
#ifndef FILE_WRITE_ACCESS
#define FILE_WRITE_ACCESS 0x0002
#endif

#define MSIEC_DEVICE_TYPE FILE_DEVICE_UNKNOWN
#define MSIEC_IOCTL_BASE  0x800

#define IOCTL_MSIEC_GET_INFO \
    CTL_CODE(MSIEC_DEVICE_TYPE, MSIEC_IOCTL_BASE + 0, METHOD_BUFFERED, FILE_READ_ACCESS)
#define IOCTL_MSIEC_READ_BYTE \
    CTL_CODE(MSIEC_DEVICE_TYPE, MSIEC_IOCTL_BASE + 1, METHOD_BUFFERED, FILE_READ_ACCESS)
#define IOCTL_MSIEC_WRITE_BYTE \
    CTL_CODE(MSIEC_DEVICE_TYPE, MSIEC_IOCTL_BASE + 2, METHOD_BUFFERED, FILE_WRITE_ACCESS)
#define IOCTL_MSIEC_READ_BLOCK \
    CTL_CODE(MSIEC_DEVICE_TYPE, MSIEC_IOCTL_BASE + 3, METHOD_BUFFERED, FILE_READ_ACCESS)

// User-mode path of the device created by the driver.
#define MSIEC_WIN32_DEVICE_NAME L"\\\\.\\MsiEcDrv"

#define MSIEC_PROTOCOL_VERSION 1
#define MSIEC_MAX_BLOCK_SIZE   256

typedef struct _MSIEC_INFO {
    unsigned long Version;
} MSIEC_INFO;
typedef MSIEC_INFO *PMSIEC_INFO;

// Both read (Value is output) and write (Value is input).
typedef struct _MSIEC_BYTE_IO {
    unsigned char Address; // EC RAM address 0x00-0xFF
    unsigned char Value;
} MSIEC_BYTE_IO;
typedef MSIEC_BYTE_IO *PMSIEC_BYTE_IO;

// Input header for IOCTL_MSIEC_READ_BLOCK; the output buffer holds Count
// bytes read starting at Address. Address + Count must not exceed 256.
typedef struct _MSIEC_BLOCK_IO {
    unsigned char Address;
    unsigned char Count;
} MSIEC_BLOCK_IO;
typedef MSIEC_BLOCK_IO *PMSIEC_BLOCK_IO;
