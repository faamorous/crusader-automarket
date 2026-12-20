#include <algorithm>
#include <cstring>
#include <format>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <locale>
#include <codecvt>
#include <map>
#include <chrono>

#include <Windows.h>
#include <ddraw.h>

#include "MinHook.h"

#include "file_log.hpp"
#include "settings.hpp"
#include "internal.hpp"
#include "menu.hpp"
#include "trade_policy.hpp"

typedef HWND (WINAPI *CreateWindowExAFn)(
    DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName,
    DWORD dwStyle, int x, int y, int nWidth, int nHeight,
    HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam
);
typedef HWND (WINAPI *CreateWindowExWFn)(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName,
    DWORD dwStyle, int x, int y, int nWidth, int nHeight,
    HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam
);

typedef HRESULT (WINAPI *DirectDrawCreateFn)(GUID*, IDirectDraw**, IUnknown*);
typedef HRESULT (WINAPI *CreateSurfaceFn)(IDirectDraw*, LPDDSURFACEDESC, LPDIRECTDRAWSURFACE*, IUnknown*);
typedef HRESULT (WINAPI *BltFn)(IDirectDrawSurface*, LPCRECT, IDirectDrawSurface*, LPCRECT, DWORD, LPDDBLTFX);

CreateWindowExAFn pCreateWindowExA = nullptr;
CreateWindowExAFn oCreateWindowExA = nullptr;
HWND WINAPI MyCreateWindowExA(
    DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName,
    DWORD dwStyle, int x, int y, int nWidth, int nHeight,
    HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam
);
CreateWindowExWFn pCreateWindowExW = nullptr;
CreateWindowExWFn oCreateWindowExW = nullptr;
HWND WINAPI MyCreateWindowExW(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName,
    DWORD dwStyle, int x, int y, int nWidth, int nHeight,
    HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam
);

WNDPROC oWndProc = nullptr;
LRESULT __stdcall MyWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

DirectDrawCreateFn pDirectDrawCreate = nullptr;
DirectDrawCreateFn oDirectDrawCreate = nullptr;
HRESULT WINAPI MyDirectDrawCreate(GUID* lpGUID, IDirectDraw** lplpDD, IUnknown* pUnkOuter);

CreateSurfaceFn pCreateSurface = nullptr;
CreateSurfaceFn oCreateSurface = nullptr;
HRESULT STDMETHODCALLTYPE MyCreateSurface(IDirectDraw* pDirectDraw, LPDDSURFACEDESC lpDDSurfaceDesc, LPDIRECTDRAWSURFACE* lplpDDSurface, IUnknown* pUnkOuter);

BltFn pBlt = nullptr;
BltFn oBlt = nullptr;
HRESULT WINAPI MyBlt(IDirectDrawSurface* pDestSurface, LPCRECT lpDestRect, IDirectDrawSurface* pSrcSurface, LPCRECT lpSrcRect, DWORD dwFlags, LPDDBLTFX lpDDBltFx);

GameInterface driver;

HWND g_hwnd;

settings::Limits productSettings;
settings::Repository repository;

static void SaveLimits() {
    switch (repository.save(productSettings)) {
    case settings::Repository::Write::saved:
        market_log::event("Settings saved"); break;
    case settings::Repository::Write::failed:
        market_log::event("Cannot save automarket.json", "ERROR"); break;
    case settings::Repository::Write::skipped: break;
    }
}

static void LoadLimits() {
    wchar_t exe[MAX_PATH]{};
    DWORD count = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (!count || count >= MAX_PATH) {
        market_log::event("Cannot locate settings directory", "ERROR");
        return;
    }
    auto path = std::filesystem::path(exe).parent_path() / L"automarket.json";
    switch (repository.load(path, productSettings)) {
    case settings::Result::loaded:
        market_log::event("Settings loaded"); break;
    case settings::Result::missing:
        SaveLimits(); break;
    case settings::Result::invalid:
        market_log::event("Invalid automarket.json; using defaults, saving disabled", "WARN"); break;
    case settings::Result::inaccessible:
        market_log::event("Cannot read automarket.json; saving disabled", "ERROR"); break;
    }
}
std::vector<std::string> availableProducts;


std::chrono::time_point<std::chrono::high_resolution_clock> lastTradeTime;
std::chrono::milliseconds tradingFrequency = std::chrono::milliseconds(100);

std::wstring ConvertToWString(const std::string& str) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.from_bytes(str);
}

bool ContainsWordIgnoreCase(const std::string& str, const std::string& word) {
    std::string lowerStr = str;
    std::string lowerWord = word;
    
    std::transform(lowerStr.begin(), lowerStr.end(), lowerStr.begin(), ::tolower);
    std::transform(lowerWord.begin(), lowerWord.end(), lowerWord.begin(), ::tolower);
    
    return lowerStr.find(lowerWord) != std::string::npos;
}

void GetWindowSize(int& width, int& height) {
    RECT rect;
    if (GetClientRect(g_hwnd, &rect)) {
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    } else {
        width = 0;
        height = 0;
    }
}

HRESULT WINAPI MyDirectDrawCreate(GUID* lpGUID, IDirectDraw** lplpDD, IUnknown* pUnkOuter) {
    MARKET_LOG_ONCE("DirectDrawCreate entered", "INFO");
    HRESULT hr = oDirectDrawCreate(lpGUID, lplpDD, pUnkOuter);

    if (!SUCCEEDED(hr) || !lplpDD || !*lplpDD) {
        MARKET_LOG_ONCE("Failed to create IDirectDraw object!", "ERROR");
        return hr;
    }

    void** vTable = *reinterpret_cast<void***>(*lplpDD);

    // Creating a hook on CreateSurface
    pCreateSurface = (CreateSurfaceFn)vTable[6];

    if (MH_CreateHook(pCreateSurface, &MyCreateSurface, reinterpret_cast<void**>(&oCreateSurface)) != MH_OK) {
        MARKET_LOG_ONCE("Failed to create hook for CreateSurface!", "ERROR");
        return hr;
    }

    if (MH_EnableHook(pCreateSurface) != MH_OK) {
        MARKET_LOG_ONCE("Failed to enable hook for CreateSurface!", "ERROR");
        MH_RemoveHook(pCreateSurface);
        return hr;
    }

    market_log::event("CreateSurface hook enabled!");

    MH_DisableHook(pDirectDrawCreate);
    MH_RemoveHook(pDirectDrawCreate);

    return hr;
}

HRESULT STDMETHODCALLTYPE MyCreateSurface(IDirectDraw* pDirectDraw, LPDDSURFACEDESC lpDDSurfaceDesc, LPDIRECTDRAWSURFACE* lplpDDSurface, IUnknown* pUnkOuter) {
    MARKET_LOG_ONCE("CreateSurface entered", "INFO");
    HRESULT hr = oCreateSurface(pDirectDraw, lpDDSurfaceDesc, lplpDDSurface, pUnkOuter);

    if (!SUCCEEDED(hr) || !lplpDDSurface || !*lplpDDSurface) {
        MARKET_LOG_ONCE("Failed to create IDirectDrawSurface object!", "ERROR");
        return hr;
    }

    void** vTable = *reinterpret_cast<void***>(*lplpDDSurface);

    // Creating a hook on Blt
    pBlt = (BltFn)vTable[5];

    if (MH_CreateHook(pBlt, &MyBlt, reinterpret_cast<void**>(&oBlt)) != MH_OK) {
        MARKET_LOG_ONCE("Failed to create hook for Blt!", "ERROR");
        return hr;
    }

    if (MH_EnableHook(pBlt) != MH_OK) {
        MARKET_LOG_ONCE("Failed to enable hook for Blt!", "ERROR");
        MH_RemoveHook(pBlt);
        return hr;
    }

    market_log::event("Blt hook enabled!");

    MH_DisableHook(pCreateSurface);
    MH_RemoveHook(pCreateSurface);

    return hr;
}

void ResetAllSettings() {


    for (const auto& product : availableProducts) {
        productSettings[product]["enabled"] = 1;
        productSettings[product]["favorite"] = 0;
        productSettings[product]["sale"] = 500;
        productSettings[product]["buy"] = 0;
    }
}

std::chrono::milliseconds GetTimeSinceLastTtrade() {
    auto start = lastTradeTime;
    auto current = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(current - start);
}

void ExecuteTrade() {
    static std::map<std::string, trade::Guard> guards;
    if (Menu::IsPaused()) return;
    if (GetTimeSinceLastTtrade() >= tradingFrequency) {
        for (const auto& [name, rule] : productSettings) {
            if (!rule.at("enabled")) { guards.erase(name); continue; }
            int before = driver.getNumberProducts(name);
            auto& guard = guards[name];
            auto action = guard.decide(before, rule.at("buy"), rule.at("sale"));
            if (action == trade::Action::none) continue;
            if (action == trade::Action::sell) driver.sellProduct(name);
            else driver.buyProduct(name);
            guard.observe(action, before, driver.getNumberProducts(name));
        }
        lastTradeTime = std::chrono::high_resolution_clock::now();
    }
}

bool MainInit(HWND hwnd);

// A localized build may assign its caption after CreateWindowEx returns.
// Only inspect the game's own foreground window on the UI thread.
static void TryLateWindowInit() {
    if (g_hwnd) return;
    static thread_local DWORD previous = 0;
    const DWORD now = GetTickCount();
    if (now - previous < 250) return;
    previous = now;

    HWND hwnd = GetForegroundWindow();
    DWORD pid = 0;
    const DWORD tid = hwnd ? GetWindowThreadProcessId(hwnd, &pid) : 0;
    if (!hwnd || pid != GetCurrentProcessId()) {
        MARKET_LOG_ONCE("Late init: waiting for game focus", "INFO");
        return;
    }
    if (tid != GetCurrentThreadId()) {
        MARKET_LOG_ONCE("Late init: UI and render threads differ", "WARN");
        return;
    }
    wchar_t title[256]{};
    if (!GetWindowTextW(hwnd, title, 256) || lstrcmpiW(title, L"Crusader") != 0) {
        MARKET_LOG_ONCE("Late init: waiting for Crusader title", "INFO");
        return;
    }
    // Reading the title may dispatch messages. Recheck before initializing.
    if (g_hwnd || !IsWindow(hwnd)) return;
    g_hwnd = hwnd;
    market_log::event("Crusader window matched (late)");
    if (!MainInit(hwnd))
        market_log::event("Late init failed", "ERROR");
}

HRESULT WINAPI MyBlt(IDirectDrawSurface* pDestSurface, LPCRECT lpDestRect, IDirectDrawSurface* pSrcSurface, LPCRECT lpSrcRect, DWORD dwFlags, LPDDBLTFX lpDDBltFx) {
    MARKET_LOG_ONCE("First Blt callback", "INFO");
    TryLateWindowInit();
    if (oWndProc) ExecuteTrade();

    HRESULT hr = oBlt(pDestSurface, lpDestRect, pSrcSurface, lpSrcRect, dwFlags, lpDDBltFx);

    if (FAILED(hr)) {
        MARKET_LOG_ONCE("Blt failed", "WARN");
        return hr;
    }

    if (!Menu::IsOpenMenu())
        return hr;

    HDC hDC;

    if (!SUCCEEDED(pDestSurface->GetDC(&hDC))) {
        MARKET_LOG_ONCE("Menu GetDC failed", "ERROR");
        return E_FAIL;
    }

    Menu::Draw(hDC);

    if (FAILED(pDestSurface->ReleaseDC(hDC))) {
        MARKET_LOG_ONCE("Menu ReleaseDC failed", "ERROR");
    } else {
        MARKET_LOG_ONCE("First menu draw completed", "INFO");
    }

    return hr;
}

bool MainInit(HWND hwnd) {
    market_log::event("MainInit started");
    availableProducts = driver.getAvailableProducts();
    ResetAllSettings();
    LoadLimits();
    Menu::Init(hwnd, productSettings, [](const char* key) {
        return driver.getNumberProducts(key);
    }, SaveLimits);
    lastTradeTime = std::chrono::high_resolution_clock::now();

    market_log::number("Products loaded", static_cast<unsigned long>(availableProducts.size()));
    oWndProc = (WNDPROC)SetWindowLongPtr(hwnd, GWLP_WNDPROC, (LONG_PTR)MyWndProc);
    if (!oWndProc) {
        market_log::number("Window procedure failed, Win32 error", GetLastError(), "ERROR");
        return false;
    }

    market_log::event("MainInit complete");
    return true;
}

HWND WINAPI MyCreateWindowExA(
    DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName,
    DWORD dwStyle, int x, int y, int nWidth, int nHeight,
    HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam
) {
    HWND hwnd = oCreateWindowExA(dwExStyle, lpClassName, lpWindowName,
                                 dwStyle, x, y, nWidth, nHeight,
                                 hWndParent, hMenu, hInstance, lpParam);

    if (hwnd != NULL && !g_hwnd) {
        char windowTitle[256];
        GetWindowTextA(hwnd, windowTitle, sizeof(windowTitle));

        MARKET_LOG_ONCE("Window callback A", "INFO");

        if (ContainsWordIgnoreCase(windowTitle, "Crusader")) {
            g_hwnd = hwnd;

            market_log::event("Crusader window matched (A)");

            MainInit(hwnd);

            MH_DisableHook(pCreateWindowExW);
            MH_RemoveHook(pCreateWindowExW);

            MH_DisableHook(pCreateWindowExA);
            MH_RemoveHook(pCreateWindowExA);
        }
    }

    return hwnd;
}

HWND WINAPI MyCreateWindowExW(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName,
    DWORD dwStyle, int x, int y, int nWidth, int nHeight,
    HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam
) {
    HWND hwnd = oCreateWindowExW(dwExStyle, lpClassName, lpWindowName,
                                 dwStyle, x, y, nWidth, nHeight,
                                 hWndParent, hMenu, hInstance, lpParam);

    if (hwnd != NULL && !g_hwnd) {
        wchar_t windowTitleW[256];
        GetWindowTextW(hwnd, windowTitleW, sizeof(windowTitleW) / sizeof(wchar_t));

        // Преобразование Unicode строки в ANSI строку
        char windowTitle[256];
        WideCharToMultiByte(CP_ACP, 0, windowTitleW, -1, windowTitle, sizeof(windowTitle), NULL, NULL);

        MARKET_LOG_ONCE("Window callback W", "INFO");

        if (ContainsWordIgnoreCase(windowTitle, "Crusader")) {
            g_hwnd = hwnd;

            market_log::event("Crusader window matched (W)");

            MainInit(hwnd);

            MH_DisableHook(pCreateWindowExW);
            MH_RemoveHook(pCreateWindowExW);

            MH_DisableHook(pCreateWindowExA);
            MH_RemoveHook(pCreateWindowExA);
        }
    }

    return hwnd;
}

bool SetupHooks() {
    if (MH_Initialize() != MH_OK)
        return false;

    // Creating a hook on DirectDrawCreate
    HMODULE hDdraw = LoadLibraryA("ddraw.dll");

    if (!hDdraw)
        return false;
    
    pDirectDrawCreate = (DirectDrawCreateFn)GetProcAddress(hDdraw, "DirectDrawCreate");

    if (!pDirectDrawCreate)
        return false;
    
    if (MH_CreateHook(pDirectDrawCreate, &MyDirectDrawCreate, reinterpret_cast<void**>(&oDirectDrawCreate)) != MH_OK)
        return false;
    
    if (MH_EnableHook(pDirectDrawCreate) != MH_OK) {
        MH_RemoveHook(pDirectDrawCreate);
        return false;
    }
    
    // Creating a window creation hook
    HMODULE hUser32 = GetModuleHandleA("user32.dll");

    if (!hUser32)
        return false;

    pCreateWindowExA = (CreateWindowExAFn)GetProcAddress(hUser32, "CreateWindowExA");

    if (!pCreateWindowExA)
        return false;

    if (MH_CreateHook(pCreateWindowExA, &MyCreateWindowExA, reinterpret_cast<void**>(&oCreateWindowExA)) != MH_OK)
        return false;

    if (MH_EnableHook(pCreateWindowExA) != MH_OK) {
        MH_RemoveHook(pCreateWindowExA);
        return false;
    }

    pCreateWindowExW = (CreateWindowExWFn)GetProcAddress(hUser32, "CreateWindowExW");

    if (!pCreateWindowExW)
        return false;
    
    if (MH_CreateHook(pCreateWindowExW, &MyCreateWindowExW, reinterpret_cast<void**>(&oCreateWindowExW)) != MH_OK)
        return false;

    if (MH_EnableHook(pCreateWindowExW) != MH_OK) {
        MH_RemoveHook(pCreateWindowExW);
        return false;
    }

    return true;
}

void CleanupHooks() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}

LRESULT __stdcall MyWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_KEYDOWN && wParam == 'M' && !(lParam & (1L << 30)))
        market_log::event("M received");
    return Menu::ImplWin32_WndProcHandler(oWndProc, hWnd, uMsg, wParam, lParam);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    switch (ul_reason_for_call) {
    case DLL_PROCESS_ATTACH:
        SetupHooks();
        break;
    case DLL_PROCESS_DETACH:
        CleanupHooks();
        break;
    }
    return TRUE;
}
