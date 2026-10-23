#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <setupapi.h>
extern "C" {
#include <hidsdi.h>
#include <hidpi.h>
}
#include <memory>
#include <sstream>
#include "protocol.hpp"

namespace atlas {
inline std::string windowsError(const char* operation, DWORD code = GetLastError()) {
    std::ostringstream out; out << operation << " failed (Windows error " << code << ")."; return out.str();
}
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h) : value(h) {}
    ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
struct Device {
    std::wstring path;
    USHORT vendor = 0, product = 0, maxFeature = 0;
    std::wstring label() const {
        return product == 0x2112 ? L"ATLAS USB wired  [1d57:2112]" : L"ATLAS USB receiver  [1d57:fa60]";
    }
};
inline std::vector<Device> enumerateDevices() {
    GUID guid;
    HidD_GetHidGuid(&guid);
    HDEVINFO list = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (list == INVALID_HANDLE_VALUE) throw std::runtime_error(windowsError("Device enumeration"));
    struct Cleanup { HDEVINFO list; ~Cleanup() { SetupDiDestroyDeviceInfoList(list); } } cleanup{list};
    std::vector<Device> result;
    for (DWORD index = 0;; ++index) {
        SP_DEVICE_INTERFACE_DATA item{}; item.cbSize = sizeof(item);
        if (!SetupDiEnumDeviceInterfaces(list, nullptr, &guid, index, &item)) {
            if (GetLastError() != ERROR_NO_MORE_ITEMS) throw std::runtime_error(windowsError("Device interface enumeration"));
            break;
        }
        DWORD needed = 0;
        SetupDiGetDeviceInterfaceDetailW(list, &item, nullptr, 0, &needed, nullptr);
        if (needed < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        std::vector<uint8_t> memory(needed);
        auto detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(memory.data());
        detail->cbSize = sizeof(*detail);
        if (!SetupDiGetDeviceInterfaceDetailW(list, &item, detail, needed, nullptr, nullptr)) continue;
        Handle handle(CreateFileW(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                  OPEN_EXISTING, 0, nullptr));
        if (handle.value == INVALID_HANDLE_VALUE) continue;
        HIDD_ATTRIBUTES attributes{}; attributes.Size = sizeof(attributes);
        if (!HidD_GetAttributes(handle.value, &attributes) || attributes.VendorID != 0x1d57 ||
            (attributes.ProductID != 0x2112 && attributes.ProductID != 0xfa60)) continue;
        PHIDP_PREPARSED_DATA preparsed = nullptr;
        if (!HidD_GetPreparsedData(handle.value, &preparsed)) continue;
        HIDP_CAPS caps{};
        NTSTATUS status = HidP_GetCaps(preparsed, &caps);
        HidD_FreePreparsedData(preparsed);
        if (status == HIDP_STATUS_SUCCESS && caps.UsagePage == 11 && caps.Usage == 0 && caps.FeatureReportByteLength)
            result.push_back({detail->DevicePath, attributes.VendorID, attributes.ProductID, caps.FeatureReportByteLength});
    }
    return result;
}
inline void sendPacket(const Device& device, const Packet& packet) {
    if (packet.size() > device.maxFeature) throw std::runtime_error("Packet exceeds device feature-report capacity.");
    Handle handle(CreateFileW(device.path.c_str(), GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
    if (handle.value == INVALID_HANDLE_VALUE) throw std::runtime_error(windowsError("Opening ATLAS"));
    // Revalidate identity after opening, since enumeration and sending are separate observations.
    HIDD_ATTRIBUTES attributes{}; attributes.Size = sizeof(attributes);
    if (!HidD_GetAttributes(handle.value, &attributes) || attributes.VendorID != device.vendor || attributes.ProductID != device.product)
        throw std::runtime_error("Device identity changed; refresh the device list.");
    PHIDP_PREPARSED_DATA preparsed = nullptr;
    if (!HidD_GetPreparsedData(handle.value, &preparsed)) throw std::runtime_error(windowsError("Reading HID capabilities"));
    HIDP_CAPS caps{}; NTSTATUS status = HidP_GetCaps(preparsed, &caps); HidD_FreePreparsedData(preparsed);
    if (status != HIDP_STATUS_SUCCESS || caps.UsagePage != 11 || caps.Usage != 0 || packet.size() > caps.FeatureReportByteLength)
        throw std::runtime_error("ATLAS feature interface changed; refresh devices.");
    Packet buffer = packet;
    // The original DLL forwards the caller's exact length, rather than max-report padding.
    if (!HidD_SetFeature(handle.value, buffer.data(), static_cast<ULONG>(buffer.size())))
        throw std::runtime_error(windowsError("HidD_SetFeature"));
}
}
