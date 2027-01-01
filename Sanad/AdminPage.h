// AdminPage.h - Page 11: Admin Dashboard
#pragma once
#include "PageBase.h"

class AdminPage : public PageBase {
protected:
    const char* TitleKey() const override { return "title_admin"; }
    const char* RefreshKey() const override { return "refresh_dash"; }
    void  OnCreate() override;
    void  OnLang() override;
    void  OnOpen() override { Load(); }
    void  OnRefresh() override { Load(); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    struct Don { std::wstring id, title, donor, cat, qty, date, status; };
    struct Req { std::wstring id, donationId, title, who, qty, date, status; };
    struct Usr { std::wstring id, name, email, phone, date; bool blocked = false; };
    using Chart = std::vector<std::pair<std::wstring, int>>;
    struct Snap {
        int st[7] = {};
        std::vector<Don> don; std::vector<Req> req; std::vector<Usr> usr;
        Chart cat, gov, mon;
    };

    static void Demo(Snap& n);
    void Load();
    void Do(const wchar_t* fn, const std::string& body);
    void Export();
    std::vector<const Don*> FDon() const;
    std::vector<const Usr*> FUsr() const;
    float TableMore(Gdiplus::Graphics& g, float x, float y, float w, const std::vector<TCol>& cols, std::vector<TRow> rows,
        int sel, int idBase, int moreId, bool expanded);
    void HBars(Gdiplus::Graphics& g, RectF r, const std::wstring& title, Chart d, Color c, bool gov);
    void VBars(Gdiplus::Graphics& g, RectF r, const std::wstring& title, const Chart& d, Color c);

    HWND eDon_ = nullptr, eUsr_ = nullptr, cFilter_ = nullptr;
    bool loading_ = false, loaded_ = false, exp_[3] = { false, false, false };
    std::wstring err_, selDon_, selReq_, selUsr_;
    Snap d_;
};
