// SettingsPage.h - Settings: language, appearance (light / dark / system), notifications, privacy & security, about.
// (Editing the profile lives in the Profile page.)
#pragma once
#include "PageBase.h"

class SettingsPage : public PageBase {
public:
    std::function<void()> onThemeChanged;         // the host re-applies the palette to every page

protected:
    const char* TitleKey() const override { return "title_settings"; }
    bool  ShowRefresh() const override { return false; }
    float DrawBody(Gdiplus::Graphics& g, float y) override;
    void  OnHit(int id) override;

private:
    void Toggle(Gdiplus::Graphics& g, int id, RectF row, const std::wstring& title, const std::wstring& sub, bool on);
    void Mock(Gdiplus::Graphics& g, RectF r, bool dark);
    void SetLanguage(int i);
    void SetTheme(int i);
    void SyncServer();
    void ResetAll();
};
