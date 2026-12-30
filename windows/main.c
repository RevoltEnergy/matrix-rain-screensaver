#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <errno.h>
#include <stdlib.h>
#include <wchar.h>

#include "../common/rain.h"
#include "resource.h"

static Rain rain;
static HFONT fonts[RAIN_LAYERS];
static HDC buffer;
static HBITMAP bitmap, original_bitmap;
static HWND preview_host;
static BOOL closing;
static POINT starting_mouse;
static ULONGLONG started, last_frame, last_settings_check;

static const WCHAR settings_key[] = L"Software\\MatrixRain";

static RainSettings load_settings(void) {
    RainSettings settings = rain_default_settings();
    DWORD values[3];
    DWORD size = sizeof(values);
    if (RegGetValueW(HKEY_CURRENT_USER, settings_key, L"Settings", RRF_RT_REG_BINARY,
                     NULL, values, &size) == ERROR_SUCCESS && size == sizeof(values)) {
        settings = rain_valid_settings((RainSettings){values[0], values[1], values[2]});
    }
    return settings;
}

static BOOL save_settings(RainSettings settings) {
    DWORD values[] = {settings.speed, settings.density, settings.color};
    return RegSetKeyValueW(HKEY_CURRENT_USER, settings_key, L"Settings", REG_BINARY,
                          values, sizeof(values)) == ERROR_SUCCESS;
}

static void update_settings_labels(HWND dialog, RainSettings settings) {
    WCHAR label[16];
    swprintf(label, 16, L"%u%%", settings.speed);
    SetDlgItemTextW(dialog, IDC_RAIN_SPEED_VALUE, label);
    swprintf(label, 16, L"%u%%", settings.density);
    SetDlgItemTextW(dialog, IDC_RAIN_DENSITY_VALUE, label);
    swprintf(label, 16, L"#%06lX", (unsigned long)settings.color);
    SetDlgItemTextW(dialog, IDC_RAIN_COLOR, label);
}

static void set_settings_controls(HWND dialog, RainSettings settings) {
    SendDlgItemMessageW(dialog, IDC_RAIN_SPEED, TBM_SETPOS, TRUE, settings.speed);
    SendDlgItemMessageW(dialog, IDC_RAIN_DENSITY, TBM_SETPOS, TRUE, settings.density);
    update_settings_labels(dialog, settings);
}

static INT_PTR CALLBACK settings_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_INITDIALOG) {
        RainSettings *settings = (RainSettings *)lparam;
        SetWindowLongPtrW(dialog, DWLP_USER, (LONG_PTR)settings);
        SendDlgItemMessageW(dialog, IDC_RAIN_SPEED, TBM_SETRANGE, TRUE,
            MAKELPARAM(RAIN_MIN_SPEED, RAIN_MAX_SPEED));
        SendDlgItemMessageW(dialog, IDC_RAIN_DENSITY, TBM_SETRANGE, TRUE,
            MAKELPARAM(RAIN_MIN_DENSITY, RAIN_MAX_DENSITY));
        set_settings_controls(dialog, *settings);
        return TRUE;
    }

    RainSettings *settings = (RainSettings *)GetWindowLongPtrW(dialog, DWLP_USER);
    if (!settings) return FALSE;

    if (message == WM_HSCROLL) {
        settings->speed = (unsigned)SendDlgItemMessageW(dialog, IDC_RAIN_SPEED, TBM_GETPOS, 0, 0);
        settings->density = (unsigned)SendDlgItemMessageW(dialog, IDC_RAIN_DENSITY, TBM_GETPOS, 0, 0);
        update_settings_labels(dialog, *settings);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        switch (LOWORD(wparam)) {
            case IDC_RAIN_COLOR: {
                static COLORREF custom_colors[16];
                CHOOSECOLORW picker = {0};
                picker.lStructSize = sizeof(picker);
                picker.hwndOwner = dialog;
                picker.rgbResult = RGB(settings->color >> 16, settings->color >> 8, settings->color);
                picker.lpCustColors = custom_colors;
                picker.Flags = CC_RGBINIT | CC_FULLOPEN;
                if (ChooseColorW(&picker)) {
                    settings->color = (uint32_t)GetRValue(picker.rgbResult) << 16 |
                                      (uint32_t)GetGValue(picker.rgbResult) << 8 |
                                      GetBValue(picker.rgbResult);
                    update_settings_labels(dialog, *settings);
                }
                return TRUE;
            }
            case IDC_RAIN_RESET:
                *settings = rain_default_settings();
                set_settings_controls(dialog, *settings);
                return TRUE;
            case IDOK:
                if (save_settings(*settings)) {
                    EndDialog(dialog, IDOK);
                } else {
                    MessageBoxW(dialog, L"Could not save the settings.", L"Matrix Rain",
                                MB_OK | MB_ICONERROR);
                }
                return TRUE;
            case IDCANCEL:
                EndDialog(dialog, IDCANCEL);
                return TRUE;
        }
    }
    if (message == WM_CLOSE) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static void release_buffer(void) {
    if (buffer) {
        SelectObject(buffer, original_bitmap);
        DeleteObject(bitmap);
        DeleteDC(buffer);
        buffer = NULL;
    }
}

static void paint_glyph(void *context, int x, int y, unsigned layer,
                        unsigned shade, RainGlyph glyph) {
    HDC dc = context;
    unsigned char rgb[3];
    rain_color(rain.settings, layer, shade, rgb);
    SelectObject(dc, fonts[layer]);
    SetTextColor(dc, RGB(rgb[0], rgb[1], rgb[2]));
    WCHAR text = rain_alphabet[glyph.index];
    const int scale = preview_host ? 2 : 1;
    int center = x / scale;
    XFORM reflection = {-1, 0, 0, 1, 2.0f * center, 0};
    BOOL mirrored = glyph.mirrored && SetWorldTransform(dc, &reflection);
    TextOutW(dc, center, (y - rain_font_sizes[layer] / 2) / scale, &text, 1);
    if (mirrored) ModifyWorldTransform(dc, NULL, MWT_IDENTITY);
}

static void paint_frame(HWND window, HDC dc) {
    RECT bounds;
    GetClientRect(window, &bounds);
    const int scale = preview_host ? 2 : 1;
    if (!IsRectEmpty(&bounds) && rain_resize(&rain, bounds.right * scale, bounds.bottom * scale)) {
        if (!buffer) {
            HDC compatible = CreateCompatibleDC(dc);
            HBITMAP surface = CreateCompatibleBitmap(dc, bounds.right, bounds.bottom);
            if (compatible && surface) {
                buffer = compatible;
                bitmap = surface;
                original_bitmap = SelectObject(buffer, bitmap);
            } else {
                if (compatible) DeleteDC(compatible);
                if (surface) DeleteObject(surface);
            }
        }
        HDC target = buffer ? buffer : dc;
        FillRect(target, &bounds, GetStockObject(BLACK_BRUSH));
        SetBkMode(target, TRANSPARENT);
        SetTextAlign(target, TA_CENTER | TA_TOP);
        HGDIOBJ previous_font = GetCurrentObject(target, OBJ_FONT);
        int graphics_mode = SetGraphicsMode(target, GM_ADVANCED);
        rain_draw(&rain, paint_glyph, target);
        if (graphics_mode) SetGraphicsMode(target, graphics_mode);
        SelectObject(target, previous_font);
        if (buffer) BitBlt(dc, 0, 0, bounds.right, bounds.bottom, buffer, 0, 0, SRCCOPY);
    }
}

static void close_window(HWND window) {
    // DestroyWindow can send WM_ACTIVATE before the window finishes closing.
    if (closing) return;
    closing = TRUE;
    DestroyWindow(window);
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_CREATE:
            GetCursorPos(&starting_mouse);
            last_settings_check = last_frame = started = GetTickCount64();
            for (unsigned layer = 0; layer < RAIN_LAYERS; ++layer) {
                int size = preview_host ? (rain_font_sizes[layer] + 1) / 2 : rain_font_sizes[layer];
                fonts[layer] = CreateFontW(-size, 0, 0, 0, FW_SEMIBOLD,
                    FALSE, FALSE, FALSE, SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
            }
            if (!SetTimer(window, 1, 1000 / 30, NULL)) {
                for (unsigned layer = 0; layer < RAIN_LAYERS; ++layer) DeleteObject(fonts[layer]);
                return -1;
            }
            return 0;
        case WM_TIMER: {
            if (preview_host) {
                RECT host_bounds, child_bounds;
                if (!GetClientRect(preview_host, &host_bounds)) {
                    close_window(window);
                    return 0;
                }
                GetClientRect(window, &child_bounds);
                if (host_bounds.right != child_bounds.right || host_bounds.bottom != child_bounds.bottom) {
                    SetWindowPos(window, NULL, 0, 0, host_bounds.right, host_bounds.bottom,
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                }
            }
            ULONGLONG now = GetTickCount64();
            if (preview_host && now - last_settings_check >= 1000) {
                rain.settings = load_settings();
                last_settings_check = now;
            }
            rain_advance(&rain, (now - last_frame) / 1000.0);
            last_frame = now;
            InvalidateRect(window, NULL, FALSE);
            return 0;
        }
        case WM_SIZE:
            release_buffer();
            InvalidateRect(window, NULL, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(window, &paint);
            if (dc) paint_frame(window, dc);
            EndPaint(window, &paint);
            return 0;
        }
        case WM_PRINTCLIENT:
            if (wparam) paint_frame(window, (HDC)wparam);
            return 0;
        case WM_SETCURSOR:
            if (!preview_host) {
                SetCursor(NULL);
                return TRUE;
            }
            break;
        case WM_MOUSEMOVE:
            if (!preview_host) {
                POINT mouse;
                if (GetCursorPos(&mouse) && GetTickCount64() - started > 300 &&
                    (labs(mouse.x - starting_mouse.x) > 5 || labs(mouse.y - starting_mouse.y) > 5)) {
                    close_window(window);
                }
            }
            return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        case WM_MOUSEWHEEL:
            if (!preview_host) close_window(window);
            return 0;
        case WM_ACTIVATE:
            if (!preview_host && LOWORD(wparam) == WA_INACTIVE && GetTickCount64() - started > 300) {
                close_window(window);
            }
            return 0;
        case WM_CLOSE:
            close_window(window);
            return 0;
        case WM_DESTROY:
            KillTimer(window, 1);
            release_buffer();
            for (unsigned layer = 0; layer < RAIN_LAYERS; ++layer) DeleteObject(fonts[layer]);
            free(rain.streams);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static HWND parent_window(const WCHAR *option, int count, WCHAR **args) {
    const WCHAR *value = option + 2;
    if (*value == L':') ++value;
    if (!*value && count > 2) value = args[2];
    if (*value < L'0' || *value > L'9') return NULL;

    WCHAR *end;
    errno = 0;
    unsigned long long handle = wcstoull(value, &end, 10);
    if (errno || *end || !handle || handle > UINTPTR_MAX) return NULL;
    return (HWND)(uintptr_t)handle;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, LPWSTR command, int show) {
    (void)previous;
    (void)command;
    (void)show;
    int count = 0;
    WCHAR **args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return 1;
    const WCHAR *option = count > 1 ? args[1] : L"/c";
    WCHAR mode = (option[0] == L'/' || option[0] == L'-') ? option[1] : 0;
    HWND parent = NULL;
    if (mode == L'p' || mode == L'P' || mode == L'c' || mode == L'C') {
        parent = parent_window(option, count, args);
    }
    LocalFree(args);
    if (mode == L'c' || mode == L'C') {
        INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_BAR_CLASSES};
        if (!InitCommonControlsEx(&controls)) return 1;
        RainSettings settings = load_settings();
        return DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_RAIN_SETTINGS),
            IsWindow(parent) ? parent : NULL, settings_dialog, (LPARAM)&settings) == -1;
    }
    if (mode == L'p' || mode == L'P') {
        if (!IsWindow(parent)) return 1;
        preview_host = parent;
        DPI_AWARENESS_CONTEXT context = GetWindowDpiAwarenessContext(preview_host);
        if (context) SetThreadDpiAwarenessContext(context);
    } else {
        if (mode != L's' && mode != L'S') return 1;
        SetProcessDPIAware();
    }
    rain.settings = load_settings();
    WNDCLASSW type = {0};
    type.lpfnWndProc = window_proc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(NULL, IDC_ARROW);
    type.lpszClassName = L"MatrixRainScreenSaver";
    if (!RegisterClassW(&type)) return 1;

    RECT bounds;
    if (preview_host) {
        if (!GetClientRect(preview_host, &bounds)) return 1;
    } else {
        bounds.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
        bounds.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
        bounds.right = bounds.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
        bounds.bottom = bounds.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    }
    HWND window = CreateWindowExW(preview_host ? WS_EX_NOPARENTNOTIFY : WS_EX_TOPMOST,
        type.lpszClassName, L"Matrix Rain",
        preview_host ? WS_CHILD | WS_CLIPSIBLINGS : WS_POPUP | WS_VISIBLE,
        bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
        parent, NULL, instance, NULL);
    if (!window) return 1;
    if (preview_host) {
        SetWindowPos(window, HWND_TOP, 0, 0, bounds.right, bounds.bottom,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        UpdateWindow(window);
    } else {
        SetCursor(NULL);
    }

    MSG event;
    BOOL result;
    while ((result = GetMessageW(&event, NULL, 0, 0)) > 0) {
        TranslateMessage(&event);
        DispatchMessageW(&event);
    }
    return result < 0;
}
