// ProfilePage.h - Page 10: Profile & Settings
#pragma once
#include "PageBase.h"

class ProfilePage : public PageBase {
protected:
    const char* TitleKey() const override { return "title_profile"; }
    void  OnCreate() override;
    void  OnLang() override;
    void  OnOpen() override;
    void  OnRefresh() override { Load(); }
    void  OnEnter(HWND) override { if (editing_) SaveProfile(); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    struct Prof {
        std::wstring name, email, phone, gov, area, avatarUrl, role;
        std::vector<char> bytes;
    };
    void Load();
    void SetEditing(bool on);
    void SaveProfile();
    void UpdatePassword();
    void UploadAvatar();

    HWND eName_ = nullptr, eEmail_ = nullptr, ePhone_ = nullptr, eArea_ = nullptr;
    HWND eCur_ = nullptr, eNew_ = nullptr, eConf_ = nullptr;
    HWND cGov_ = nullptr;
    bool editing_ = false, loading_ = false;
    std::wstring role_;
    std::unique_ptr<Gdiplus::Bitmap> avatar_;
};
