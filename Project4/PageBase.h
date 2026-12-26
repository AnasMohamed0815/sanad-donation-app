// PageBase.h - shared base for pages 8-11: GDI+ drawing (LTR coords, auto RTL mirror), fixed header, scrolling body,
// hit-testing, tabs/buttons/tables/cards, native EDIT/COMBOBOX controls that scroll with the page, async helper, toast.
#pragma once
#include "Common.h"
#include "AppCore.h"
#include "Draw.h"
#include "Loc.h"
#include "Rest.h"
#include "Settings.h"

using Gdiplus::RectF;
using Gdiplus::Color;

struct TCol { std::wstring title; float w; };                                   // w = relative width
struct TRow { std::vector<std::wstring> cells; int pillCol = -1; Color pill = Theme::Muted; };

inline std::wstring Tr(const char* k) { return Loc::T(k); }
std::unique_ptr<Gdiplus::Bitmap> BitmapFromBytes(const std::vector<char>& bytes);
Color        StatusColor(const std::wstring& key);
std::wstring StatusText(const std::wstring& key);
std::wstring CatText(const std::wstring& key);
std::wstring ShortId(const std::wstring& id);
std::wstring DateOnly(const std::wstring& iso);
std::wstring DateTimeShort(const std::wstring& iso);
std::wstring Trim(const std::wstring& s);
std::wstring LookupText(const char* prefix, const std::wstring& key);   // Tr(prefix + key), or the key itself if unknown
bool         IsUuidStr(const std::wstring& s);
std::unique_ptr<Gdiplus::Bitmap> LoadLogoFile();      // assets\\logo.png next to the exe (nullptr if missing)

class PageBase {
public:
    std::function<void(PageId, const std::wstring&)> onNavigate;
    std::function<void()> onBack;
    std::function<void()> onLanguageChanged;

    static bool Register(HINSTANCE hInst);
    HWND Create(HWND parent, HINSTANCE hInst);
    HWND Hwnd() const { return hwnd_; }
    void Open();
    void ApplyTheme();                             // call after Theme::Apply(): recreates brushes, re-themes native controls                                   // call every time the page is shown
    virtual ~PageBase();

protected:
    static constexpr float kHeaderH = 80.f;
    virtual bool ShowHeader() const { return true; }              // Login / Register hide the fixed header
    float HdrH() const { return ShowHeader() ? S(kHeaderH) : 0.f; }

    // ---- to override
    virtual const char* TitleKey() const = 0;
    virtual const char* RefreshKey() const { return "refresh"; }
    virtual const char* BackKey() const { return "back_btn"; }
    virtual bool  ShowRefresh() const { return true; }
    virtual void  DrawFixed(Gdiplus::Graphics& g) {}   // fixed layer behind the scrolling body (sidebars...), window coordinates
    virtual void  OnEdit(HWND) {}                   // EN_CHANGE of one of our edits
    virtual void  OnCreate() {}
    virtual void  OnLang() {}                       // (re)fill localized combos
    virtual void  OnOpen() {}                       // load data
    virtual void  OnRefresh() {}
    virtual float DrawBody(Gdiplus::Graphics& g, float y) = 0;   // returns bottom y
    virtual void  OnHit(int id) {}                  // ids >= 10
    virtual void  OnCombo(HWND) {}
    virtual void  OnEnter(HWND) {}

    // ---- helpers
    float S(float v) const { return v * scale_; }
    void  Invalidate() { if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE); }
    void  ApplyLang();
    void  Async(std::function<std::function<void()>()> work, bool latestOnly);   // work runs on a thread, result lambda on the UI thread
    void  Toast(const std::wstring& text, bool error = false);
    bool  Confirm(const std::wstring& text);
    static std::wstring GetText(HWND h);

    enum { EF_PASSWORD = 1, EF_MULTILINE = 2, EF_NUMBER = 4 };
    HWND  AddEdit(int flags = 0, int maxLen = 120);
    HWND  AddDate();                                                 // date picker (SysDateTimePick32)
    HWND  AddCombo();
    void  Place(HWND h, RectF r);                                    // body coordinates (LTR)
    void  Field(Gdiplus::Graphics& g, HWND edit, RectF box, float rightPad = 0, bool multiline = false);   // white rounded box + edit inside (rightPad leaves room for an icon)
    float AuthSide(Gdiplus::Graphics& g, Gdiplus::Bitmap* logo);          // fixed left panel of Login / Register; returns its width
    void  Link(Gdiplus::Graphics& g, int id, RectF r, const std::wstring& text, int align = 1);   // 0 leading, 1 centre, 2 trailing
    void  CheckBox(Gdiplus::Graphics& g, int id, RectF r, bool on, const std::wstring& text, float* textEnd = nullptr);

    void  AddHit(int id, RectF r, bool scrollable = true);
    void  FillR(Gdiplus::Graphics& g, RectF r, const Color& c);
    void  Card(Gdiplus::Graphics& g, RectF r);
    float TextW(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f);
    void  Btn(Gdiplus::Graphics& g, int id, RectF r, const wchar_t* glyph, const std::wstring& text, int style = 0,
        bool enabled = true, bool scrollable = true);               // style 0 primary, 1 secondary, 2 danger
    float Tabs(Gdiplus::Graphics& g, int idBase, float x, float y, const std::vector<std::wstring>& names, int sel);
    void  Pill(Gdiplus::Graphics& g, RectF cell, const std::wstring& text, Color c);
    void  Stat(Gdiplus::Graphics& g, RectF r, const wchar_t* glyph, const std::wstring& label, const std::wstring& value, Color accent);
    float Table(Gdiplus::Graphics& g, float x, float y, float w, const std::vector<TCol>& cols, const std::vector<TRow>& rows,
        int sel, int idBase, const std::wstring& emptyText);
    float Notice(Gdiplus::Graphics& g, float x, float y, float w, const std::wstring& text, bool error = false);

    HWND hwnd_ = nullptr;
    HINSTANCE hInst_ = nullptr;
    Painter P_;
    float scale_ = 1.f, W_ = 1200.f, H_ = 800.f, scrollY_ = 0.f, maxScroll_ = 0.f, contentH_ = 0.f;
    int hover_ = 0, pressed_ = 0;
    std::unique_ptr<Gdiplus::Font> fTitle_, fH2_, fBody_, fBodyB_, fSmall_, fSmallB_, fNum_, fIcon_, fIconL_;

private:
    struct Hit { int id; RectF r; bool scroll; };
    struct Ctl { HWND h; RECT last; bool vis; bool combo; };

    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK EditSub(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    LRESULT Msg(HWND, UINT, WPARAM, LPARAM);
    void BuildFonts();
    void OnPaint(HDC hdc);
    void DrawHeader(Gdiplus::Graphics& g);
    void DrawScrollbar(Gdiplus::Graphics& g);
    void DrawToast(Gdiplus::Graphics& g);
    void ApplyPlacement();
    int  HitTest(POINT p) const;

    HFONT hFont_ = nullptr;
    HBRUSH hWhite_ = nullptr, hBg_ = nullptr;
    void ResetCtls();
    bool tracking_ = false, toastErr_ = false;
    POINT mouse_ = { -1, -1 };
    std::vector<Hit> hits_;
    std::vector<Ctl> ctls_;
    std::map<HWND, RECT> placed_;
    std::wstring toast_;
    size_t latestTok_ = 0;
};
