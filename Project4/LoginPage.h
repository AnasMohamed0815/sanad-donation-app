// LoginPage.h - Page 2: Login
#pragma once
#include "PageBase.h"

class LoginPage : public PageBase {
public:
    std::function<void()> onLoggedIn;            // raised after Session was filled
    void TryAutoLogin();                         // silent sign-in with the saved ("Remember me") refresh token
    void SetEmail(const std::wstring& email);

protected:
    const char* TitleKey() const override { return "title_login"; }
    bool  ShowHeader() const override { return false; }
    void  OnCreate() override;
    void  OnLang() override;
    void  OnCombo(HWND c) override;
    void  OnEnter(HWND h) override { if (h == eEmail_) SetFocus(ePw_); else DoLogin(); }
    void  DrawFixed(Gdiplus::Graphics& g) override { sideW_ = AuthSide(g, logo_.get()); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    void DoLogin();
    void Forgot();
    void ShowInfo(const char* titleKey, const char* textKey);

    HWND eEmail_ = nullptr, ePw_ = nullptr, cLang_ = nullptr;
    bool remember_ = true, showPw_ = false, busy_ = false;
    int failCount_ = 0;
    float sideW_ = 0;
    ULONGLONG lockUntil_ = 0;
    std::unique_ptr<Gdiplus::Bitmap> logo_;
};
