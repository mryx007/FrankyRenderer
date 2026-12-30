#pragma once
// Recognises film (24 pictures) stored as 60 fields. Five frames hold four
// pictures as fields AA AB BC CC DD, two of them repeats. Keeping the first
// field of each frame, its partner is in the same frame, the one before, the
// one before, either, and the same frame. Combing and repeats both have to
// agree; any contradiction ends it and the ordinary deinterlacer goes on.
// Whole pictures with every fifth one doubled: DoubledPictures. 25 or 30
// whole pictures per second: WholePictures.
#include <algorithm>
#include <array>
#include <cstdint>

struct FilmTypes
{
    struct Measure
    {
        int current = 0, previous = 0; // comb score with the partner from this or the previous frame
        double first = 0, second = 0;  // largest change of each field since the previous frame
    };

    enum class Kind
    {
        Video, // deinterlace
        Film,  // one film picture
        Repeat // the film picture before it again
    };

    struct Decision
    {
        Kind kind = Kind::Video;
        bool weavePrevious = false; // the second field comes from the previous frame
        int index = 0;              // 0 to 3 within the five frames
        bool whole = false;         // every frame is a picture of its own, nothing repeats
    };

    static constexpr int Cycle = 5;

    static bool ClearlyWorse(int score, int other)
    {
        return score >= 30 && score > 3 * other;
    }
};

// Whole pictures, the fifth of every five frames repeating the fourth.
class DoubledPictures : public FilmTypes
{
    struct Candidate
    {
        int repeats = 0, whole = 0;
    };

    std::array<Measure, Cycle> recent = {};
    std::array<Candidate, Cycle> candidates = {};
    uint64_t count = 0, foundAt = 0, brokenAt = 0;
    bool locked = false, running = false;
    int phase = -1, normal = 0;
    double grain = 0; // how much a doubled picture changes by itself

    const Measure& Back(int age) const
    {
        return recent[(count - 1 - age) % Cycle];
    }

    // The least motion of the four frames before this one.
    double Moved() const
    {
        double least = 1e9;
        for (int age = 1; age < Cycle; age++)
            least = std::min({least, Back(age).first, Back(age).second});
        return least;
    }

    void Observe(const Measure& m)
    {
        int base = 1 << 30;
        for (const auto& r : recent)
            base = std::min({base, r.current, r.previous});
        const bool whole = ClearlyWorse(m.previous, m.current);
        if (ClearlyWorse(m.current, m.previous) ||
            (m.current >= std::max(40, base * 3 / 2) && m.previous < 2 * m.current))
        {
            candidates = {};
            return;
        }
        for (int i = 0; i < Cycle; i++)
        {
            auto& c = candidates[i];
            if (int((count - 1 + Cycle - i) % Cycle) != Cycle - 1)
            {
                c.whole += whole;
                continue;
            }
            const double change = std::max(m.first, m.second), moved = Moved();
            if (whole || (change > .7 * moved && moved >= 1.5))
                c = {};
            else if (count >= Cycle && moved >= 1.5 && change < .4 * moved)
                c.repeats++;
        }
    }

    bool Enough(int i) const
    {
        const auto& c = candidates[i];
        if (i == phase && brokenAt - foundAt >= 60 && count - brokenAt < 300 && c.repeats >= 1 && c.whole >= 3)
            return true;
        return c.repeats >= 3 && c.whole >= 6;
    }

  public:
    void Reset()
    {
        *this = {};
    }

    bool Locked() const
    {
        return locked;
    }

    Decision Next(const Measure& m)
    {
        recent[count++ % Cycle] = m;
        Observe(m);
        if (!locked)
        {
            for (int i = 0; i < Cycle && !locked; i++)
                if (Enough(i))
                {
                    locked = true;
                    running = false;
                    phase = i;
                    foundAt = count;
                    normal = 0;
                    grain = 1e9;
                    for (const auto& r : recent)
                    {
                        normal = std::max(normal, r.current);
                        grain = std::min(grain, std::max(r.first, r.second));
                    }
                }
            return {};
        }
        const int step = int((count - 1 + Cycle - phase) % Cycle);
        const double change = std::max(m.first, m.second);
        const bool combed = m.current > std::max(50, normal * 3 / 2) && m.previous < 2 * m.current;
        const bool noRepeat = step == Cycle - 1 && (ClearlyWorse(m.previous, m.current) ||
                                                    (change > std::max(3., 2.5 * grain) && change > .7 * Moved()));
        if (ClearlyWorse(m.current, m.previous) || combed || noRepeat)
        {
            locked = running = false;
            brokenAt = count;
            candidates = {};
            return {};
        }
        if (step == Cycle - 1)
            grain += .2 * (std::min(change, 1.5 * grain) - grain);
        normal = std::max(m.current, normal - (normal + 15) / 16);
        running |= step == 0;
        if (!running)
            return {};
        return step == Cycle - 1 ? Decision{Kind::Repeat, false, 3} : Decision{Kind::Film, false, step};
    }
};

// Every frame one whole picture, its fields in the same frame or, shifted by
// a field, the second one in the frame before.
class WholePictures : public FilmTypes
{
    std::array<Measure, Cycle> recent = {};
    uint64_t count = 0, foundAt = 0, brokenAt = 0;
    std::array<int, 2> evidence = {}; // for this and for the previous frame
    bool locked = false, shifted = false;
    bool doubt = false; // the last frame did not fit: the next one has to fit clearly
    int normal = 0;
    int misses = 0; // lately: 10 for a frame that did not fit, less with each that does

    // Nothing fits: motion between the two fields.
    static bool Combed(int expected, int other, int usual)
    {
        return expected > usual && other < 2 * expected;
    }

    bool Enough(bool previous) const
    {
        const bool again = previous == shifted && brokenAt - foundAt >= 60 && count - brokenAt < 300;
        return evidence[previous] >= (again ? 6 : 25);
    }

  public:
    void Reset()
    {
        *this = {};
    }

    bool Locked() const
    {
        return locked;
    }

    Decision Next(const Measure& m)
    {
        recent[count++ % Cycle] = m;
        if (!locked)
        {
            int base = 1 << 30;
            for (const auto& r : recent)
                base = std::min({base, r.current, r.previous});
            for (int previous = 0; previous < 2; previous++)
            {
                const int expected = previous ? m.previous : m.current, other = previous ? m.current : m.previous;
                if (ClearlyWorse(expected, other) || Combed(expected, other, std::max(39, base * 3 / 2)))
                    evidence[previous] = 0;
                else if (ClearlyWorse(other, expected))
                    evidence[previous]++;
            }
            for (int previous = 0; previous < 2 && !locked; previous++)
                if (Enough(previous != 0))
                {
                    locked = true;
                    shifted = previous != 0;
                    foundAt = count;
                    normal = misses = 0;
                    doubt = false;
                    for (const auto& r : recent)
                        normal = std::max(normal, shifted ? r.previous : r.current);
                }
            return {};
        }
        const int expected = shifted ? m.previous : m.current, other = shifted ? m.current : m.previous;
        // Motion that combs both ways alike lies between the two fields.
        const bool moving = expected >= 40 && other < expected * 3 / 2 && std::min(m.first, m.second) > 6;
        const bool wrong =
            ClearlyWorse(expected, other) || moving || Combed(expected, other, std::max(50, normal * 3 / 2));
        if (wrong || (doubt && !ClearlyWorse(other, expected)))
        {
            // A caption moving for one frame: only that one is deinterlaced.
            doubt = true;
            misses += wrong ? 10 : 3;
            if (misses >= 25)
            {
                locked = false;
                brokenAt = count;
                evidence = {};
            }
            return {};
        }
        doubt = false;
        misses = std::max(0, misses - 1);
        normal = std::max(expected, normal - (normal + 15) / 16);
        return {Kind::Film, shifted, 0, true};
    }
};

// When the display may change to the film's 24 Hz: only after three seconds of
// film and back after ten without, so it does not follow every short part.
// Whole pictures stay at the rate of the fields, which shows them evenly.
class FilmDisplayRate
{
    int film = 0, quiet = 0;
    bool active = false;

  public:
    // One captured frame; true while the display belongs to the film.
    bool Next(const FilmTypes::Decision& decision)
    {
        if (decision.kind != FilmTypes::Kind::Video && !decision.whole)
        {
            quiet = 0;
            active |= ++film >= 90;
        }
        else if (++quiet > 30)
        {
            film = 0;
            active &= quiet <= 300;
        }
        return active;
    }
};

class FilmCadence : public FilmTypes
{
    // What speaks for one of the five possible starts of the pattern.
    struct Candidate
    {
        int fromCurrent = 0, fromPrevious = 0, repeats = 0;
        int least = 0;   // cycles whose two repeated fields changed least
        double hint = 0; // weak comb differences added up
        bool unsure = false;
    };

    DoubledPictures doubled;
    WholePictures pictures;
    std::array<Measure, Cycle> recent = {};
    std::array<Candidate, Cycle> candidates = {};
    uint64_t count = 0, foundAt = 0, brokenAt = 0;
    bool locked = false, running = false;
    int phase = -1, normal = 0;
    double grain = 0; // how much repeated fields change by themselves

    const Measure& Back(int age) const
    {
        return recent[(count - 1 - age) % Cycle];
    }

    static bool UsesPrevious(int step)
    {
        return step == 1 || step == 2;
    }

    enum class Repeats
    {
        No,
        Unclear, // hardly any motion
        Yes
    };

    // Called with the last frame of a cycle: did its two fields repeat?
    Repeats CycleRepeats() const
    {
        double firstMoved = 1e9, secondMoved = 1e9, noise = 1e9;
        for (int step = 0; step < Cycle; step++)
        {
            const auto& m = Back(Cycle - 1 - step);
            noise = std::min({noise, m.first, m.second});
            if (step != 1)
                firstMoved = std::min(firstMoved, m.first);
            if (step != 3)
                secondMoved = std::min(secondMoved, m.second);
        }
        const double first = Back(3).first, second = Back(1).second;
        if (firstMoved < 1.5 || secondMoved < 1.5)
            return Repeats::Unclear;
        if (first < .4 * firstMoved && second < .4 * secondMoved)
            return Repeats::Yes;
        // Grain changes a repeated field too: motion has to stand out from it.
        return (first > .7 * firstMoved && first > 2.5 * noise) || (second > .7 * secondMoved && second > 2.5 * noise)
                   ? Repeats::No
                   : Repeats::Unclear;
    }

    // Grain hides how little a repeated field changes, but it still changes
    // least of the five: 1 if both fields do, -1 if neither does.
    int RepeatsChangeLeast() const
    {
        double first = 1e9, second = 1e9;
        for (int step = 0; step < Cycle; step++)
        {
            const auto& m = Back(Cycle - 1 - step);
            if (step != 1)
                first = std::min(first, m.first);
            if (step != 3)
                second = std::min(second, m.second);
        }
        if (first < 1.5 && second < 1.5)
            return 0; // hardly any motion
        const double firstRepeat = Back(3).first, secondRepeat = Back(1).second;
        if (firstRepeat < .8 * first && secondRepeat < .8 * second)
            return 1;
        return firstRepeat > first && secondRepeat > second ? -1 : 0;
    }

    void Observe(const Measure& m)
    {
        // Fine patterns in the picture comb whichever way it is woven.
        int base = 1 << 30;
        for (const auto& r : recent)
            base = std::min({base, r.current, r.previous});
        for (int i = 0; i < Cycle; i++)
        {
            auto& c = candidates[i];
            const int step = int((count - 1 + Cycle - i) % Cycle);
            const int expected = UsesPrevious(step) ? m.previous : m.current;
            const int other = UsesPrevious(step) ? m.current : m.previous;
            const bool supports = ClearlyWorse(other, expected);
            if (ClearlyWorse(expected, other) || (step == 3 && supports))
            {
                c = {};
                continue;
            }
            if (step != 3 && expected + other >= 16)
                c.hint += double(other - expected) / (expected + other);
            if (supports)
                ++(UsesPrevious(step) ? c.fromPrevious : c.fromCurrent);
            c.unsure |= expected >= std::max(40, base * 3 / 2) && other < 2 * expected;
            if (step != Cycle - 1 || count < Cycle)
                continue;
            const auto repeated = CycleRepeats();
            const int least = RepeatsChangeLeast();
            c.least = least < 0 ? 0 : c.least + least;
            if (repeated == Repeats::No || (c.unsure && repeated != Repeats::Yes))
                c = {};
            else if (repeated == Repeats::Yes)
                c.repeats++;
            c.unsure = false;
        }
    }

    bool Enough(int i) const
    {
        const auto& c = candidates[i];
        const int evidence = c.fromCurrent + c.fromPrevious;
        // Back in the same pattern soon after a break in a longer film part.
        if (i == phase && brokenAt - foundAt >= 60 && count - brokenAt < 300 && !c.unsure &&
            (c.repeats >= 1 || evidence >= 4))
            return true;
        return !c.unsure && (c.repeats >= 3 || c.least >= 4 || (c.least >= 2 && c.hint >= 6) ||
                             (evidence >= 10 && std::min(c.fromCurrent, c.fromPrevious) >= 4));
    }

  public:
    void Reset()
    {
        *this = {};
    }

    bool Locked() const
    {
        return locked || doubled.Locked() || pictures.Locked();
    }

    Decision Next(const Measure& m)
    {
        auto whole = doubled.Next(m);
        const auto single = pictures.Next(m);
        if (whole.kind == Kind::Video)
            whole = single;
        recent[count++ % Cycle] = m;
        Observe(m);
        if (!locked)
        {
            for (int i = 0; i < Cycle && !locked; i++)
                if (Enough(i))
                {
                    locked = true;
                    running = false;
                    phase = i;
                    foundAt = count;
                    normal = 0;
                    grain = 1e9;
                    for (const auto& r : recent)
                    {
                        normal = std::max(normal, std::min(r.current, r.previous));
                        grain = std::min({grain, r.first, r.second});
                    }
                }
            return whole;
        }
        const int step = int((count - 1 + Cycle - phase) % Cycle);
        const int expected = UsesPrevious(step) ? m.previous : m.current;
        const int other = UsesPrevious(step) ? m.current : m.previous;
        // Grain and fine patterns comb by themselves: only more than usual
        // counts, and only when the other partner is not much worse still.
        const bool combed = expected > std::max(50, normal * 3 / 2) && other < 2 * expected;
        // A field that should repeat but moved like the other one.
        double firstMoved = 1e9, secondMoved = 1e9;
        for (int age = 1; age < Cycle; age++)
        {
            firstMoved = std::min(firstMoved, Back(age).first);
            secondMoved = std::min(secondMoved, Back(age).second);
        }
        const double still = std::max(3., 2.5 * grain);
        const bool noRepeat = (step == 1 && m.first > still && m.first > .7 * firstMoved && m.first > .5 * m.second) ||
                              (step == 3 && m.second > still && m.second > .7 * secondMoved && m.second > .5 * m.first);
        if (ClearlyWorse(expected, other) || (step == 3 && ClearlyWorse(other, expected)) || combed || noRepeat)
        {
            locked = running = false;
            brokenAt = count;
            candidates = {};
            return {};
        }
        if (step == 1 || step == 3)
            grain += .2 * (std::min(step == 1 ? m.first : m.second, 1.5 * grain) - grain);
        normal = std::max(expected, normal - (normal + 15) / 16);
        running |= step == 0;
        if (!running)
            return {};
        if (step == 1)
            return {Kind::Repeat, true, 0};
        return {Kind::Film, UsesPrevious(step), step ? step - 1 : 0};
    }
};
