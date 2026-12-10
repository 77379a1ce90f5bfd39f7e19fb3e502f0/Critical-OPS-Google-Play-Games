#pragma once

#include <d3d11.h>
#include <dxgi.h>
#include <windows.h>

namespace gpg::render
{

    class RenderDevice
    {
    public:
        RenderDevice() = default;
        ~RenderDevice();

        RenderDevice(const RenderDevice&) = delete;
        RenderDevice& operator=(const RenderDevice&) = delete;
        RenderDevice(RenderDevice&&) = delete;
        RenderDevice& operator=(RenderDevice&&) = delete;

        bool init();
        void shutdown();

        bool create_swap_chain(HWND hwnd, int width, int height, IDXGISwapChain** out_swap_chain) const;

        bool is_initialized() const noexcept
        {
            return m_device != nullptr && m_context != nullptr && m_factory != nullptr;
        }
        ID3D11Device* device() const noexcept
        {
            return m_device;
        }
        ID3D11DeviceContext* context() const noexcept
        {
            return m_context;
        }

    private:
        ID3D11Device* m_device{nullptr};
        ID3D11DeviceContext* m_context{nullptr};
        IDXGIFactory* m_factory{nullptr};
    };

} // namespace gpg::render
