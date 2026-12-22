#pragma once
// Content profiles: [Settings\Profiles\<name>] with Folders, Files, Blurays, Monitors,
// Resolution ("1080-2160", 0 = open), FrameRate, Ranges, Shortcut and the
// "Section.key" values that differ from Main. A profile applies when all its
// conditions hold (none: nowhere); the closest folder wins, then more
// conditions, then the first tab. Decided once per file, before the first
// picture; the menu previews the profile it shows. A file or Blu-ray ISO added
// to a profile always gets that one.
#include "Settings/BlurayDisc.h"
#include "Settings/CustomShaders.h"
#include "Settings/SettingsIni.h"
#include "Settings/QualityPresets.h"
#include "Settings/SettingsStore.h"
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace ContentProfiles
{
struct Profile
{
    std::wstring name;
    std::vector<std::wstring> folders, monitors;
    // File names without their folder, so a moved file keeps its profile.
    std::vector<std::wstring> files;
    std::vector<BlurayDisc::Disc> blurays;
    // Video conditions; 0 and empty mean any.
    int minLines = 0, maxLines = 0, minFps = 0, maxFps = 0;
    std::vector<std::wstring> ranges;
    SettingsIni::Entries overrides;
    // Keys that switch the playing video to this profile (Shortcuts::Combo);
    // 0 = none. Set with SetShortcut; Save keeps the stored one.
    DWORD shortcut = 0;
};

// Dynamic ranges a profile can ask for, as stored.
inline constexpr const wchar_t* RangeNames[] = {L"SDR", L"HDR10", L"HDR10+", L"HLG", L"DV"};
// Resolution classes in lines, and frame rates, the menu offers.
inline constexpr int LineClasses[] = {480, 576, 720, 1080, 1440, 2160, 4320};
inline constexpr int FrameRates[] = {24, 25, 30, 50, 60, 120};

// What the video conditions look at, known before the first picture; 0 and
// empty mean unknown, which no condition accepts. A file can carry several
// dynamic ranges, e.g. Dolby Vision on an HDR10+ base layer; the first is the
// one shown.
struct Video
{
    int lines = 0, fps = 0;
    std::vector<std::wstring> ranges;
};

// Whether the profile lists the range the video shows (its first one).
inline bool MatchesShownRange(const Profile& profile, const Video& video)
{
    return !video.ranges.empty() &&
           std::find(profile.ranges.begin(), profile.ranges.end(), video.ranges.front()) != profile.ranges.end();
}

// The resolution class closest to the picture: 1920x800 is 1080p, 4096x2160
// and 1440x1080 too keep their height's class.
inline int LineClass(int width, int height)
{
    if (width <= 0 || height <= 0)
        return 0;
    const double lines = std::max(double(height), width * 9.0 / 16.0);
    int best = LineClasses[0];
    for (const int value : LineClasses)
        if (std::abs(std::log(lines / value)) < std::abs(std::log(lines / best)))
            best = value;
    return best;
}

// 23.976 counts as 24, 59.94 as 60.
inline int FrameRateClass(long long averageDuration)
{
    return averageDuration > 0 ? int(std::lround(1e7 / double(averageDuration))) : 0;
}

inline bool HasVideoConditions(const Profile& profile)
{
    return profile.minLines || profile.maxLines || profile.minFps || profile.maxFps || !profile.ranges.empty();
}

// Whether HDR10 and HDR10+ lead to different profiles, so HDR10+ must be
// known before the decision.
inline bool SeparatesHdr10Plus(const std::vector<Profile>& profiles)
{
    for (const auto& profile : profiles)
    {
        const auto has = [&](const wchar_t* name)
        { return std::find(profile.ranges.begin(), profile.ranges.end(), name) != profile.ranges.end(); };
        if (has(L"HDR10") != has(L"HDR10+"))
            return true;
    }
    return false;
}

inline bool MatchesVideo(const Profile& profile, const Video& video)
{
    const auto within = [](int value, int low, int high)
    { return (!low && !high) || (value > 0 && (!low || value >= low) && (!high || value <= high)); };
    if (!within(video.lines, profile.minLines, profile.maxLines) || !within(video.fps, profile.minFps, profile.maxFps))
        return false;
    if (profile.ranges.empty())
        return true;
    for (const auto& range : video.ranges)
        if (std::find(profile.ranges.begin(), profile.ranges.end(), range) != profile.ranges.end())
            return true;
    return false;
}

inline std::wstring JoinRange(int low, int high)
{
    return low || high ? std::to_wstring(low) + L"-" + std::to_wstring(high) : L"";
}

inline void SplitRange(const std::wstring& text, int& low, int& high)
{
    low = high = 0;
    const auto dash = text.find(L'-');
    if (dash == std::wstring::npos)
        return;
    low = std::clamp(_wtoi(text.substr(0, dash).c_str()), 0, 100000);
    high = std::clamp(_wtoi(text.substr(dash + 1).c_str()), 0, 100000);
    if (low && high && low > high)
        std::swap(low, high);
}

// The normal settings ("Main") in the menu and in a forced choice.
inline constexpr const wchar_t* DefaultName = L"Main";

// Lower case, backslashes and a trailing separator, so "D:\Anime" does not
// also match "D:\Anime2".
inline std::wstring FolderKey(std::wstring path)
{
    std::replace(path.begin(), path.end(), L'/', L'\\');
    std::error_code error;
    auto full = std::filesystem::absolute(std::filesystem::path(path), error);
    if (!error)
        path = full.lexically_normal().wstring();
    if (!path.empty() && path.back() != L'\\')
        path += L'\\';
    CharLowerBuffW(path.data(), DWORD(path.size()));
    return path;
}

inline std::wstring KeyPath()
{
    return SettingsStore::Root() + L"\\Profiles";
}

// Earlier versions kept one INI file per profile in this folder.
inline std::wstring OldDirectory()
{
    const auto folder = SettingsStore::Folder();
    return folder.empty() ? L"" : folder + L"\\Profiles";
}

inline std::vector<std::wstring> SplitList(const std::wstring& list)
{
    std::vector<std::wstring> result;
    for (std::wstring rest = list; !rest.empty();)
    {
        const auto end = rest.find(L';');
        auto item = rest.substr(0, end);
        rest = end == std::wstring::npos ? L"" : rest.substr(end + 1);
        item.erase(0, item.find_first_not_of(L" \t"));
        item.erase(item.find_last_not_of(L" \t") + 1);
        if (!item.empty())
            result.push_back(item);
    }
    return result;
}

// A quoted, ';'-separated list taken literally (no escapes), so Windows paths
// need no doubled backslashes.
inline std::vector<std::wstring> ReadList(SettingsIni::Entries& entries, const char* key)
{
    const auto found = entries.find({"Profile", key});
    if (found == entries.end())
        return {};
    auto raw = found->second;
    entries.erase(found);
    if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"')
        raw = raw.substr(1, raw.size() - 2);
    std::wstring list(raw.size(), L'\0');
    list.resize(size_t(
        std::max(0,
                 MultiByteToWideChar(
                     CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), int(raw.size()), list.data(), int(list.size())))));
    return SplitList(list);
}

inline std::wstring JoinList(const std::vector<std::wstring>& items)
{
    std::wstring list;
    for (const auto& item : items)
        list += (list.empty() ? L"" : L";") + item;
    return list;
}

// Stored as "id|name;id|name".
inline std::wstring JoinBlurays(const std::vector<BlurayDisc::Disc>& blurays)
{
    std::vector<std::wstring> items;
    for (const auto& bluray : blurays)
        items.push_back(bluray.id + L"|" + bluray.name);
    return JoinList(items);
}

inline std::vector<BlurayDisc::Disc> SplitBlurays(const std::wstring& list)
{
    std::vector<BlurayDisc::Disc> blurays;
    for (const auto& item : SplitList(list))
    {
        const auto bar = item.find(L'|');
        const auto id = item.substr(0, bar);
        if (DisplayProfiles::ValidId(id))
            blurays.push_back({id, bar == std::wstring::npos ? L"Blu-ray" : item.substr(bar + 1)});
    }
    return blurays;
}

// A profile file of earlier versions; throws on malformed files. A profile without folders is
// valid (just created in the menu) and matches nothing.
inline Profile Parse(const std::wstring& name, const std::string& text)
{
    auto entries = SettingsIni::ReadEntries(text, 256 * 1024);
    Profile profile;
    profile.name = name;
    profile.folders = ReadList(entries, "folders");
    profile.monitors = ReadList(entries, "monitors");
    for (auto& [key, value] : entries)
        if (key.first != "Profile")
            profile.overrides.emplace(key, value);
    return profile;
}

inline SettingsStore::Value Text(const std::wstring& text)
{
    const auto bytes = reinterpret_cast<const BYTE*>(text.c_str());
    return {REG_SZ, std::vector<BYTE>(bytes, bytes + (text.size() + 1) * sizeof(wchar_t))};
}

inline SettingsStore::Value Number(DWORD value)
{
    const auto bytes = reinterpret_cast<const BYTE*>(&value);
    return {REG_DWORD, std::vector<BYTE>(bytes, bytes + sizeof(value))};
}

// Writes the profile as it is, replacing what was stored under its name.
inline bool Store(const Profile& profile)
{
    SettingsStore::Node node;
    node.values[L"Folders"] = Text(JoinList(profile.folders));
    node.values[L"Monitors"] = Text(JoinList(profile.monitors));
    if (!profile.files.empty())
        node.values[L"Files"] = Text(JoinList(profile.files));
    if (!profile.blurays.empty())
        node.values[L"Blurays"] = Text(JoinBlurays(profile.blurays));
    if (const auto lines = JoinRange(profile.minLines, profile.maxLines); !lines.empty())
        node.values[L"Resolution"] = Text(lines);
    if (const auto fps = JoinRange(profile.minFps, profile.maxFps); !fps.empty())
        node.values[L"FrameRate"] = Text(fps);
    if (!profile.ranges.empty())
        node.values[L"Ranges"] = Text(JoinList(profile.ranges));
    if (profile.shortcut)
        node.values[L"Shortcut"] = Number(profile.shortcut);
    if (!profile.overrides.empty())
    {
        const auto text = SettingsIni::JoinEntries(profile.overrides);
        node.values[L"Overrides"] = {REG_BINARY, std::vector<BYTE>(text.begin(), text.end())};
    }
    return SettingsStore::ReplaceSubtree(KeyPath() + L"\\" + profile.name, node) == ERROR_SUCCESS;
}

// Profile files of earlier versions are taken over once, then removed.
inline void MoveOldFiles()
{
    // Custom quality files of earlier versions too: the profiles are read on
    // every start of the menu and of playback.
    MoveOldCustomQuality();
    static std::once_flag once;
    std::call_once(once,
                   []
                   {
                       const auto directory = OldDirectory();
                       std::error_code error;
                       if (directory.empty() || !std::filesystem::is_directory(directory, error))
                           return;
                       std::vector<std::filesystem::path> moved;
                       for (const auto& entry : std::filesystem::directory_iterator(directory, error))
                       {
                           std::error_code itemError;
                           if (!entry.is_regular_file(itemError) || _wcsicmp(entry.path().extension().c_str(), L".ini"))
                               continue;
                           try
                           {
                               std::ifstream file(entry.path(), std::ios::binary);
                               const std::string text((std::istreambuf_iterator<char>(file)),
                                                      std::istreambuf_iterator<char>());
                               const auto name = entry.path().stem().wstring();
                               if (!SettingsStore::Exists(KeyPath() + L"\\" + name) && !Store(Parse(name, text)))
                                   continue;
                           }
                           catch (const std::exception&)
                           {
                               continue; // a broken file stays where it is
                           }
                           moved.push_back(entry.path());
                       }
                       if (!SettingsStore::Flush())
                           return;
                       for (const auto& path : moved)
                           std::filesystem::remove(path, error);
                       std::filesystem::remove(directory, error); // only when empty
                   });
}

inline std::vector<Profile> Load()
{
    MoveOldFiles();
    std::vector<Profile> profiles;
    SettingsStore::Key root;
    if (SettingsStore::Open(KeyPath(), root) != ERROR_SUCCESS)
        return profiles;
    for (const auto& name : root.SubKeys())
    {
        Profile profile;
        profile.name = name;
        for (const auto& [value, data] : SettingsStore::At(KeyPath() + L"\\" + name).Values())
        {
            std::wstring text;
            if (!_wcsicmp(value.c_str(), L"Overrides") && data.type == REG_BINARY)
                profile.overrides = SettingsIni::SplitEntries(std::string(data.data.begin(), data.data.end()));
            else if (!_wcsicmp(value.c_str(), L"Folders") && SettingsStore::PlainString(data, text))
                profile.folders = SplitList(text);
            else if (!_wcsicmp(value.c_str(), L"Files") && SettingsStore::PlainString(data, text))
                profile.files = SplitList(text);
            else if (!_wcsicmp(value.c_str(), L"Blurays") && SettingsStore::PlainString(data, text))
                profile.blurays = SplitBlurays(text);
            else if (!_wcsicmp(value.c_str(), L"Monitors") && SettingsStore::PlainString(data, text))
                profile.monitors = SplitList(text);
            else if (!_wcsicmp(value.c_str(), L"Resolution") && SettingsStore::PlainString(data, text))
                SplitRange(text, profile.minLines, profile.maxLines);
            else if (!_wcsicmp(value.c_str(), L"FrameRate") && SettingsStore::PlainString(data, text))
                SplitRange(text, profile.minFps, profile.maxFps);
            else if (!_wcsicmp(value.c_str(), L"Shortcut") && data.type == REG_DWORD &&
                     data.data.size() == sizeof(DWORD))
                memcpy(&profile.shortcut, data.data.data(), sizeof(DWORD));
            else if (!_wcsicmp(value.c_str(), L"Ranges") && SettingsStore::PlainString(data, text))
                for (const auto& range : SplitList(text))
                    for (const auto* known : RangeNames)
                        if (!_wcsicmp(range.c_str(), known))
                            profile.ranges.push_back(known);
        }
        profiles.push_back(std::move(profile));
    }
    std::sort(profiles.begin(),
              profiles.end(),
              [](const auto& a, const auto& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
    return profiles;
}

inline const Profile* Find(const std::vector<Profile>& profiles, const std::wstring& name)
{
    for (const auto& profile : profiles)
        if (!_wcsicmp(profile.name.c_str(), name.c_str()))
            return &profile;
    return nullptr;
}

inline DWORD StoredShortcut(const std::wstring& name)
{
    DWORD value = 0, size = sizeof(value), type = 0;
    return SettingsStore::At(KeyPath() + L"\\" + name).Query(L"Shortcut", &type, &value, &size) == ERROR_SUCCESS &&
                   type == REG_DWORD && size == sizeof(value)
               ? value
               : 0;
}

// Saves folders, displays, conditions and settings; the shortcut stays as
// stored, since a copy loaded earlier may not know a key set since then.
inline bool Save(const Profile& profile)
{
    MoveOldFiles();
    auto saved = profile;
    saved.shortcut = StoredShortcut(profile.name);
    return Store(saved);
}

// Gives a profile its keys (0 removes them); false when it does not exist.
inline bool SetShortcut(const std::wstring& name, DWORD combo)
{
    const auto profiles = Load();
    const auto found = std::find_if(
        profiles.begin(), profiles.end(), [&](const Profile& p) { return !_wcsicmp(p.name.c_str(), name.c_str()); });
    if (found == profiles.end())
        return false;
    auto changed = *found;
    changed.shortcut = combo;
    return Store(changed);
}

inline bool Remove(const std::wstring& name)
{
    MoveOldFiles();
    return SettingsStore::DeleteTree(KeyPath() + L"\\" + name) == ERROR_SUCCESS;
}

// Saves a profile under a new name: folders and displays as given, settings
// from the store, since other pages may have changed them. The loaded list
// must outlive the copy (issue #73: MPC-BE crashed).
inline bool Rename(Profile& profile, const std::wstring& to)
{
    auto renamed = profile;
    const auto stored = Load();
    if (const auto* current = Find(stored, profile.name))
    {
        renamed.overrides = current->overrides;
        renamed.shortcut = current->shortcut;
    }
    renamed.name = to;
    {
        SettingsStore::Batch batch;
        // Only the case changes: saving under the new name replaces it.
        if (_wcsicmp(profile.name.c_str(), to.c_str()) && !Remove(profile.name))
            return false;
        if (!Store(renamed))
            return false;
    }
    profile = renamed;
    return true;
}

inline bool AllowsDisplay(const Profile& profile, const std::wstring& display)
{
    if (profile.monitors.empty())
        return true;
    for (const auto& id : profile.monitors)
        if (id == display)
            return true;
    return false;
}

// The profile for the file and video, or nullptr: of those whose conditions
// all hold, the one with the closest folder, then with more conditions, then
// one that lists the range shown over one that matched another range of the
// file, then the first. Profiles the display does not allow are left out.
inline const Profile* Match(const std::vector<Profile>& profiles,
                            const std::wstring& file,
                            const std::wstring& display = {},
                            const Video& video = {})
{
    std::wstring path;
    if (!file.empty())
    {
        path = FolderKey(file);
        path.pop_back(); // a file, not a folder
    }
    const Profile* best = nullptr;
    size_t bestLength = 0;
    int bestCount = -1;
    bool bestShown = false;
    for (const auto& profile : profiles)
    {
        size_t length = 0;
        for (const auto& entry : profile.folders)
            if (const auto folder = FolderKey(entry);
                folder.size() > length && path.size() > folder.size() && !path.compare(0, folder.size(), folder))
                length = folder.size();
        if ((!profile.folders.empty() && !length) || (profile.folders.empty() && !HasVideoConditions(profile)) ||
            !MatchesVideo(profile, video) || !AllowsDisplay(profile, display))
            continue;
        const int count =
            !!(profile.minLines || profile.maxLines) + !!(profile.minFps || profile.maxFps) + !profile.ranges.empty();
        const bool shown = MatchesShownRange(profile, video);
        if (length > bestLength || (length == bestLength && count > bestCount) ||
            (length == bestLength && count == bestCount && shown && !bestShown))
        {
            best = &profile;
            bestLength = length;
            bestCount = count;
            bestShown = shown;
        }
    }
    return best;
}

// The profile that already holds this folder, if any (a folder belongs to one).
inline const Profile* FolderOwner(const std::vector<Profile>& profiles, const std::wstring& folder)
{
    const auto key = FolderKey(folder);
    for (const auto& profile : profiles)
        for (const auto& entry : profile.folders)
            if (FolderKey(entry) == key)
                return &profile;
    return nullptr;
}

// The name of a file without its folder; empty for a folder or nothing.
inline std::wstring FileName(const std::wstring& path)
{
    const auto slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

// The profile a file was added to, if any (it belongs to one), found by its
// name. Like a Blu-ray it wins over folders and video conditions.
inline const Profile* FileOwner(const std::vector<Profile>& profiles, const std::wstring& file)
{
    const auto name = FileName(file);
    if (!name.empty())
        for (const auto& profile : profiles)
            for (const auto& entry : profile.files)
                if (!_wcsicmp(entry.c_str(), name.c_str()))
                    return &profile;
    return nullptr;
}

// The profile a Blu-ray was added to, if any (it belongs to one). It wins over
// folders and video conditions; only the display can rule it out.
inline const Profile* BlurayOwner(const std::vector<Profile>& profiles, const std::wstring& id)
{
    if (!id.empty())
        for (const auto& profile : profiles)
            for (const auto& bluray : profile.blurays)
                if (bluray.id == id)
                    return &profile;
    return nullptr;
}

// Every profile as stored, so a cancelled menu can put them back as they were.
inline SettingsStore::Node Capture()
{
    MoveOldFiles();
    return SettingsStore::Subtree(KeyPath());
}

// Puts the profiles back as captured. Keys apply at once, outside OK/Cancel:
// a profile that is still there keeps the keys it has now.
inline void Restore(const SettingsStore::Node& profiles)
{
    auto restored = profiles;
    for (auto& [name, node] : restored.keys)
    {
        node.values.erase(L"Shortcut");
        if (const DWORD keys = StoredShortcut(name))
            node.values[L"Shortcut"] = Number(keys);
    }
    SettingsStore::ReplaceSubtree(KeyPath(), restored);
}

// The profile for the playing file: the one the menu previews (a profile
// name or DefaultName), else the automatic one.
inline const Profile*
Resolve(const std::vector<Profile>& profiles, const std::wstring& preview, const Profile* automatic)
{
    if (preview.empty())
        return automatic;
    return _wcsicmp(preview.c_str(), DefaultName) ? Find(profiles, preview) : nullptr;
}

// Shared by the renderer and its menu in the player's process: the playing
// file and the profile its folder gives it, and the profile the open menu
// shows instead. Only the renderer playing that file previews it.
struct SharedState
{
    std::mutex lock;
    std::wstring file, automatic, preview, previewFile;
    BlurayDisc::Disc bluray; // the one playing, for the menu to add
    bool previewing = false;
};

inline SharedState& Shared()
{
    static SharedState state;
    return state;
}

inline void PublishPlaying(const std::wstring& file, const std::wstring& automatic, const BlurayDisc::Disc& bluray = {})
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    state.file = file;
    state.automatic = automatic;
    state.bluray = bluray;
}

// The playing file, empty when nothing plays, its path is unknown or it is a
// Blu-ray (its playlists have the same names on every disc).
inline std::wstring PlayingFile()
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    return state.bluray.id.empty() ? state.file : std::wstring();
}

inline BlurayDisc::Disc PlayingBluray()
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    return state.bluray;
}

// The video closed; another renderer may already play the next one.
inline void ForgetBluray(const std::wstring& id)
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    if (state.bluray.id == id)
        state.bluray = {};
}

// The profile the playing video gets by its folder; empty for Main.
inline std::wstring PlayingProfile()
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    return state.automatic;
}

inline void StartPreview(const std::wstring& name)
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    state.preview = name;
    state.previewFile = state.file;
    state.previewing = true;
}

inline void StopPreview()
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    state.previewing = false;
}

// The profile the menu previews for this file, empty when it previews none.
inline std::wstring Preview(const std::wstring& file)
{
    auto& state = Shared();
    std::lock_guard guard(state.lock);
    return state.previewing && !_wcsicmp(state.previewFile.c_str(), file.c_str()) ? state.preview : std::wstring();
}

// The normal settings with the profile's values on top. A profile that would
// produce invalid settings is ignored.
// Profiles saved with shaders\Custom\SSimDownscaler_AR.glsl, now the AR switch
// of SSimDownscaler: its on/off, THR and DEBUG go to SSimDownscaler, with AR on.
inline SettingsIni::Entries FoldOldSsimAntiring(SettingsIni::Entries overrides)
{
    const std::string from = "CustomShader." + CustomShaders::Utf8(CustomShaders::OldSsimAntiringFile),
                      to = std::string("Shader.") + BuiltinShaderCatalog[SsimDownscalerId].file;
    const auto enabled = overrides.find({from, "enabled"});
    if (enabled == overrides.end() || overrides.count({to, "enabled"}))
        return overrides;
    overrides[{to, "enabled"}] = enabled->second;
    uint32_t bits = 0, moved = 4;
    overrides[{to, "parameter2"}] = "1.0";
    if (const auto found = overrides.find({from, "overrides"}); found != overrides.end())
        SettingsIni::Decode(found->second, bits);
    // The old file's parameters: ANTIRING, THR, DEBUG.
    for (int p = 1; p <= 2; ++p)
        if (const auto value = overrides.find({from, "parameter" + std::to_string(p)});
            bits & (1u << p) && value != overrides.end())
        {
            overrides[{to, "parameter" + std::to_string(p - 1)}] = value->second;
            moved |= 1u << (p - 1);
        }
    overrides[{to, "overrides"}] = std::to_string(moved);
    return overrides;
}

inline PlaceboSettings Apply(const PlaceboSettings& base, const Profile& profile)
{
    if (profile.overrides.empty())
        return base;
    PlaceboSettings result = base;
    SettingsIni::Entries overrides;
    try
    {
        overrides = FoldOldSsimAntiring(profile.overrides);
        SettingsIni::Visit(result,
                           [&](const std::string& section, const std::string& key, auto& value)
                           {
                               const auto found = overrides.find({section, key});
                               if (found != overrides.end())
                                   SettingsIni::Decode(found->second, value);
                           });
    }
    catch (const std::exception&)
    {
        return base;
    }
    return SUCCEEDED(ValidateSettings(result)) ? result : base;
}

inline SettingsIni::Entries Snapshot(PlaceboSettings settings)
{
    SettingsIni::Entries out;
    SettingsIni::Visit(settings,
                       [&](const std::string& section, const std::string& key, auto& value)
                       { out[{section, key}] = SettingsIni::Encode(value); });
    return out;
}

// What a profile stores: every setting that differs from the normal ones.
inline SettingsIni::Entries Differences(const PlaceboSettings& base, const PlaceboSettings& edited)
{
    const auto before = Snapshot(base);
    SettingsIni::Entries out;
    for (const auto& [key, value] : Snapshot(edited))
        if (const auto found = before.find(key); found == before.end() || found->second != value)
            out.emplace(key, value);
    return out;
}

// What a new profile stores: the built-in value of every setting in which
// Main differs from it, so it starts as after a fresh install.
inline SettingsIni::Entries Neutral(const PlaceboSettings& main)
{
    PlaceboSettings fresh;
    wcscpy_s(fresh.displayProfile, main.displayProfile);
    return Differences(main, fresh);
}

} // namespace ContentProfiles
