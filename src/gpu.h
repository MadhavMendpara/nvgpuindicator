#pragma once
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <cfgmgr32.h>
#include <initguid.h>
#include <devpkey.h>

namespace gpu {
enum class State { On, Sleep, Absent, Disabled, Error, Unknown };
struct Reading {
    State state;
    const wchar_t* text;
    ULONG detail = 0;
};

inline Reading classify(ULONG flags, ULONG problem, ULONG power) {
    if (flags & DN_HAS_PROBLEM) {
        if (problem == CM_PROB_DISABLED)
            return {State::Disabled, L"Disabled in Windows"};
        return {State::Error, L"Device problem", problem};
    }
    if (!(flags & DN_STARTED))
        return {State::Unknown, L"Driver not started"};
    switch (power) {
        case PowerDeviceD0: return {State::On, L"Powered on (D0)"};
        case PowerDeviceD1: return {State::Sleep, L"Low power (D1)"};
        case PowerDeviceD2: return {State::Sleep, L"Low power (D2)"};
        case PowerDeviceD3: return {State::Sleep, L"Sleeping (D3)"};
        default: return {State::Unknown, L"Power state unavailable"};
    }
}

// Only the RTX 4050 Laptop GPU. NVIDIA audio and USB functions have other IDs.
constexpr wchar_t target[] = L"PCI\\VEN_10DE&DEV_28E1&";
inline bool matches(const wchar_t* id) {
    return lstrlenW(id) >= int(ARRAYSIZE(target)-1) &&
        CompareStringOrdinal(id, ARRAYSIZE(target)-1, target, -1, TRUE) == CSTR_EQUAL;
}

class Monitor {
    DEVINST device = 0;
    bool cached = false;

    CONFIGRET find() {
        constexpr ULONG filter = CM_GETIDLIST_FILTER_CLASS | CM_GETIDLIST_FILTER_PRESENT;
        const wchar_t* display = L"{4d36e968-e325-11ce-bfc1-08002be10318}";
        wchar_t ids[8192] = {};
        CONFIGRET rc = CM_Get_Device_ID_ListW(display, ids, ARRAYSIZE(ids), filter);
        if (rc != CR_SUCCESS) return rc;
        for (auto id = ids; *id; id += lstrlenW(id) + 1) {
            if (!matches(id)) continue;
            rc = CM_Locate_DevNodeW(&device, id, CM_LOCATE_DEVNODE_NORMAL);
            cached = rc == CR_SUCCESS;
            return rc;
        }
        return CR_SUCCESS;
    }

public:
    Reading read(bool rescan = false) {
        if (rescan) cached = false;
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (!cached) {
                CONFIGRET rc = find();
                if (rc != CR_SUCCESS) return {State::Error, L"Device scan failed", rc};
                if (!cached) return {State::Absent, L"Disconnected"};
            }
            ULONG status = 0, problem = 0;
            CONFIGRET rc = CM_Get_DevNode_Status(&status, &problem, device, 0);
            if (rc != CR_SUCCESS) {
                cached = false;
                if (!attempt) continue;
                return {State::Error, L"Status check failed", rc};
            }
            if ((status & DN_HAS_PROBLEM) || !(status & DN_STARTED))
                return classify(status, problem, 0);

            // Read Windows' last reported device power state. No graphics context,
            // performance counters, temperature requests or NVIDIA driver calls.
            DEVPROPTYPE type = 0;
            CM_POWER_DATA data = {};
            ULONG bytes = sizeof(data);
            rc = CM_Get_DevNode_PropertyW(device, &DEVPKEY_Device_PowerData, &type,
                reinterpret_cast<BYTE*>(&data), &bytes, 0);
            if (rc != CR_SUCCESS || type != DEVPROP_TYPE_BINARY ||
                bytes < sizeof(data) || data.PD_Size != sizeof(data)) {
                cached = false;
                return {State::Unknown, L"Cannot read power state", rc};
            }
            return classify(status, problem, data.PD_MostRecentPowerState);
        }
        return {State::Unknown, L"Device changing"};
    }
};
}
