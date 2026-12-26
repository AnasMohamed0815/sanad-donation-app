// RegisterPage.h - Page 1: Register (create a new account)
#pragma once
#include "PageBase.h"

class RegisterPage : public PageBase {
public:
    std::function<void()> onLoggedIn;            // only when e-mail confirmation is switched off in Supabase

protected:
    const char* TitleKey() const override { return "title_register"; }
    bool  ShowHeader() const override { return false; }
    void  OnCreate() override;
    void  OnLang() override;
    void  OnOpen() override { scrollY_ = 0; }
    void  OnCombo(HWND c) override;
    void  OnEnter(HWND) override { DoRegister(); }
    void  DrawFixed(Gdiplus::Graphics& g) override { sideW_ = AuthSide(g, logo_.get()); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    void DoRegister();
    void ClearForm();

    HWND eName_ = nullptr, eEmail_ = nullptr, ePhone_ = nullptr, ePw_ = nullptr, eConf_ = nullptr, eArea_ = nullptr;
    HWND cGov_ = nullptr, cLang_ = nullptr;
    float sideW_ = 0;
    bool agree_ = false, showPw_ = false, busy_ = false;
    std::unique_ptr<Gdiplus::Bitmap> logo_;
};
