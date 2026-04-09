#include <cstdio>
#include <d3d11.h>
#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <windows.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static void Log(const char *fmt, ...) {
    char buf[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof(buf), fmt, a);
    va_end(a);
    printf("[DBG] %s\n", buf);
    fflush(stdout);
}

static void LogHR(const char *label, HRESULT hr) {
    if (SUCCEEDED(hr)) {
        Log("%s -> OK", label);
        return;
    }
    char msg[256] = {};
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, hr, 0, msg, sizeof(msg), nullptr);
    for (int i = (int)strlen(msg) - 1; i >= 0 && (msg[i] == '\n' || msg[i] == '\r'); --i)
        msg[i] = 0;
    Log("%s -> FAILED 0x%08X: %s", label, (unsigned)hr, msg);
}

static ID3D11Device *g_dev = nullptr;
static ID3D11DeviceContext *g_ctx = nullptr;
static IDXGISwapChain *g_sc = nullptr;
static ID3D11RenderTargetView *g_rtv = nullptr;
static HWND g_hwnd = nullptr;

static void CreateRTV() {
    ID3D11Texture2D *bb = nullptr;
    if (SUCCEEDED(g_sc->GetBuffer(0, IID_PPV_ARGS(&bb)))) {
        g_dev->CreateRenderTargetView(bb, nullptr, &g_rtv);
        bb->Release();
    }
}

static bool CreateD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL lvls[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL fl;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, lvls, 2, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &fl, &g_ctx);
    LogHR("D3D11CreateDeviceAndSwapChain", hr);

    if (hr == DXGI_ERROR_UNSUPPORTED) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP,
            nullptr, 0, lvls, 2, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &fl, &g_ctx);
        LogHR("D3D11CreateDeviceAndSwapChain (WARP)", hr);
    }

    if (FAILED(hr))
        return false;

    Log("Feature level: 0x%X", (unsigned)fl);
    CreateRTV();
    return true;
}

static void CleanupD3D() {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_sc)  { g_sc->Release();  g_sc  = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SIZE:
        if (g_dev && wParam != SIZE_MINIMIZED) {
            if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
            g_sc->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRTV();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

static void ApplyBypass(HWND hwnd) {
    typedef BOOL(WINAPI *SWDA)(HWND, DWORD);
    auto fn = reinterpret_cast<SWDA>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowDisplayAffinity"));

    if (fn) {
        BOOL ok = fn(hwnd, 0x11);
        Log("SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE) -> %s", ok ? "OK" : "FAILED");
    } else {
        Log("SetWindowDisplayAffinity: not found");
    }

    MARGINS m = {-1, -1, -1, -1};
    LogHR("DwmExtendFrameIntoClientArea", DwmExtendFrameIntoClientArea(hwnd, &m));

    BOOL noT = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &noT, sizeof(noT));

    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

int main() {
    SetConsoleTitleA("overlay - debug");
    Log("starting");

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"OverlayBypass";
    RegisterClassExW(&wc);

    int W = GetSystemMetrics(SM_CXSCREEN);
    int H = GetSystemMetrics(SM_CYSCREEN);
    Log("screen: %dx%d", W, H);

    g_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"overlay",
        WS_POPUP,
        0, 0, W, H,
        nullptr, nullptr, wc.hInstance, nullptr);

    if (!g_hwnd) {
        Log("CreateWindowExW failed");
        return 1;
    }
    Log("hwnd: 0x%p", (void *)g_hwnd);

    // colorkey: DWM cuts out pure black pixels -> transparent background
    BOOL sla = SetLayeredWindowAttributes(g_hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    Log("SetLayeredWindowAttributes -> %s", sla ? "OK" : "FAILED");

    ApplyBypass(g_hwnd);

    if (!CreateD3D(g_hwnd)) {
        Log("CreateD3D failed");
        CleanupD3D();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(g_hwnd, SW_SHOWNA);
    UpdateWindow(g_hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().Alpha = 0.92f;

    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    Log("ready. INSERT=click-through  END=exit");

    bool running = true;
    bool click_through = false;
    int frames = 0;

    while (running) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                running = false;
        }
        if (!running)
            break;

        if (GetAsyncKeyState(VK_INSERT) & 1) {
            click_through = !click_through;
            LONG ex = GetWindowLongW(g_hwnd, GWL_EXSTYLE);
            if (click_through) ex |= WS_EX_TRANSPARENT;
            else               ex &= ~WS_EX_TRANSPARENT;
            SetWindowLongW(g_hwnd, GWL_EXSTYLE, ex);
            Log("click-through: %s", click_through ? "on" : "off");
        }

        if (GetAsyncKeyState(VK_END) & 1) {
            running = false;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_Once);
        ImGui::SetNextWindowSize(ImVec2(400, 200), ImGuiCond_Once);
        ImGui::Begin("bypass test");
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "active | frame %d", frames);
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f),
            click_through ? "[INSERT] click-through: on" : "[INSERT] click-through: off");
        ImGui::Text("[END] exit");
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "obs sees this -> FAILED");
        ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "obs black     -> SUCCESS");
        ImGui::End();

        ImGui::Render();

        const float cc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_ctx->ClearRenderTargetView(g_rtv, cc);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_sc->Present(1, 0);

        if (frames == 0)
            Log("first frame ok");
        ++frames;
    }

    Log("shutdown after %d frames", frames);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupD3D();
    DestroyWindow(g_hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}
