#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>

#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/html/parser.hpp"
#include "browserdirector/layout/layout.hpp"
#include "browserdirector/network/http.hpp"
#include "browserdirector/paint/paint.hpp"
#include "browserdirector/paint/software.hpp"
#include "browserdirector/url.hpp"
#include "browserdirector/xml/parser.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {
constexpr int address_id = 1001;
constexpr int go_id = 1002;
constexpr int toolbar_height = 42;
constexpr std::size_t max_document_bytes = 8U * 1024U * 1024U;

struct BrowserState {
    HWND address{};
    HWND go{};
    std::vector<std::wstring> history;
    std::size_t history_index{0};
    std::vector<std::uint32_t> dib;
    int image_width{0};
    int image_height{0};
    int scroll_y{0};
    std::wstring status;
};

std::string narrow(const std::wstring& value) {
    if (value.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(),
        static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
        result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring widen(const std::string& value) {
    if (value.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(),
        static_cast<int>(value.size()), nullptr, 0);
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
        result.data(), size);
    return result;
}

void collect_styles(const browserdirector::html::Node& node,
                    browserdirector::css::Parser& parser,
                    std::vector<browserdirector::css::StyleSheet>& sheets) {
    if (node.type == browserdirector::html::NodeType::Element && node.name == "style")
        sheets.push_back(parser.parse(node.text_content()));
    for (const auto& child : node.children) collect_styles(*child, parser, sheets);
}

void update_scrollbar(HWND window, BrowserState& state) {
    RECT client{};
    GetClientRect(window, &client);
    const int viewport = std::max(0L, client.bottom - toolbar_height);
    const int maximum = std::max(0, state.image_height - viewport);
    state.scroll_y = std::clamp(state.scroll_y, 0, maximum);
    SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS};
    info.nMin = 0;
    info.nMax = std::max(0, state.image_height - 1);
    info.nPage = static_cast<UINT>(viewport);
    info.nPos = state.scroll_y;
    SetScrollInfo(window, SB_VERT, &info, TRUE);
}

LRESULT CALLBACK address_proc(HWND edit, UINT message, WPARAM wparam, LPARAM lparam,
                                UINT_PTR, DWORD_PTR parent_value) {
    if (message == WM_KEYDOWN && wparam == VK_RETURN) {
        SendMessageW(reinterpret_cast<HWND>(parent_value), WM_COMMAND,
                     MAKEWPARAM(address_id, BN_CLICKED), reinterpret_cast<LPARAM>(edit));
        return 0;
    }
    return DefSubclassProc(edit, message, wparam, lparam);
}

bool render_page(HWND window, BrowserState& state, const std::wstring& location) {
    std::string address = narrow(location);
    std::string source;
    std::error_code path_error;
    const bool drive_path = address.size() >= 3 &&
        std::isalpha(static_cast<unsigned char>(address[0])) &&
        address[1] == ':' && (address[2] == '\\\\' || address[2] == '/');
    const bool local_path = drive_path || address.rfind("./", 0) == 0 ||
        address.rfind("../", 0) == 0 || address.find('\\\\') != std::string::npos ||
        std::filesystem::exists(std::filesystem::path(location), path_error);
    if (!local_path && address.find("://") == std::string::npos)
        address = "https://" + address;
    browserdirector::Url base = local_path ? browserdirector::Url{} :
        browserdirector::parse_url(address);
    if (base.valid()) {
        if (!base.is_http()) {
            state.status = L"Only HTTP and HTTPS pages are supported.";
            return false;
        }
        browserdirector::network::HttpRequest request;
        request.url = base;
        request.maximum_body_bytes = max_document_bytes;
        browserdirector::network::HttpClient client;
        const auto response = client.get(request);
        if (!response.error.empty() || response.body.empty()) {
            state.status = widen(response.error.empty() ? "The server returned an empty page." : response.error);
            return false;
        }
        source = response.body;
        base = browserdirector::parse_url(response.effective_url.empty() ? address : response.effective_url);
    } else {
        std::ifstream file(std::filesystem::path(location), std::ios::binary);
        if (!file) {
            state.status = L"Could not open that file or URL.";
            return false;
        }
        source.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        if (source.size() > max_document_bytes) {
            state.status = L"Document exceeds the 8 MiB safety limit.";
            return false;
        }
    }

    const auto ext = std::filesystem::path(location).extension().wstring();
    const bool xml = ext == L".xml" || ext == L".xhtml" || ext == L".xht" ||
                     ext == L".svg" || source.rfind("<?xml", 0) == 0;
    std::unique_ptr<browserdirector::html::Node> dom;
    if (xml) {
        browserdirector::xml::Parser parser;
        auto parsed = parser.parse(source);
        if (!parsed.success) {
            state.status = widen("XML parse error: " + parsed.error);
            return false;
        }
        dom = std::move(parsed.document);
    } else {
        browserdirector::html::Parser parser;
        dom = parser.parse(source);
    }

    browserdirector::css::Parser css_parser;
    std::vector<browserdirector::css::StyleSheet> sheets;
    collect_styles(*dom, css_parser, sheets);
    const browserdirector::css::StyleEngine style_engine;
    const auto styled = style_engine.compute(*dom, sheets);

    RECT client{};
    GetClientRect(window, &client);
    const double width = static_cast<double>(std::clamp(
        static_cast<int>(client.right), 320, 4096));
    const browserdirector::layout::LayoutEngine layout_engine;
    const auto layout = layout_engine.layout(*dom, styled, width);
    const browserdirector::paint::PaintEngine paint_engine;
    const auto list = paint_engine.build(layout, styled);

    const int image_height = std::clamp(static_cast<int>(std::ceil(list.height)), 1, 16384);
    const int image_width = std::clamp(static_cast<int>(std::ceil(list.width)), 1, 4096);
    try {
        browserdirector::paint::SoftwareSurface surface(
            static_cast<std::size_t>(image_width), static_cast<std::size_t>(image_height));
        browserdirector::paint::render(list, surface);
        state.dib.resize(static_cast<std::size_t>(image_width) * image_height);
        const auto& pixels = surface.pixels();
        for (std::size_t i = 0; i < pixels.size(); ++i) {
            const auto& p = pixels[i];
            state.dib[i] = (static_cast<std::uint32_t>(p.red) << 16) |
                           (static_cast<std::uint32_t>(p.green) << 8) |
                           static_cast<std::uint32_t>(p.blue);
        }
    } catch (...) {
        state.status = L"Could not allocate the page image.";
        return false;
    }

    state.image_width = image_width;
    state.image_height = image_height;
    state.scroll_y = 0;
    state.status = L"Ready";
    update_scrollbar(window, state);
    InvalidateRect(window, nullptr, TRUE);
    return true;
}

void navigate(HWND window, BrowserState& state) {
    const int length = GetWindowTextLengthW(state.address);
    std::wstring target(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(state.address, target.data(), length + 1);
    target.resize(static_cast<std::size_t>(length));
    if (target.empty()) return;
    if (render_page(window, state, target)) {
        if (state.history.empty() || state.history[state.history_index] != target) {
            state.history.resize(state.history_index + (state.history.empty() ? 0 : 1));
            state.history.push_back(target);
            state.history_index = state.history.size() - 1;
        }
        SetWindowTextW(state.address, target.c_str());
    }
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* state = reinterpret_cast<BrowserState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        state = static_cast<BrowserState*>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    if (!state) return DefWindowProcW(window, message, wparam, lparam);

    switch (message) {
    case WM_CREATE: {
        state->address = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"https://example.com/",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, 8, 8, 600, 26,
            window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(address_id)), nullptr, nullptr);
        state->go = CreateWindowW(L"BUTTON", L"Go", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            616, 8, 64, 26, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(go_id)), nullptr, nullptr);
        SendMessageW(state->address, EM_SETLIMITTEXT, 4096, 0);
        SetWindowSubclass(state->address, address_proc, 1,
                          reinterpret_cast<DWORD_PTR>(window));
        return 0;
    }
    case WM_SIZE: {
        const int width = LOWORD(lparam);
        MoveWindow(state->address, 8, 8, std::max(80, width - 88), 26, TRUE);
        MoveWindow(state->go, std::max(96, width - 72), 8, 64, 26, TRUE);
        update_scrollbar(window, *state);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wparam) == go_id ||
            (LOWORD(wparam) == address_id && HIWORD(wparam) == BN_CLICKED)) {
            navigate(window, *state);
            return 0;
        }
        if (LOWORD(wparam) == address_id && HIWORD(wparam) == EN_KILLFOCUS) return 0;
        break;
    case WM_KEYDOWN:
        if (wparam == VK_F5) { navigate(window, *state); return 0; }
        if ((GetKeyState(VK_CONTROL) & 0x8000) && wparam == 'L') {
            SetFocus(state->address);
            SendMessageW(state->address, EM_SETSEL, 0, -1);
            return 0;
        }
        if ((GetKeyState(VK_MENU) & 0x8000) && (wparam == VK_LEFT || wparam == VK_RIGHT)) {
            if (wparam == VK_LEFT && state->history_index > 0) --state->history_index;
            else if (wparam == VK_RIGHT && state->history_index + 1 < state->history.size()) ++state->history_index;
            else return 0;
            const auto target = state->history[state->history_index];
            SetWindowTextW(state->address, target.c_str());
            render_page(window, *state, target);
            return 0;
        }
        break;
    case WM_MOUSEWHEEL: {
        state->scroll_y -= GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA * 72;
        update_scrollbar(window, *state);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_VSCROLL: {
        SCROLLINFO info{sizeof(info), SIF_ALL};
        GetScrollInfo(window, SB_VERT, &info);
        switch (LOWORD(wparam)) {
        case SB_LINEUP: info.nPos -= 40; break;
        case SB_LINEDOWN: info.nPos += 40; break;
        case SB_PAGEUP: info.nPos -= static_cast<int>(info.nPage); break;
        case SB_PAGEDOWN: info.nPos += static_cast<int>(info.nPage); break;
        case SB_THUMBTRACK: info.nPos = info.nTrackPos; break;
        default: break;
        }
        state->scroll_y = info.nPos;
        update_scrollbar(window, *state);
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        RECT content{0, toolbar_height, client.right, client.bottom};
        FillRect(dc, &content, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
        if (!state->dib.empty() && state->image_width > 0 && state->image_height > 0) {
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = state->image_width;
            info.bmiHeader.biHeight = -state->image_height;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            const int viewport_height = std::max(0, static_cast<int>(client.bottom) - toolbar_height);
            const int visible = std::min(state->image_height - state->scroll_y,
                                         viewport_height);
            if (visible > 0)
                StretchDIBits(dc, 0, toolbar_height, state->image_width, visible,
                    0, state->scroll_y, state->image_width, visible, state->dib.data(),
                    &info, DIB_RGB_COLORS, SRCCOPY);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    const wchar_t class_name[] = L"BrowserDirectorWindow";
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = class_name;
    if (!RegisterClassExW(&wc)) return 1;

    BrowserState state;
    HWND window = CreateWindowExW(0, class_name, L"BrowserDirector",
        WS_OVERLAPPEDWINDOW | WS_VSCROLL, CW_USEDEFAULT, CW_USEDEFAULT,
        1100, 760, nullptr, nullptr, instance, &state);
    if (!window) return 1;
    ShowWindow(window, show);
    UpdateWindow(window);
    SetFocus(state.address);
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
