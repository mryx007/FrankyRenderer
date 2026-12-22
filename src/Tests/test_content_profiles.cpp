#include "Settings/ContentProfiles.h"
#include "Settings/FolderLut.h"
#include <cstdio>
#include <fstream>

static void Require(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

int wmain()
{
    try
    {
        using namespace ContentProfiles;
        const std::wstring tv(64, L'a'), monitor(64, L'b');
        const auto anime = Parse(L"Anime",
                                 "[Profile]\r\nfolders=\"D:\\Anime; E:/Serien/Anime/\"\r\n"
                                 "[Renderer]\r\nsmoothMotion=1\r\nsharpenStrength=0.25\r\nhdrMode=1\r\n");
        Require(anime.folders.size() == 2, "Folders were not split");
        Require(anime.monitors.empty(), "A profile without displays applies on all of them");
        Require(anime.overrides.size() == 3, "Profile settings were dropped");

        const auto fourK = Parse(L"Anime 4K",
                                 "[Profile]\r\nfolders=\"d:\\anime\\4k\"\r\nmonitors=\"" + std::string(64, 'a') +
                                     "\"\r\n[Renderer]\r\nsmoothMotion=0\r\n");
        Require(fourK.monitors.size() == 1 && fourK.monitors[0] == tv, "Displays were not read");
        const std::vector<Profile> profiles{anime, fourK};
        auto match = [&](const wchar_t* file, const std::wstring& display = {})
        {
            const auto* found = Match(profiles, file, display.empty() ? tv : display);
            return found ? found->name : std::wstring();
        };
        Require(match(L"D:\\Anime\\Frieren\\01.mkv") == L"Anime", "Subfolder did not match");
        Require(match(L"d:\\ANIME\\x.mkv") == L"Anime", "Case changed the match");
        Require(match(L"D:\\Anime\\4K\\Frieren\\01.mkv") == L"Anime 4K", "Closest folder did not win");
        Require(match(L"E:\\Serien\\Anime\\x.mkv") == L"Anime", "Second folder or slashes did not match");
        Require(match(L"D:\\Anime2\\x.mkv").empty(), "Folder prefix matched a sibling folder");
        Require(match(L"D:\\Filme\\x.mkv").empty(), "Unrelated folder matched");
        Require(match(L"").empty(), "Stream without file matched");
        // A display the closest profile does not allow gets the next matching one.
        Require(match(L"D:\\Anime\\4K\\x.mkv", monitor) == L"Anime", "Profile applied on a display it does not allow");
        Require(FolderOwner(profiles, L"d:/anime/") == &profiles[0], "Folder owner was not found");
        Require(!FolderOwner(profiles, L"D:\\Filme"), "Free folder had an owner");

        // A profile the menu previews wins over the automatic one; Default means none.
        Require(Resolve(profiles, L"Anime 4K", nullptr) == &profiles[1], "Chosen profile was not used");
        Require(!Resolve(profiles, DefaultName, &profiles[0]), "Default still used a profile");
        Require(Resolve(profiles, L"", &profiles[0]) == &profiles[0], "Automatic profile was not used");

        // A Blu-ray ISO is known by its content: same id under another path,
        // another id once a stream or playlist differs.
        {
            wchar_t temp[MAX_PATH] = {};
            GetTempPathW(MAX_PATH, temp);
            const auto base = std::wstring(temp) + L"FrankyBlurayTest" + std::to_wstring(GetCurrentProcessId());
            const auto make = [&](const wchar_t* name, const char* stream, const char* index = "INDX0200")
            {
                const auto bdmv = base + L"\\" + name + L"\\BDMV\\";
                std::filesystem::create_directories(bdmv + L"PLAYLIST");
                std::filesystem::create_directories(bdmv + L"STREAM");
                std::ofstream(bdmv + L"index.bdmv", std::ios::binary) << index;
                std::ofstream(bdmv + L"MovieObject.bdmv", std::ios::binary) << "MOBJ0200";
                std::ofstream(bdmv + L"PLAYLIST\\00001.mpls", std::ios::binary) << "MPLS0200";
                std::ofstream(bdmv + L"STREAM\\00001.m2ts", std::ios::binary) << stream;
                return bdmv + L"PLAYLIST\\00001.mpls";
            };
            const auto film = make(L"FILM; 1", "stream");
            const auto first = BlurayDisc::Identify(film);
            Require(DisplayProfiles::ValidId(first.id) && first.name == L"FILM  1", "Blu-ray was not recognised");
            const auto folder = base + L"\\FILM; 1\\bdmv/";
            Require(BlurayDisc::Identify(folder + L"STREAM/00001.m2ts").id == first.id, "A stream gave another id");
            const auto copy = BlurayDisc::Identify(make(L"Copy", "stream"));
            Require(copy.id == first.id && copy.name == L"Copy", "A copy was not recognised");
            const auto second = BlurayDisc::Identify(make(L"Volume 2", "stream of volume 2"));
            Require(!second.id.empty() && second.id != first.id, "Two discs of a series were the same");
            Require(BlurayDisc::Identify(make(L"Other", "stream", "INDX0300")).id != first.id, "Index was ignored");
            Require(BlurayDisc::Identify(L"").id.empty() && BlurayDisc::Identify(L"D:\\Filme\\x.mkv").id.empty() &&
                        BlurayDisc::Identify(base + L"\\None\\BDMV\\PLAYLIST\\1.mpls").id.empty(),
                    "Something else was taken for a Blu-ray");
            std::filesystem::remove(base + L"\\Other\\BDMV\\MovieObject.bdmv");
            Require(BlurayDisc::Identify(base + L"\\Other\\BDMV\\PLAYLIST\\00001.mpls").id.empty(),
                    "An incomplete Blu-ray was recognised");
            std::filesystem::remove_all(base);

            Profile cinema{L"Cinema"};
            cinema.blurays = {first, second};
            const std::vector<Profile> list{anime, cinema};
            Require(BlurayOwner(list, second.id) == &list[1], "Blu-ray owner was not found");
            Require(!BlurayOwner(list, L"") && !BlurayOwner(list, tv), "Unknown Blu-ray had an owner");
            Require(!Match(list, L"D:\\Filme\\x.mkv", tv, {1080, 24, {L"SDR"}}), "Other videos used the ISO's profile");
            const auto back = SplitBlurays(JoinBlurays(cinema.blurays));
            Require(back.size() == 2 && back[0].id == first.id && back[0].name == first.name &&
                        back[1].name == L"Volume 2",
                    "Blu-ray list changed");
            Require(SplitBlurays(L"broken|X;|;" + tv).size() == 1, "A broken entry was kept");
            PublishPlaying(film, L"", first);
            ForgetBluray(second.id);
            Require(PlayingBluray().id == first.id, "Another video's end cleared the playing Blu-ray");
            ForgetBluray(first.id);
            Require(PlayingBluray().id.empty(), "The closed Blu-ray still played");
        }

        // A file added to a profile is found by its name wherever it is, and
        // wins over folders; a Blu-ray playlist never counts as such a file.
        {
            Profile raised{L"Raised blacks"};
            raised.files = {L"Film (2020).mkv"};
            const std::vector<Profile> list{anime, raised};
            Require(FileOwner(list, L"D:\\Anime\\FILM (2020).MKV") == &list[1] &&
                        FileOwner(list, L"E:/Neu/Film (2020).mkv") == &list[1],
                    "File owner was not found by its name");
            Require(!FileOwner(list, L"D:\\Anime\\Film (2021).mkv") && !FileOwner(list, L"") &&
                        !FileOwner(list, L"D:\\Anime\\"),
                    "Another file had an owner");
            Require(!Match(list, L"E:\\Neu\\Film (2020).mkv"), "A listed file alone made a match by folder");
            Require(FileName(L"D:\\a\\b.mkv") == L"b.mkv" && FileName(L"b.mkv") == L"b.mkv", "File name is wrong");
            PublishPlaying(L"D:\\Anime\\x.mkv", L"");
            Require(PlayingFile() == L"D:\\Anime\\x.mkv", "The playing file was not known");
            PublishPlaying(L"D:\\Disc\\BDMV\\PLAYLIST\\00001.mpls", L"", {std::wstring(64, L'b'), L"Disc"});
            Require(PlayingFile().empty(), "A Blu-ray playlist counted as a file");
            PublishPlaying(L"", L"");
        }

        // Video conditions: resolution class, rounded frame rate, dynamic range.
        Require(LineClass(1920, 800) == 1080 && LineClass(1440, 1080) == 1080 && LineClass(4096, 2160) == 2160 &&
                    LineClass(720, 576) == 576 && LineClass(854, 480) == 480 && LineClass(0, 0) == 0,
                "Resolution class is wrong");
        Require(FrameRateClass(417083) == 24 && FrameRateClass(166833) == 60 && FrameRateClass(0) == 0,
                "Frame rate class is wrong");
        {
            Profile hdr{L"HDR"}, uhd{L"UHD"}, lowFps{L"Low"}, animeHdr{L"Anime HDR"}, plain{L"Plain"};
            hdr.ranges = {L"HDR10", L"HDR10+", L"DV"};
            uhd.minLines = 2160;
            uhd.ranges = {L"HDR10"};
            lowFps.maxFps = 30;
            lowFps.maxLines = 1080;
            lowFps.ranges = {L"SDR"};
            animeHdr.folders = {L"D:\\Anime"};
            animeHdr.ranges = {L"HDR10"};
            plain.monitors = {tv};
            const std::vector<Profile> list{animeHdr, hdr, lowFps, plain, uhd};
            const auto pick = [&](const wchar_t* file, Video video)
            {
                const auto* found = Match(list, file, tv, video);
                return found ? found->name : std::wstring();
            };
            Require(pick(L"D:\\Filme\\x.mkv", {1080, 24, {L"HDR10+"}}) == L"HDR", "Dynamic range did not match");
            Require(pick(L"D:\\Filme\\x.mkv", {2160, 24, {L"HDR10"}}) == L"UHD", "More conditions did not win");
            Require(pick(L"D:\\Anime\\x.mkv", {2160, 24, {L"HDR10"}}) == L"Anime HDR", "Folder did not win");
            Require(pick(L"D:\\Anime\\x.mkv", {1080, 24, {L"SDR"}}) == L"Low", "Folder profile ignored its range");
            Require(pick(L"", {720, 30, {L"SDR"}}) == L"Low", "Stream without file was left out");
            Require(pick(L"D:\\Filme\\x.mkv", {1080, 60, {L"SDR"}}).empty(), "Frame rate limit was ignored");
            Require(pick(L"D:\\Filme\\x.mkv", {}).empty(), "Unknown video matched a condition");
            Require(SeparatesHdr10Plus({uhd}) && !SeparatesHdr10Plus({hdr}), "HDR10+ need was wrong");
            // Dolby Vision on an HDR10+ base layer counts as both; the range shown wins a tie.
            Profile plus{L"Plus"}, dolby{L"Dolby"};
            plus.ranges = {L"HDR10+"};
            dolby.ranges = {L"DV"};
            const Video layered{2160, 24, {L"DV", L"HDR10+"}};
            Require(Match({plus}, L"", tv, layered) == nullptr ? false : true, "HDR10+ base layer was ignored");
            const std::vector<Profile> both{plus, dolby};
            Require(Match(both, L"", tv, layered) == &both[1], "The range shown did not win");
            const Video baseShown{2160, 24, {L"HDR10+", L"DV"}};
            Require(Match(both, L"", tv, baseShown) == &both[0], "The base layer shown did not win");
        }

        // The menu previews only on the video that was playing when it chose.
        PublishPlaying(L"D:\\Anime\\x.mkv", L"Anime");
        Require(PlayingProfile() == L"Anime", "Playing profile was not published");
        StartPreview(L"Anime 4K");
        Require(Preview(L"d:\\anime\\X.mkv") == L"Anime 4K", "Preview did not reach the playing video");
        Require(Preview(L"D:\\Filme\\y.mkv").empty(), "Preview reached another video");
        StopPreview();
        Require(Preview(L"D:\\Anime\\x.mkv").empty(), "Preview outlived the menu");

        PlaceboSettings base;
        base.smoothMotion = FALSE;
        base.sharpenStrength = .5f;
        base.hdrMode = 2;
        base.saturation = 1.25f;
        const auto applied = Apply(base, anime);
        Require(applied.smoothMotion == TRUE && applied.sharpenStrength == .25f && applied.hdrMode == 1,
                "Overrides were not applied");
        Require(applied.saturation == 1.25f, "Other settings changed");

        // A profile stores only what differs from Default.
        auto edited = applied;
        edited.saturation = 1.5f;
        const auto differences = Differences(base, edited);
        Require(differences.size() == 4 && differences.at({"Renderer", "saturation"}) == "1.5",
                "Differences were not found");

        // Profiles saved with SSimDownscaler_AR.glsl from shaders\Custom switch on SSimDownscaler.
        const auto oldSsim = Parse(L"OldSsim",
                                   "[CustomShader.SSimDownscaler_AR.glsl]\r\nenabled=1\r\noverrides=2\r\n"
                                   "parameter1=0.25\r\n");
        const auto folded = Apply(base, oldSsim).userShaders.shaders[SsimDownscalerId];
        Require(folded.enabled == 1 && folded.overrides == 5 && folded.values[0] == .25f && folded.values[2] == 1,
                "Old SSimDownscaler_AR profile did not switch on SSimDownscaler");

        const auto broken = Parse(L"Broken", "[Profile]\r\nfolders=\"D:\\X\"\r\n[Renderer]\r\nsharpenStrength=9\r\n");
        Require(Apply(base, broken).sharpenStrength == .5f, "Out-of-range profile was applied");

        const auto empty = Parse(L"New", "[Renderer]\r\nsmoothMotion=1\r\n");
        Require(empty.folders.empty() && !Match({empty}, L"D:\\Anime\\x.mkv"), "Profile without folders matched");

        // Save and load keep folder spelling, displays, overrides and the name,
        // in the settings file. Its own registry key and file, never the user's.
        wchar_t temp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, temp);
        const auto id = std::to_wstring(GetCurrentProcessId());
        const auto root = L"Software\\FrankyProfilesTest" + id;
        const auto folder = std::wstring(temp) + L"FrankyProfilesTest" + id;
        SetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_ROOT", root.c_str());
        SetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_INI", (folder + L"\\Settings.ini").c_str());
        // A profile file of an earlier version is taken over and removed.
        std::filesystem::create_directories(folder + L"\\Profiles");
        std::ofstream(folder + L"\\Profiles\\Old.ini", std::ios::binary)
            << "[Profile]\r\nfolders=\"F:\\Old\"\r\nmonitors=\"\"\r\n[Renderer]\r\nsmoothMotion=1\r\n";
        Require(Save(fourK) && Save(anime), "Profile was not saved");
        auto loaded = Load();
        Require(loaded.size() == 3 && loaded[0].name == L"Anime" && loaded[1].name == L"Anime 4K" &&
                    loaded[2].name == L"Old",
                "Saved profiles were not loaded in order");
        Require(loaded[0].folders == anime.folders && loaded[1].monitors == fourK.monitors, "Lists changed");
        {
            Profile video{L"Video"};
            video.minLines = 2160;
            video.maxFps = 30;
            video.ranges = {L"HDR10+", L"DV"};
            video.blurays = {{tv, L"FILM"}};
            video.files = {L"Film (2020).mkv", L"Other.mp4"};
            Require(Save(video), "Video profile was not saved");
            const auto back = Load();
            const auto* found = Find(back, L"Video");
            Require(found && found->minLines == 2160 && !found->maxLines && !found->minFps && found->maxFps == 30 &&
                        found->ranges == video.ranges && found->blurays.size() == 1 && found->blurays[0].id == tv &&
                        found->blurays[0].name == L"FILM" && found->files == video.files,
                    "Video conditions were not kept");
            Require(Remove(L"Video"), "Video profile was not removed");
        }
        Require(loaded[0].overrides == anime.overrides, "Overrides changed");
        Require(loaded[0].folders[0] == L"D:\\Anime", "Folder was not kept as written");
        Require(loaded[2].folders == std::vector<std::wstring>{L"F:\\Old"} && loaded[2].overrides.size() == 1 &&
                    !std::filesystem::exists(folder + L"\\Profiles"),
                "An earlier profile file was not taken over");
        SettingsStore::Flush();
        std::ifstream file(folder + L"\\Settings.ini", std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        file.close();
        Require(text.find("[Settings\\Profiles\\Anime]") != text.npos &&
                    text.find("Renderer.smoothMotion=1") != text.npos &&
                    text.find("Folders=\"D:\\\\Anime;") != text.npos,
                "Profiles are not readable in the settings file");
        // A cancelled menu puts the profiles back as they were.
        const auto opening = Capture();
        Require(Remove(L"Old") && Load().size() == 2, "Profile was not removed");
        Restore(opening);
        Require(Load().size() == 3 && Find(Load(), L"Old"), "Profiles were not put back");
        Restore({});
        Require(Load().empty(), "Profiles were not cleared");
        // Rename keeps the stored settings and the page's folders (issue #73).
        Require(Save(anime), "Profile for renaming was not saved");
        auto onPage = anime;
        onPage.overrides.clear();
        onPage.folders = {L"G:\\Neu"};
        Require(Rename(onPage, L"Zeichentrick") && onPage.name == L"Zeichentrick", "Profile was not renamed");
        loaded = Load();
        Require(loaded.size() == 1 && loaded[0].name == L"Zeichentrick", "Old name was kept");
        Require(loaded[0].overrides == anime.overrides && onPage.overrides == anime.overrides,
                "Renaming lost the profile's settings");
        Require(loaded[0].folders == onPage.folders, "Renaming lost the page's folders");
        Require(Rename(onPage, L"ZEICHENTRICK") && Load().size() == 1 && Load()[0].name == L"ZEICHENTRICK",
                "Changing only the case failed");
        Restore({});
        SetEnvironmentVariableW(L"PLACEBO_RENDERER_TEST_INI", nullptr);
        RegDeleteTreeW(HKEY_CURRENT_USER, root.c_str());
        std::filesystem::remove_all(folder);
        puts(
            "PASS content profiles: folders, closest folder wins, sibling prefix, case, displays, folder owner, "
            "files, Blu-ray ISOs, video conditions, menu preview, differences, reset to Default, invalid profile ignored, empty profile, save and load in "
            "Settings.ini, earlier files taken over, put back after Cancel, rename");

        // LUT from Video Folder: the video's name wins, else the only .cube file.
        {
            const auto folder = std::wstring(temp) + L"FrankyFolderLutTest" + id;
            std::filesystem::create_directories(folder);
            const auto touch = [&](const wchar_t* name) { std::ofstream(folder + L"\\" + name) << "LUT_3D_SIZE 2\n"; };
            const auto video = folder + L"\\Film.mkv";
            touch(L"Film.mkv");
            Require(FolderLut::Find(L"").result == FolderLut::Result::NoPath, "A stream had a folder");
            Require(FolderLut::Find(video).result == FolderLut::Result::None, "A folder without LUT found one");
            touch(L"Kino.CUBE");
            auto found = FolderLut::Find(video);
            Require(found.result == FolderLut::Result::Only && found.path == folder + L"\\Kino.CUBE",
                    "The folder's only LUT was not used");
            touch(L"Other.cube");
            Require(FolderLut::Find(video).result == FolderLut::Result::Several && FolderLut::Find(video).path.empty(),
                    "One of several LUTs was chosen at random");
            touch(L"Film.cube");
            found = FolderLut::Find(video);
            Require(found.result == FolderLut::Result::Named && found.path == folder + L"\\Film.cube",
                    "The LUT named like the video did not win");
            Require(FolderLut::Find(folder + L"\\Missing\\x.mkv").result == FolderLut::Result::None,
                    "A missing folder failed");
            std::filesystem::remove_all(folder);
            // The switch is a setting a profile can change.
            const auto profile = Parse(L"Grading", "[Profile]\r\nfolders=\r\n[Renderer]\r\nlutFromFolder=1\r\n");
            Require(Apply(PlaceboSettings{}, profile).lutFromFolder == TRUE, "A profile could not switch it on");
            PlaceboSettings invalid;
            invalid.lutFromFolder = 2;
            Require(FAILED(ValidateSettings(invalid)), "An invalid switch value was accepted");
            puts("PASS LUT from Video Folder: named LUT wins, only LUT, several choose none, no LUT, no path, "
                 "missing folder, profile override, validation");
        }
        {
            // A new profile starts with all built-in settings, as after a fresh install.
            PlaceboSettings main;
            main.brightness = .5f;
            main.smoothMotion = !PlaceboSettings{}.smoothMotion;
            main.outputLevels = PlaceboSettings{}.outputLevels ? 0 : 1;
            main.hdrNits = 1000;
            Profile fresh;
            fresh.overrides = Neutral(main);
            const auto shown = Apply(main, fresh);
            Require(shown.brightness == PlaceboSettings{}.brightness &&
                        shown.smoothMotion == PlaceboSettings{}.smoothMotion,
                    "A new profile did not start with built-in video settings");
            Require(shown.outputLevels == PlaceboSettings{}.outputLevels && shown.hdrNits == PlaceboSettings{}.hdrNits,
                    "A new profile took display settings from Main");
            main.brightness = 0;
            Require(Apply(main, fresh).brightness == PlaceboSettings{}.brightness,
                    "Resetting Main changed the new profile");
            Require(Neutral(PlaceboSettings{}).empty(), "Built-in settings need no profile values");
            puts("PASS new profile: all built-in settings, independent of Main's changes");
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        printf("FAIL %s\n", error.what());
        return 1;
    }
}
