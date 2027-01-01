// RequestDonationPage.h - Page 7: Request Donation
#pragma once
#include "PageBase.h"

class RequestDonationPage : public PageBase {
public:
    void SetDonation(const std::wstring& id) { id_ = id; }

protected:
    const char* TitleKey() const override { return "title_request"; }
    const char* BackKey() const override { return "back_btn"; }
    void  OnCreate() override;
    void  OnLang() override;
    void  OnOpen() override { Load(); }
    void  OnRefresh() override { Load(); }
    void  OnCombo(HWND c) override;
    void  OnEdit(HWND c) override;
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    enum Fld { R_QTY, R_NAME, R_PHONE, R_GOV, R_CITY, R_PICKUP, R_DATE, R_MSG, R_COUNT };
    struct Sum {
        std::wstring id, title, cat, donor, donorGov, imageUrl;
        int avail = 0;
        std::vector<char> img;
    };
    struct Pre { std::wstring name, phone, gov, city; };
    void Load();
    void ClearForm();
    void ClearErrors();
    bool Validate(std::wstring& phone, SYSTEMTIME& date);
    void Submit();
    void Err(Gdiplus::Graphics& g, Fld f, RectF below);

    HWND eQty_ = nullptr, eName_ = nullptr, ePhone_ = nullptr, eCity_ = nullptr, ePickup_ = nullptr, eMsg_ = nullptr;
    HWND cGov_ = nullptr, dDate_ = nullptr;
    std::wstring id_, error_, errors_[R_COUNT];
    bool loading_ = false, busy_ = false;
    Sum s_;
    Pre pre_;
    std::unique_ptr<Gdiplus::Bitmap> img_;
};
