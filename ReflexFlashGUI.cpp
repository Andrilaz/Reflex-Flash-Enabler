// Build in an x64 Native Tools Command Prompt for Visual Studio:
// cl /nologo /utf-8 /std:c++17 /EHsc /W4 /MT /O2 ReflexFlashGUI.cpp /Fe:"Reflex Flash Enabler.exe" /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTUAC:"level='requireAdministrator' uiAccess='false'"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static_assert(sizeof(void*) == 8, "Build for Windows x64.");

namespace
{
    constexpr int enableButton = 101;
    constexpr int disableButton = 102;
    constexpr int resetButton = 103;
    constexpr int idleMarkerCheck = 104;
    constexpr int statusLabel = 105;
    constexpr int titleLabel = 106;
    constexpr int settingsLabel = 107;
    constexpr int previewLabel = 108;
    constexpr int hudLabel = 115;
    constexpr int hudStatusLabel = 116;
    constexpr int showHudButton = 117;
    constexpr int hideHudButton = 118;
    constexpr int sliderIdOffset = 10;
    constexpr UINT durationSliderLimit = 2000;
    constexpr int fileNotFound = -132;

    constexpr COLORREF windowColor = RGB(30, 31, 34);
    constexpr COLORREF cardColor = RGB(39, 40, 45);
    constexpr COLORREF borderColor = RGB(60, 62, 69);
    constexpr COLORREF fieldColor = RGB(30, 32, 36);
    constexpr COLORREF textColor = RGB(246, 246, 248);
    constexpr COLORREF secondaryText = RGB(192, 196, 206);
    constexpr COLORREF accentColor = RGB(111, 190, 242);

    constexpr RECT settingsCard{14, 44, 246, 184};
    constexpr RECT previewCard{256, 44, 394, 184};
    constexpr RECT previewBounds{265, 73, 385, 148};
    constexpr RECT hudCard{14, 220, 394, 264};

    struct FlashIndicatorParams
    {
        std::uint32_t version;
        std::uint8_t enabled;
        std::uint8_t widthPixels;
        std::uint8_t heightPixels;
        std::uint8_t xPercent;
        std::uint8_t yPercent;
        std::uint8_t showIdleMarker;
        std::uint8_t padding[2];
        std::uint32_t durationMs;
        std::uint8_t reserved[124];
    };

    static_assert(sizeof(FlashIndicatorParams) == 140);
    static_assert(offsetof(FlashIndicatorParams, enabled) == 4);
    static_assert(offsetof(FlashIndicatorParams, durationMs) == 12);

    using QueryInterface = void* (__cdecl*)(std::uint32_t);
    using NvApiInitializeOrUnload = int (__cdecl*)();
    using FlashIndicatorSet = int (__cdecl*)(FlashIndicatorParams*);

    // NVDRS_SETTING_V1 layout for a DWORD setting. Each value union takes 4100 bytes.
    struct DrsDwordValue
    {
        std::uint32_t value;
        std::uint8_t reserved[4096];
    };

    struct DrsSetting
    {
        std::uint32_t version;
        wchar_t name[2048];
        std::uint32_t id;
        std::uint32_t type;
        std::uint32_t location;
        std::uint32_t isCurrentPredefined;
        std::uint32_t isPredefinedValid;
        DrsDwordValue predefined;
        DrsDwordValue current;
    };

    static_assert(sizeof(DrsSetting) == 0x3020);
    static_assert(offsetof(DrsSetting, id) == 0x1004);
    static_assert(offsetof(DrsSetting, current) == 0x201C);

    using DrsSessionHandle = struct DrsSessionHandleTag*;
    using DrsProfileHandle = struct DrsProfileHandleTag*;
    using DrsSessionCall = int (__cdecl*)(DrsSessionHandle);

    struct DrsSession
    {
        DrsSessionCall destroy;
        DrsSessionHandle handle = nullptr;

        ~DrsSession()
        {
            if (handle)
            {
                destroy(handle);
            }
        }
    };

    int setVerificationHud(QueryInterface query, bool enabled)
    {
        // The HUD switch used by NVIDIA ReflexTestEnable v1.4 in the base profile.
        constexpr std::uint32_t verificationHudId = 0x10E82990;
        constexpr int noImplementation = -3;
        constexpr int settingNotFound = -160;

        const auto create = reinterpret_cast<int (__cdecl*)(DrsSessionHandle*)>(query(0x0694D52Eu));
        const auto destroy = reinterpret_cast<DrsSessionCall>(query(0xDAD9CFF8u));
        const auto load = reinterpret_cast<DrsSessionCall>(query(0x375DBD6Bu));
        const auto save = reinterpret_cast<DrsSessionCall>(query(0xFCBC7E14u));
        const auto getBase = reinterpret_cast<int (__cdecl*)(DrsSessionHandle, DrsProfileHandle*)>(
            query(0xDA8466A0u));
        const auto set = reinterpret_cast<int (__cdecl*)(DrsSessionHandle, DrsProfileHandle, DrsSetting*)>(
            query(0x577DD202u));
        const auto remove = reinterpret_cast<int (__cdecl*)(DrsSessionHandle, DrsProfileHandle, std::uint32_t)>(
            query(0xE4A26362u));
        if (!create || !destroy || !load || !save || !getBase || (enabled ? !set : !remove))
        {
            return noImplementation;
        }

        DrsSession session{destroy};
        int status = create(&session.handle);
        if (status != 0)
        {
            return status;
        }
        status = load(session.handle);
        if (status != 0)
        {
            return status;
        }
        DrsProfileHandle profile = nullptr;
        status = getBase(session.handle, &profile);
        if (status != 0)
        {
            return status;
        }

        if (enabled)
        {
            DrsSetting setting{};
            setting.version = 0x10000u | static_cast<std::uint32_t>(sizeof(DrsSetting));
            setting.id = verificationHudId;
            setting.current.value = 1;
            status = set(session.handle, profile, &setting);
        }
        else
        {
            status = remove(session.handle, profile, verificationHudId);
            if (status == settingNotFound)
            {
                return 0;
            }
        }
        return status == 0 ? save(session.handle) : status;
    }

    struct FlashSettings
    {
        UINT width = 160;
        UINT height = 160;
        UINT x = 25;
        UINT y = 50;
        UINT duration = 1000;
        bool showIdleMarker = true;
    };

    struct NumericField
    {
        int id;
        const wchar_t* label;
        UINT FlashSettings::*value;
        UINT minimum;
        UINT maximum;
    };

    constexpr NumericField fields[]{
        {110, L"Width, px", &FlashSettings::width, 1, 200},
        {111, L"Height, px", &FlashSettings::height, 1, 200},
        {112, L"X from left, %", &FlashSettings::x, 0, 100},
        {113, L"Y from top, %", &FlashSettings::y, 0, 100},
        {114, L"Duration, ms", &FlashSettings::duration, 1, UINT_MAX}
    };

    UINT sliderMaximum(const NumericField& field)
    {
        return field.maximum == UINT_MAX ? durationSliderLimit : field.maximum;
    }

    int applyIndicator(FlashIndicatorSet set, bool enabled, const FlashSettings& settings)
    {
        // The driver keeps geometry for 0xFF fields and duration for a zero value.
        constexpr std::uint8_t keepGeometry = 0xFF;
        FlashIndicatorParams params{
            0x0001008C, static_cast<std::uint8_t>(enabled),
            enabled ? static_cast<std::uint8_t>(settings.width) : keepGeometry,
            enabled ? static_cast<std::uint8_t>(settings.height) : keepGeometry,
            enabled ? static_cast<std::uint8_t>(settings.x) : keepGeometry,
            enabled ? static_cast<std::uint8_t>(settings.y) : keepGeometry,
            static_cast<std::uint8_t>(enabled && settings.showIdleMarker),
            {}, enabled ? settings.duration : 0u, {}
        };
        return set(&params);
    }

    struct NvApi
    {
        HMODULE module = nullptr;
        QueryInterface query = nullptr;
        NvApiInitializeOrUnload unload = nullptr;
        FlashIndicatorSet setIndicator = nullptr;
        bool initialized = false;
        std::wstring error;

        ~NvApi()
        {
            if (initialized && unload)
            {
                unload();
            }
            if (module)
            {
                FreeLibrary(module);
            }
        }

        bool connect()
        {
            module = LoadLibraryExW(
                L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!module)
            {
                const DWORD code = GetLastError();
                error = L"Could not load nvapi64.dll. Windows error: ";
                error += std::to_wstring(code);
                return false;
            }

#pragma warning(suppress: 4191)
            query = reinterpret_cast<QueryInterface>(
                GetProcAddress(module, "nvapi_QueryInterface"));
            if (!query)
            {
                error = L"nvapi_QueryInterface is unavailable.";
                return false;
            }

            const auto initialize = reinterpret_cast<NvApiInitializeOrUnload>(
                query(0x0150E828u));
            unload = reinterpret_cast<NvApiInitializeOrUnload>(query(0xD22BDD7Eu));
            if (!initialize)
            {
                error = L"NvAPI_Initialize is unavailable.";
                return false;
            }

            const int result = initialize();
            if (result != 0)
            {
                error = L"NVAPI initialization failed. Status: ";
                error += std::to_wstring(result);
                return false;
            }
            initialized = true;

            setIndicator = reinterpret_cast<FlashIndicatorSet>(query(0xBB417425u));
            if (!setIndicator)
            {
                error = L"The installed driver does not expose the flash indicator function.";
                return false;
            }
            return true;
        }
    };

    // A standard dialog whose controls are positioned in dialog units.
    struct alignas(DWORD) DialogTemplate
    {
        DLGTEMPLATE header{
            WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN |
                DS_CENTER | DS_SETFONT,
            0, 0, 0, 0, 408, 276
        };
        WORD menu = 0;
        WORD dialogClass = 0;
        wchar_t title[sizeof(L"Reflex Flash Enabler") / sizeof(wchar_t)] =
            L"Reflex Flash Enabler";
        WORD fontSize = 9;
        wchar_t fontName[sizeof(L"Segoe UI") / sizeof(wchar_t)] = L"Segoe UI";
    };
    static_assert(offsetof(DialogTemplate, menu) == sizeof(DLGTEMPLATE));

    HWND addControl(
        HWND parent, const wchar_t* windowClass, const wchar_t* text,
        DWORD style, DWORD extendedStyle, int id, RECT bounds)
    {
        MapDialogRect(parent, &bounds);
        const HWND control = CreateWindowExW(
            extendedStyle, windowClass, text, WS_CHILD | WS_VISIBLE | style,
            bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
            parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            GetModuleHandleW(nullptr), nullptr);
        SendMessageW(control, WM_SETFONT, SendMessageW(parent, WM_GETFONT, 0, 0), TRUE);
        return control;
    }

    void fillRounded(HDC dc, const RECT& bounds, int radius, COLORREF fill, COLORREF border)
    {
        if (bounds.right <= bounds.left || bounds.bottom <= bounds.top)
        {
            return;
        }
        const HBRUSH brush = CreateSolidBrush(fill);
        if (radius == 0)
        {
            FillRect(dc, &bounds, brush);
            DeleteObject(brush);
            return;
        }
        const HPEN pen = CreatePen(PS_SOLID, 1, border);
        const HGDIOBJ oldBrush = SelectObject(dc, brush);
        const HGDIOBJ oldPen = SelectObject(dc, pen);
        RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(pen);
        DeleteObject(brush);
    }

    RECT previewRect(HWND window)
    {
        RECT bounds = previewBounds;
        MapDialogRect(window, &bounds);
        return bounds;
    }

    void refreshPreview(HWND window)
    {
        const RECT bounds = previewRect(window);
        InvalidateRect(window, &bounds, FALSE);
    }

    UINT previewValue(HWND window, const NumericField& field, UINT fallback)
    {
        BOOL translated = FALSE;
        const UINT value = GetDlgItemInt(window, field.id, &translated, FALSE);
        return translated && value >= field.minimum && value <= field.maximum ? value : fallback;
    }

    void paintPreview(HWND window, HDC dc)
    {
        RECT screen = previewRect(window);
        fillRounded(dc, screen, 9, cardColor, cardColor);
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        const bool haveResolution = EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) &&
            mode.dmPelsWidth && mode.dmPelsHeight;
        const int displayWidth = haveResolution ? static_cast<int>(mode.dmPelsWidth) : 1920;
        const int displayHeight = haveResolution ? static_cast<int>(mode.dmPelsHeight) : 1080;
        const int availableWidth = screen.right - screen.left - 8;
        const int availableHeight = screen.bottom - screen.top - 8;
        const int width = std::min(availableWidth, MulDiv(availableHeight, displayWidth, displayHeight));
        const int height = MulDiv(width, displayHeight, displayWidth);
        if (width < 2 || height < 2)
        {
            return;
        }
        screen.left += (screen.right - screen.left - width) / 2;
        screen.top += (screen.bottom - screen.top - height) / 2;
        screen.right = screen.left + width;
        screen.bottom = screen.top + height;
        fillRounded(dc, screen, 9, RGB(21, 23, 27), borderColor);

        const HPEN grid = CreatePen(PS_SOLID, 1, RGB(43, 46, 53));
        const HGDIOBJ previous = SelectObject(dc, grid);
        for (int division = 1; division < 4; ++division)
        {
            const int x = screen.left + width * division / 4;
            const int y = screen.top + height * division / 4;
            MoveToEx(dc, x, screen.top + 1, nullptr);
            LineTo(dc, x, screen.bottom - 1);
            MoveToEx(dc, screen.left + 1, y, nullptr);
            LineTo(dc, screen.right - 1, y);
        }
        SelectObject(dc, previous);
        DeleteObject(grid);

        const FlashSettings defaults;
        const int markerWidth = std::clamp(MulDiv(
            static_cast<int>(previewValue(window, fields[0], defaults.width)), width, displayWidth), 2, width);
        const int markerHeight = std::clamp(MulDiv(
            static_cast<int>(previewValue(window, fields[1], defaults.height)), height, displayHeight), 2, height);
        const int x = screen.left + MulDiv(width - markerWidth,
            static_cast<int>(previewValue(window, fields[2], defaults.x)), 100);
        const int y = screen.top + MulDiv(height - markerHeight,
            static_cast<int>(previewValue(window, fields[3], defaults.y)), 100);
        fillRounded(dc, {x, y, x + markerWidth, y + markerHeight}, 3, textColor, accentColor);
    }

    void paintWindow(HWND window, HDC dc)
    {
        RECT panel{};
        GetClientRect(window, &panel);
        fillRounded(dc, panel, 0, windowColor, windowColor);
        for (RECT card : {settingsCard, previewCard, hudCard})
        {
            MapDialogRect(window, &card);
            fillRounded(dc, card, 12, cardColor, borderColor);
        }
        for (int top = 69; top <= 141; top += 18)
        {
            RECT input{198, top, 235, top + 17};
            MapDialogRect(window, &input);
            fillRounded(dc, input, 7, fieldColor, borderColor);
        }
        paintPreview(window, dc);
    }

    bool drawButton(const DRAWITEMSTRUCT& item)
    {
        const bool isHudButton = item.CtlID == showHudButton || item.CtlID == hideHudButton;
        if (!isHudButton && item.CtlID != enableButton && item.CtlID != disableButton && item.CtlID != resetButton)
        {
            return false;
        }
        const bool primary = item.CtlID == enableButton;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const bool focused = (item.itemState & ODS_FOCUS) != 0;
        const COLORREF fill = primary ? (pressed ? RGB(90, 163, 211) : accentColor)
                                      : (pressed ? RGB(56, 58, 64) : cardColor);
        const COLORREF background = isHudButton ? cardColor : windowColor;
        fillRounded(item.hDC, item.rcItem, 0, background, background);
        fillRounded(item.hDC, item.rcItem, 8, fill, focused ? textColor : (primary ? fill : borderColor));
        std::array<wchar_t, 48> label{};
        GetWindowTextW(item.hwndItem, label.data(), static_cast<int>(label.size()));
        SetBkMode(item.hDC, TRANSPARENT);
        SetTextColor(item.hDC, primary ? RGB(17, 28, 38) : textColor);
        const auto previous = SelectObject(item.hDC,
            reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0)));
        RECT bounds = item.rcItem;
        DrawTextW(item.hDC, label.data(), -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(item.hDC, previous);
        return true;
    }

    LRESULT CALLBACK repaintSlider(HWND slider, UINT message, WPARAM action, LPARAM data,
        UINT_PTR, DWORD_PTR)
    {
        if (message == WM_PAINT)
        {
            // The native trackbar can invalidate just the thumb. Our rail also changes.
            InvalidateRect(slider, nullptr, FALSE);
        }
        return DefSubclassProc(slider, message, action, data);
    }

    LRESULT drawSlider(const NMCUSTOMDRAW& item)
    {
        if (item.dwDrawStage != CDDS_PREPAINT)
        {
            return CDRF_DODEFAULT;
        }
        RECT track{}, thumb{}, client{};
        GetClientRect(item.hdr.hwndFrom, &client);
        SendMessageW(item.hdr.hwndFrom, TBM_GETCHANNELRECT, 0, reinterpret_cast<LPARAM>(&track));
        SendMessageW(item.hdr.hwndFrom, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
        fillRounded(item.hdc, client, 0, cardColor, cardColor);
        const int cy = (thumb.top + thumb.bottom) / 2;
        const int cx = (thumb.left + thumb.right) / 2;
        const int radius = std::max(4, static_cast<int>((client.bottom - client.top) / 5));
        const RECT rail{track.left, cy - 2, track.right, cy + 2};
        fillRounded(item.hdc, rail, 5, RGB(79, 82, 91), RGB(79, 82, 91));
        fillRounded(item.hdc, {rail.left, rail.top, cx, rail.bottom}, 5, accentColor, accentColor);
        fillRounded(item.hdc, {cx - radius, cy - radius, cx + radius, cy + radius},
            2 * radius, fieldColor, GetFocus() == item.hdr.hwndFrom ? textColor : accentColor);
        fillRounded(item.hdc, {cx - 3, cy - 3, cx + 3, cy + 3}, 6, accentColor, accentColor);
        return CDRF_SKIPDEFAULT;
    }

    void resetFields(HWND window)
    {
        const FlashSettings defaults;
        for (const auto& field : fields)
        {
            SetDlgItemInt(window, field.id, defaults.*field.value, FALSE);
        }
        CheckDlgButton(window, idleMarkerCheck, BST_CHECKED);
    }

    bool createControls(HWND window)
    {
        if (!addControl(window, L"Static", L"Reflex Flash Enabler", SS_LEFT, 0,
                titleLabel, {14, 12, 394, 37}) ||
            !addControl(window, L"Static", L"Flash settings", SS_LEFT, 0,
                settingsLabel, {25, 52, 231, 66}) ||
            !addControl(window, L"Static", L"Preview", SS_LEFT, 0,
                previewLabel, {266, 52, 383, 66}))
        {
            return false;
        }

        int top = 69;
        for (const auto& field : fields)
        {
            if (!addControl(window, L"Static", field.label, SS_LEFT, 0, -1,
                    {25, top + 3, 98, top + 16}))
            {
                return false;
            }
            const HWND slider = addControl(
                window, TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_NOTICKS,
                0, field.id + sliderIdOffset, {99, top, 194, top + 17});
            if (!slider || !SetWindowSubclass(slider, repaintSlider, 0, 0))
            {
                return false;
            }
            SendMessageW(slider, TBM_SETRANGEMIN, FALSE, field.minimum);
            SendMessageW(slider, TBM_SETRANGEMAX, TRUE, sliderMaximum(field));
            SendMessageW(slider, TBM_SETPAGESIZE, 0, field.maximum == UINT_MAX ? 100 : 10);

            const HWND edit = addControl(
                window, L"Edit", L"", WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL | ES_RIGHT,
                0, field.id, {201, top + 3, 232, top + 15});
            if (!edit)
            {
                return false;
            }
            SendMessageW(edit, EM_SETLIMITTEXT, field.maximum == UINT_MAX ? 10 : 3, 0);
            top += 18;
        }

        return addControl(window, L"Button", L"Show dark square between clicks",
                   WS_TABSTOP | BS_AUTOCHECKBOX, 0, idleMarkerCheck, {25, 162, 233, 177}) &&
            addControl(window, L"Static", L"",
                   SS_LEFT, 0, statusLabel, {266, 150, 384, 181}) &&
            addControl(window, L"Button", L"Reset", WS_TABSTOP | BS_OWNERDRAW,
                   0, resetButton, {14, 194, 74, 211}) &&
            addControl(window, L"Button", L"Disable", WS_TABSTOP | BS_OWNERDRAW,
                   0, disableButton, {226, 194, 291, 211}) &&
            addControl(window, L"Button", L"Enable / apply",
                   WS_TABSTOP | BS_OWNERDRAW, 0, enableButton, {297, 194, 394, 211}) &&
            addControl(window, L"Static", L"Reflex Verification HUD", SS_LEFT, 0,
                   hudLabel, {25, 227, 218, 242}) &&
            addControl(window, L"Static", L"Restart the game after changes.", SS_LEFT, 0,
                   hudStatusLabel, {25, 244, 218, 258}) &&
            addControl(window, L"Button", L"Show HUD", WS_TABSTOP | BS_OWNERDRAW,
                   0, showHudButton, {226, 233, 301, 251}) &&
            addControl(window, L"Button", L"Hide HUD", WS_TABSTOP | BS_OWNERDRAW,
                   0, hideHudButton, {307, 233, 383, 251});
    }

    void applyWindowStyle(HWND window)
    {
        const BOOL dark = TRUE;
        const auto rounded = DWMWCP_ROUND;
        DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &rounded, sizeof(rounded));
        DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &windowColor, sizeof(windowColor));
        DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &textColor, sizeof(textColor));
        SetWindowTheme(GetDlgItem(window, idleMarkerCheck), L"", L"");

        LOGFONTW font{};
        const auto base = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
        if (!GetObjectW(base, sizeof(font), &font))
        {
            return;
        }
        font.lfWeight = FW_SEMIBOLD;
        font.lfHeight = MulDiv(font.lfHeight, 11, 9);
        const HFONT heading = CreateFontIndirectW(&font);
        if (heading)
        {
            SetPropW(window, L"HeadingFont", heading);
            SendDlgItemMessageW(window, settingsLabel, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
            SendDlgItemMessageW(window, previewLabel, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
            SendDlgItemMessageW(window, hudLabel, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
        }
        font.lfHeight = MulDiv(font.lfHeight, 20, 11);
        const HFONT title = CreateFontIndirectW(&font);
        if (title)
        {
            SetPropW(window, L"TitleFont", title);
            SendDlgItemMessageW(window, titleLabel, WM_SETFONT, reinterpret_cast<WPARAM>(title), TRUE);
        }
    }

    bool syncSliderAndValue(HWND window, UINT message, WPARAM action, LPARAM control)
    {
        if (message != WM_HSCROLL &&
            (message != WM_COMMAND || HIWORD(action) != EN_CHANGE))
        {
            return false;
        }
        const int id = GetDlgCtrlID(reinterpret_cast<HWND>(control));
        for (const auto& field : fields)
        {
            const int sliderId = field.id + sliderIdOffset;
            if (message == WM_HSCROLL && id == sliderId)
            {
                const LRESULT position = SendDlgItemMessageW(window, sliderId, TBM_GETPOS, 0, 0);
                SetDlgItemInt(window, field.id, static_cast<UINT>(position), FALSE);
                refreshPreview(window);
                return true;
            }
            if (message == WM_COMMAND && id == field.id)
            {
                BOOL translated = FALSE;
                const UINT value = GetDlgItemInt(window, field.id, &translated, FALSE);
                if (translated && value >= field.minimum && value <= field.maximum)
                {
                    const UINT position = std::min(value, sliderMaximum(field));
                    const HWND slider = GetDlgItem(window, sliderId);
                    SendMessageW(slider, TBM_SETPOS, TRUE, position);
                    InvalidateRect(slider, nullptr, FALSE);
                }
                refreshPreview(window);
                return true;
            }
        }
        return false;
    }

    bool readSettings(HWND window, FlashSettings& settings)
    {
        for (const auto& field : fields)
        {
            std::array<wchar_t, 16> text{};
            GetDlgItemTextW(window, field.id, text.data(), static_cast<int>(text.size()));
            BOOL translated = FALSE;
            const UINT value = GetDlgItemInt(window, field.id, &translated, FALSE);
            const std::wstring_view digits(text.data());
            if (!translated || digits.find_first_not_of(L"0123456789") != std::wstring_view::npos ||
                value < field.minimum || value > field.maximum)
            {
                std::wstring message = field.label;
                message += field.maximum == UINT_MAX
                    ? L": enter a positive integer."
                    : L": enter " + std::to_wstring(field.minimum) +
                        L" to " + std::to_wstring(field.maximum) + L".";
                SetDlgItemTextW(window, statusLabel, message.c_str());
                const HWND edit = GetDlgItem(window, field.id);
                SetFocus(edit);
                SendMessageW(edit, EM_SETSEL, 0, -1);
                return false;
            }
            settings.*field.value = value;
        }
        settings.showIdleMarker = IsDlgButtonChecked(window, idleMarkerCheck) == BST_CHECKED;
        return true;
    }

    void toggleIndicator(HWND window, const NvApi& api, bool enable)
    {
        FlashSettings settings;
        if (enable && !readSettings(window, settings))
        {
            return;
        }
        const int status = applyIndicator(api.setIndicator, enable, settings);
        std::wstring message;
        if (status == 0)
        {
            message = enable
                ? L"Applied. Return to the game and left-click."
                : L"Disabled.";
        }
        else
        {
            message = L"NVAPI error: ";
            message += std::to_wstring(status);
            if (status == fileNotFound)
            {
                message += L"\nCheck the NVIDIA Display Container LS service.";
            }
        }

        SetDlgItemTextW(window, statusLabel, message.c_str());
    }

    void toggleHud(HWND window, const NvApi& api, bool enabled)
    {
        const int status = setVerificationHud(api.query, enabled);
        if (status == 0)
        {
            SetDlgItemTextW(window, hudStatusLabel, enabled
                ? L"HUD enabled. Restart the game."
                : L"HUD disabled. Restart the game.");
            return;
        }
        const std::wstring message = L"HUD profile update failed. NVAPI " + std::to_wstring(status);
        SetDlgItemTextW(window, hudStatusLabel, message.c_str());
    }

    INT_PTR CALLBACK onDialogEvent(HWND window, UINT notification, WPARAM action, LPARAM data)
    {
        if (notification == WM_INITDIALOG)
        {
            SetWindowLongPtrW(window, DWLP_USER, data);
            if (!createControls(window))
            {
                EndDialog(window, -1);
                return TRUE;
            }
            applyWindowStyle(window);
            resetFields(window);
            SendMessageW(window, DM_SETDEFID, enableButton, 0);
            return TRUE;
        }
        if (notification == WM_LBUTTONDOWN)
        {
            POINT cursor{GET_X_LPARAM(data), GET_Y_LPARAM(data)};
            ClientToScreen(window, &cursor);
            SendMessageW(window, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(cursor.x, cursor.y));
            return TRUE;
        }
        if (notification == WM_PAINT)
        {
            PAINTSTRUCT paint{};
            const HDC dc = BeginPaint(window, &paint);
            paintWindow(window, dc);
            EndPaint(window, &paint);
            return TRUE;
        }
        if (notification == WM_PRINTCLIENT)
        {
            paintWindow(window, reinterpret_cast<HDC>(action));
            return TRUE;
        }
        if (notification == WM_ERASEBKGND)
        {
            return TRUE;
        }
        if (notification == WM_CTLCOLORSTATIC || notification == WM_CTLCOLOREDIT ||
            notification == WM_CTLCOLORBTN)
        {
            static const HBRUSH background = CreateSolidBrush(windowColor);
            static const HBRUSH card = CreateSolidBrush(cardColor);
            static const HBRUSH input = CreateSolidBrush(fieldColor);
            const HDC dc = reinterpret_cast<HDC>(action);
            const int id = GetDlgCtrlID(reinterpret_cast<HWND>(data));
            const bool isInput = notification == WM_CTLCOLOREDIT;
            SetTextColor(dc, id == statusLabel || id == hudStatusLabel ? secondaryText : textColor);
            SetBkColor(dc, isInput ? fieldColor : (id == titleLabel ? windowColor : cardColor));
            return reinterpret_cast<INT_PTR>(isInput ? input : (id == titleLabel ? background : card));
        }
        if (notification == WM_DRAWITEM && drawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(data)))
        {
            return TRUE;
        }
        if (notification == WM_NOTIFY)
        {
            const auto& header = *reinterpret_cast<const NMHDR*>(data);
            if (header.code == NM_CUSTOMDRAW &&
                header.idFrom >= static_cast<UINT_PTR>(fields[0].id + sliderIdOffset) &&
                header.idFrom <= static_cast<UINT_PTR>(fields[4].id + sliderIdOffset))
            {
                const auto& item = *reinterpret_cast<const NMCUSTOMDRAW*>(data);
                SetWindowLongPtrW(window, DWLP_MSGRESULT, drawSlider(item));
                return TRUE;
            }
        }
        if (notification == WM_NCDESTROY)
        {
            DeleteObject(RemovePropW(window, L"TitleFont"));
            DeleteObject(RemovePropW(window, L"HeadingFont"));
            return FALSE;
        }
        if (notification == WM_CLOSE || (notification == WM_COMMAND && LOWORD(action) == IDCANCEL))
        {
            EndDialog(window, 0);
            return TRUE;
        }
        if (syncSliderAndValue(window, notification, action, data))
        {
            return TRUE;
        }
        if (notification == WM_COMMAND && HIWORD(action) == BN_CLICKED)
        {
            const int button = LOWORD(action);
            if (button == resetButton)
            {
                resetFields(window);
                SetDlgItemTextW(window, statusLabel, L"Defaults restored. Click Enable / apply.");
                return TRUE;
            }
            if (button == enableButton || button == disableButton)
            {
                const auto* api = reinterpret_cast<const NvApi*>(
                    GetWindowLongPtrW(window, DWLP_USER));
                toggleIndicator(window, *api, button == enableButton);
                return TRUE;
            }
            if (button == showHudButton || button == hideHudButton)
            {
                const auto* api = reinterpret_cast<const NvApi*>(
                    GetWindowLongPtrW(window, DWLP_USER));
                toggleHud(window, *api, button == showHudButton);
                return TRUE;
            }
        }
        return FALSE;
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int)
{
    const bool probeOnly = std::wstring_view(arguments) == L"--probe";
    NvApi api;
    if (!api.connect())
    {
        if (!probeOnly)
        {
            MessageBoxW(nullptr, api.error.c_str(), L"Reflex Flash Enabler",
                MB_OK | MB_ICONERROR);
        }
        return 1;
    }
    if (probeOnly)
    {
        return 0;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const INITCOMMONCONTROLSEX controls{sizeof(INITCOMMONCONTROLSEX), ICC_BAR_CLASSES};
    if (!InitCommonControlsEx(&controls))
    {
        MessageBoxW(nullptr, L"Could not initialize the slider controls.", L"Reflex Flash Enabler",
            MB_OK | MB_ICONERROR);
        return 1;
    }
    const DialogTemplate dialog;
    const INT_PTR result = DialogBoxIndirectParamW(
        instance, &dialog.header, nullptr, onDialogEvent, reinterpret_cast<LPARAM>(&api));
    if (result == -1)
    {
        MessageBoxW(nullptr, L"Could not open the settings window.", L"Reflex Flash Enabler",
            MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}

