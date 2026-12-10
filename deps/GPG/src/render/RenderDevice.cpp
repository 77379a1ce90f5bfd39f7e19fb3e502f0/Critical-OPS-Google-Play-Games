#include "RenderDevice.hpp"

namespace gpg::render
{

    RenderDevice::~RenderDevice()
    {
        shutdown();
    }

    bool RenderDevice::init()
    {
        if (is_initialized()) return true;

        // Enable per-monitor V2 DPI awareness once for all host windows
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

        const D3D_FEATURE_LEVEL levels[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
        D3D_FEATURE_LEVEL achieved{};

        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &m_device, &achieved, &m_context);
        if (FAILED(hr))
        {
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &m_device, &achieved, &m_context);
        }
        if (FAILED(hr) || !m_device || !m_context)
        {
            shutdown();
            return false;
        }

        IDXGIDevice* dxgi_device = nullptr;
        IDXGIAdapter* dxgi_adapter = nullptr;
        if (SUCCEEDED(m_device->QueryInterface(IID_PPV_ARGS(&dxgi_device))) && dxgi_device)
        {
            if (SUCCEEDED(dxgi_device->GetAdapter(&dxgi_adapter)) && dxgi_adapter)
            {
                dxgi_adapter->GetParent(IID_PPV_ARGS(&m_factory));
                dxgi_adapter->Release();
            }
            dxgi_device->Release();
        }

        if (!m_factory)
        {
            shutdown();
            return false;
        }

        return true;
    }

    void RenderDevice::shutdown()
    {
        if (m_factory)
        {
            m_factory->Release();
            m_factory = nullptr;
        }
        if (m_context)
        {
            m_context->Release();
            m_context = nullptr;
        }
        if (m_device)
        {
            m_device->Release();
            m_device = nullptr;
        }
    }

    bool RenderDevice::create_swap_chain(HWND hwnd, int width, int height, IDXGISwapChain** out_swap_chain) const
    {
        if (!is_initialized() || !hwnd || !out_swap_chain) return false;

        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = static_cast<UINT>(width > 0 ? width : 1);
        sd.BufferDesc.Height = static_cast<UINT>(height > 0 ? height : 1);
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator = 60;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.SampleDesc.Quality = 0;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        return SUCCEEDED(m_factory->CreateSwapChain(m_device, &sd, out_swap_chain)) && (*out_swap_chain != nullptr);
    }

} // namespace gpg::render
