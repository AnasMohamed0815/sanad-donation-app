#pragma once
#include "Common.h"

// Borderless, centered window: logo + progress bar. Fades in, waits, fades out, then raises onFinished.
class SplashWindow {
public:
    std::function<void()> onFinished;     // called once, when the splash closes
    DWORD minDurationMs = 2400;           // how long the logo stays fully visible

    static bool Register(HINSTANCE hInst);
    HWND Create(HINSTANCE hInst);

private:
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT OnMessage(HWND, UINT, WPARAM, LPARAM);
    void Paint(HDC hdc);
    void Tick();

    HWND  hwnd_ = nullptr;
    float scale_ = 1.f;
    DWORD start_ = 0;
    bool  finished_ = false;
    std::unique_ptr<Gdiplus::Bitmap> logo_;
};