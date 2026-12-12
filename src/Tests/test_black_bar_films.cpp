// Runs the black bar detection over real film frames put into random formats, so
// the true picture area is always known. Not part of CI: it needs recordings.
//   test_black_bar_films RUNS SEED FILE...    random sessions, prints a summary
//   test_black_bar_films one SEED FILE...     one session with every event
// A recording holds the brightest RGB channel as 1024x576 bytes at 5 fps.
#define NOMINMAX
#include "Renderer/BlackBarDetector.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

constexpr int FilmW = 1024, FilmH = 576;
constexpr double Frame = .2;

struct Film
{
    std::string name;
    const uint8_t* data = nullptr;
    size_t frames = 0;
    int top = 0, bottom = FilmH; // the picture of the recording

    bool Open(const char* path)
    {
        name = path;
        name = name.substr(name.find_last_of("/\\") + 1);
        const HANDLE file =
            CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER size = {};
        if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &size) || size.QuadPart < FilmW * FilmH * 1000)
            return false;
        const HANDLE map = CreateFileMappingA(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        data = static_cast<const uint8_t*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
        frames = size_t(size.QuadPart) / (FilmW * FilmH);
        // Rows ever lit over a third of the width belong to the picture.
        std::vector<int> lit(FilmH);
        for (size_t i = 0; i < 400; ++i)
        {
            const uint8_t* f = data + frames * i / 400 * FilmW * FilmH;
            for (int y = 0; y < FilmH; ++y)
            {
                int n = 0;
                for (int x = 0; x < FilmW; ++x)
                    n += f[y * FilmW + x] > 12;
                lit[y] += n > FilmW / 3;
            }
        }
        while (top < FilmH / 3 && lit[top] < 8)
            ++top;
        while (bottom > FilmH * 2 / 3 && lit[bottom - 1] < 8)
            --bottom;
        top += top ? 2 : 0;
        bottom -= bottom < FilmH ? 2 : 0;
        return data && frames > 1000;
    }
};

struct Segment
{
    double bar = 0, skew = 0;   // bar height as a share of the frame; rows the lower bar differs
    double seconds = 0;         // length
    double slide = 0, fade = 0; // animated change and fade from black at the start
    bool cut = false;           // show the middle of the film picture instead of scaling it
    int subtitle = 0;           // 0 none, 1 bottom bar, 2 over the edge, 3 top bar, 4 in the picture
    int logo = 0;               // 0 none, 1 in the top bar, 2 in the bottom bar
    bool narrow = false;        // a 4:3 picture between black sides
    bool seek = false;          // starts with a seek
    double pause = 0;           // seconds the last picture stands still
};

struct Event
{
    std::string text;
};

struct Totals
{
    double hours = 0, cutSeconds = 0, litCutSeconds = 0, barSeconds = 0, waitSeconds = 0;
    int formats = 0, changes = 0, cuts = 0, litCuts = 0, returns = 0, slow = 0, missed = 0, flicker = 0;
    std::vector<double> waits;
};

static Totals Session(unsigned seed, const std::vector<Film>& films, bool dynamic, FILE* log, std::vector<Event>* bad)
{
    std::mt19937 random(seed);
    uint32_t quick = seed * 2654435761u + 1;
    const auto grain = [&](int limit)
    {
        quick ^= quick << 13, quick ^= quick >> 17, quick ^= quick << 5;
        return uint8_t(quick % uint32_t(limit));
    };
    const auto chance = [&](double p) { return std::uniform_real_distribution<>(0, 1)(random) < p; };
    const auto between = [&](double a, double b) { return std::uniform_real_distribution<>(a, b)(random); };
    const Film& film = films[random() % films.size()];
    const int probes[][4] = {{1024, 576, 3840, 2160},
                             {1024, 576, 1920, 1080},
                             {1024, 576, 1280, 720},
                             {1024, 576, 3840, 2160},
                             {720, 480, 720, 480},
                             {640, 360, 640, 360}};
    const auto& probe = probes[random() % 6];
    const int w = probe[0], h = probe[1], sourceW = probe[2], sourceH = probe[3];
    const int noise = int(random() % 5), ring = chance(.4) ? int(1 + random() % 3) : 0;
    const bool soft = chance(.5);

    // The formats of this video: mostly two, sometimes many.
    const double formats[] = {0, .0195, .0556, .0955, .1216, .1277, .1298, .178};
    std::vector<double> used = {chance(.8) ? 0 : formats[random() % 8], formats[1 + random() % 7]};
    if (chance(.3))
        used.push_back(formats[random() % 8]);
    const bool fast = chance(.3);
    std::vector<Segment> plan;
    double length = 0;
    size_t last = random() % used.size();
    while (length < 900)
    {
        Segment s;
        if (!plan.empty() && chance(.85))
            last = (last + 1 + random() % (used.size() - 1)) % used.size();
        s.bar = used[last];
        s.skew = chance(.2) ? between(-2, 2) : 0;
        s.seconds = fast ? between(2, 25) : std::exp(between(std::log(5.), std::log(240.)));
        s.slide = chance(.25) ? between(.3, 2.5) : 0;
        s.fade = chance(.2) ? between(.4, 3) : 0;
        s.cut = chance(.5);
        s.subtitle = chance(.35) ? int(1 + random() % 4) : 0;
        s.logo = chance(.08) ? int(1 + random() % 2) : 0;
        s.narrow = chance(.04);
        s.seek = chance(.08);
        s.pause = chance(.06) ? between(2, 40) : 0;
        length += s.seconds + s.pause;
        plan.push_back(s);
    }

    BlackBarSettings settings;
    settings.enabled = TRUE;
    settings.dynamic = dynamic;
    BlackBarDetector detector;
    std::vector<uint8_t> gray(size_t(w) * h), pixels(size_t(w) * h * 4, 255);
    std::vector<int> columns(w);
    Totals t;
    size_t frame = random() % film.frames;
    uint64_t now = 1000;
    RECT shown = {0, 0, sourceW, sourceH};
    double cutFor = 0, litFor = 0, previousBar = plan[0].bar, sinceChange = 100;
    double subtitleLeft = 0, subtitleGap = 1;
    unsigned textSeed = 1;
    std::vector<double> seen; // formats cropped before
    const auto tell = [&](const char* what, double value, const Segment& s)
    {
        char line[256];
        const int at = int(frame * Frame);
        snprintf(line,
                 sizeof(line),
                 "seed %u %7.1f s  %-22s %6.1f  true %.0f  crop %ld/%ld of %d  %s %d:%02d:%02d%s%s%s",
                 seed,
                 now / 1000.,
                 what,
                 value,
                 s.bar * sourceH,
                 shown.top,
                 sourceH - shown.bottom,
                 sourceH,
                 film.name.c_str(),
                 at / 3600,
                 at / 60 % 60,
                 at % 60,
                 s.subtitle ? " subtitle" : "",
                 s.logo ? " logo" : "",
                 s.narrow ? " 4:3" : "");
        if (log)
            fprintf(log, "%s\n", line);
        if (bad && !log)
            bad->push_back({line});
    };
    for (const auto& s : plan)
    {
        if (s.seek)
        {
            frame = random() % film.frames;
            detector.Discontinuity();
        }
        const double total = s.seconds + s.pause;
        double wait = 0;
        bool reached = s.bar == 0, provable = false;
        double provableFor = 0;
        t.formats += std::abs(s.bar - previousBar) > .004;
        for (double at = 0; at < total;)
        {
            const double step = chance(.02) ? between(.5, 2.5) : between(.2, .24);
            const bool paused = at >= s.seconds;
            if (!paused)
                frame += size_t(std::max(1., std::round(step / Frame)));
            if (frame >= film.frames)
                frame = 0;
            const double move = s.slide > 0 ? std::min(1., at / s.slide) : 1;
            const double bar = previousBar + (s.bar - previousBar) * move;
            const int top = int(std::lround(bar * h)), bottom = h - (bar > .01 ? std::max(0, top + int(s.skew)) : top);
            const double gain = s.fade > 0 ? std::min(1., at / s.fade) : 1;

            // The film picture in the frame.
            const uint8_t* source = film.data + frame * FilmW * FilmH;
            const int filmH = film.bottom - film.top;
            const int sideW = s.narrow ? w / 8 : 0;
            for (int x = 0; x < w; ++x)
                columns[x] = x < sideW || x >= w - sideW ? -1 : (x - sideW) * (FilmW - 1) / std::max(1, w - 2 * sideW);
            for (int y = 0; y < h; ++y)
            {
                uint8_t* line = &gray[size_t(y) * w];
                if (y < top || y >= bottom)
                {
                    const int away = y < top ? top - y : y - bottom + 1;
                    for (int x = 0; x < w; ++x)
                        line[x] = noise ? grain(noise + 1) : uint8_t(0);
                    // Blocks of compression noise beside the picture edge.
                    if (away <= ring && bar > .01)
                        for (int x = int(random() % 64); x < w; x += 8 + int(random() % 90))
                            for (int i = 0; i < 8 && x + i < w; ++i)
                                line[x + i] = uint8_t(4 + grain(12));
                    continue;
                }
                const int inside = y - top, height = bottom - top;
                const int row = s.cut ? film.top + (filmH - filmH * height / h) / 2 + inside * filmH / h
                                      : film.top + inside * filmH / height;
                const uint8_t* from = source + size_t(std::clamp(row, 0, FilmH - 1)) * FilmW;
                const bool dim = soft && bar > .01 && (inside == 0 || inside == height - 1);
                for (int x = 0; x < w; ++x)
                {
                    int v = columns[x] < 0 ? 0 : from[columns[x]];
                    v = gain < 1 ? int(v * gain) : v;
                    line[x] = uint8_t(dim ? v / 2 : v);
                }
            }
            // Subtitles come and go; letters are blocks of random width.
            if (!paused)
            {
                subtitleGap -= step;
                if (s.subtitle && subtitleLeft <= 0 && subtitleGap <= 0)
                {
                    subtitleLeft = between(1, 6);
                    subtitleGap = subtitleLeft + between(.1, 12);
                    textSeed = unsigned(random());
                }
                subtitleLeft -= step;
            }
            if (s.subtitle && subtitleLeft > 0)
            {
                std::mt19937 letters(textSeed);
                const int size = h / 24, lines = 1 + int(letters() % 2);
                int y0 = s.subtitle == 1   ? h - h / 40 - size * lines * 5 / 4
                         : s.subtitle == 2 ? bottom - size / 2
                         : s.subtitle == 3 ? h / 40
                                           : bottom - 3 * size;
                for (int l = 0; l < lines; ++l, y0 += size * 5 / 4)
                {
                    const int wide = w / 8 + int(letters() % (w / 2));
                    for (int x = (w - wide) / 2; x < (w + wide) / 2;)
                    {
                        const int ink = 2 + int(letters() % 5), gap = 1 + int(letters() % 4);
                        const int tall = letters() % 3 ? size * 2 / 3 : size;
                        for (int y = y0 + size - tall; y < y0 + size; ++y)
                            for (int i = 0; i < ink && x + i < w; ++i)
                                if (y >= 0 && y < h)
                                    gray[size_t(y) * w + x + i] = 225;
                        x += ink + gap + (letters() % 7 ? 0 : 8);
                    }
                }
            }
            if (s.logo)
            {
                const int y0 = s.logo == 1 ? h / 40 : h - h / 40 - h / 18;
                for (int y = y0; y < y0 + h / 18; ++y)
                    for (int x = w * 7 / 8; x < w * 15 / 16; ++x)
                        gray[size_t(y) * w + x] = uint8_t(120 + (x * y) % 100);
            }
            for (size_t i = 0; i < gray.size(); ++i)
                pixels[i * 4] = pixels[i * 4 + 1] = pixels[i * 4 + 2] = gray[i];

            detector.Observe(pixels.data(), w, h, size_t(w) * 4, sourceW, sourceH, settings, now);
            const RECT crop = detector.ContentBounds(sourceW, sourceH);
            const double scale = double(sourceH) / h, near_ = std::max(3 * scale, sourceH / 100.);
            sinceChange += step;
            if (std::abs(crop.top - shown.top) > near_ || std::abs(crop.bottom - shown.bottom) > near_)
            {
                ++t.changes;
                t.flicker += sinceChange < 2;
                sinceChange = 0;
                shown = crop;
                if (log)
                    tell("change", 0, s);
            }
            shown = crop;
            // Picture outside the crop, and how much of it can be seen.
            const int cropTop = int(crop.top / scale + .5), cropBottom = int(crop.bottom / scale + .5);
            const RECT view = detector.Bounds(sourceW, sourceH); // a bar with text in it is shown
            const int viewTop = int(view.top / scale + .5), viewBottom = int(view.bottom / scale + .5);
            const bool cut = viewTop > top + 3 || viewBottom < bottom - 3;
            size_t lit = 0;
            if (cut)
                for (int y = top; y < bottom; ++y)
                    if (y < viewTop - 1 || y > viewBottom)
                        for (int x = 0; x < w; ++x)
                            lit += gray[size_t(y) * w + x] > 16;
            const bool visible = lit > size_t(w) * h / 400;
            const auto count = [&](bool on, double& time, double& sum, int& number, const char* what)
            {
                if (on)
                {
                    if (log && *what == 'V' && time <= 1.6 && time + step > 1.6)
                    {
                        char file[64];
                        snprintf(file, sizeof(file), "cut_%u_%.0f.pgm", seed, now / 1000.);
                        tell(file, 0, s);
                        if (FILE* image; !fopen_s(&image, file, "wb"))
                        {
                            for (int y : {viewTop, viewBottom})
                                for (int x = 0; x < w && y > 0 && y < h; x += 8)
                                    gray[size_t(y) * w + x] = 255;
                            fprintf(image, "P5\n%d %d\n255\n", w, h);
                            fwrite(gray.data(), 1, gray.size(), image);
                            fclose(image);
                        }
                    }
                    time += step;
                    sum += step;
                    return;
                }
                if (time > 1.6)
                {
                    ++number;
                    tell(what, time, s);
                }
                time = 0;
            };
            count(cut, cutFor, t.cutSeconds, t.cuts, "dark picture cut");
            count(visible, litFor, t.litCutSeconds, t.litCuts, "VISIBLE picture cut");
            if (s.bar > 0 && move >= 1)
            {
                t.barSeconds += step;
                const int slack = std::max(4, h / 100);
                const bool right = std::abs(cropTop - top) <= slack && std::abs(cropBottom - bottom) <= slack;
                // Could anybody see the edges here? Both lit over most of the width.
                const auto edgeLit = [&](int y, int d)
                {
                    int most = 0;
                    for (int i = 0; i < 4; ++i, y += d)
                    {
                        int n = 0;
                        for (int x = 0; x < w; ++x)
                            n += gray[size_t(y) * w + x] > 5;
                        most = std::max(most, n);
                    }
                    return most > w * .62;
                };
                if (!right && edgeLit(top, 1) && edgeLit(bottom - 1, -1) && !paused && !s.logo)
                    provableFor += step;
                if (!right)
                    t.waitSeconds += step;
                if (!reached)
                    wait += step;
                if (right && !reached)
                {
                    reached = true;
                    ++t.returns;
                    t.waits.push_back(wait);
                }
                else if (reached && !right && at > 1 && !provable && !cut)
                {
                    provable = true; // lost the crop within the format
                    ++t.slow;
                    tell("crop opened", at, s);
                }
            }
            now += uint64_t(step * 1000);
            at += step;
        }
        if (!reached && provableFor > 10)
        {
            ++t.missed;
            tell("bars never cropped", provableFor, s);
        }
        previousBar = s.bar;
        t.hours += total / 3600;
    }
    return t;
}

int main(int argc, char** argv)
{
    if (argc < 4)
        return 2;
    std::vector<Film> films;
    for (int i = 3; i < argc; ++i)
    {
        Film film;
        if (!film.Open(argv[i]))
            return printf("cannot read %s\n", argv[i]), 2;
        printf(
            "%s: %.0f min, picture rows %d-%d\n", film.name.c_str(), film.frames * Frame / 60, film.top, film.bottom);
        films.push_back(film);
    }
    const unsigned first = unsigned(atoi(argv[2]));
    if (!strcmp(argv[1], "one"))
        return Session(first, films, true, stdout, nullptr), 0;
    const int runs = atoi(argv[1]);
    for (const bool dynamic : {false, true})
    {
        std::atomic<int> next = 0;
        std::mutex lock;
        Totals all;
        std::vector<Event> events;
        std::vector<std::thread> threads;
        for (unsigned i = 0; i < std::max(2u, std::thread::hardware_concurrency() - 4); ++i)
            threads.emplace_back(
                [&]
                {
                    for (int run; (run = next++) < runs;)
                    {
                        std::vector<Event> bad;
                        const Totals t = Session(first + unsigned(run), films, dynamic, nullptr, &bad);
                        std::lock_guard guard(lock);
                        all.hours += t.hours, all.cutSeconds += t.cutSeconds, all.litCutSeconds += t.litCutSeconds;
                        all.barSeconds += t.barSeconds, all.waitSeconds += t.waitSeconds;
                        all.formats += t.formats, all.changes += t.changes, all.cuts += t.cuts;
                        all.litCuts += t.litCuts, all.returns += t.returns, all.slow += t.slow;
                        all.missed += t.missed, all.flicker += t.flicker;
                        all.waits.insert(all.waits.end(), t.waits.begin(), t.waits.end());
                        events.insert(events.end(), bad.begin(), bad.end());
                    }
                });
        for (auto& thread : threads)
            thread.join();
        std::sort(all.waits.begin(), all.waits.end());
        const auto share = [&](double p)
        { return all.waits.empty() ? 0. : all.waits[size_t(p * double(all.waits.size() - 1))]; };
        printf("\n== switch %s: %.0f h, %d changes of format\n", dynamic ? "on" : "off", all.hours, all.formats);
        printf("crop changes %d, within 2 s of another %d\n", all.changes, all.flicker);
        printf("visible picture cut: %d times, %.0f s in all\n", all.litCuts, all.litCutSeconds);
        printf("dark picture cut:    %d times, %.0f s in all\n", all.cuts, all.cutSeconds);
        printf("bars shown %.1f %% of the time they were there, cropped %d times after %.1f s (90 %%: %.1f s)\n",
               100 * all.waitSeconds / std::max(1., all.barSeconds),
               all.returns,
               share(.5),
               share(.9));
        printf("crop opened inside a format: %d, bars never cropped though visible > 10 s: %d\n", all.slow, all.missed);
        if (dynamic)
            for (const auto& event : events)
                printf("%s\n", event.text.c_str());
    }
    return 0;
}
