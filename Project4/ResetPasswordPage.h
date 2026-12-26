// ResetPasswordPage.h - "Forgot password": e-mail -> code -> new password (no web page needed).
#pragma once
#include "PageBase.h"

class ResetPasswordPage : public PageBase {
public:
    void SetEmail(const std::wstring& e);

protected:
    const char* TitleKey() const override { return "title_reset"; }
    bool  ShowHeader() const override { return false; }
    void  OnCreate() override;
    void  OnOpen() override { step_ = 0; for (HWND h : { eCode_, eNew_, eConf_ }) SetWindowTextW(h, L""); showPw_ = false; Invalidate(); }
    void  OnEnter(HWND h) override { if (step_ == 0) SendCode(); else if (h == eConf_ || h == eNew_ || h == eCode_) DoReset(); }
    void  DrawFixed(Gdiplus::Graphics& g) override { sideW_ = AuthSide(g, logo_.get()); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    void SendCode();
    void DoReset();

    HWND eEmail_ = nullptr, eCode_ = nullptr, eNew_ = nullptr, eConf_ = nullptr;
    int step_ = 0;                       // 0 = ask for the e-mail, 1 = code + new password
    bool busy_ = false, showPw_ = false;
    float sideW_ = 0;
    ULONGLONG lastSend_ = 0;
    std::wstring email_;
    std::unique_ptr<Gdiplus::Bitmap> logo_;
};
