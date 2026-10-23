#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <cstdio>
#include <cwchar>
#include <thread>
#include <memory>
#include <sstream>
#include <iomanip>
#include "hid.hpp"
#include "profile.hpp"
#include "selftest.hpp"

namespace {
constexpr UINT transferDone = WM_APP + 1;
constexpr int refreshId = 100, previewId = 101, sendId = 102, loadId = 103, saveId = 104, resetId = 105;
HWND mainWindow = nullptr;
bool smokeMode = false;
std::wstring smokeOutput;
HFONT font = nullptr, titleFont = nullptr;

std::wstring wide(const std::string& text) {
    if (text.empty()) return {};
    int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<size_t>(length), 0);
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), length);
    return result;
}
std::wstring getText(HWND control) {
    int length = GetWindowTextLengthW(control);
    std::wstring result(static_cast<size_t>(length) + 1, 0);
    GetWindowTextW(control, result.data(), length + 1); result.resize(static_cast<size_t>(length)); return result;
}
int getNumber(HWND control) {
    auto text = getText(control);
    size_t end = 0;
    int number;
    try { number = std::stoi(text, &end); } catch (...) { throw std::runtime_error("Enter a valid integer."); }
    if (end != text.size()) throw std::runtime_error("Enter a valid integer without extra characters.");
    return number;
}
uint32_t getColor(HWND control) {
    auto text = getText(control);
    if (text.size() != 7 || text[0] != L'#') throw std::runtime_error("Use color format #RRGGBB.");
    for (size_t i = 1; i < text.size(); ++i) if (!iswxdigit(text[i])) throw std::runtime_error("Invalid RGB color.");
    return static_cast<uint32_t>(std::stoul(text.substr(1), nullptr, 16));
}
std::wstring colorText(uint32_t color) {
    wchar_t text[8]; swprintf(text, 8, L"#%06x", static_cast<unsigned>(color)); return text;
}
const std::vector<std::pair<int, std::wstring>> buttonNames = {
    {0,L"Disabled"},{1,L"Left click"},{2,L"Right click"},{3,L"Middle click"},{4,L"Forward"},{5,L"Back"},
    {6,L"DPI cycle"},{7,L"DPI up"},{8,L"DPI down"},{9,L"Double click"},{11,L"Scroll up"},{12,L"Scroll down"},
    {13,L"Tilt left"},{14,L"Tilt right"},{32,L"Cut"},{33,L"Copy"},{34,L"Paste"},{35,L"Open"},{36,L"Save"},
    {37,L"Find"},{38,L"Redo"},{39,L"Undo"},{40,L"Select all"},{41,L"Print"},{42,L"Close window"},
    {43,L"Switch windows"},{44,L"Show desktop"},{45,L"Run command"},{46,L"Lock PC"},{50,L"Screenshot"},
    {51,L"Task view"},{64,L"Media player"},{65,L"Play/pause"},{66,L"Stop"},{67,L"Previous track"},
    {68,L"Next track"},{69,L"Volume up"},{70,L"Volume down"},{71,L"Mute"},{80,L"Browser home"},
    {81,L"Favorites"},{82,L"Browser forward"},{83,L"Browser back"},{84,L"Browser stop"},{85,L"Refresh"},
    {86,L"Search"},{87,L"Email"},{88,L"Calculator"},{89,L"Computer"}
};
const wchar_t* lightNames[] = {L"0 - Off",L"1 - Static",L"2 - Breathing",L"3 - Neon",L"4 - Color breathing",
    L"5 - Color static",L"6 - Mixed breathing",L"7 - Rainbow wave",L"8 - Lightning",L"9 - Static mixed",
    L"10 - Marquee",L"11 - Marquee 2"};

struct TransferResult { bool ok; std::wstring text; };
struct App {
    HWND window, tabs{}, devicesBox{}, status{}, sendButton{};
    std::array<std::vector<HWND>, 5> pages;
    std::array<HWND, 8> dpi{}, enabled{}, active{}, colors{};
    std::array<HWND, 18> buttons{};
    std::array<HWND, 4> polling{};
    HWND angle{}, ripple{}, mode{}, brightness{}, speed{}, lightColor{};
    atlas::Profile profile;
    std::vector<atlas::Device> devices;
    bool busy = false;
    std::thread worker;

    explicit App(HWND hwnd) : window(hwnd) { create(); populate(); refresh(); }
    ~App() { if (worker.joinable()) worker.join(); }
    HWND control(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                 int id = 0, int page = -1) {
        HWND c = CreateWindowExW((style & ES_AUTOHSCROLL) && std::wstring(cls) == L"EDIT" ? WS_EX_CLIENTEDGE : 0,
                    cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, window,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!c) throw std::runtime_error(atlas::windowsError("Creating control"));
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (page >= 0) pages.at(static_cast<size_t>(page)).push_back(c);
        return c;
    }
    HWND label(const wchar_t* text, int x, int y, int w, int h, int page = -1) {
        return control(L"STATIC", text, SS_LEFT, x, y, w, h, 0, page);
    }
    HWND edit(int x, int y, int w, int page, int id = 0) {
        auto c = control(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, x, y, w, 26, id, page);
        SendMessageW(c, EM_SETLIMITTEXT, 16, 0); return c;
    }
    HWND check(const wchar_t* text, int x, int y, int w, int page, int id = 0) {
        return control(L"BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w, 26, id, page);
    }
    HWND combo(int x, int y, int w, int page = -1, int id = 0) {
        return control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, w, 320, id, page);
    }
    void create() {
        auto title = label(L"ATLAS  /  WINDOWS", 24, 18, 600, 40);
        SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(titleFont), TRUE);
        label(L"Native C++ reconstruction  |  USB wired + receiver  |  v0.1.0", 24, 62, 820, 24);
        devicesBox = combo(24, 94, 684);
        control(L"BUTTON", L"Refresh devices", BS_PUSHBUTTON | WS_TABSTOP, 720, 94, 164, 27, refreshId);
        label(L"Settings shown are a local profile, not a read-back of the mouse.", 24, 132, 850, 25);
        tabs = control(WC_TABCONTROLW, L"", WS_TABSTOP, 20, 166, 866, 455);
        const wchar_t* names[] = {L"DPI / Sensor",L"Polling rate",L"Lighting",L"Buttons",L"Profiles / Info"};
        for (int i = 0; i < 5; ++i) { TCITEMW item{}; item.mask = TCIF_TEXT; item.pszText = const_cast<wchar_t*>(names[i]); TabCtrl_InsertItem(tabs, i, &item); }
        label(L"Enabled", 44, 213, 120, 22, 0); label(L"Active", 178, 213, 100, 22, 0);
        label(L"DPI", 282, 213, 120, 22, 0); label(L"Stage color", 448, 213, 200, 22, 0);
        for (int i = 0; i < 8; ++i) {
            int y = 244 + i * 34;
            enabled[i] = check((L"Stage " + std::to_wstring(i + 1)).c_str(), 44, y, 110, 0);
            active[i] = control(L"BUTTON", L"", BS_RADIOBUTTON | WS_TABSTOP, 190, y, 35, 26, 300 + i, 0);
            dpi[i] = edit(282, y, 125, 0); colors[i] = edit(448, y, 120, 0);
            control(L"BUTTON", L"Pick...", BS_PUSHBUTTON | WS_TABSTOP, 586, y, 85, 26, 400 + i, 0);
        }
        angle = check(L"Angle snap", 44, 522, 180, 0); ripple = check(L"Ripple control", 282, 522, 180, 0);
        label(L"DPI: steps of 50 through 10000, then steps of 100. Zero is allowed only for disabled stages.", 44, 563, 810, 36, 0);
        const wchar_t* rateNames[] = {L"125 Hz - Power saving",L"250 Hz - Office",L"500 Hz - Gaming",L"1000 Hz - E-sports"};
        for (int i = 0; i < 4; ++i)
            polling[i] = control(L"BUTTON", rateNames[i], BS_RADIOBUTTON | WS_TABSTOP, 48, 232 + i * 63, 390, 34, 500 + i, 1);
        label(L"Mode", 48, 230, 180, 25, 2); mode = combo(252, 228, 320, 2);
        for (auto name : lightNames) SendMessageW(mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        label(L"Brightness (1-8)", 48, 286, 190, 25, 2); brightness = edit(252, 283, 120, 2);
        label(L"Animation speed (1-8)", 48, 342, 190, 25, 2); speed = edit(252, 339, 120, 2);
        label(L"RGB color", 48, 398, 180, 25, 2); lightColor = edit(252, 395, 160, 2);
        control(L"BUTTON", L"Pick...", BS_PUSHBUTTON | WS_TABSTOP, 432, 395, 100, 26, 408, 2);
        label(L"Brightness is encoded for Static and Static mixed modes, matching the original sender.\r\nMode labels are provisional; numeric mode IDs come from the original code.", 48, 466, 780, 80, 2);
        for (int i = 0; i < 18; ++i) {
            int x = i < 9 ? 44 : 472, y = 222 + (i % 9) * 36;
            label((L"Slot " + std::to_wstring(i + 1)).c_str(), x, y + 3, 90, 23, 3);
            buttons[i] = combo(x + 92, y, 275, 3);
            for (const auto& entry : buttonNames) {
                int index = static_cast<int>(SendMessageW(buttons[i], CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(entry.second.c_str())));
                SendMessageW(buttons[i], CB_SETITEMDATA, static_cast<WPARAM>(index), entry.first);
            }
        }
        label(L"18 firmware button / gesture slots. Physical mapping beyond main buttons needs validation.\r\nCustom shortcuts and macros are not included in this build.", 44, 565, 804, 43, 3);
        control(L"BUTTON", L"Load profile...", BS_PUSHBUTTON | WS_TABSTOP, 44, 225, 170, 32, loadId, 4);
        control(L"BUTTON", L"Save profile...", BS_PUSHBUTTON | WS_TABSTOP, 230, 225, 170, 32, saveId, 4);
        control(L"BUTTON", L"Original defaults", BS_PUSHBUTTON | WS_TABSTOP, 416, 225, 190, 32, resetId, 4);
        label(L"Standalone C++ / Win32 application. No Python, Wine or vendor DLL required on Windows.\r\n\r\n"
              L"Reconstructed from the supplied Pressplay ATLAS 2025-02-06 package using REA + Ghidra.\r\n"
              L"Profiles use the versioned .atlas text format; they are not original .pro files.\r\n\r\n"
              L"Preview shows exact bytes without sending. Send affects only the selected feature tab.\r\n"
              L"A successful transfer is not a verified firmware acknowledgement.\r\n\r\n"
              L"Not implemented: Bluetooth GATT, battery UI, debounce/sleep, macro recording,\r\n"
              L"automatic application profiles, tray integration and original DuiLib skins.\r\n\r\n"
              L"Hardware changes and wireless ACK/retry behavior remain unverified.\r\n"
              L"See README.md and RECONSTRUCTION.md alongside the source.", 44, 280, 800, 300, 4);
        status = label(L"Ready - no configuration sent.", 24, 640, 500, 50);
        control(L"BUTTON", L"Preview packets", BS_PUSHBUTTON | WS_TABSTOP, 538, 638, 166, 34, previewId);
        sendButton = control(L"BUTTON", L"Send current tab", BS_PUSHBUTTON | WS_TABSTOP, 718, 638, 166, 34, sendId);
        showPage();
    }
    static bool checked(HWND c) { return SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED; }
    static void setCheck(HWND c, bool value) { SendMessageW(c, BM_SETCHECK, value ? BST_CHECKED : BST_UNCHECKED, 0); }
    void populate() {
        for (size_t i = 0; i < 8; ++i) {
            SetWindowTextW(dpi[i], std::to_wstring(profile.dpi[i]).c_str());
            SetWindowTextW(colors[i], colorText(profile.colors[i]).c_str());
            setCheck(enabled[i], profile.enabled[i]); setCheck(active[i], profile.active == static_cast<int>(i));
        }
        setCheck(angle, profile.angle); setCheck(ripple, profile.ripple);
        const int rates[] = {125,250,500,1000};
        for (size_t i = 0; i < 4; ++i) setCheck(polling[i], rates[i] == profile.polling);
        SendMessageW(mode, CB_SETCURSEL, profile.lightMode, 0);
        SetWindowTextW(brightness, std::to_wstring(profile.brightness).c_str());
        SetWindowTextW(speed, std::to_wstring(profile.speed).c_str());
        SetWindowTextW(lightColor, colorText(profile.lightColor).c_str());
        for (size_t i = 0; i < 18; ++i) {
            for (size_t j = 0; j < buttonNames.size(); ++j)
                if (buttonNames[j].first == profile.buttons[i]) SendMessageW(buttons[i], CB_SETCURSEL, j, 0);
        }
    }
    atlas::Profile collect() {
        auto p = profile;
        for (size_t i = 0; i < 8; ++i) {
            p.dpi[i] = getNumber(dpi[i]); p.colors[i] = getColor(colors[i]); p.enabled[i] = checked(enabled[i]);
            if (checked(active[i])) p.active = static_cast<int>(i);
        }
        p.angle = checked(angle); p.ripple = checked(ripple);
        const int rates[] = {125,250,500,1000};
        for (size_t i = 0; i < 4; ++i) if (checked(polling[i])) p.polling = rates[i];
        p.lightMode = static_cast<int>(SendMessageW(mode, CB_GETCURSEL, 0, 0));
        p.brightness = getNumber(brightness); p.speed = getNumber(speed); p.lightColor = getColor(lightColor);
        for (size_t i = 0; i < 18; ++i) {
            auto index = SendMessageW(buttons[i], CB_GETCURSEL, 0, 0);
            if (index == CB_ERR) throw std::runtime_error("Select an assignment for every button slot.");
            p.buttons[i] = static_cast<int>(SendMessageW(buttons[i], CB_GETITEMDATA, index, 0));
        }
        atlas::validate(p); return p;
    }
    void showPage() {
        int selected = TabCtrl_GetCurSel(tabs);
        for (size_t page = 0; page < pages.size(); ++page)
            for (auto c : pages[page]) ShowWindow(c, static_cast<int>(page) == selected ? SW_SHOW : SW_HIDE);
        InvalidateRect(window, nullptr, TRUE);
    }
    void refresh() {
        if (busy) return;
        devices = atlas::enumerateDevices();
        SendMessageW(devicesBox, CB_RESETCONTENT, 0, 0);
        for (size_t i = 0; i < devices.size(); ++i) {
            auto label = devices[i].label() + L"  #" + std::to_wstring(i + 1);
            SendMessageW(devicesBox, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        if (devices.empty()) SendMessageW(devicesBox, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"No ATLAS USB feature interface detected"));
        SendMessageW(devicesBox, CB_SETCURSEL, 0, 0);
    }
    void pickColor(HWND target) {
        uint32_t color = getColor(target);
        COLORREF custom[16]{};
        CHOOSECOLORW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = window;
        dialog.lpCustColors = custom; dialog.Flags = CC_FULLOPEN | CC_RGBINIT;
        dialog.rgbResult = RGB((color >> 16) & 255, (color >> 8) & 255, color & 255);
        if (ChooseColorW(&dialog)) {
            color = (static_cast<uint32_t>(GetRValue(dialog.rgbResult)) << 16) |
                    (static_cast<uint32_t>(GetGValue(dialog.rgbResult)) << 8) | GetBValue(dialog.rgbResult);
            SetWindowTextW(target, colorText(color).c_str());
        }
    }
    void preview() {
        auto bytes = atlas::packet(collect(), TabCtrl_GetCurSel(tabs));
        auto text = L"Report " + std::to_wstring(bytes[0]) + L", " + std::to_wstring(bytes.size()) +
                    L" bytes\r\n\r\n" + wide(atlas::hex(bytes)) + L"\r\n\r\nNo configuration transferred.";
        MessageBoxW(window, text.c_str(), L"ATLAS - exact packet preview", MB_OK | MB_ICONINFORMATION);
    }
    void send() {
        if (busy) return;
        auto bytes = atlas::packet(collect(), TabCtrl_GetCurSel(tabs));
        auto selected = SendMessageW(devicesBox, CB_GETCURSEL, 0, 0);
        if (selected < 0 || static_cast<size_t>(selected) >= devices.size()) throw std::runtime_error("No ATLAS feature interface selected.");
        auto device = devices[static_cast<size_t>(selected)];
        if (worker.joinable()) worker.join();
        busy = true; EnableWindow(sendButton, FALSE); SetWindowTextW(status, L"Sending feature report...");
        worker = std::thread([this, device, bytes] {
            auto result = std::make_unique<TransferResult>();
            try {
                atlas::sendPacket(device, bytes); result->ok = true;
                result->text = L"Transfer sent. Firmware application / wireless ACK unverified.";
            } catch (const std::exception& e) { result->ok = false; result->text = wide(e.what()); }
            auto raw = result.release();
            if (!PostMessageW(window, transferDone, 0, reinterpret_cast<LPARAM>(raw))) delete raw;
        });
    }
    std::wstring profileDialog(bool save) {
        wchar_t path[32768] = L"atlas-profile.atlas";
        OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = window;
        dialog.lpstrFilter = L"ATLAS Windows profile (*.atlas)\0*.atlas\0All files\0*.*\0\0";
        dialog.lpstrFile = path; dialog.nMaxFile = 32768; dialog.lpstrDefExt = L"atlas";
        dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        bool ok = (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) != FALSE;
        if (!ok && CommDlgExtendedError()) throw std::runtime_error("Profile file dialog failed.");
        return ok ? path : L"";
    }
    void save() {
        auto p = collect(); auto path = profileDialog(true); if (path.empty()) return;
        auto text = atlas::serialize(p);
        std::filesystem::path temp = path + L".tmp-" + std::to_wstring(GetCurrentProcessId());
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out.write(text.data(), static_cast<std::streamsize>(text.size())); out.close();
            if (!out) { DeleteFileW(temp.c_str()); throw std::runtime_error("Failed writing profile."); }
        }
        if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DWORD error = GetLastError(); DeleteFileW(temp.c_str()); throw std::runtime_error(atlas::windowsError("Saving profile", error));
        }
        profile = p; SetWindowTextW(status, L"Profile saved locally. No configuration sent.");
    }
    void load() {
        auto path = profileDialog(false); if (path.empty()) return;
        auto p = atlas::loadProfile(std::filesystem::path(path));
        // Only expose fields that the GUI can represent without changing them silently.
        for (int code : p.buttons)
            if (std::none_of(buttonNames.begin(), buttonNames.end(), [code](const auto& n) {return n.first == code;}))
                throw std::runtime_error("Profile has a button assignment not supported by this GUI.");
        profile = p; populate(); SetWindowTextW(status, L"Profile loaded locally. No configuration sent.");
    }
    void command(int id) {
        if (id >= 300 && id < 308) {
            for (int i = 0; i < 8; ++i) setCheck(active[static_cast<size_t>(i)], i == id - 300);
        } else if (id >= 500 && id < 504) {
            for (int i = 0; i < 4; ++i) setCheck(polling[static_cast<size_t>(i)], i == id - 500);
        } else if (id >= 400 && id < 409) pickColor(id == 408 ? lightColor : colors[static_cast<size_t>(id - 400)]);
        else if (id == refreshId) refresh();
        else if (id == previewId) preview();
        else if (id == sendId) send();
        else if (id == loadId) load();
        else if (id == saveId) save();
        else if (id == resetId) { profile = atlas::Profile{}; populate(); SetWindowTextW(status, L"Original defaults loaded locally. No configuration sent."); }
    }
};
std::unique_ptr<App> app;

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    try {
        switch (message) {
            case WM_CREATE:
                app = std::make_unique<App>(window);
                if (smokeMode) SetTimer(window, 1, 1200, nullptr);
                return 0;
            case WM_COMMAND: if (app && HIWORD(wparam) == BN_CLICKED) app->command(LOWORD(wparam)); return 0;
            case WM_NOTIFY:
                if (app && reinterpret_cast<NMHDR*>(lparam)->hwndFrom == app->tabs && reinterpret_cast<NMHDR*>(lparam)->code == TCN_SELCHANGE)
                    app->showPage();
                return 0;
            case transferDone: {
                std::unique_ptr<TransferResult> result(reinterpret_cast<TransferResult*>(lparam));
                app->busy = false; if (app->worker.joinable()) app->worker.join(); EnableWindow(app->sendButton, TRUE);
                SetWindowTextW(app->status, result->text.c_str());
                if (!result->ok) MessageBoxW(window, result->text.c_str(), L"ATLAS transfer", MB_OK | MB_ICONERROR);
                return 0;
            }
            case WM_TIMER:
                if (smokeMode) {
                    KillTimer(window, 1);
                    auto p = app->collect();
                    for (int section = 0; section < 5; ++section) {
                        TabCtrl_SetCurSel(app->tabs, section); app->showPage();
                        if (section < 4) atlas::packet(p, section);
                    }
                    if (atlas::serialize(p) != atlas::serialize(atlas::Profile{}))
                        throw std::runtime_error("GUI controls changed default profile values.");
                    if (!smokeOutput.empty()) {
                        std::ofstream out(std::filesystem::path(smokeOutput), std::ios::binary | std::ios::trunc);
                        out << "PASS: GUI creation, 5 tab switches, profile collection and 4 packet builders; no HID writes.\n";
                        out.close(); if (!out) throw std::runtime_error("Cannot write smoke-test receipt.");
                    }
                    PostMessageW(window, WM_CLOSE, 0, 0);
                }
                return 0;
            case WM_CLOSE:
                if (app && app->busy) { SetWindowTextW(app->status, L"Waiting for the current HID transfer to finish..."); return 0; }
                DestroyWindow(window); return 0;
            case WM_DESTROY: PostQuitMessage(0); return 0;
        }
    } catch (const std::exception& error) {
        if (smokeMode) { PostQuitMessage(1); return message == WM_CREATE ? -1 : 0; }
        MessageBoxW(window, wide(error.what()).c_str(), L"ATLAS", MB_OK | MB_ICONERROR);
        return message == WM_CREATE ? -1 : 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;
    if (argc >= 2 && std::wstring(argv[1]) == L"--self-test") {
        int code = 0; std::string result;
        try { result = "PASS: " + std::to_string(atlas::selfTest()) + " protocol/profile assertions\n"; }
        catch (const std::exception& e) { result = std::string("FAIL: ") + e.what() + "\n"; code = 1; }
        if (argc >= 3) {
            std::ofstream out(std::filesystem::path(argv[2]), std::ios::binary | std::ios::trunc);
            out << result; out.close(); if (!out) code = 1;
        } else {
            DWORD written; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), result.data(), static_cast<DWORD>(result.size()), &written, nullptr);
        }
        LocalFree(argv); return code;
    }
    smokeMode = argc >= 2 && std::wstring(argv[1]) == L"--smoke-test";
    if (smokeMode && argc >= 3) smokeOutput = argv[2];
    LocalFree(argv);
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_TAB_CLASSES}; InitCommonControlsEx(&common);
    font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    titleFont = CreateFontW(-28, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    WNDCLASSW cls{}; cls.lpfnWndProc = windowProc; cls.hInstance = instance; cls.lpszClassName = L"AtlasNativeWindows";
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW); cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    cls.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    if (!RegisterClassW(&cls)) return 1;
    RECT rectangle{0, 0, 910, 704};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&rectangle, style, FALSE, 0);
    mainWindow = CreateWindowExW(0, cls.lpszClassName, L"Pressplay ATLAS - Windows (C++)", style,
                      CW_USEDEFAULT, CW_USEDEFAULT, rectangle.right - rectangle.left, rectangle.bottom - rectangle.top,
                      nullptr, nullptr, instance, nullptr);
    if (!mainWindow) { app.reset(); DeleteObject(font); DeleteObject(titleFont); return 1; }
    ShowWindow(mainWindow, smokeMode ? SW_HIDE : show); UpdateWindow(mainWindow);
    MSG message{}; int outcome;
    while ((outcome = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(mainWindow, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    }
    app.reset(); DeleteObject(font); DeleteObject(titleFont);
    return outcome < 0 ? 1 : static_cast<int>(message.wParam);
}
