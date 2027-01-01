// NotificationsPage.h - Page 9: Notifications
#pragma once
#include "PageBase.h"

class NotificationsPage : public PageBase {
protected:
    const char* TitleKey() const override { return "title_notif"; }
    void  OnOpen() override { Load(); }
    void  OnRefresh() override { Load(); }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    struct N { std::wstring id, title, msg, type, date; bool read = false; };
    void Load();
    void Act(int kind, const std::wstring& id);     // 0 mark read, 1 delete, 2 mark all, 3 clear all

    bool loading_ = false;
    std::wstring error_;
    std::vector<N> items_;
    int tab_ = 0;
};
