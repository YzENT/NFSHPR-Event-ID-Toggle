#include "pch.h"
#include "config.h"
#include "overlay.h"
#include "memory.h"


HMODULE g_realD3D11 = nullptr;

typedef HRESULT(WINAPI* PFN_D3D11CreateDevice)(
    IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT,
    ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);

typedef HRESULT(WINAPI* PFN_D3D11CreateDeviceAndSwapChain)(
    IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT,
    const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**,
    ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);

static PFN_D3D11CreateDevice             real_D3D11CreateDevice             = nullptr;
static PFN_D3D11CreateDeviceAndSwapChain real_D3D11CreateDeviceAndSwapChain = nullptr;

// ── Overlay state ─────────────────────────────────────────────────────────────
static bool g_overlayVisible = true;
static bool g_overlayInit    = false;

// ── Keybind polling ───────────────────────────────────────────────────────────
static bool g_prevKeyDown = false;
static ULONGLONG g_lastToggleTick = 0;

static bool IsCtrlDown()
{
    return (GetAsyncKeyState(VK_CONTROL) & 0x8000)
        || (GetAsyncKeyState(VK_LCONTROL) & 0x8000)
        || (GetAsyncKeyState(VK_RCONTROL) & 0x8000);
}

static bool IsAltDown()
{
    return (GetAsyncKeyState(VK_MENU) & 0x8000)
        || (GetAsyncKeyState(VK_LMENU) & 0x8000)
        || (GetAsyncKeyState(VK_RMENU) & 0x8000);
}

static bool IsShiftDown()
{
    return (GetAsyncKeyState(VK_SHIFT) & 0x8000)
        || (GetAsyncKeyState(VK_LSHIFT) & 0x8000)
        || (GetAsyncKeyState(VK_RSHIFT) & 0x8000);
}

static void PollToggleKey()
{
    const auto& bind = Config::GetToggleBind();

    bool ctrlOk  = !bind.ctrl  || IsCtrlDown();
    bool altOk   = !bind.alt   || IsAltDown();
    bool shiftOk = !bind.shift || IsShiftDown();
    bool keyDown = ctrlOk && altOk && shiftOk &&
                   (GetAsyncKeyState(bind.vkey) & 0x8000);

    ULONGLONG now = GetTickCount64();
    if (keyDown && !g_prevKeyDown && (now - g_lastToggleTick) > 180)
    {
        g_overlayVisible = !g_overlayVisible;
        g_lastToggleTick = now;
    }

    g_prevKeyDown = keyDown;
}

// ── Present hook ──────────────────────────────────────────────────────────────
typedef HRESULT(WINAPI* PFN_Present)(IDXGISwapChain*, UINT, UINT);
static PFN_Present g_realPresent = nullptr;
static int g_presentCount = 0;

static HRESULT WINAPI Hooked_Present(IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags)
{
    g_presentCount++;

    if (!g_overlayInit)
    {
        Overlay::Init(pSwapChain);
        g_overlayInit = true;
    }

    // Check for hot-reload of events.json and settings.cfg
    Config::CheckAndReloadEvents("events.json");
    Config::CheckAndReloadSettings("settings.cfg");

    PollToggleKey();

    if (g_overlayVisible)
    {
        auto dbg               = Memory::ReadEventIDDebug();
        DWORD eventID          = dbg.eventID;
        const std::string& name = Config::GetEventName(eventID);
        const std::string& comment = Config::GetEventComment(eventID);

        Overlay::Render(pSwapChain, name, comment);
    }

    return g_realPresent(pSwapChain, SyncInterval, Flags);
}

static void HookSwapChainPresent(IDXGISwapChain* pSwapChain)
{
    if (g_realPresent) return;

    void** vtable = *reinterpret_cast<void***>(pSwapChain);
    DWORD oldProtect;
    VirtualProtect(&vtable[8], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);
    g_realPresent = reinterpret_cast<PFN_Present>(vtable[8]);
    vtable[8]     = reinterpret_cast<void*>(Hooked_Present);
    VirtualProtect(&vtable[8], sizeof(void*), oldProtect, &oldProtect);
}

// ── Hook via a dummy device+swapchain created at DLL load time ────────────────
static void InstallHookEarly()
{
    HWND hwnd = CreateWindowExW(0, L"STATIC", L"dummy", WS_POPUP,
                                0, 0, 8, 8, nullptr, nullptr,
                                GetModuleHandleW(nullptr), nullptr);
    if (!hwnd) return;

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount          = 1;
    sd.BufferDesc.Format    = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.Width     = 8;
    sd.BufferDesc.Height    = 8;
    sd.BufferUsage          = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow         = hwnd;
    sd.SampleDesc.Count     = 1;
    sd.Windowed             = TRUE;
    sd.SwapEffect           = DXGI_SWAP_EFFECT_DISCARD;

    ID3D11Device*        pDevice    = nullptr;
    ID3D11DeviceContext* pContext   = nullptr;
    IDXGISwapChain*      pSwapChain = nullptr;

    const UINT hookFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = real_D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, hookFlags,
        nullptr, 0, D3D11_SDK_VERSION,
        &sd, &pSwapChain, &pDevice, nullptr, &pContext);

    if (SUCCEEDED(hr) && pSwapChain)
    {
        HookSwapChainPresent(pSwapChain);
        pSwapChain->Release();
    }

    if (pContext) pContext->Release();
    if (pDevice)  pDevice->Release();
    DestroyWindow(hwnd);
}

// ── Exported functions ────────────────────────────────────────────────────────
extern "C" HRESULT WINAPI D3D11CreateDevice(
    IDXGIAdapter* pAdapter, D3D_DRIVER_TYPE DriverType, HMODULE Software,
    UINT Flags, const D3D_FEATURE_LEVEL* pFeatureLevels, UINT FeatureLevels,
    UINT SDKVersion, ID3D11Device** ppDevice,
    D3D_FEATURE_LEVEL* pFeatureLevel, ID3D11DeviceContext** ppImmediateContext)
{
    Flags |= D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    return real_D3D11CreateDevice(
        pAdapter, DriverType, Software, Flags, pFeatureLevels,
        FeatureLevels, SDKVersion, ppDevice, pFeatureLevel, ppImmediateContext);
}

extern "C" HRESULT WINAPI D3D11CreateDeviceAndSwapChain(
    IDXGIAdapter* pAdapter, D3D_DRIVER_TYPE DriverType, HMODULE Software,
    UINT Flags, const D3D_FEATURE_LEVEL* pFeatureLevels, UINT FeatureLevels,
    UINT SDKVersion, const DXGI_SWAP_CHAIN_DESC* pSwapChainDesc,
    IDXGISwapChain** ppSwapChain, ID3D11Device** ppDevice,
    D3D_FEATURE_LEVEL* pFeatureLevel, ID3D11DeviceContext** ppImmediateContext)
{
    Flags |= D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = real_D3D11CreateDeviceAndSwapChain(
        pAdapter, DriverType, Software, Flags, pFeatureLevels, FeatureLevels,
        SDKVersion, pSwapChainDesc, ppSwapChain, ppDevice,
        pFeatureLevel, ppImmediateContext);

    if (SUCCEEDED(hr) && ppSwapChain && *ppSwapChain)
        HookSwapChainPresent(*ppSwapChain);

    return hr;
}

// ── DLL entry ─────────────────────────────────────────────────────────────────
BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);

        wchar_t sysPath[MAX_PATH];
        GetSystemDirectoryW(sysPath, MAX_PATH);
        wcscat_s(sysPath, L"\\d3d11.dll");
        g_realD3D11 = LoadLibraryW(sysPath);
        if (!g_realD3D11) return FALSE;

        real_D3D11CreateDevice =
            (PFN_D3D11CreateDevice)GetProcAddress(g_realD3D11, "D3D11CreateDevice");
        real_D3D11CreateDeviceAndSwapChain =
            (PFN_D3D11CreateDeviceAndSwapChain)GetProcAddress(g_realD3D11, "D3D11CreateDeviceAndSwapChain");

        if (!real_D3D11CreateDevice || !real_D3D11CreateDeviceAndSwapChain)
            return FALSE;

        Config::LoadEvents("events.json");
        Config::LoadSettings("settings.cfg");

        InstallHookEarly();
    }
    else if (ul_reason_for_call == DLL_PROCESS_DETACH)
    {
        Overlay::Shutdown();
        if (g_realD3D11) FreeLibrary(g_realD3D11);
    }
    return TRUE;
}