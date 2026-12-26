// ActivityPage.h - Page 8: My Activity
#pragma once
#include "PageBase.h"

class ActivityPage : public PageBase {
public:
    void SetTab(const std::wstring& arg) { tab_ = arg == L"requests" ? 1 : 0; sel_ = -1; }   // "donations" | "requests" | "completed"
protected:
    const char* TitleKey() const override { return "title_activity"; }
    void  OnOpen() override { Load(); }
    void  OnRefresh() override { Load(); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    struct Row { std::wstring id, ref, name, cat, qty, date, status, who; };
    static void Demo(std::vector<Row>& d, std::vector<Row>& r);
    std::vector<const Row*> View() const;
    void Load();
    void Mutate(const wchar_t* fn, const std::wstring& id);

    bool loading_ = false;
    std::wstring error_;
    std::vector<Row> don_, req_;
    int tab_ = 0, sel_ = -1;
};
