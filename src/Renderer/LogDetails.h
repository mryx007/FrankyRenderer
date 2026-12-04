#pragma once
// Details for the diagnostic log and report: which file a filter really
// comes from, and a media type in full.
#include <windows.h>
#include <dshow.h>
#include <dvdmedia.h>
#include <uuids.h>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "version.lib")

namespace LogDetails
{
// File name (no folder: it may hold the user's name), file version and
// description of the DLL or EXE whose code implements `object`. Several
// DirectVobSub builds share one name and CLSID, and players bring their own
// internal filters, so the registry would not tell (issue 64).
inline std::wstring ObjectModule(IUnknown* object)
{
    if (!object)
        return {};
    HMODULE module = nullptr;
    const auto code = *reinterpret_cast<const void* const*>(object);
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCWSTR>(code),
                            &module))
        return {};
    wchar_t path[2048] = {};
    const DWORD length = GetModuleFileNameW(module, path, 2048);
    if (!length || length >= 2048)
        return {};
    std::wstring result = path;
    if (const auto slash = result.find_last_of(L"\\/"); slash != std::wstring::npos)
        result.erase(0, slash + 1);
    DWORD handle = 0;
    const DWORD size = GetFileVersionInfoSizeW(path, &handle);
    std::vector<BYTE> data(size);
    if (!size || !GetFileVersionInfoW(path, 0, size, data.data()))
        return result;
    VS_FIXEDFILEINFO* fixed = nullptr;
    UINT fixedSize = 0;
    if (VerQueryValueW(data.data(), L"\\", reinterpret_cast<void**>(&fixed), &fixedSize) && fixed &&
        fixedSize >= sizeof(*fixed))
    {
        wchar_t version[64];
        swprintf_s(version,
                   L" %u.%u.%u.%u",
                   HIWORD(fixed->dwFileVersionMS),
                   LOWORD(fixed->dwFileVersionMS),
                   HIWORD(fixed->dwFileVersionLS),
                   LOWORD(fixed->dwFileVersionLS));
        result += version;
    }

    struct Translation
    {
        WORD language, codePage;
    }* translations = nullptr;

    UINT translationSize = 0;
    if (VerQueryValueW(
            data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&translations), &translationSize) &&
        translations && translationSize >= sizeof(Translation))
    {
        wchar_t key[96];
        swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\FileDescription", translations->language, translations->codePage);
        wchar_t* description = nullptr;
        UINT descriptionSize = 0;
        if (VerQueryValueW(data.data(), key, reinterpret_cast<void**>(&description), &descriptionSize) && description &&
            descriptionSize > 1)
            result += L" (" + std::wstring(description) + L")";
    }
    return result;
}

inline std::string FourCc(DWORD code)
{
    std::string text;
    for (int i = 0; i < 4; ++i)
    {
        const char c = char((code >> (i * 8)) & 0xff);
        if (c < 32 || c > 126)
            return {};
        text += c;
    }
    return text;
}

inline std::string Subtype(const GUID& subtype)
{
    struct Known
    {
        const GUID* guid;
        const char* name;
    };

    static const Known known[] = {{&MEDIASUBTYPE_RGB32, "RGB32"},
                                  {&MEDIASUBTYPE_ARGB32, "ARGB32"},
                                  {&MEDIASUBTYPE_RGB24, "RGB24"},
                                  {&MEDIASUBTYPE_RGB565, "RGB565"},
                                  {&MEDIASUBTYPE_RGB555, "RGB555"}};
    for (const auto& entry : known)
        if (subtype == *entry.guid)
            return entry.name;
    if (auto fourcc = FourCc(subtype.Data1); !fourcc.empty())
        return fourcc;
    char text[16];
    snprintf(text, sizeof(text), "%08lX", subtype.Data1);
    return text;
}

// One line: subtype, format block, size with the sign of the height (the row
// order of RGB), compression, rectangles, aspect ratio and interlacing.
inline std::string MediaType(const AM_MEDIA_TYPE& type)
{
    std::string text = Subtype(type.subtype);
    const BITMAPINFOHEADER* bitmap = nullptr;
    const RECT* source = nullptr;
    const RECT* target = nullptr;
    REFERENCE_TIME frame = 0;
    const VIDEOINFOHEADER2* info2 = nullptr;
    if (type.formattype == FORMAT_VideoInfo && type.pbFormat && type.cbFormat >= sizeof(VIDEOINFOHEADER))
    {
        const auto* info = reinterpret_cast<const VIDEOINFOHEADER*>(type.pbFormat);
        text += " VIH";
        bitmap = &info->bmiHeader;
        source = &info->rcSource;
        target = &info->rcTarget;
        frame = info->AvgTimePerFrame;
    }
    else if (type.formattype == FORMAT_VideoInfo2 && type.pbFormat && type.cbFormat >= sizeof(VIDEOINFOHEADER2))
    {
        info2 = reinterpret_cast<const VIDEOINFOHEADER2*>(type.pbFormat);
        text += " VIH2";
        bitmap = &info2->bmiHeader;
        source = &info2->rcSource;
        target = &info2->rcTarget;
        frame = info2->AvgTimePerFrame;
    }
    else
        text += " format=" + Subtype(type.formattype);
    char part[256];
    if (bitmap)
    {
        const auto compression = FourCc(bitmap->biCompression);
        snprintf(part,
                 sizeof(part),
                 " %ldx%ld (%s) %ubit compression=%s size=%lu",
                 bitmap->biWidth,
                 bitmap->biHeight,
                 bitmap->biHeight < 0 ? "top-down" : "height>0",
                 unsigned(bitmap->biBitCount),
                 bitmap->biCompression == BI_RGB         ? "BI_RGB"
                 : bitmap->biCompression == BI_BITFIELDS ? "BI_BITFIELDS"
                 : compression.empty()                   ? "?"
                                                         : compression.c_str(),
                 bitmap->biSizeImage);
        text += part;
    }
    if (source && target)
    {
        snprintf(part,
                 sizeof(part),
                 " src=%ld,%ld,%ld,%ld dst=%ld,%ld,%ld,%ld frame=%lld",
                 source->left,
                 source->top,
                 source->right,
                 source->bottom,
                 target->left,
                 target->top,
                 target->right,
                 target->bottom,
                 frame);
        text += part;
    }
    if (info2)
    {
        snprintf(part,
                 sizeof(part),
                 " aspect=%lu:%lu interlace=%08lX control=%08lX",
                 info2->dwPictAspectRatioX,
                 info2->dwPictAspectRatioY,
                 info2->dwInterlaceFlags,
                 info2->dwControlFlags);
        text += part;
    }
    return text;
}
} // namespace LogDetails
