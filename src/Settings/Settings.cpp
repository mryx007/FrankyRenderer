#include "Settings/Settings.h"
#include "Settings/SettingsChoices.h"
#include "Settings/HdrTuning.h"
#include "Renderer/DisplayModes.h"
#include "Settings/SettingsFileFields.h"
#include "Settings/CustomShaders.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

// Settings.ini shows the binary settings blocks field by field.
static const bool g_fileFields = (SettingsFileFields::Register(), true);

static std::wstring Key(const std::wstring& display = {})
{
    return display.empty() ? DisplayProfiles::Root() : DisplayProfiles::Key(display);
}

static void Float(const SettingsStore::Key& key, const wchar_t* name, float& value)
{
    DWORD type = 0, bytes = sizeof(value);
    float saved;
    if (key.Query(name, &type, reinterpret_cast<BYTE*>(&saved), &bytes) == ERROR_SUCCESS && type == REG_BINARY &&
        bytes == sizeof(saved) && std::isfinite(saved))
        value = saved;
}

static void Bool(const SettingsStore::Key& key, const wchar_t* name, BOOL& value)
{
    DWORD type = 0, bytes = sizeof(DWORD), saved;
    if (key.Query(name, &type, reinterpret_cast<BYTE*>(&saved), &bytes) == ERROR_SUCCESS && type == REG_DWORD &&
        bytes == sizeof(saved))
        value = !!saved;
}

template <size_t N> static void String(const SettingsStore::Key& key, const wchar_t* name, wchar_t (&value)[N])
{
    DWORD type = 0, bytes = sizeof(value);
    wchar_t saved[N] = {};
    if (key.Query(name, &type, reinterpret_cast<BYTE*>(saved), &bytes) == ERROR_SUCCESS && type == REG_SZ &&
        bytes <= sizeof(saved) && saved[N - 1] == 0)
        wcscpy_s(value, saved);
}

static void Path(const SettingsStore::Key& key, const wchar_t* name, wchar_t (&value)[1024])
{
    DWORD type = 0, bytes = sizeof(value);
    wchar_t saved[1024] = {};
    if (key.Query(name, &type, reinterpret_cast<BYTE*>(saved), &bytes) == ERROR_SUCCESS && type == REG_SZ &&
        bytes <= sizeof(saved) && saved[1023] == 0)
        wcscpy_s(value, saved);
}

static void LoadScaling(const SettingsStore::Key& key, PlaceboSettings& settings)
{
    DWORD type = 0, bytes = sizeof(ScalingSettings);
    ScalingSettings saved;
    const LONG result = key.Query(L"ScalingV1", &type, reinterpret_cast<BYTE*>(&saved), &bytes);
    if (result != ERROR_FILE_NOT_FOUND)
    {
        if (result == ERROR_SUCCESS && type == REG_BINARY && bytes == sizeof(saved) && ValidScaling(saved))
            settings.scaling = saved;
        return;
    }
    // Migrate explicit legacy selections without overwriting existing pictures.
    auto name = [](const wchar_t* value, char (&out)[64])
    {
        size_t i = 0;
        for (; i < 63 && value[i]; i++)
            out[i] = static_cast<char>(value[i]);
        out[i] = 0;
    };
    if (key.Query(L"Upscaler", nullptr, nullptr, nullptr) == ERROR_SUCCESS)
        name(settings.upscaler, settings.scaling.filters[0].filter);
    if (key.Query(L"Downscaler", nullptr, nullptr, nullptr) == ERROR_SUCCESS)
        name(settings.downscaler, settings.scaling.filters[1].filter);
    if (settings.chromaScaler)
        strcpy_s(settings.scaling.filters[2].filter, ScalerChoices[settings.chromaScaler - 1].name);
    settings.scaling.antiringing = settings.antiringing > 0 ? settings.antiringing : -1;
    for (int i = 0; i < 2; i++)
    {
        const float blur = i ? settings.downscalerBlur : settings.upscalerBlur;
        if (blur > 0)
        {
            auto& f = settings.scaling.filters[i];
            strcpy_s(f.preset, f.filter);
            strcpy_s(f.filter, "custom");
            f.overrides |= 4;
            f.values[2] = blur;
        }
    }
    if (!ValidScaling(settings.scaling))
        settings.scaling = {};
}

// Keep every valid part of a stored profile. One out-of-range value, for
// example after an update narrows a limit, must not reset the whole display.
static PlaceboSettings Salvage(const PlaceboSettings& loaded)
{
    PlaceboSettings result;
    wcscpy_s(result.displayProfile, loaded.displayProfile);
    using Copy = void (*)(PlaceboSettings&, const PlaceboSettings&);
#define GROUP(...) [](PlaceboSettings& d, const PlaceboSettings& s) { __VA_ARGS__; }
#define FIELD(name) GROUP(d.name = s.name)
#define COPY_TEXT(name) GROUP(memcpy(d.name, s.name, sizeof(d.name)))
    const Copy groups[] = {
        FIELD(tonal),
        FIELD(userShaders),
        FIELD(blackBars),
        FIELD(imagePosition),
        FIELD(anamorphic),
        FIELD(anamorphicFactor),
        FIELD(extras),
        // Dependent pairs first together, then individually.
        GROUP(d.kneeMinimum = s.kneeMinimum; d.kneeMaximum = s.kneeMaximum),
        FIELD(kneeMinimum),
        FIELD(kneeMaximum),
        FIELD(kneeAdaptation),
        FIELD(splineContrast),
        FIELD(blackCutoff),
        FIELD(perceptualStrength),
        FIELD(softclipKnee),
        FIELD(contrastRecovery),
        FIELD(contrastSmoothness),
        FIELD(colorMapping),
        GROUP(d.sceneLow = s.sceneLow; d.sceneHigh = s.sceneHigh),
        FIELD(sceneLow),
        FIELD(sceneHigh),
        FIELD(saturation),
        FIELD(contrast),
        FIELD(brightness),
        FIELD(gamma),
        FIELD(sdrNits),
        FIELD(deband),
        GROUP(d.hdrMode = s.hdrMode; d.hdrPassthrough = s.hdrPassthrough),
        FIELD(autoHdr),
        FIELD(clippingProtection),
        COPY_TEXT(upscaler),
        COPY_TEXT(downscaler),
        FIELD(deinterlacing),
        FIELD(fieldOverride),
        FIELD(ivtc),
        FIELD(toneMapping),
        FIELD(hdrNits),
        FIELD(antiringing),
        FIELD(upscalerBlur),
        FIELD(downscalerBlur),
        FIELD(debandIterations),
        FIELD(ditherMethod),
        FIELD(debandThreshold),
        FIELD(debandRadius),
        FIELD(debandGrain),
        FIELD(ditherTemporal),
        FIELD(chromaScaler),
        FIELD(outputFormat),
        GROUP(memcpy(d.iccPath, s.iccPath, sizeof(d.iccPath)); d.iccEnabled = s.iccEnabled),
        COPY_TEXT(iccPath),
        FIELD(iccIntent),
        GROUP(memcpy(d.lutPath, s.lutPath, sizeof(d.lutPath)); d.lutEnabled = s.lutEnabled),
        COPY_TEXT(lutPath),
        FIELD(lutFromFolder),
        GROUP(memcpy(d.hdrLutPath, s.hdrLutPath, sizeof(d.hdrLutPath)); d.hdrLutEnabled = s.hdrLutEnabled),
        COPY_TEXT(hdrLutPath),
        FIELD(adaptiveSharpen),
        FIELD(sharpenStrength),
        FIELD(smoothMotion),
        FIELD(outputLevels),
        FIELD(displayDepth),
        GROUP(d.measuredQuality = s.measuredQuality; d.qualityStamp = s.qualityStamp),
        FIELD(peakDetect),
        FIELD(peakSmoothing),
        FIELD(peakPercentile),
        FIELD(gamutMapping),
        FIELD(showClipping),
        FIELD(hue),
        FIELD(temperature),
        FIELD(colorAdjustment),
        FIELD(allowDelayedPeak),
        FIELD(scaling),
        FIELD(presentAhead),
        FIELD(cpuQueue),
        FIELD(gpuQueue),
        FIELD(displayGammaCurve),
        FIELD(sdrGammaCurve),
        FIELD(hdrSdrGammaCurve),
        FIELD(displayContrast),
        FIELD(displayPrimaries),
        FIELD(motionThreshold),
        FIELD(rtxSuperResolution),
        FIELD(rtxHdr),
        FIELD(useDolbyVision),
        FIELD(useHdr10Plus),
        FIELD(imageAnalysis),
        FIELD(statisticsOverTopBar),
        FIELD(statisticsOverBottomBar),
        FIELD(linearDownscaling),
        FIELD(displayModeSwitch),
        COPY_TEXT(displayModes),
        FIELD(displayModeDelay),
        FIELD(windowsHdrToggle),
        FIELD(shaderAutoOrder),
    };
#undef COPY_TEXT
#undef FIELD
#undef GROUP
    for (const auto copy : groups)
    {
        auto candidate = result;
        copy(candidate, loaded);
        if (SUCCEEDED(ValidateSettings(candidate)))
            result = candidate;
    }
    return result;
}

PlaceboSettings LoadSettings(const std::wstring& display)
{
    PlaceboSettings settings;
    if (!display.empty())
    {
        if (!DisplayProfiles::ValidId(display))
            return settings;
        wcscpy_s(settings.displayProfile, display.c_str());
    }
    SettingsStore::Key key;
    if (SettingsStore::Open(Key(display), key) != ERROR_SUCCESS)
        return settings;
    {
        DWORD t = 0, n = sizeof(UserShaderSettings);
        UserShaderSettings saved;
        const auto result = key.Query(L"UserShadersV4", &t, reinterpret_cast<BYTE*>(&saved), &n);

        // V3 held the built-in shaders only; custom slots start disabled.
        struct V3Shaders
        {
            ShaderConfig shaders[ShaderBuiltinCount];
            int order[ShaderBuiltinCount];
        } v3;

        DWORD v3Size = sizeof(v3);
        const auto resultV3 = result == ERROR_FILE_NOT_FOUND
                                  ? key.Query(L"UserShadersV3", &t, reinterpret_cast<BYTE*>(&v3), &v3Size)
                                  : result;

        // V2 held the first 21 shaders; the added ones start disabled.
        struct V2Shaders
        {
            ShaderConfig shaders[21];
            int order[21];
        } v2;

        DWORD v2Size = sizeof(v2);
        if (result == ERROR_SUCCESS && t == REG_BINARY && n == sizeof(saved) && ValidUserShaders(saved))
            settings.userShaders = saved;
        else if (result == ERROR_FILE_NOT_FOUND && resultV3 == ERROR_SUCCESS)
        {
            UserShaderSettings migrated;
            std::copy(std::begin(v3.shaders), std::end(v3.shaders), migrated.shaders);
            std::copy(std::begin(v3.order), std::end(v3.order), migrated.order);
            CompleteShaderOrder(migrated.order, ShaderBuiltinCount);
            if (t == REG_BINARY && v3Size == sizeof(v3) && ValidUserShaders(migrated))
                settings.userShaders = migrated;
        }
        else if (result == ERROR_FILE_NOT_FOUND &&
                 key.Query(L"UserShadersV2", &t, reinterpret_cast<BYTE*>(&v2), &v2Size) == ERROR_SUCCESS)
        {
            UserShaderSettings migrated;
            std::copy(std::begin(v2.shaders), std::end(v2.shaders), migrated.shaders);
            std::copy(std::begin(v2.order), std::end(v2.order), migrated.order);
            CompleteShaderOrder(migrated.order, 21);
            if (t == REG_BINARY && v2Size == sizeof(v2) && ValidUserShaders(migrated))
                settings.userShaders = migrated;
        }
        else if (result == ERROR_FILE_NOT_FOUND)
        {
            // V1 contained an additional Adaptive Sharpen at index 0. Keep the
            // Processing control and preserve all other shader settings/order.
            struct LegacyShaders
            {
                ShaderConfig shaders[22];
                int order[22];
            } old;

            constexpr int legacyCount = 21; // V1 shaders after dropping index 0

            n = sizeof(old);
            if (key.Query(L"UserShadersV1", &t, reinterpret_cast<BYTE*>(&old), &n) == ERROR_SUCCESS &&
                t == REG_BINARY && n == sizeof(old))
            {
                UserShaderSettings migrated;
                for (int i = 0; i < legacyCount; i++)
                    migrated.shaders[i] = old.shaders[i + 1];
                uint32_t seen = 0;
                int count = 0;
                bool valid = true;
                for (int id : old.order)
                {
                    if (id < 0 || id >= 22 || (seen & (1u << id)))
                    {
                        valid = false;
                        break;
                    }
                    seen |= 1u << id;
                    if (id)
                        migrated.order[count++] = id - 1;
                }
                CompleteShaderOrder(migrated.order, count);
                if (valid && count == legacyCount && ValidUserShaders(migrated))
                    settings.userShaders = migrated;
            }
        }
    }
    if (const int old = CustomShaders::OldSsimAntiringId(); old >= 0)
    {
        const ShaderConfig was = settings.userShaders.shaders[old];
        FoldSsimAntiringVariant(settings.userShaders, old, was);
    }
    {
        DWORD t = 0, n = sizeof(TonalSettings);
        TonalSettings saved;
        if (key.Query(L"HdrTonalV1", &t, reinterpret_cast<BYTE*>(&saved), &n) == ERROR_SUCCESS && t == REG_BINARY &&
            n == sizeof(saved) && ValidTonal(saved))
            settings.tonal = saved;
    }
    {
        DWORD t = 0, n = sizeof(ColorMappingSettings);
        ColorMappingSettings saved;
        if (key.Query(L"ColorMappingV1", &t, reinterpret_cast<BYTE*>(&saved), &n) == ERROR_SUCCESS && t == REG_BINARY &&
            n == sizeof(saved) && ValidMappingOverrides(saved))
            settings.colorMapping = saved;
    }
    {
        DWORD type = 0, size = sizeof(RendererExtras);
        RendererExtras saved;
        if (key.Query(L"RendererExtrasV1", &type, reinterpret_cast<BYTE*>(&saved), &size) == ERROR_SUCCESS &&
            type == REG_BINARY && size == sizeof(saved) && ValidExtras(saved))
            settings.extras = saved;
    }
    {
        DWORD t = 0, n = sizeof(BlackBarSettings);
        BlackBarSettings saved;
        if (key.Query(L"BlackBarsV1", &t, reinterpret_cast<BYTE*>(&saved), &n) == ERROR_SUCCESS && t == REG_BINARY &&
            (n == sizeof(saved) || n == offsetof(BlackBarSettings, dynamic)) && ValidBlackBars(saved))
            settings.blackBars = saved;
    }
    Float(key, L"Hue", settings.hue);
    Float(key, L"Temperature", settings.temperature);
    Bool(key, L"ColorAdjustment", settings.colorAdjustment);
    Float(key, L"Saturation", settings.saturation);
    Float(key, L"Contrast", settings.contrast);
    Float(key, L"Brightness", settings.brightness);
    Float(key, L"Gamma", settings.gamma);
    Float(key, L"SDRNits", settings.sdrNits);
    Float(key, L"KneeAdaptation", settings.kneeAdaptation);
    Float(key, L"SplineContrast", settings.splineContrast);
    Float(key, L"KneeMinimum", settings.kneeMinimum);
    Float(key, L"KneeMaximum", settings.kneeMaximum);
    Float(key, L"BlackCutoff", settings.blackCutoff);
    Float(key, L"PerceptualStrength", settings.perceptualStrength);
    Float(key, L"SoftclipKnee", settings.softclipKnee);
    Bool(key, L"ShowClipping", settings.showClipping);
    Bool(key, L"AdaptiveSharpen", settings.adaptiveSharpen);
    Bool(key, L"RtxSuperResolution", settings.rtxSuperResolution);
    Bool(key, L"RtxHdr", settings.rtxHdr);
    Bool(key, L"UseDolbyVision", settings.useDolbyVision);
    Bool(key, L"UseHdr10Plus", settings.useHdr10Plus);
    Bool(key, L"ImageAnalysis", settings.imageAnalysis);
    Bool(key, L"StatisticsOverTopBar", settings.statisticsOverTopBar);
    Bool(key, L"StatisticsOverBottomBar", settings.statisticsOverBottomBar);
    Bool(key, L"LinearDownscaling", settings.linearDownscaling);
    Bool(key, L"Anamorphic", settings.anamorphic);
    Float(key, L"AnamorphicFactor", settings.anamorphicFactor);
    Bool(key, L"DisplayModeSwitch", settings.displayModeSwitch);
    String(key, L"DisplayModes", settings.displayModes);
    Float(key, L"DisplayModeDelay", settings.displayModeDelay);
    {
        DWORD toggle = 0, type = 0, bytes = 4;
        if (key.Query(L"WindowsHdrToggle", &type, reinterpret_cast<BYTE*>(&toggle), &bytes) == ERROR_SUCCESS &&
            type == REG_DWORD && bytes == 4 && toggle <= 4)
            settings.windowsHdrToggle = static_cast<int>(toggle);
    }
    Float(key, L"SharpenStrength", settings.sharpenStrength);
    Float(key, L"MotionThreshold", settings.motionThreshold);
    Bool(key, L"AllowDelayedPeak", settings.allowDelayedPeak);
    Bool(key, L"ShaderAutoOrder", settings.shaderAutoOrder);
    Bool(key, L"PeakDetect", settings.peakDetect);
    Float(key, L"PeakSmoothing", settings.peakSmoothing);
    Float(key, L"SceneLow", settings.sceneLow);
    Float(key, L"SceneHigh", settings.sceneHigh);
    Float(key, L"PeakPercentile", settings.peakPercentile);
    Float(key, L"ContrastRecovery", settings.contrastRecovery);
    Float(key, L"ContrastSmoothness", settings.contrastSmoothness);
    Float(key, L"HDRNits", settings.hdrNits);
    Float(key, L"Antiringing", settings.antiringing);
    Float(key, L"UpscalerBlur", settings.upscalerBlur);
    Float(key, L"DownscalerBlur", settings.downscalerBlur);
    Float(key, L"DebandThreshold", settings.debandThreshold);
    Float(key, L"DebandRadius", settings.debandRadius);
    Float(key, L"DebandGrain", settings.debandGrain);
    Bool(key, L"DitherTemporal", settings.ditherTemporal);
    Bool(key, L"SmoothMotion", settings.smoothMotion);
    Bool(key, L"ICCEnabled", settings.iccEnabled);
    Bool(key, L"LUTEnabled", settings.lutEnabled);
    Bool(key, L"LUTFromFolder", settings.lutFromFolder);
    Path(key, L"ICCPath", settings.iccPath);
    Path(key, L"LUTPath", settings.lutPath);
    Bool(key, L"HDRLUTEnabled", settings.hdrLutEnabled);
    Path(key, L"HDRLUTPath", settings.hdrLutPath);
    {
        DWORD saved = 0, type = 0, bytes = 4;
        if (key.Query(L"Deband", &type, reinterpret_cast<BYTE*>(&saved), &bytes) == ERROR_SUCCESS &&
            type == REG_DWORD && bytes == 4 && (saved <= 1 || saved == 0xffffffff))
            settings.deband = saved == 0xffffffff ? FALSE : static_cast<BOOL>(saved);
    }
    Bool(key, L"HDRPassthrough", settings.hdrPassthrough);
    Bool(key, L"AutoHDR", settings.autoHdr);
    Bool(key, L"ClippingProtection", settings.clippingProtection);
    String(key, L"Upscaler", settings.upscaler);
    String(key, L"Downscaler", settings.downscaler);
    {
        DWORD mode = 0, type = 0, bytes = 4;
        const auto result = key.Query(L"HDRMode", &type, reinterpret_cast<BYTE*>(&mode), &bytes);
        if (result == ERROR_SUCCESS && type == REG_DWORD && bytes == 4 && mode <= 3)
            settings.hdrMode = static_cast<int>(mode);
        else if (result == ERROR_FILE_NOT_FOUND)
            settings.hdrMode = settings.hdrPassthrough ? 1 : 2;
    }
    DWORD type = 0, size = 4, value = 1;
    if (key.Query(L"Deinterlacing", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 2)
        settings.deinterlacing = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"FieldOverride", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 2)
        settings.fieldOverride = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"Ivtc", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS && type == REG_DWORD &&
        size == 4 && value <= 1)
        settings.ivtc = static_cast<BOOL>(value);
    size = 4;
    value = 0;
    if (key.Query(L"ToneMapping", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value < std::size(ToneChoices))
        settings.toneMapping = static_cast<int>(value);
    size = 4;
    value = 1;
    if (key.Query(L"DebandIterations", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && (value <= 16 || value == 0xffffffff))
        settings.debandIterations = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"DitherMethod", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value < std::size(DitherChoices))
        settings.ditherMethod = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"ChromaScaler", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= std::size(ScalerChoices))
        settings.chromaScaler = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"ImagePosition", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 2)
        settings.imagePosition = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"PresentAhead", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 4)
        settings.presentAhead = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"CpuQueue", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS && type == REG_DWORD &&
        size == 4 && value >= 1 && value <= 32)
        settings.cpuQueue = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"GpuQueue", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS && type == REG_DWORD &&
        size == 4 && value >= 2 && value <= 16)
        settings.gpuQueue = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"DisplayGammaCurve", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && (value <= 1 || ValidGammaCurve(static_cast<int>(value))))
        settings.displayGammaCurve = static_cast<int>(value);
    else
    {
        // Earlier nightlies stored an index: auto, 2.2, 2.4, 2.6, BT.1886.
        static constexpr int Legacy[] = {0, 220, 240, 260, 1};
        size = 4;
        value = 0;
        if (key.Query(L"DisplayGamma", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
            type == REG_DWORD && size == 4 && value < std::size(Legacy))
            settings.displayGammaCurve = Legacy[value];
    }
    size = 4;
    value = 0;
    if (key.Query(L"DisplayContrast", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 1000000)
        settings.displayContrast = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"DisplayPrimaries", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 5)
        settings.displayPrimaries = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"SdrGammaCurve", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && (value == 0 || ValidGammaCurve(static_cast<int>(value))))
        settings.sdrGammaCurve = static_cast<int>(value);
    else
    {
        // Earlier nightlies stored an index: off, 1.8, 2.0, 2.2, 2.4, 2.6, 2.8.
        static constexpr int Legacy[] = {0, 180, 200, 220, 240, 260, 280};
        size = 4;
        value = 0;
        if (key.Query(L"SdrGamma", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
            type == REG_DWORD && size == 4 && value < std::size(Legacy))
            settings.sdrGammaCurve = Legacy[value];
    }
    size = 4;
    value = 0;
    if (key.Query(L"HdrSdrGammaCurve", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && (value <= 1 || ValidGammaCurve(static_cast<int>(value))))
        settings.hdrSdrGammaCurve = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"OutputFormat", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value < std::size(OutputChoices))
        settings.outputFormat = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"GamutMapping", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value < std::size(GamutChoices))
        settings.gamutMapping = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"OutputLevels", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 2)
        settings.outputLevels = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"DisplayDepth", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4)
        for (int depth : DisplayDepths)
            if (value == static_cast<DWORD>(depth))
                settings.displayDepth = depth;
    size = 4;
    value = 0;
    if (key.Query(L"MeasuredQuality", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4 && value <= 258)
        settings.measuredQuality = static_cast<int>(value);
    size = 4;
    value = 0;
    if (key.Query(L"QualityStamp", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == 4)
        settings.qualityStamp = value;
    size = 4;
    value = 0;
    if (key.Query(L"ICCIntent", &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS && type == REG_DWORD &&
        size == 4 && value <= 1)
        settings.iccIntent = static_cast<int>(value);
    LoadScaling(key, settings);
    // An incomplete saved color path must not reset unrelated choices (AutoHDR).
    if (settings.iccEnabled && !settings.iccPath[0])
        settings.iccEnabled = FALSE;
    if (settings.lutEnabled && !settings.lutPath[0])
        settings.lutEnabled = FALSE;
    if (settings.hdrLutEnabled && !settings.hdrLutPath[0])
        settings.hdrLutEnabled = FALSE;
    NormalizeLegacyHdrSettings(settings);
    if (FAILED(ValidateSettings(settings)))
        return Salvage(settings);
    return settings;
}

HRESULT ValidateSettings(const PlaceboSettings& s)
{
    if (s.displayProfile[64] || (s.displayProfile[0] && !DisplayProfiles::ValidId(s.displayProfile)))
        return E_INVALIDARG;
    if (!ValidTonal(s.tonal))
        return E_INVALIDARG;
    if (!ValidUserShaders(s.userShaders))
        return E_INVALIDARG;
    if (!ValidBlackBars(s.blackBars) || s.imagePosition < 0 || s.imagePosition > 2)
        return E_INVALIDARG;
    if ((s.anamorphic != FALSE && s.anamorphic != TRUE) || !(s.anamorphicFactor >= 1 && s.anamorphicFactor <= 2))
        return E_INVALIDARG;
    if (!ValidExtras(s.extras))
        return E_INVALIDARG;
    if (!ValidCombinedMapping(s))
        return E_INVALIDARG;
    if (s.hdrMode < 1 || s.hdrMode > 3 || s.windowsHdrToggle < 0 || s.windowsHdrToggle > 4)
        return E_INVALIDARG;
    if (!ValidScaling(s.scaling))
        return E_INVALIDARG;
    if (s.presentAhead < 0 || s.presentAhead > 4)
        return E_INVALIDARG;
    if (s.cpuQueue < 1 || s.cpuQueue > 32 || s.gpuQueue < 2 || s.gpuQueue > 16)
        return E_INVALIDARG;
    if ((s.displayGammaCurve != 0 && s.displayGammaCurve != 1 && !ValidGammaCurve(s.displayGammaCurve)) ||
        (s.sdrGammaCurve != 0 && !ValidGammaCurve(s.sdrGammaCurve)) ||
        (s.hdrSdrGammaCurve != 0 && s.hdrSdrGammaCurve != 1 && !ValidGammaCurve(s.hdrSdrGammaCurve)) ||
        s.displayContrast < 0 || s.displayContrast > 1000000 || s.displayPrimaries < 0 || s.displayPrimaries > 5)
        return E_INVALIDARG;
    if ((s.imageAnalysis != FALSE && s.imageAnalysis != TRUE) ||
        (s.statisticsOverTopBar != FALSE && s.statisticsOverTopBar != TRUE) ||
        (s.statisticsOverBottomBar != FALSE && s.statisticsOverBottomBar != TRUE) ||
        (s.linearDownscaling != FALSE && s.linearDownscaling != TRUE) || (s.ivtc != FALSE && s.ivtc != TRUE))
        return E_INVALIDARG;
    if ((s.rtxSuperResolution != FALSE && s.rtxSuperResolution != TRUE) || (s.rtxHdr != FALSE && s.rtxHdr != TRUE))
        return E_INVALIDARG;
    if ((s.useDolbyVision != FALSE && s.useDolbyVision != TRUE) || (s.useHdr10Plus != FALSE && s.useHdr10Plus != TRUE))
        return E_INVALIDARG;
    std::vector<DisplayModes::Mode> modes;
    if ((s.displayModeSwitch != FALSE && s.displayModeSwitch != TRUE) || wcsnlen_s(s.displayModes, 256) >= 256 ||
        !DisplayModes::Parse(s.displayModes, modes) || !std::isfinite(s.displayModeDelay) || s.displayModeDelay < 0 ||
        s.displayModeDelay > 10)
        return E_INVALIDARG;
    if (!ValidHdrTuning(s))
        return E_INVALIDARG;
    auto range = [](float value, float low, float high)
    { return std::isfinite(value) && value >= low && value <= high; };
    if (!range(s.peakSmoothing, 0, 1000) || !range(s.sceneLow, 0, 100) || !range(s.sceneHigh, 0, 100) ||
        (s.sceneLow > 0 && s.sceneHigh > 0 && s.sceneLow > s.sceneHigh) || !range(s.peakPercentile, 0, 100) ||
        !range(s.contrastRecovery, 0, 2) || !range(s.contrastSmoothness, 1, 32) || s.gamutMapping < 0 ||
        s.gamutMapping >= static_cast<int>(std::size(GamutChoices)))
        return E_INVALIDARG;
    if (!range(s.sharpenStrength, 0, 2) || !range(s.motionThreshold, 0, .5f))
        return E_INVALIDARG;
    if (s.deinterlacing < 0 || s.deinterlacing > 2)
        return E_INVALIDARG;
    if (s.measuredQuality < 0 || s.measuredQuality > 258 || (s.measuredQuality > 0 && s.measuredQuality < 128))
        return E_INVALIDARG;
    if (s.fieldOverride < 0 || s.fieldOverride > 2)
        return E_INVALIDARG;
    if (s.chromaScaler < 0 || s.chromaScaler > static_cast<int>(std::size(ScalerChoices)))
        return E_INVALIDARG;
    if (s.outputLevels < 0 || s.outputLevels > 2 ||
        std::find(std::begin(DisplayDepths), std::end(DisplayDepths), s.displayDepth) == std::end(DisplayDepths))
        return E_INVALIDARG;
    if (s.outputFormat < 0 || s.outputFormat >= static_cast<int>(std::size(OutputChoices)))
        return E_INVALIDARG;
    if (s.iccIntent < 0 || s.iccIntent > 1 || wcsnlen_s(s.iccPath, 1024) >= 1024 ||
        wcsnlen_s(s.lutPath, 1024) >= 1024 || (s.iccEnabled && !s.iccPath[0]) || (s.lutEnabled && !s.lutPath[0]) ||
        s.lutFromFolder < 0 || s.lutFromFolder > 1 || wcsnlen_s(s.hdrLutPath, 1024) >= 1024 ||
        (s.hdrLutEnabled != FALSE && s.hdrLutEnabled != TRUE) || (s.hdrLutEnabled && !s.hdrLutPath[0]))
        return E_INVALIDARG;
    if (s.toneMapping < 0 || s.toneMapping >= static_cast<int>(std::size(ToneChoices)))
        return E_INVALIDARG;
    if (s.deband < 0 || s.deband > 1 || s.debandIterations < -1 || s.debandIterations > 16 || s.ditherMethod < 0 ||
        s.ditherMethod >= static_cast<int>(std::size(DitherChoices)) ||
        (s.debandThreshold != -1 && !range(s.debandThreshold, 0, 1000)) ||
        (s.debandRadius != -1 && !range(s.debandRadius, 0, 1000)) ||
        (s.debandGrain != -1 && !range(s.debandGrain, 0, 1000)))
        return E_INVALIDARG;
    if ((s.hdrNits != 0 && !range(s.hdrNits, 80, 10000)) || !range(s.antiringing, 0, 1))
        return E_INVALIDARG;
    for (float width : {s.upscalerBlur, s.downscalerBlur})
        if (width != 0 && !range(width, .5f, 2))
            return E_INVALIDARG;
    if (!range(s.hue, -3.141593f, 3.141593f) || !range(s.temperature, -1.143f, 5.286f) ||
        !range(s.saturation, 0, 100) || !range(s.contrast, 0, 100) || !range(s.brightness, -1, 1) ||
        !range(s.gamma, 0, 100) || !range(s.sdrNits, 40, 1000))
        return E_INVALIDARG;
    for (const auto* name : {s.upscaler, s.downscaler})
    {
        if (!name[0] || wcsnlen_s(name, 64) >= 64)
            return E_INVALIDARG;
        for (size_t i = 0; name[i]; i++)
            if (name[i] > 127)
                return E_INVALIDARG;
    }
    return S_OK;
}

RenderSettings BackendSettings(const PlaceboSettings& s)
{
    RenderSettings out;
    out.tonal = s.tonal;
    out.userShaders = s.userShaders;
    out.blackBars = s.blackBars;
    out.imagePosition = s.imagePosition;
    out.anamorphic = s.anamorphic ? s.anamorphicFactor : 1.f;
    out.extras = s.extras;
    out.colorMapping = s.colorMapping;
    out.hdrMode = s.hdrMode;
    out.windowsHdrToggle = s.windowsHdrToggle;
    out.hue = s.hue;
    out.temperature = s.temperature;
    out.colorAdjustment = !!s.colorAdjustment;
    out.scaling = s.scaling;
    ValidScaling(s.scaling, &out.motionRadius);
    out.presentAhead = s.presentAhead;
    out.gpuQueue = s.gpuQueue;
    out.displayGammaCurve = s.displayGammaCurve;
    out.sdrGammaCurve = s.sdrGammaCurve;
    out.hdrSdrGammaCurve = s.hdrSdrGammaCurve;
    out.displayContrast = s.displayContrast;
    out.displayPrimaries = s.displayPrimaries;
    out.motionThreshold = s.motionThreshold;
    out.kneeAdaptation = s.kneeAdaptation;
    out.splineContrast = s.splineContrast;
    out.kneeMinimum = s.kneeMinimum;
    out.kneeMaximum = s.kneeMaximum;
    out.blackCutoff = s.blackCutoff;
    out.perceptualStrength = s.perceptualStrength;
    out.softclipKnee = s.softclipKnee;
    out.showClipping = !!s.showClipping;
    out.adaptiveSharpen = !!s.adaptiveSharpen;
    out.rtxSuperResolution = !!s.rtxSuperResolution;
    out.rtxHdr = !!s.rtxHdr;
    out.useDolbyVision = !!s.useDolbyVision;
    out.useHdr10Plus = !!s.useHdr10Plus;
    out.imageAnalysis = !!s.imageAnalysis;
    out.statisticsOverTopBar = !!s.statisticsOverTopBar;
    out.statisticsOverBottomBar = !!s.statisticsOverBottomBar;
    out.linearDownscaling = !!s.linearDownscaling;
    out.sharpenStrength = s.sharpenStrength;
    out.peakDetect = !!s.peakDetect;
    out.allowDelayedPeak = !!s.allowDelayedPeak;
    out.shaderAutoOrder = !!s.shaderAutoOrder;
    out.peakSmoothing = s.peakSmoothing;
    out.sceneLow = s.sceneLow;
    out.sceneHigh = s.sceneHigh;
    out.peakPercentile = s.peakPercentile;
    out.contrastRecovery = s.contrastRecovery;
    out.contrastSmoothness = s.contrastSmoothness;
    out.gamutMapping = s.gamutMapping;
    out.outputLevels = s.outputLevels;
    out.displayDepth = s.displayDepth;
    out.deinterlacing = s.deinterlacing;
    out.smoothMotion = !!s.smoothMotion;
    out.iccEnabled = !!s.iccEnabled;
    out.lutEnabled = !!s.lutEnabled;
    out.iccIntent = s.iccIntent;
    out.iccPath = s.iccPath;
    out.lutPath = s.lutPath;
    out.hdrLutEnabled = !!s.hdrLutEnabled;
    out.hdrLutPath = s.hdrLutPath;
    out.outputFormat = s.outputFormat;
    out.chromaUpscaler = s.chromaScaler ? ScalerChoices[s.chromaScaler - 1].name : "auto";
    out.saturation = s.saturation;
    out.contrast = s.contrast;
    out.brightness = s.brightness;
    out.gamma = s.gamma;
    out.sdrNits = s.sdrNits;
    out.hdrNits = s.hdrNits;
    out.antiringing = s.antiringing;
    out.upscalerBlur = s.upscalerBlur;
    out.downscalerBlur = s.downscalerBlur;
    out.toneMapping = ToneChoices[s.toneMapping].name;
    const auto& debandDefaults =
        pl_render_default_params.deband_params ? *pl_render_default_params.deband_params : pl_deband_default_params;
    out.deband = !!s.deband;
    out.debandIterations = s.debandIterations < 0 ? debandDefaults.iterations : s.debandIterations;
    out.debandThreshold = s.debandThreshold < 0 ? debandDefaults.threshold : s.debandThreshold;
    out.debandRadius = s.debandRadius < 0 ? debandDefaults.radius : s.debandRadius;
    out.debandGrain = s.debandGrain < 0 ? debandDefaults.grain : s.debandGrain;
    out.ditherMethod = s.ditherMethod;
    out.ditherTemporal = !!s.ditherTemporal;
    out.hdrPassthrough = s.hdrMode != 2;
    out.autoHdr = false; // Legacy field retained only for INI/COM compatibility.
    out.clippingProtection = !!s.clippingProtection;
    out.upscaler.clear();
    out.downscaler.clear();
    for (const auto* p = s.upscaler; *p; p++)
        out.upscaler += static_cast<char>(*p);
    for (const auto* p = s.downscaler; *p; p++)
        out.downscaler += static_cast<char>(*p);
    return out;
}

// The settings this process last wrote for each profile. A menu slider
// writes on every movement; values that did not change since then are not
// written again. Trusted for 2 s after all values were last written, so a
// change from another process or a deleted profile key is hidden for at most
// that long.
namespace
{
struct WrittenSettings
{
    PlaceboSettings values;
    ULONGLONG at = 0;
    unsigned deleted = 0, generation = 0;
};

std::mutex writtenLock;
std::vector<std::pair<std::wstring, WrittenSettings>> written;
} // namespace

static HRESULT WriteSettings(const PlaceboSettings& s)
{
    HRESULT valid = ValidateSettings(s);
    if (FAILED(valid))
        return valid;
    // One write of the settings file; taken before writtenLock, as everywhere.
    SettingsStore::Batch batch;
    // A settings file changed or deleted outside this process.
    const auto generation = SettingsStore::Sync();
    std::lock_guard writing(writtenLock);
    const auto now = GetTickCount64();
    // By registry key, not profile name: the same profile under another
    // settings root (tests, a moved root) is a different place to write.
    const auto path = Key(s.displayProfile);
    auto entry = std::find_if(written.begin(), written.end(), [&](const auto& w) { return w.first == path; });
    const PlaceboSettings* before = nullptr;
    if (entry != written.end() && now - entry->second.at < 2000 &&
        entry->second.deleted == DisplayProfiles::KeysDeleted.load() && entry->second.generation == generation)
        before = &entry->second.values;
    SettingsStore::Key key;
    bool opened = false;
    LONG result = ERROR_SUCCESS;
    auto save = [&](const wchar_t* name, DWORD type, const void* data, DWORD bytes)
    {
        if (result)
            return;
        if (before)
        {
            // Every value lies inside the settings; compare it at the same place.
            const auto offset = static_cast<const BYTE*>(data) - reinterpret_cast<const BYTE*>(&s);
            if (!memcmp(reinterpret_cast<const BYTE*>(before) + offset, data, bytes))
                return;
        }
        if (!opened)
        {
            result = SettingsStore::Create(path, key);
            opened = !result;
        }
        if (!result)
            result = key.Set(name, type, data, bytes);
    };
    save(L"HdrTonalV1", REG_BINARY, &s.tonal, sizeof(s.tonal));
    save(L"UserShadersV4", REG_BINARY, &s.userShaders, sizeof(s.userShaders));
    save(L"BlackBarsV1", REG_BINARY, &s.blackBars, sizeof(s.blackBars));
    save(L"ImagePosition", REG_DWORD, &s.imagePosition, 4);
    save(L"Anamorphic", REG_DWORD, &s.anamorphic, 4);
    save(L"AnamorphicFactor", REG_BINARY, &s.anamorphicFactor, 4);
    save(L"RendererExtrasV1", REG_BINARY, &s.extras, sizeof(s.extras));
    save(L"ColorMappingV1", REG_BINARY, &s.colorMapping, sizeof(s.colorMapping));
    save(L"HDRMode", REG_DWORD, &s.hdrMode, 4);
    save(L"AllowDelayedPeak", REG_DWORD, &s.allowDelayedPeak, 4);
    save(L"ShaderAutoOrder", REG_DWORD, &s.shaderAutoOrder, 4);
    save(L"Hue", REG_BINARY, &s.hue, 4);
    save(L"Temperature", REG_BINARY, &s.temperature, 4);
    save(L"ColorAdjustment", REG_DWORD, &s.colorAdjustment, 4);
    save(L"ScalingV1", REG_BINARY, &s.scaling, sizeof(s.scaling));
    save(L"KneeAdaptation", REG_BINARY, &s.kneeAdaptation, 4);
    save(L"SplineContrast", REG_BINARY, &s.splineContrast, 4);
    save(L"KneeMinimum", REG_BINARY, &s.kneeMinimum, 4);
    save(L"KneeMaximum", REG_BINARY, &s.kneeMaximum, 4);
    save(L"BlackCutoff", REG_BINARY, &s.blackCutoff, 4);
    save(L"PerceptualStrength", REG_BINARY, &s.perceptualStrength, 4);
    save(L"SoftclipKnee", REG_BINARY, &s.softclipKnee, 4);
    save(L"ShowClipping", REG_DWORD, &s.showClipping, 4);
    save(L"AdaptiveSharpen", REG_DWORD, &s.adaptiveSharpen, 4);
    save(L"RtxSuperResolution", REG_DWORD, &s.rtxSuperResolution, 4);
    save(L"RtxHdr", REG_DWORD, &s.rtxHdr, 4);
    save(L"UseDolbyVision", REG_DWORD, &s.useDolbyVision, 4);
    save(L"UseHdr10Plus", REG_DWORD, &s.useHdr10Plus, 4);
    save(L"ImageAnalysis", REG_DWORD, &s.imageAnalysis, 4);
    save(L"StatisticsOverTopBar", REG_DWORD, &s.statisticsOverTopBar, 4);
    save(L"StatisticsOverBottomBar", REG_DWORD, &s.statisticsOverBottomBar, 4);
    save(L"LinearDownscaling", REG_DWORD, &s.linearDownscaling, 4);
    save(L"DisplayModeSwitch", REG_DWORD, &s.displayModeSwitch, 4);
    save(L"DisplayModes", REG_SZ, s.displayModes, static_cast<DWORD>((wcslen(s.displayModes) + 1) * 2));
    save(L"DisplayModeDelay", REG_BINARY, &s.displayModeDelay, 4);
    save(L"WindowsHdrToggle", REG_DWORD, &s.windowsHdrToggle, 4);
    save(L"SharpenStrength", REG_BINARY, &s.sharpenStrength, 4);
    save(L"MotionThreshold", REG_BINARY, &s.motionThreshold, 4);
    save(L"PeakDetect", REG_DWORD, &s.peakDetect, 4);
    save(L"PeakSmoothing", REG_BINARY, &s.peakSmoothing, 4);
    save(L"SceneLow", REG_BINARY, &s.sceneLow, 4);
    save(L"SceneHigh", REG_BINARY, &s.sceneHigh, 4);
    save(L"PeakPercentile", REG_BINARY, &s.peakPercentile, 4);
    save(L"ContrastRecovery", REG_BINARY, &s.contrastRecovery, 4);
    save(L"ContrastSmoothness", REG_BINARY, &s.contrastSmoothness, 4);
    save(L"GamutMapping", REG_DWORD, &s.gamutMapping, 4);
    save(L"Saturation", REG_BINARY, &s.saturation, 4);
    save(L"Contrast", REG_BINARY, &s.contrast, 4);
    save(L"Brightness", REG_BINARY, &s.brightness, 4);
    save(L"Gamma", REG_BINARY, &s.gamma, 4);
    save(L"SDRNits", REG_BINARY, &s.sdrNits, 4);
    save(L"Deinterlacing", REG_DWORD, &s.deinterlacing, 4);
    save(L"ToneMapping", REG_DWORD, &s.toneMapping, 4);
    save(L"HDRNits", REG_BINARY, &s.hdrNits, 4);
    save(L"Antiringing", REG_BINARY, &s.antiringing, 4);
    save(L"UpscalerBlur", REG_BINARY, &s.upscalerBlur, 4);
    save(L"DownscalerBlur", REG_BINARY, &s.downscalerBlur, 4);
    save(L"DebandIterations", REG_DWORD, &s.debandIterations, 4);
    save(L"DebandThreshold", REG_BINARY, &s.debandThreshold, 4);
    save(L"DebandRadius", REG_BINARY, &s.debandRadius, 4);
    save(L"DebandGrain", REG_BINARY, &s.debandGrain, 4);
    save(L"DitherMethod", REG_DWORD, &s.ditherMethod, 4);
    save(L"DitherTemporal", REG_DWORD, &s.ditherTemporal, 4);
    save(L"ChromaScaler", REG_DWORD, &s.chromaScaler, 4);
    save(L"OutputLevels", REG_DWORD, &s.outputLevels, 4);
    save(L"DisplayDepth", REG_DWORD, &s.displayDepth, 4);
    save(L"MeasuredQuality", REG_DWORD, &s.measuredQuality, 4);
    save(L"QualityStamp", REG_DWORD, &s.qualityStamp, 4);
    save(L"PresentAhead", REG_DWORD, &s.presentAhead, 4);
    save(L"CpuQueue", REG_DWORD, &s.cpuQueue, 4);
    save(L"GpuQueue", REG_DWORD, &s.gpuQueue, 4);
    save(L"DisplayGammaCurve", REG_DWORD, &s.displayGammaCurve, 4);
    save(L"SdrGammaCurve", REG_DWORD, &s.sdrGammaCurve, 4);
    save(L"HdrSdrGammaCurve", REG_DWORD, &s.hdrSdrGammaCurve, 4);
    save(L"DisplayContrast", REG_DWORD, &s.displayContrast, 4);
    save(L"DisplayPrimaries", REG_DWORD, &s.displayPrimaries, 4);
    save(L"OutputFormat", REG_DWORD, &s.outputFormat, 4);
    save(L"SmoothMotion", REG_DWORD, &s.smoothMotion, 4);
    save(L"ICCEnabled", REG_DWORD, &s.iccEnabled, 4);
    save(L"LUTEnabled", REG_DWORD, &s.lutEnabled, 4);
    save(L"LUTFromFolder", REG_DWORD, &s.lutFromFolder, 4);
    save(L"ICCIntent", REG_DWORD, &s.iccIntent, 4);
    save(L"ICCPath", REG_SZ, s.iccPath, static_cast<DWORD>((wcslen(s.iccPath) + 1) * 2));
    save(L"LUTPath", REG_SZ, s.lutPath, static_cast<DWORD>((wcslen(s.lutPath) + 1) * 2));
    save(L"HDRLUTEnabled", REG_DWORD, &s.hdrLutEnabled, 4);
    save(L"HDRLUTPath", REG_SZ, s.hdrLutPath, static_cast<DWORD>((wcslen(s.hdrLutPath) + 1) * 2));
    save(L"FieldOverride", REG_DWORD, &s.fieldOverride, 4);
    save(L"Ivtc", REG_DWORD, &s.ivtc, 4);
    save(L"Deband", REG_DWORD, &s.deband, 4);
    save(L"HDRPassthrough", REG_DWORD, &s.hdrPassthrough, 4);
    save(L"AutoHDR", REG_DWORD, &s.autoHdr, 4);
    save(L"ClippingProtection", REG_DWORD, &s.clippingProtection, 4);
    save(L"Upscaler", REG_SZ, s.upscaler, static_cast<DWORD>((wcslen(s.upscaler) + 1) * 2));
    save(L"Downscaler", REG_SZ, s.downscaler, static_cast<DWORD>((wcslen(s.downscaler) + 1) * 2));
    if (result)
    {
        if (entry != written.end())
            written.erase(entry);
        return HRESULT_FROM_WIN32(result);
    }
    if (entry == written.end())
    {
        written.push_back({path, {}});
        entry = written.end() - 1;
    }
    entry->second.values = s;
    // The time counts from the last write of every value, not from the last
    // partial one: otherwise steady changes would keep it alive and hide a
    // value another player wrote for as long as they go on.
    if (!before)
    {
        entry->second.at = now;
        entry->second.deleted = DisplayProfiles::KeysDeleted.load();
        entry->second.generation = generation;
    }
    return S_OK;
}

// The values another display takes over from linked settings. Its display
// modes and measured quality belong to that display and stay its own.
static PlaceboSettings LinkedCopy(const PlaceboSettings& s, const std::wstring& id, const PlaceboSettings& own)
{
    auto copy = s;
    wcscpy_s(copy.displayProfile, id.c_str());
    wcscpy_s(copy.displayModes, own.displayModes);
    copy.measuredQuality = own.measuredQuality;
    copy.qualityStamp = own.qualityStamp;
    return copy;
}

HRESULT SaveSettings(const PlaceboSettings& s)
{
    SettingsStore::Batch batch;
    auto hr = WriteSettings(s);
    if (FAILED(hr) || !s.displayProfile[0] || !DisplayProfiles::Linked())
        return hr;
    for (const auto& id : DisplayProfiles::StoredIds())
    {
        if (id == s.displayProfile)
            continue;
        hr = WriteSettings(LinkedCopy(s, id, LoadSettings(id)));
        if (FAILED(hr))
            return hr;
    }
    return S_OK;
}

HRESULT PrepareDisplaySettings(PlaceboSettings& settings,
                               const std::vector<DisplayProfiles::Device>& devices,
                               HMONITOR preferred)
{
    const auto result = EnsureDisplayProfiles(devices, LoadSettings());
    if (FAILED(result))
        return result;
    // A playing renderer already identifies its output. Do not switch that
    // profile just because its settings dialog is on another screen.
    if (settings.displayProfile[0])
        return DisplayProfiles::ValidId(settings.displayProfile) ? S_OK : E_INVALIDARG;
    const auto selected = std::find_if(
        devices.begin(), devices.end(), [&](const auto& device) { return preferred && device.monitor == preferred; });
    if (selected == devices.end())
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    // Before playback there is no video HWND/profile. Bind the editor to its
    // own display instead of exposing the legacy, unassigned settings store.
    settings = LoadSettings(selected->id);
    return S_OK;
}

HRESULT EnsureDisplayProfiles(const std::vector<DisplayProfiles::Device>& devices, const PlaceboSettings& legacy)
{
    if (devices.empty())
        return S_FALSE;
    SettingsStore::Batch batch;
    DWORD version = 0, bytes = sizeof(version);
    SettingsStore::Get(DisplayProfiles::Root(), L"DisplayProfilesVersion", REG_DWORD, &version, &bytes);
    for (const auto& device : devices)
    {
        if (!DisplayProfiles::ValidId(device.id))
            return E_INVALIDARG;
        SettingsStore::Key key;
        const auto path = DisplayProfiles::Key(device.id);
        if (SettingsStore::Open(path, key) != ERROR_SUCCESS)
        {
            // Preserve the existing setup once, then use factory defaults for
            // genuinely new displays. Never copy another display's edits.
            auto initial = version == 1 ? PlaceboSettings{} : legacy;
            wcscpy_s(initial.displayProfile, device.id.c_str());
            // Linked displays share their settings with a new one as well.
            if (DisplayProfiles::Linked())
                for (const auto& id : DisplayProfiles::StoredIds())
                {
                    initial = LinkedCopy(LoadSettings(id), device.id, PlaceboSettings{});
                    break;
                }
            auto hr = WriteSettings(initial);
            if (FAILED(hr))
                return hr;
            const auto result = SettingsStore::Open(path, key);
            if (result != ERROR_SUCCESS)
                return HRESULT_FROM_WIN32(result);
        }
        auto write = [&](const wchar_t* name, const std::wstring& value)
        { return key.Set(name, REG_SZ, value.c_str(), DWORD((value.size() + 1) * sizeof(wchar_t))); };
        auto result = write(L"DeviceName", device.name);
        if (result == ERROR_SUCCESS)
            result = write(L"DeviceIdentity", device.identity);
        if (result != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(result);
    }
    version = 1;
    return HRESULT_FROM_WIN32(
        SettingsStore::Put(DisplayProfiles::Root(), L"DisplayProfilesVersion", REG_DWORD, &version, sizeof(version)));
}
