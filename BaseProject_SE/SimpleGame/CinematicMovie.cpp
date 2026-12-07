#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include "CinematicMovie.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <sstream>
#include <thread>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

struct CinematicMovie::Impl
{
    mutable std::mutex mutex;
    std::condition_variable condition;
    std::atomic<bool> stopping = false;
    std::thread worker;
    Status status;
    Frame pending;
    bool dirty = false;
    double requested = 0;

    HRESULT Read(const std::filesystem::path& path)
    {
        ComPtr<IMFAttributes> attributes;
        ComPtr<IMFSourceReader> reader;
        ComPtr<IMFMediaType> format;
        HRESULT result = MFCreateAttributes(attributes.GetAddressOf(), 2);
        if (FAILED(result))
        {
            return result;
        }
        attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
        result = MFCreateSourceReaderFromURL(path.c_str(), attributes.Get(), reader.GetAddressOf());
        if (FAILED(result))
        {
            return result;
        }
        reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
        result = reader->SetStreamSelection(MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
        if (FAILED(result))
        {
            return result;
        }
        result = MFCreateMediaType(format.GetAddressOf());
        if (FAILED(result))
        {
            return result;
        }
        format->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        format->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        result = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, format.Get());
        if (FAILED(result))
        {
            return result;
        }
        format.Reset();
        result = reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, format.GetAddressOf());
        if (FAILED(result))
        {
            return result;
        }
        UINT32 width = 0, height = 0, fps = 24, denominator = 1;
        result = MFGetAttributeSize(format.Get(), MF_MT_FRAME_SIZE, &width, &height);
        if (FAILED(result) || !width || !height || width > 2048 || height > 2048)
        {
            return E_INVALIDARG;
        }
        MFGetAttributeRatio(format.Get(), MF_MT_FRAME_RATE, &fps, &denominator);
        const double frameSeconds = fps && denominator ? static_cast<double>(denominator) / fps : 1.0 / 24;
        PROPVARIANT duration;
        PropVariantInit(&duration);
        reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &duration);
        {
            std::lock_guard<std::mutex> lock(mutex);
            status.width = width;
            status.height = height;
            status.duration = duration.vt == VT_UI8 ? duration.uhVal.QuadPart / 10000000.0 : 0;
            status.ready = true;
        }
        PropVariantClear(&duration);
        LONG defaultStride = static_cast<LONG>(width * 4);
        UINT32 strideValue = 0;
        if (SUCCEEDED(format->GetUINT32(MF_MT_DEFAULT_STRIDE, &strideValue)))
        {
            defaultStride = static_cast<LONG>(strideValue);
        }
        Frame next;
        next.width = width;
        next.height = height;
        double decodedThrough = -1;
        while (!stopping)
        {
            {
                std::unique_lock<std::mutex> lock(mutex);
                condition.wait(lock, [&] { return stopping || requested > decodedThrough; });
            }
            if (stopping)
            {
                break;
            }
            DWORD flags = 0;
            LONGLONG timestamp = 0;
            ComPtr<IMFSample> sample;
            result = reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr, &flags, &timestamp,
                                        sample.GetAddressOf());
            if (FAILED(result))
            {
                return result;
            }
            if (flags & MF_SOURCE_READERF_ERROR)
            {
                return E_FAIL;
            }
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)
            {
                ComPtr<IMFMediaType> current;
                UINT32 changedWidth = 0, changedHeight = 0;
                GUID subtype = {};
                result = reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, current.GetAddressOf());
                if (FAILED(result) || FAILED(MFGetAttributeSize(current.Get(), MF_MT_FRAME_SIZE, &changedWidth, &changedHeight)) ||
                    FAILED(current->GetGUID(MF_MT_SUBTYPE, &subtype)) || changedWidth < width ||
                    changedWidth > width + 15 || changedHeight < height || changedHeight > height + 15 ||
                    (subtype != MFVideoFormat_RGB32 && subtype != MFVideoFormat_ARGB32))
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    status.error = "format change " + std::to_string(width) + "x" + std::to_string(height) +
                        " -> " + std::to_string(changedWidth) + "x" + std::to_string(changedHeight) +
                        " subtype=" + std::to_string(subtype.Data1);
                    return E_UNEXPECTED;
                }
                // H.264 decoders may expose macroblock padding; retain the movie's visible aperture.
                defaultStride = static_cast<LONG>(changedWidth * 4);
                if (SUCCEEDED(current->GetUINT32(MF_MT_DEFAULT_STRIDE, &strideValue)))
                    defaultStride = static_cast<LONG>(strideValue);
            }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
            {
                std::lock_guard<std::mutex> lock(mutex);
                status.eof = true;
                return S_OK;
            }
            if (!sample)
            {
                continue;
            }
            ComPtr<IMFMediaBuffer> buffer;
            result = sample->ConvertToContiguousBuffer(buffer.GetAddressOf());
            if (FAILED(result))
            {
                return result;
            }
            ComPtr<IMF2DBuffer> twoD;
            BYTE* first = nullptr;
            LONG pitch = defaultStride;
            bool locked2D = SUCCEEDED(buffer.As(&twoD)) && SUCCEEDED(twoD->Lock2D(&first, &pitch));
            if (!locked2D)
            {
                DWORD length = 0;
                result = buffer->Lock(&first, nullptr, &length);
                if (FAILED(result))
                {
                    return result;
                }
                const auto stride = std::abs(static_cast<std::int64_t>(pitch));
                if (stride < width * 4 || stride * height > length)
                {
                    buffer->Unlock();
                    return E_INVALIDARG;
                }
                if (pitch < 0)
                {
                    first += stride * (height - 1);
                }
            }
            if (std::abs(static_cast<std::int64_t>(pitch)) < width * 4)
            {
                locked2D ? twoD->Unlock2D() : buffer->Unlock();
                return E_INVALIDARG;
            }
            next.rgba.resize(static_cast<std::size_t>(width) * height * 4);
            for (unsigned y = 0; y < height; ++y)
            {
                const BYTE* source = first + static_cast<std::ptrdiff_t>(y) * pitch;
                auto* target = next.rgba.data() + static_cast<std::size_t>(y) * width * 4;
                for (unsigned x = 0; x < width; ++x)
                {
                    target[x * 4] = source[x * 4 + 2];
                    target[x * 4 + 1] = source[x * 4 + 1];
                    target[x * 4 + 2] = source[x * 4];
                    target[x * 4 + 3] = 255;
                }
            }
            locked2D ? twoD->Unlock2D() : buffer->Unlock();
            next.seconds = (std::max)(0.0, timestamp / 10000000.0);
            decodedThrough = next.seconds + frameSeconds * .95;
            {
                std::lock_guard<std::mutex> lock(mutex);
                pending.width = width;
                pending.height = height;
                pending.seconds = next.seconds;
                pending.rgba.swap(next.rgba);
                dirty = true;
                ++status.frames;
            }
            condition.notify_all();
        }
        return S_OK;
    }

    void Run(const std::filesystem::path& path)
    {
        const HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        HRESULT result = apartment;
        if (SUCCEEDED(apartment))
        {
            result = MFStartup(MF_VERSION, MFSTARTUP_LITE);
            if (SUCCEEDED(result))
            {
                try
                {
                    result = Read(path);
                }
                catch (...)
                {
                    result = E_FAIL;
                }
                MFShutdown();
            }
            CoUninitialize();
        }
        {
            std::lock_guard<std::mutex> lock(mutex);
            status.finished = true;
            status.failed = FAILED(result) && !stopping;
            if (status.failed)
            {
                std::ostringstream message;
                message << status.error << " Media Foundation 0x" << std::hex << static_cast<unsigned long>(result);
                status.error = message.str();
            }
        }
        condition.notify_all();
    }
};

CinematicMovie::CinematicMovie(const std::filesystem::path& movie) : impl(std::make_unique<Impl>())
{
    impl->worker = std::thread([this, movie] { impl->Run(movie); });
}

CinematicMovie::~CinematicMovie()
{
    Stop();
    if (impl->worker.joinable())
    {
        impl->worker.join();
    }
}

void CinematicMovie::Request(double seconds)
{
    if (!std::isfinite(seconds) || seconds < 0)
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(impl->mutex);
        impl->requested = (std::max)(impl->requested, (std::min)(seconds, 300.0));
    }
    impl->condition.notify_all();
}

void CinematicMovie::Stop()
{
    impl->stopping = true;
    impl->condition.notify_all();
}

bool CinematicMovie::TakeFrame(Frame& frame)
{
    std::lock_guard<std::mutex> lock(impl->mutex);
    if (!impl->dirty)
    {
        return false;
    }
    frame.width = impl->pending.width;
    frame.height = impl->pending.height;
    frame.seconds = impl->pending.seconds;
    frame.rgba.swap(impl->pending.rgba);
    impl->dirty = false;
    return true;
}

bool CinematicMovie::WaitForFrame(Frame& frame, unsigned milliseconds)
{
    {
        std::unique_lock<std::mutex> lock(impl->mutex);
        impl->condition.wait_for(lock, std::chrono::milliseconds(milliseconds),
                                 [&] { return impl->dirty || impl->status.finished; });
    }
    return TakeFrame(frame);
}

CinematicMovie::Status CinematicMovie::Inspect() const
{
    std::lock_guard<std::mutex> lock(impl->mutex);
    return impl->status;
}
