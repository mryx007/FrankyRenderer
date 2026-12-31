// Film Detection: film, doubled and whole pictures in interlaced video are
// recognised from the picture, real fields never are.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer/FieldMatch.h"
#include "Renderer/FilmCadence.h"
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

namespace
{
constexpr int W = 160, H = 128;
using Kind = FilmCadence::Kind;
using Image = std::vector<uint8_t>;

// The scene at `time`, one row; it moves sideways and has fine detail.
uint8_t Pixel(int x, int y, double time)
{
    const double u = x - 3 * time;
    return uint8_t(std::lround(128 + 60 * std::sin(u * .35) + 40 * std::sin(y * .12 + u * .05)));
}

// Frame n of a video: when its first and its second field were taken.
struct Fields
{
    double first, second;
};

struct Result
{
    int film = 0, whole = 0, repeats = 0, wrong = 0, found = -1;
    std::vector<FilmCadence::Decision> decisions;
};

// Plays a video through the measurement and the decision. A woven picture
// whose two fields come from different times counts as wrong.
Result Play(int frames, bool top, const std::function<Fields(int)>& video, double grain = 0)
{
    FieldMatch match;
    match.Resize(W, H);
    FilmCadence cadence;
    Result out;
    std::mt19937 random(7);
    std::normal_distribution<double> noise(0, grain > 0 ? grain : 1);
    Image now(W * H), before(W * H);
    Fields past{};
    for (int n = 0; n < frames; n++)
    {
        const auto at = video(n);
        std::swap(now, before);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                const double value =
                    Pixel(x, y, (y % 2 == 0) == top ? at.first : at.second) + (grain > 0 ? noise(random) : 0);
                now[size_t(y) * W + x] = uint8_t(std::clamp(value, 0., 255.));
            }
        if (n)
        {
            const FieldMatch::Picture a{now.data(), W}, b{before.data(), W};
            FilmCadence::Measure m;
            m.current = match.CombedScore(a, a);
            m.previous = top ? match.CombedScore(a, b) : match.CombedScore(b, a);
            m.first = match.FieldChange(a, b, top).area;
            m.second = match.FieldChange(a, b, !top).area;
            const auto d = cadence.Next(m);
            out.decisions.push_back(d);
            if (d.kind != Kind::Video && out.found < 0)
                out.found = n;
            out.film += d.kind == Kind::Film && !d.whole;
            out.whole += d.kind == Kind::Film && d.whole;
            out.repeats += d.kind == Kind::Repeat;
            out.wrong += d.kind == Kind::Film && at.first != (d.weavePrevious ? past.second : at.second);
        }
        past = at;
    }
    return out;
}

// Film pictures 2.5 fields apart as fields AA AB BC CC DD.
Fields Telecine(int n)
{
    static constexpr int First[] = {0, 0, 1, 2, 3}, Second[] = {0, 1, 2, 2, 3};
    const int cycle = n / 5 * 4;
    return {2.5 * (cycle + First[n % 5]), 2.5 * (cycle + Second[n % 5])};
}

Fields Real(int n)
{
    return {2. * n, 2. * n + 1};
}

bool Check(bool ok, const char* text)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", text);
    return ok;
}
}

int main()
{
    bool ok = true;
    for (bool top : {true, false})
    {
        printf("%s field first\n", top ? "Top" : "Bottom");
        const auto film = Play(200, top, Telecine);
        ok &= Check(film.found > 0 && film.found <= 45 && film.film >= 120 && !film.wrong && !film.whole &&
                        std::abs(film.film - 4 * film.repeats) <= 4,
                    "film as fields is found, four pictures and one repeat in five frames");
        const auto grain = Play(300, top, Telecine, 4);
        ok &= Check(grain.film >= 180 && !grain.wrong, "film grain does not end the pattern");
        const auto doubled = Play(200,
                                  top,
                                  [](int n)
                                  {
                                      const double t = 2.5 * (n / 5 * 4 + std::min(n % 5, 3));
                                      return Fields{t, t};
                                  });
        ok &= Check(doubled.repeats >= 30 && !doubled.wrong, "every fifth picture doubled is left out");
        const auto whole = Play(200, top, [](int n) { return Fields{2. * n, 2. * n}; });
        ok &= Check(whole.whole >= 160 && !whole.repeats && !whole.film && !whole.wrong,
                    "whole pictures are shown as they are, none left out");
        const auto shifted = Play(200, top, [](int n) { return Fields{2. * n, 2. * n + 2}; });
        ok &= Check(shifted.whole >= 160 && !shifted.repeats && !shifted.film && !shifted.wrong,
                    "whole pictures shifted by one field are woven from two frames");
        const auto real = Play(400, top, Real);
        ok &= Check(!real.film && !real.whole && !real.repeats, "real fields are always deinterlaced");
        const auto noisy = Play(400, top, Real, 4);
        ok &= Check(!noisy.film && !noisy.whole && !noisy.repeats, "real fields with grain are always deinterlaced");
        const auto still = Play(200, top, [](int) { return Fields{0, 0}; });
        ok &= Check(!still.film && !still.whole && !still.repeats, "a still picture proves nothing");
        const auto change = Play(300, top, [](int n) { return n < 150 ? Telecine(n) : Real(n); });
        int late = 0;
        for (size_t i = 150; i < change.decisions.size(); i++)
            late += change.decisions[i].kind != Kind::Video;
        ok &= Check(change.film >= 60 && late <= 1, "film ends with the first real fields");
        // A caption moves for one frame every two seconds.
        const auto caption = Play(300, top, [](int n) { return Fields{2. * n, n % 50 == 49 ? 2. * n + 1 : 2. * n}; });
        ok &= Check(caption.whole >= 230 && !caption.wrong, "one combed frame does not end whole pictures");
        const auto cut = Play(300, top, [](int n) { return n < 148 ? Telecine(n) : Telecine(n + 1002); });
        int after = 0;
        for (size_t i = 200; i < cut.decisions.size(); i++)
            after += cut.decisions[i].kind != Kind::Video;
        ok &= Check(after >= 95 && cut.wrong <= 1, "film is found again after a cut in the pattern");
    }

    // Heavy grain, no clear combing: repeated fields change only a bit less.
    const auto found = [](bool film)
    {
        FilmCadence cadence;
        std::mt19937 random(3);
        std::uniform_real_distribution<double> change(6, 7.5);
        for (int n = 0; n < 2000; n++)
        {
            FilmCadence::Measure m{12, 12, change(random), change(random)};
            if (film && n % 5 == 1)
                m.first = 4.5;
            if (film && n % 5 == 3)
                m.second = 4.5;
            if (cadence.Next(m).kind != Kind::Video)
                return n;
        }
        return -1;
    };
    const int hidden = found(true);
    ok &= Check(hidden > 0 && hidden <= 30, "repeats nearly hidden by grain are found within a second");
    ok &= Check(found(false) < 0, "the same grain without repeats is never film");

    using Decision = FilmCadence::Decision;
    FilmDisplayRate display;
    const auto run = [&](const Decision& d, int frames)
    {
        bool last = false;
        for (int i = 0; i < frames; i++)
            last = display.Next(d);
        return last;
    };
    const Decision film{Kind::Film}, video{}, whole{Kind::Film, false, 0, true};
    ok &= Check(!run(film, 60) && !run(video, 60) && !run(film, 60), "short film parts do not switch the display");
    ok &= Check(run(film, 40), "three seconds of film switch the display");
    ok &= Check(run(video, 290) && run(film, 1) && run(video, 290) && !run(video, 20),
                "the display goes back after ten seconds without film");
    ok &= Check(!run(whole, 500), "whole pictures keep the display at the rate of the fields");
    puts(ok ? "PASS film cadence" : "FAIL film cadence");
    return ok ? 0 : 1;
}
