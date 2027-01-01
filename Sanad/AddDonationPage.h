// AddDonationPage.h - Page 6: Add Donation (also used for "Edit Donation": arg "edit:<id>")
#pragma once
#include "PageBase.h"

class AddDonationPage : public PageBase {
public:
    void SetMode(const std::wstring& arg);       // "" = new donation, "edit:<uuid>" = edit an existing one

protected:
    const char* TitleKey() const override { return editId_.empty() ? "title_add" : "edit_don"; }
    void  OnCreate() override;
    void  OnLang() override;
    void  OnOpen() override;
    void  OnCombo(HWND c) override;
    void  OnEdit(HWND c) override;
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    enum Fld { F_NAME, F_CAT, F_DESC, F_QTY, F_COND, F_EXPIRY, F_GOV, F_CITY, F_PICKUP, F_AVAIL, F_COUNT };
    struct Form {
        std::wstring name, desc, city, pickup;
        int cat = 0, cond = 0, gov = 0, avail = 0, qty = 0;
        bool food = false; SYSTEMTIME expiry{};
    };
    void   ReadForm(Form& f) const;
    bool   Validate(const Form& f);
    void   ClearForm();
    void   ClearErrors();
    bool   Dirty() const;
    void   ChooseImage();
    void   RemoveImage();
    void   Submit();
    void   LoadForEdit();
    void   UpdateExpiryState();
    void   FillCombo(HWND c, const char* prefix, const char* const* codes, int n);
    void   Err(Gdiplus::Graphics& g, Fld f, RectF below);

    HWND eName_ = nullptr, eDesc_ = nullptr, eQty_ = nullptr, eCity_ = nullptr, ePickup_ = nullptr;
    HWND cCat_ = nullptr, cCond_ = nullptr, cGov_ = nullptr, cAvail_ = nullptr, dExp_ = nullptr;
    std::wstring errors_[F_COUNT];
    std::wstring editId_, imageUrl_;
    std::vector<char> imageBytes_;
    std::wstring imageExt_, imageMime_;
    std::unique_ptr<Gdiplus::Bitmap> preview_;
    bool busy_ = false;
};
