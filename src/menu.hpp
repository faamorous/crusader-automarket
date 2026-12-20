#pragma once
#include <Windows.h>
#include "settings.hpp"
namespace Menu {
    using Stock = int(*)(const char*);
    void Init(HWND,settings::Limits&,Stock,void(*)());
    void Uninit();
    LRESULT ImplWin32_WndProcHandler(WNDPROC, HWND, UINT, WPARAM, LPARAM);
    void Draw(HDC);
    bool IsOpenMenu();
    bool IsPaused();
}
