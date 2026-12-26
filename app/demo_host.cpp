#include "phot/host.hpp"
#include "phot/logging.hpp"
#include "phot/overlay.hpp"

#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>

#include <MinHook.h>
#include <imgui.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

constexpr UINT kInitialWidth = 1280;
constexpr UINT kInitialHeight = 720;
constexpr const wchar_t* kWindowClassName = L"PhotDemoHostWindowClass";
constexpr const wchar_t* kWindowTitle = L"PHOT demo_host";

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using ResizeBuffersFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swapChain = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;

ID3D11VertexShader* g_vertexShader = nullptr;
ID3D11PixelShader* g_pixelShader = nullptr;
ID3D11InputLayout* g_inputLayout = nullptr;
ID3D11Buffer* g_vertexBuffer = nullptr;
ID3D11Buffer* g_constantBuffer = nullptr;

UINT g_width = kInitialWidth;
UINT g_height = kInitialHeight;

PresentFn oPresent = nullptr;
ResizeBuffersFn oResizeBuffers = nullptr;
bool g_hooksInstalled = false;

struct Vertex {
    float pos[3];
    float color[4];
};

struct TransformCB {
    float mvp[16];
};

const char* kShaderSource = R"(
cbuffer TransformCB : register(b0) {
    float4x4 mvp;
};

struct VSInput {
    float3 pos   : POSITION;
    float4 color : COLOR;
};

struct PSInput {
    float4 pos   : SV_POSITION;
    float4 color : COLOR;
};

PSInput VSMain(VSInput input) {
    PSInput output;
    output.pos = mul(float4(input.pos, 1.0f), mvp);
    output.color = input.color;
    return output;
}

float4 PSMain(PSInput input) : SV_TARGET {
    return input.color;
}
)";

template <typename T>
void safe_release(T*& ptr) {
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

bool create_render_target() {
    safe_release(g_rtv);
    if (!g_swapChain || !g_device) {
        return false;
    }
    ID3D11Texture2D* backBuffer = nullptr;
    HRESULT hr = g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer));
    if (FAILED(hr) || !backBuffer) {
        return false;
    }
    hr = g_device->CreateRenderTargetView(backBuffer, nullptr, &g_rtv);
    backBuffer->Release();
    return SUCCEEDED(hr);
}

HRESULT STDMETHODCALLTYPE hkPresent(IDXGISwapChain* pSwapChain, UINT syncInterval, UINT flags) {
    if (pSwapChain == g_swapChain && g_context && g_rtv &&
        phot::overlay::is_initialized() && phot::overlay::is_visible()) {
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        phot::overlay::render();
    }
    return oPresent(pSwapChain, syncInterval, flags);
}

HRESULT STDMETHODCALLTYPE hkResizeBuffers(IDXGISwapChain* pSwapChain,
                                          UINT bufferCount,
                                          UINT width,
                                          UINT height,
                                          DXGI_FORMAT newFormat,
                                          UINT swapChainFlags) {
    if (pSwapChain == g_swapChain) {
        safe_release(g_rtv);
    }

    const HRESULT hr = oResizeBuffers(pSwapChain, bufferCount, width, height, newFormat, swapChainFlags);

    if (pSwapChain == g_swapChain && SUCCEEDED(hr)) {
        if (width > 0 && height > 0) {
            g_width = width;
            g_height = height;
        }
        create_render_target();
    }

    return hr;
}

// Installs MinHook on demo_host's own IDXGISwapChain::Present (slot 8) and ResizeBuffers (slot 13)
// by creating a temporary in-process dummy swap chain to read the vtable addresses.
bool install_swapchain_hooks(HINSTANCE hInstance) {
    if (MH_Initialize() != MH_OK) {
        PHOT_LOG_ERROR("demo_host", "MH_Initialize failed.");
        return false;
    }

    WNDCLASSEXW dummyClass{};
    dummyClass.cbSize = sizeof(dummyClass);
    dummyClass.lpfnWndProc = DefWindowProcW;
    dummyClass.hInstance = hInstance;
    dummyClass.lpszClassName = L"PhotDummySwapChainClass";
    RegisterClassExW(&dummyClass);

    HWND dummyHwnd = CreateWindowExW(
        0, dummyClass.lpszClassName, L"", WS_OVERLAPPEDWINDOW,
        0, 0, 100, 100, nullptr, nullptr, hInstance, nullptr);

    if (!dummyHwnd) {
        UnregisterClassW(dummyClass.lpszClassName, hInstance);
        PHOT_LOG_ERROR("demo_host", "Failed to create dummy window for swap chain vtable lookup.");
        return false;
    }

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 100;
    sd.BufferDesc.Height = 100;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = dummyHwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    ID3D11Device* dummyDevice = nullptr;
    ID3D11DeviceContext* dummyContext = nullptr;
    IDXGISwapChain* dummySwapChain = nullptr;
    D3D_FEATURE_LEVEL featureLevel{};

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &sd, &dummySwapChain, &dummyDevice, &featureLevel, &dummyContext);

    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
            D3D11_SDK_VERSION, &sd, &dummySwapChain, &dummyDevice, &featureLevel, &dummyContext);
    }

    bool ok = false;
    if (SUCCEEDED(hr) && dummySwapChain) {
        void** vtable = *reinterpret_cast<void***>(dummySwapChain);
        void* presentAddr = vtable[8];
        void* resizeAddr = vtable[13];

        const MH_STATUS s1 = MH_CreateHook(presentAddr, reinterpret_cast<void*>(&hkPresent),
                                           reinterpret_cast<void**>(&oPresent));
        const MH_STATUS s2 = MH_CreateHook(resizeAddr, reinterpret_cast<void*>(&hkResizeBuffers),
                                           reinterpret_cast<void**>(&oResizeBuffers));
        const MH_STATUS s3 = (s1 == MH_OK && s2 == MH_OK) ? MH_EnableHook(MH_ALL_HOOKS) : MH_ERROR_NOT_CREATED;

        if (s1 == MH_OK && s2 == MH_OK && s3 == MH_OK) {
            ok = true;
            g_hooksInstalled = true;
            PHOT_LOG_INFO("demo_host", "Installed in-process MinHook hooks on IDXGISwapChain::Present and ResizeBuffers.");
        } else {
            PHOT_LOG_ERROR("demo_host", "Failed to create/enable MinHook swap chain hooks.");
        }
    } else {
        PHOT_LOG_ERROR("demo_host", "Failed to create dummy D3D11 swap chain.");
    }

    safe_release(dummySwapChain);
    safe_release(dummyContext);
    safe_release(dummyDevice);
    DestroyWindow(dummyHwnd);
    UnregisterClassW(dummyClass.lpszClassName, hInstance);
    return ok;
}

bool create_d3d_device(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = g_width;
    sd.BufferDesc.Height = g_height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel{};
    const D3D_FEATURE_LEVEL featureLevels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevels, 2,
        D3D11_SDK_VERSION, &sd, &g_swapChain, &g_device, &featureLevel, &g_context);

    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, featureLevels, 2,
            D3D11_SDK_VERSION, &sd, &g_swapChain, &g_device, &featureLevel, &g_context);
    }

    if (FAILED(hr)) {
        PHOT_LOG_ERROR("demo_host", "D3D11CreateDeviceAndSwapChain failed.");
        return false;
    }

    return create_render_target();
}

bool create_triangle_pipeline() {
    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    ID3DBlob* errBlob = nullptr;

    HRESULT hr = D3DCompile(kShaderSource, std::strlen(kShaderSource), nullptr, nullptr, nullptr,
                            "VSMain", "vs_4_0", 0, 0, &vsBlob, &errBlob);
    if (FAILED(hr)) {
        if (errBlob) {
            PHOT_LOG_ERROR("demo_host", static_cast<const char*>(errBlob->GetBufferPointer()));
            errBlob->Release();
        }
        return false;
    }

    hr = D3DCompile(kShaderSource, std::strlen(kShaderSource), nullptr, nullptr, nullptr,
                    "PSMain", "ps_4_0", 0, 0, &psBlob, &errBlob);
    if (FAILED(hr)) {
        if (errBlob) {
            PHOT_LOG_ERROR("demo_host", static_cast<const char*>(errBlob->GetBufferPointer()));
            errBlob->Release();
        }
        safe_release(vsBlob);
        return false;
    }

    hr = g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &g_vertexShader);
    if (FAILED(hr)) {
        safe_release(vsBlob);
        safe_release(psBlob);
        return false;
    }

    hr = g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &g_pixelShader);
    safe_release(psBlob);
    if (FAILED(hr)) {
        safe_release(vsBlob);
        return false;
    }

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    hr = g_device->CreateInputLayout(layout, 2, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_inputLayout);
    safe_release(vsBlob);
    if (FAILED(hr)) {
        return false;
    }

    const Vertex vertices[3] = {
        {{ 0.0f,   0.55f, 0.0f}, {0.95f, 0.25f, 0.30f, 1.0f}},
        {{ 0.50f, -0.45f, 0.0f}, {0.25f, 0.85f, 0.45f, 1.0f}},
        {{-0.50f, -0.45f, 0.0f}, {0.25f, 0.55f, 0.95f, 1.0f}},
    };

    D3D11_BUFFER_DESC vbDesc{};
    vbDesc.ByteWidth = sizeof(vertices);
    vbDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vbData{};
    vbData.pSysMem = vertices;

    hr = g_device->CreateBuffer(&vbDesc, &vbData, &g_vertexBuffer);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = sizeof(TransformCB);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    hr = g_device->CreateBuffer(&cbDesc, nullptr, &g_constantBuffer);
    return SUCCEEDED(hr);
}

void render_triangle(float angle) {
    if (!g_context || !g_rtv) {
        return;
    }

    const float aspect = (g_height > 0) ? (static_cast<float>(g_width) / static_cast<float>(g_height)) : 1.0f;
    const float c = std::cos(angle);
    const float s = std::sin(angle);

    // Z-axis rotation matrix with aspect correction (row-major for mul(vec, mat)).
    TransformCB cb{};
    cb.mvp[0] = c / aspect;  cb.mvp[1] = s;  cb.mvp[2] = 0.0f;  cb.mvp[3] = 0.0f;
    cb.mvp[4] = -s / aspect; cb.mvp[5] = c;  cb.mvp[6] = 0.0f;  cb.mvp[7] = 0.0f;
    cb.mvp[8] = 0.0f;        cb.mvp[9] = 0.0f; cb.mvp[10] = 1.0f; cb.mvp[11] = 0.0f;
    cb.mvp[12] = 0.0f;       cb.mvp[13] = 0.0f; cb.mvp[14] = 0.0f; cb.mvp[15] = 1.0f;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(g_context->Map(g_constantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        g_context->Unmap(g_constantBuffer, 0);
    }

    const float clearColor[4] = {0.08f, 0.10f, 0.14f, 1.0f};
    g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_context->ClearRenderTargetView(g_rtv, clearColor);

    D3D11_VIEWPORT vp{};
    vp.TopLeftX = 0.0f;
    vp.TopLeftY = 0.0f;
    vp.Width = static_cast<float>(g_width);
    vp.Height = static_cast<float>(g_height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    g_context->RSSetViewports(1, &vp);

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    g_context->IASetInputLayout(g_inputLayout);
    g_context->IASetVertexBuffers(0, 1, &g_vertexBuffer, &stride, &offset);
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    g_context->VSSetShader(g_vertexShader, nullptr, 0);
    g_context->VSSetConstantBuffers(0, 1, &g_constantBuffer);
    g_context->PSSetShader(g_pixelShader, nullptr, 0);

    g_context->Draw(3, 0);
}

void cleanup_d3d() {
    safe_release(g_constantBuffer);
    safe_release(g_vertexBuffer);
    safe_release(g_inputLayout);
    safe_release(g_pixelShader);
    safe_release(g_vertexShader);
    safe_release(g_rtv);
    safe_release(g_swapChain);
    safe_release(g_context);
    safe_release(g_device);
}

bool is_swallowed_input_message(UINT msg) {
    switch (msg) {
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MBUTTONDBLCLK:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            return true;
        default:
            return false;
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN && wParam == VK_OEM_3) {
        phot::overlay::toggle_visible();
        PHOT_LOG_INFO("demo_host", std::string("Overlay toggled: ") +
                                       (phot::overlay::is_visible() ? "visible" : "hidden"));
        return 0;
    }

    if (msg == WM_SIZE && g_swapChain && wParam != SIZE_MINIMIZED) {
        const UINT w = static_cast<UINT>(LOWORD(lParam));
        const UINT h = static_cast<UINT>(HIWORD(lParam));
        if (w > 0 && h > 0) {
            g_swapChain->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
        }
        return 0;
    }

    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    if (phot::overlay::is_initialized() && phot::overlay::is_visible()) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) {
            return 1;
        }
        if (is_swallowed_input_message(msg)) {
            return 0;
        }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int main() {
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    phot::Host host;
    if (!host.init()) {
        PHOT_LOG_ERROR("demo_host", "Failed to initialize phot::Host.");
        return 1;
    }
    host.load_all();

    phot::overlay::set_host(&host);
    phot::overlay::set_visible(host.get_config().overlay.enabled);
    phot::overlay::set_font_scale(host.get_config().overlay.font_scale);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = kWindowClassName;
    if (!RegisterClassExW(&wc)) {
        PHOT_LOG_ERROR("demo_host", "RegisterClassExW failed.");
        host.shutdown();
        return 1;
    }

    RECT rect{0, 0, static_cast<LONG>(kInitialWidth), static_cast<LONG>(kInitialHeight)};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowExW(
        0, kWindowClassName, kWindowTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        PHOT_LOG_ERROR("demo_host", "CreateWindowExW failed.");
        UnregisterClassW(kWindowClassName, hInstance);
        host.shutdown();
        return 1;
    }

    install_swapchain_hooks(hInstance);

    if (!create_d3d_device(hwnd) || !create_triangle_pipeline()) {
        PHOT_LOG_ERROR("demo_host", "Failed to initialize D3D11 device or triangle pipeline.");
        cleanup_d3d();
        if (g_hooksInstalled) {
            MH_DisableHook(MH_ALL_HOOKS);
        }
        MH_Uninitialize();
        DestroyWindow(hwnd);
        UnregisterClassW(kWindowClassName, hInstance);
        host.shutdown();
        return 1;
    }

    if (!phot::overlay::init(hwnd, g_device, g_context)) {
        PHOT_LOG_ERROR("demo_host", "Failed to initialize D3D11 ImGui overlay.");
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    PHOT_LOG_INFO("demo_host", "Entering main loop. Press '~' to toggle PHOT Overlay.");

    auto lastTime = std::chrono::steady_clock::now();
    float triangleAngle = 0.0f;
    bool running = true;

    while (running) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (!running) {
            break;
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - lastTime).count();
        lastTime = now;

        host.tick(dt);
        triangleAngle += dt * host.get_binding_value("motion.multiplier", 1.0f);

        render_triangle(triangleAngle);

        if (!g_hooksInstalled && phot::overlay::is_visible()) {
            phot::overlay::render();
        }

        g_swapChain->Present(1, 0);
    }

    host.get_config().overlay.enabled = phot::overlay::is_visible();
    host.get_config().overlay.font_scale = phot::overlay::get_font_scale();

    phot::overlay::shutdown();
    phot::overlay::set_host(nullptr);
    host.shutdown();

    if (g_hooksInstalled) {
        MH_DisableHook(MH_ALL_HOOKS);
        g_hooksInstalled = false;
    }
    MH_Uninitialize();

    cleanup_d3d();
    DestroyWindow(hwnd);
    UnregisterClassW(kWindowClassName, hInstance);
    return 0;
}

#else

int main() {
    PHOT_LOG_ERROR("demo_host", "PHOT demo_host requires Windows (Win32 + D3D11 + DXGI).");
    return 1;
}

#endif
