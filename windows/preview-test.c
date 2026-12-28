#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <wchar.h>

static void pump(void) {
    MSG event;
    while (PeekMessageW(&event, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&event);
    Sleep(25);
}

static uint64_t frame(HWND window) {
    RECT bounds;
    POINT origin = {0};
    assert(GetClientRect(window, &bounds) && ClientToScreen(window, &origin));
    int width = bounds.right, height = bounds.bottom;
    HDC screen = GetDC(NULL), copy = CreateCompatibleDC(screen);
    BITMAPINFO info = {0};
    info.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), width, -height,
        1, 32, BI_RGB, 0, 0, 0, 0, 0};
    uint32_t *pixels;
    HBITMAP bitmap = CreateDIBSection(copy, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    assert(bitmap);
    HGDIOBJ original = SelectObject(copy, bitmap);
    assert(BitBlt(copy, 0, 0, width, height, screen, origin.x, origin.y, SRCCOPY));
    GdiFlush();
    uint64_t hash = 0;
    unsigned green = 0;
    for (int i = 0; i < width * height; ++i) {
        uint32_t color = pixels[i];
        unsigned r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
        if (g > r + 20 && g > b + 20) {
            hash = hash * 33 + (color & 0xFFFFFF) + i;
            ++green;
        }
    }
    SelectObject(copy, original);
    DeleteObject(bitmap);
    DeleteDC(copy);
    ReleaseDC(NULL, screen);
    return green > 30 ? hash : 0;
}

static void animated(HWND child) {
    uint64_t first = 0;
    for (int i = 0; i < 160; ++i) {
        pump();
        uint64_t current = frame(child);
        if (current && first && current != first) return;
        if (current) first = current;
    }
    assert(!"Expected changing green pixels in the embedded preview");
}

int main(void) {
    SetProcessDPIAware();
    WNDCLASSW type = {0};
    type.hInstance = GetModuleHandleW(NULL);
    type.lpfnWndProc = DefWindowProcW;
    type.lpszClassName = L"MatrixRainTestHost";
    assert(RegisterClassW(&type));
    HWND host = CreateWindowExW(WS_EX_TOPMOST, type.lpszClassName, L"Preview host",
        WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 40, 40, 210, 160,
        NULL, NULL, type.hInstance, NULL);
    assert(host);

    WCHAR command[128];
    swprintf(command, 128, L"\"build\\Matrix Rain.scr\" /p:%llu", (unsigned long long)(uintptr_t)host);
    STARTUPINFOW startup = {0};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process;
    assert(CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process));

    HWND child = NULL;
    for (int i = 0; i < 160 && !child; ++i) {
        pump();
        child = FindWindowExW(host, NULL, L"MatrixRainScreenSaver", NULL);
        if (child && !IsWindowVisible(child)) child = NULL;
    }
    assert(child);
    puts("The saver created a visible child in the separate preview host.");
    fflush(stdout);
    animated(child);

    assert(SetWindowPos(host, NULL, 0, 0, 290, 200, SWP_NOMOVE | SWP_NOZORDER));
    RECT bounds = {0};
    for (int i = 0; i < 160; ++i) {
        pump();
        assert(GetClientRect(child, &bounds));
        if (bounds.right == 290 && bounds.bottom == 200) break;
    }
    assert(bounds.right == 290 && bounds.bottom == 200);
    animated(child);
    puts("The preview displayed changing frames before and after resizing.");

    DestroyWindow(host);
    for (int i = 0; i < 160 && WaitForSingleObject(process.hProcess, 0) != WAIT_OBJECT_0; ++i) pump();
    DWORD status;
    assert(GetExitCodeProcess(process.hProcess, &status) && status == 0);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    puts("The saver exited when its preview host closed.");
}
