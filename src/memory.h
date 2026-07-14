#pragma once
#include "pch.h"

namespace Memory
{
    // Pointer chain: *(*(NFS11Remastered.exe + 0x12791F8) + 0x2B564)
    static constexpr uintptr_t BASE_OFFSET  = 0x12791F8;
    static constexpr uintptr_t PTR_OFFSET   = 0x2B564;

    struct ReadDebug
    {
        HMODULE   module  = nullptr;
        uintptr_t base    = 0;
        uintptr_t ptr1    = 0;
        uint8_t   bytes[4] = {};
        DWORD     eventID = 0;
        bool      ok      = false;
    };

    inline ReadDebug ReadEventIDDebug()
    {
        ReadDebug out;

        // Use the main module handle directly to avoid hard-coded exe name issues.
        out.module = GetModuleHandleW(nullptr);
        if (!out.module) return out;

        out.base = reinterpret_cast<uintptr_t>(out.module);

        if (!ReadProcessMemory(
                GetCurrentProcess(),
                reinterpret_cast<LPCVOID>(out.base + BASE_OFFSET),
                &out.ptr1, sizeof(out.ptr1), nullptr) || out.ptr1 == 0)
            return out;

        if (!ReadProcessMemory(
                GetCurrentProcess(),
                reinterpret_cast<LPCVOID>(out.ptr1 + PTR_OFFSET),
                out.bytes, sizeof(out.bytes), nullptr))
            return out;

        // Reconstruct DWORD in little-endian order
        out.eventID = (DWORD)out.bytes[0]
                    | ((DWORD)out.bytes[1] << 8)
                    | ((DWORD)out.bytes[2] << 16)
                    | ((DWORD)out.bytes[3] << 24);

        out.ok = true;
        return out;
    }

    inline DWORD ReadEventID()
    {
        return ReadEventIDDebug().eventID;
    }
}
