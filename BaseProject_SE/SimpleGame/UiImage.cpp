#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "UiImage.h"
#include "DarkAgeRenderer.h"
#include "RenderProfiler.h"
#include <filesystem>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")

bool UiImage::Decode(const wchar_t* relativePath, int& imageWidth, int& imageHeight,
                     std::vector<unsigned char>& imagePixels)
{
    wchar_t executable[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
    {
        return 0;
    }
    const auto path = std::filesystem::path(executable).parent_path() / relativePath;
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE)
    {
        return 0;
    }
    bool decoded = false;
    {
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        UINT width = 0, height = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(factory.GetAddressOf()))) &&
            SUCCEEDED(factory->CreateDecoderFromFilename(
                path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, decoder.GetAddressOf())) &&
            SUCCEEDED(decoder->GetFrame(0, frame.GetAddressOf())) &&
            SUCCEEDED(frame->GetSize(&width, &height)) && width > 0 && height > 0 && width <= 4096 &&
            height <= 4096 && SUCCEEDED(factory->CreateFormatConverter(converter.GetAddressOf())) &&
            SUCCEEDED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                                            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        {
            std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
            if (SUCCEEDED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()),
                                                pixels.data())))
            {
                imageWidth = static_cast<int>(width);
                imageHeight = static_cast<int>(height);
                imagePixels = std::move(pixels);
                decoded = true;
            }
        }
    }
    if (SUCCEEDED(apartment))
    {
        CoUninitialize();
    }
    RenderProfiler::Event(decoded ? "ui_image_decoded" : "ui_image_failed",
                          std::filesystem::path(relativePath).generic_string());
    return decoded;
}

unsigned UiImage::Load(const wchar_t* relativePath)
{
    int width = 0, height = 0;
    std::vector<unsigned char> pixels;
    return Decode(relativePath, width, height, pixels) ? AshenRenderer::CreateImage(width, height, pixels)
                                                       : 0;
}
