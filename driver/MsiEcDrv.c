/*
 * MsiEcDrv.sys - minimal WDM driver exposing the MSI Embedded Controller
 * (EC) RAM to MControlCenter on Windows.
 *
 * The EC is reached through the standard ACPI EC IO ports:
 *   0x62 - data port    0x66 - command/status port (bit0 OBF, bit1 IBF)
 *   read : cmd 0x80 -> addr -> data
 *   write: cmd 0x81 -> addr -> data
 * All transactions are serialized with a fast mutex and polled with
 * timeouts, so a wedged EC cannot hang the caller forever.
 *
 * This is a root-enumerated legacy driver (see MsiEcDrv.inf): it creates
 * \Device\MsiEcDrv + \DosDevices\MsiEcDrv and serves the IOCTLs declared
 * in msiec_ioctl.h. Reads are allowed for interactive users; writes
 * writes are exposed only to the local device ACL configured by Windows;
 * the installer must therefore be run elevated.
 */

#include <ntddk.h>
#include "msiec_ioctl.h"

#ifndef SECURITY_MAX_SID_SIZE
#define SECURITY_MAX_SID_SIZE 68
#endif

#define EC_DATA_PORT   0x62
#define EC_CMD_PORT    0x66
#define EC_STS_OBF     0x01
#define EC_STS_IBF     0x02
#define EC_CMD_READ    0x80
#define EC_CMD_WRITE   0x81
#define EC_POLL_LIMIT  100000

static PDEVICE_OBJECT g_DeviceObject = NULL;
static FAST_MUTEX g_EcMutex;

static VOID CompleteIrp(PIRP Irp, NTSTATUS Status, ULONG_PTR Information)
{
    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
}

static BOOLEAN EcWaitStatus(UCHAR Mask)
{
    ULONG i;
    for (i = 0; i < EC_POLL_LIMIT; i++) {
        UCHAR status = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_CMD_PORT);
        if ((status & Mask) == Mask) {
            return TRUE;
        }
        KeStallExecutionProcessor(1);
    }
    return FALSE;
}

static BOOLEAN EcWaitIbfClear(void)
{
    ULONG i;
    for (i = 0; i < EC_POLL_LIMIT; i++) {
        UCHAR status = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_CMD_PORT);
        if ((status & EC_STS_IBF) == 0) {
            return TRUE;
        }
        KeStallExecutionProcessor(1);
    }
    return FALSE;
}

/* Caller must hold g_EcMutex and run at PASSIVE_LEVEL. */
static NTSTATUS EcReadByteLocked(UCHAR Address, PUCHAR Value)
{
    if (!EcWaitIbfClear()) {
        return STATUS_IO_TIMEOUT;
    }
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_CMD_PORT, EC_CMD_READ);
    if (!EcWaitIbfClear()) {
        return STATUS_IO_TIMEOUT;
    }
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_DATA_PORT, Address);
    if (!EcWaitStatus(EC_STS_OBF)) {
        return STATUS_IO_TIMEOUT;
    }
    *Value = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_DATA_PORT);
    return STATUS_SUCCESS;
}

/* Caller must hold g_EcMutex and run at PASSIVE_LEVEL. */
static NTSTATUS EcWriteByteLocked(UCHAR Address, UCHAR Value)
{
    if (!EcWaitIbfClear()) {
        return STATUS_IO_TIMEOUT;
    }
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_CMD_PORT, EC_CMD_WRITE);
    if (!EcWaitIbfClear()) {
        return STATUS_IO_TIMEOUT;
    }
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_DATA_PORT, Address);
    if (!EcWaitIbfClear()) {
        return STATUS_IO_TIMEOUT;
    }
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)EC_DATA_PORT, Value);
    return STATUS_SUCCESS;
}

static NTSTATUS DispatchDeviceControl(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack;
    ULONG inputLength;
    ULONG outputLength;
    ULONG ioctl;
    ULONG function;
    NTSTATUS status;

    UNREFERENCED_PARAMETER(DeviceObject);

    stack = IoGetCurrentIrpStackLocation(Irp);
    ioctl = stack->Parameters.DeviceIoControl.IoControlCode;
    // Match the function field rather than the access bits. This keeps the
    // private device protocol compatible with callers that open the device
    // read-only versus read/write (Windows may encode those access bits
    // differently through a filtered handle).
    function = (ioctl >> 2) & 0xFFF;
    inputLength = stack->Parameters.DeviceIoControl.InputBufferLength;
    outputLength = stack->Parameters.DeviceIoControl.OutputBufferLength;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL) {
        CompleteIrp(Irp, STATUS_INVALID_DEVICE_STATE, 0);
        return STATUS_INVALID_DEVICE_STATE;
    }

    status = STATUS_INVALID_DEVICE_REQUEST;

    switch (function) {
    case MSIEC_IOCTL_BASE + 0: {
        PMSIEC_INFO info = (PMSIEC_INFO)Irp->AssociatedIrp.SystemBuffer;
        if (outputLength < sizeof(MSIEC_INFO)) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        info->Version = MSIEC_PROTOCOL_VERSION;
        status = STATUS_SUCCESS;
        CompleteIrp(Irp, status, sizeof(MSIEC_INFO));
        return status;
    }

    case MSIEC_IOCTL_BASE + 1: {
        PMSIEC_BYTE_IO io = (PMSIEC_BYTE_IO)Irp->AssociatedIrp.SystemBuffer;
        UCHAR address;
        UCHAR value = 0;
        if (inputLength < sizeof(MSIEC_BYTE_IO) || outputLength < sizeof(MSIEC_BYTE_IO)) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        address = io->Address;
        ExAcquireFastMutex(&g_EcMutex);
        status = EcReadByteLocked(address, &value);
        ExReleaseFastMutex(&g_EcMutex);
        if (NT_SUCCESS(status)) {
            io->Value = value;
            CompleteIrp(Irp, status, sizeof(MSIEC_BYTE_IO));
        } else {
            CompleteIrp(Irp, status, 0);
        }
        return status;
    }

    case MSIEC_IOCTL_BASE + 2: {
        PMSIEC_BYTE_IO io = (PMSIEC_BYTE_IO)Irp->AssociatedIrp.SystemBuffer;
        if (inputLength < sizeof(MSIEC_BYTE_IO)) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        ExAcquireFastMutex(&g_EcMutex);
        status = EcWriteByteLocked(io->Address, io->Value);
        ExReleaseFastMutex(&g_EcMutex);
        CompleteIrp(Irp, status, NT_SUCCESS(status) ? sizeof(MSIEC_BYTE_IO) : 0);
        return status;
    }

    case MSIEC_IOCTL_BASE + 3: {
        PMSIEC_BLOCK_IO header = (PMSIEC_BLOCK_IO)Irp->AssociatedIrp.SystemBuffer;
        PUCHAR out = (PUCHAR)Irp->AssociatedIrp.SystemBuffer;
        UCHAR address;
        UCHAR count;
        ULONG i;
        if (inputLength < sizeof(MSIEC_BLOCK_IO) || outputLength == 0) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        /* Copy the header out first: the output overwrites the same buffer. */
        address = header->Address;
        count = header->Count;
        if (count == 0 || count > MSIEC_MAX_BLOCK_SIZE ||
            (ULONG)address + count > 256 || outputLength < count) {
            status = STATUS_INVALID_PARAMETER;
            break;
        }
        ExAcquireFastMutex(&g_EcMutex);
        status = STATUS_SUCCESS;
        for (i = 0; i < count; i++) {
            status = EcReadByteLocked((UCHAR)(address + i), &out[i]);
            if (!NT_SUCCESS(status)) {
                break;
            }
        }
        ExReleaseFastMutex(&g_EcMutex);
        CompleteIrp(Irp, status, NT_SUCCESS(status) ? count : 0);
        return status;
    }

    default:
        break;
    }

    CompleteIrp(Irp, status, 0);
    return status;
}

static NTSTATUS DispatchCreateClose(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    CompleteIrp(Irp, STATUS_SUCCESS, 0);
    return STATUS_SUCCESS;
}

static VOID DriverUnload(PDRIVER_OBJECT DriverObject)
{
    UNICODE_STRING linkName;
    UNREFERENCED_PARAMETER(DriverObject);

    RtlInitUnicodeString(&linkName, L"\\DosDevices\\MsiEcDrv");
    IoDeleteSymbolicLink(&linkName);
    if (g_DeviceObject != NULL) {
        IoDeleteDevice(g_DeviceObject);
        g_DeviceObject = NULL;
    }
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING deviceName;
    UNICODE_STRING linkName;
    NTSTATUS status;

    UNREFERENCED_PARAMETER(RegistryPath);

    ExInitializeFastMutex(&g_EcMutex);
    RtlInitUnicodeString(&deviceName, L"\\Device\\MsiEcDrv");
    status = IoCreateDevice(DriverObject, 0, &deviceName,
                            FILE_DEVICE_UNKNOWN, 0, FALSE, &g_DeviceObject);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    RtlInitUnicodeString(&linkName, L"\\DosDevices\\MsiEcDrv");
    status = IoCreateSymbolicLink(&linkName, &deviceName);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(g_DeviceObject);
        g_DeviceObject = NULL;
        return status;
    }

    DriverObject->DriverUnload = DriverUnload;
    DriverObject->MajorFunction[IRP_MJ_CREATE] = DispatchCreateClose;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = DispatchCreateClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchDeviceControl;
    g_DeviceObject->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}
