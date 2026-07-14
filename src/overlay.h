#pragma once
#include "pch.h"
#include "config.h"
#include <d2d1.h>
#include <dwrite.h>
#include <string>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

namespace Overlay
{
    static ID2D1Factory*          g_d2dFactory    = nullptr;
    static IDWriteFactory*        g_dwFactory     = nullptr;
    static IDWriteTextFormat*     g_textFormat    = nullptr;
    static ID2D1RenderTarget*     g_renderTarget  = nullptr;
    static ID2D1SolidColorBrush*  g_brushText     = nullptr;
    static ID2D1SolidColorBrush*  g_brushShadow   = nullptr;
    static IDXGISurface*          g_lastSurface   = nullptr;
    static float                  g_lastFontSize  = -1.0f;  // Track font size for hot-reload

    static constexpr float SHADOW_OFF   = 1.5f;
    static constexpr float PAD_SPACING  = 5.0f;   // Space between lines
    static constexpr float PAD_BORDER   = 15.0f;  // Border padding

    inline void DebugMsg(const char* msg)
    {
        OutputDebugStringA(msg);
        OutputDebugStringA("\n");
    }

    inline void ReleaseTargetResources()
    {
        if (g_brushText)    { g_brushText->Release();    g_brushText    = nullptr; }
        if (g_brushShadow)  { g_brushShadow->Release();  g_brushShadow  = nullptr; }
        if (g_renderTarget) { g_renderTarget->Release(); g_renderTarget = nullptr; }
        g_lastSurface = nullptr;
    }

    inline void RecreateTextFormat()
    {
        if (g_textFormat) { g_textFormat->Release(); g_textFormat = nullptr; }
        
        if (!g_dwFactory) return;

        float fontSize = Config::GetFontSize();
        HRESULT hr = g_dwFactory->CreateTextFormat(
            L"Segoe UI", nullptr,
            DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            fontSize, L"en-us",
            &g_textFormat);
        
        if (SUCCEEDED(hr) && g_textFormat)
        {
            g_textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            g_textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
            g_lastFontSize = fontSize;
        }
    }

    inline void Init(IDXGISwapChain* pSwapChain)
    {
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2dFactory);
        if (FAILED(hr) || !g_d2dFactory)
        {
            DebugMsg("Overlay::Init: D2D1CreateFactory failed");
            return;
        }

        hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(&g_dwFactory));
        if (FAILED(hr) || !g_dwFactory)
        {
            DebugMsg("Overlay::Init: DWriteCreateFactory failed");
            return;
        }

        hr = g_dwFactory->CreateTextFormat(
            L"Segoe UI", nullptr,
            DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            Config::GetFontSize(), L"en-us",
            &g_textFormat);
        if (FAILED(hr) || !g_textFormat)
        {
            DebugMsg("Overlay::Init: CreateTextFormat failed");
            return;
        }

        if (g_textFormat)
        {
            g_textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            g_textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
            g_lastFontSize = Config::GetFontSize();
        }
    }

    inline bool EnsureRenderTarget(IDXGISwapChain* pSwapChain)
    {
        IDXGISurface* pSurface = nullptr;
        HRESULT hr = pSwapChain->GetBuffer(0, __uuidof(IDXGISurface), (void**)&pSurface);
        if (FAILED(hr))
        {
            DebugMsg("Overlay::EnsureRenderTarget: GetBuffer failed");
            return false;
        }

        if (pSurface == g_lastSurface)
        {
            pSurface->Release();
            return g_renderTarget != nullptr;
        }

        // Surface changed (resize etc.) — rebuild
        ReleaseTargetResources();
        g_lastSurface = pSurface;  // store raw ptr for comparison only

        DXGI_SURFACE_DESC desc;
        pSurface->GetDesc(&desc);

        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED));

        hr = g_d2dFactory->CreateDxgiSurfaceRenderTarget(pSurface, &props, &g_renderTarget);
        pSurface->Release();
        if (FAILED(hr) || !g_renderTarget)
        {
            DebugMsg("Overlay::EnsureRenderTarget: CreateDxgiSurfaceRenderTarget failed");
            return false;
        }

        // Convert RGBA colour from settings to D2D1::ColorF
        hr = g_renderTarget->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White, 1.0f), &g_brushText);
        if (FAILED(hr) || !g_brushText)
        {
            DebugMsg("Overlay::EnsureRenderTarget: CreateSolidColorBrush text failed");
            return false;
        }

        hr = g_renderTarget->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.75f), &g_brushShadow);
        if (FAILED(hr) || !g_brushShadow)
        {
            DebugMsg("Overlay::EnsureRenderTarget: CreateSolidColorBrush shadow failed");
            return false;
        }
        return true;
    }

    inline void Render(IDXGISwapChain* pSwapChain, const std::string& eventName, const std::string& eventComment)
    {
        if (!g_d2dFactory || !g_textFormat)
        {
            DebugMsg("Overlay::Render: missing factory or text format");
            return;
        }
        
        // Check if font size changed (for hot-reload)
        float currentFontSize = Config::GetFontSize();
        if (currentFontSize != g_lastFontSize)
        {
            RecreateTextFormat();
        }
        
        if (!EnsureRenderTarget(pSwapChain))
        {
            return;
        }

        // Convert to wide string
        int len = MultiByteToWideChar(CP_UTF8, 0, eventName.c_str(), -1, nullptr, 0);
        std::wstring wide(len, 0);
        MultiByteToWideChar(CP_UTF8, 0, eventName.c_str(), -1, wide.data(), len);

        // Convert comment to wide string
        int commentLen = MultiByteToWideChar(CP_UTF8, 0, eventComment.c_str(), -1, nullptr, 0);
        std::wstring wideComment(commentLen, 0);
        MultiByteToWideChar(CP_UTF8, 0, eventComment.c_str(), -1, wideComment.data(), commentLen);

        D2D1_SIZE_F size = g_renderTarget->GetSize();
        float fontSize = Config::GetFontSize();
        Config::OverlayPosition pos = Config::GetOverlayPosition();
        
        // Calculate positions based on overlay position setting
        float posX = 0, posY = 0;
        
        if (pos == Config::OverlayPosition::TOP_LEFT)
        {
            posX = PAD_BORDER;
            posY = PAD_BORDER;
        }
        else if (pos == Config::OverlayPosition::TOP_RIGHT)
        {
            posX = size.width - 400.0f;  // Approximate width, right-aligned
            posY = PAD_BORDER;
        }
        else if (pos == Config::OverlayPosition::BOTTOM_LEFT)
        {
            posX = PAD_BORDER;
            posY = size.height - (fontSize * 2 + PAD_SPACING + PAD_BORDER + 10.0f);
        }
        else if (pos == Config::OverlayPosition::BOTTOM_RIGHT)
        {
            posX = size.width - 400.0f;  // Approximate width, right-aligned
            posY = size.height - (fontSize * 2 + PAD_SPACING + PAD_BORDER + 10.0f);
        }
        
        // Event name rect
        D2D1_RECT_F nameShadowRect = D2D1::RectF(
            posX + SHADOW_OFF, posY + SHADOW_OFF,
            size.width, size.height);
        D2D1_RECT_F nameRect = D2D1::RectF(posX, posY, size.width, size.height);
        
        // Comment rect (below event name)
        float commentY = posY + fontSize + PAD_SPACING;
        D2D1_RECT_F commentShadowRect = D2D1::RectF(
            posX + SHADOW_OFF, commentY + SHADOW_OFF,
            size.width, size.height);
        D2D1_RECT_F commentRect = D2D1::RectF(posX, commentY, size.width, size.height);

        g_renderTarget->BeginDraw();
        
        // Draw event name with shadow
        g_renderTarget->DrawText(wide.c_str(), (UINT32)wide.size() - 1,
            g_textFormat, nameShadowRect, g_brushShadow);
        g_renderTarget->DrawText(wide.c_str(), (UINT32)wide.size() - 1,
            g_textFormat, nameRect, g_brushText);
        
        // Draw comment with shadow
        g_renderTarget->DrawText(wideComment.c_str(), (UINT32)wideComment.size() - 1,
            g_textFormat, commentShadowRect, g_brushShadow);
        g_renderTarget->DrawText(wideComment.c_str(), (UINT32)wideComment.size() - 1,
            g_textFormat, commentRect, g_brushText);

        HRESULT hr = g_renderTarget->EndDraw();
        // Device lost — release and rebuild next frame
        if (hr == D2DERR_RECREATE_TARGET)
            ReleaseTargetResources();
        else if (FAILED(hr))
            DebugMsg("Overlay::Render: EndDraw failed");
    }

    inline void Shutdown()
    {
        ReleaseTargetResources();
        if (g_textFormat) { g_textFormat->Release(); g_textFormat = nullptr; }
        if (g_dwFactory)  { g_dwFactory->Release();  g_dwFactory  = nullptr; }
        if (g_d2dFactory) { g_d2dFactory->Release(); g_d2dFactory = nullptr; }
    }
}
