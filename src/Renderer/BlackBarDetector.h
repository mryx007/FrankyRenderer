#pragma once
#include "Renderer/Trace.h"
#include "Settings/BlackBarSettings.h"
#include "Renderer/BlackBarPixels.h"
#include <algorithm>
#include <cstdint>
#include <vector>

// Probe is decoded RGB before adjustments and separate subtitles. Not OCR:
// isolated bright border bands are treated as possible embedded text/logos.
class BlackBarDetector
{
    // The crop is measured once and then kept: it may only grow when more
    // picture appears (IMAX scenes, a first measurement that was too tight).
    // Dark scenes that look like bars never make it tighter afterwards.
    // Growth and text in a bar count only once they stayed PersistMs.
    static constexpr uint64_t PersistMs = 600;
    // Shortly after the first measurement a stable different crop may still
    // replace it (a bright logo in a bar at the start); afterwards it only grows.
    static constexpr uint64_t StableMs = 2000, CorrectionMs = 30000;
    RECT crop = {}, candidate = {}, grow = {}, text = {};
    uint64_t since = 0, growSince = 0, lastGood = 0, settled = 0;
    unsigned confirmations = 0, growSeen = 0;

    // settings.dynamic: follow every change of format. Bars count only once
    // proven: straight edges, equally high, standing still. A format new to this
    // video also needs a cut of the film, which real bars survive; formats
    // proven before return quickly.
    static constexpr uint64_t NewBarsMs = 5000, StillBarsMs = 15000, KnownBarsMs = 600, ProofGapMs = 3000,
                              SlideMs = 1500;
    static constexpr unsigned FineSamples = 5;
    RECT proof = {}, opening = {};
    uint64_t proofSince = 0, proofLast = 0;
    unsigned proofs = 0, cuts = 0, fineSeen = 0;
    std::vector<RECT> known, arcs; // arcs: the known formats with curved edges
    bool bowed = false;            // the last sample shows a curved edge
    std::vector<uint8_t> scene;    // coarse picture of the last sample

    // Whether the picture differs from the last sample like after a cut.
    bool SceneCut(const uint8_t* pixels, int w, int h, size_t pitch)
    {
        constexpr int Columns = 32, Rows = 18;
        const bool first = scene.empty();
        scene.resize(Columns * Rows);
        int change = 0, sum = 1;
        for (int i = 0; i < Columns * Rows; ++i)
        {
            const int x = (i % Columns * 2 + 1) * w / (Columns * 2), y = (i / Columns * 2 + 1) * h / (Rows * 2);
            const uint8_t* p = pixels + size_t(y) * pitch + size_t(x) * 4;
            const int value = std::max({p[0], p[1], p[2]});
            change += std::abs(value - scene[i]);
            sum += std::max(value, int(scene[i]));
            scene[i] = uint8_t(value);
        }
        return !first && change > sum * .35;
    }

    // A curved film gate: the first light of the columns follows one arc, the
    // same left and right, above and below. Dark parts of the scene only start
    // later, so the earliest of the four corners is the edge, and enough
    // columns on both sides have to agree with it. A straight edge with a dark
    // corner is none: an arc has several steps, also further in.
    static bool Bowed(const uint8_t* pixels, int w, int h, size_t pitch, int limit, int top, int bottom)
    {
        if (std::min(top, bottom) <= std::max(3, h / 100))
            return false;
        constexpr int Parts = 32, Half = Parts / 2;
        const int reach = h / 25;
        int first[2][Parts];
        bool sharp[2][Parts];
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < Parts; ++i)
            {
                int found[5], clear = 0;
                for (int k = 0; k < 5; ++k)
                {
                    const int x = (i * 10 + k * 2 + 1) * w / (Parts * 10), from = side ? bottom : top;
                    const auto value = [&](int y)
                    {
                        const int row = side ? std::max(0, h - 1 - from - y) : std::min(h - 1, from + y);
                        const uint8_t* p = pixels + size_t(row) * pitch + size_t(x) * 4;
                        return std::max({p[0], p[1], p[2]});
                    };
                    int y = 0;
                    while (y <= reach && value(y) <= limit)
                        ++y;
                    found[k] = y;
                    clear += value(y + 3) > limit + 12;
                }
                std::nth_element(found, found + 2, found + 5);
                first[side][i] = found[2];
                sharp[side][i] = clear >= 3;
            }
        int pairs = 0, agreed = 0, clear = 0, on[2] = {}, inward = 0, outward = 0, start = 0, before = -1, levels = 0,
            inner = -1;
        for (int i = 0; i < Half; ++i)
        {
            const int m = Parts - 1 - i;
            const int depth = std::min({first[0][i], first[0][m], first[1][i], first[1][m]});
            if (depth > reach)
                continue; // black beside the picture
            ++pairs;
            int same = 0;
            for (int side = 0; side < 2; ++side)
                for (const int x : {i, m})
                    if (first[side][x] <= depth + 1)
                    {
                        ++same;
                        ++on[side];
                        clear += sharp[side][x];
                    }
            agreed += same >= 2;
            if (before < 0)
                start = depth;
            else
            {
                inward += std::max(0, depth - before);
                outward += std::max(0, before - depth);
            }
            levels += depth != before;
            if (pairs == 4)
                inner = depth;
            before = depth;
        }
        return pairs >= Half / 2 && agreed * 4 >= pairs * 3 && std::min(on[0], on[1]) >= 4 &&
               on[0] + on[1] >= pairs * 1.6 && clear >= (on[0] + on[1]) * .35 && std::abs(before - start) >= 3 &&
               std::abs(before - inner) >= 2 && levels >= 4 && std::min(inward, outward) <= 1;
    }

    struct Edges
    {
        const std::vector<int>&rows, &rr; // lit pixels per row from the top and from the bottom
        int top, bottom;                  // where the picture starts, text and logos left out
        int litTop, litBottom;            // the first light of any kind
        bool solid;                       // enough picture to prove bars; a sparse one only opens the crop
        bool text;                        // light in both bars opens the crop, even when it is narrow
    };

    void Follow(const Edges& e, int w, int sourceW, int sourceH, uint64_t now)
    {
        const auto& [rows, rr, top, bottom, litTop, litBottom, solid, anyLight] = e;
        const int h = int(rows.size()), slack = std::max(3, h / 100);
        const int still = std::max(2, sourceH * 3 / (2 * h)), same = std::max(still, sourceH / 200);
        const auto rect = [&](int t, int b)
        {
            return RECT{0,
                        LONG(std::max(0, t - 1) * sourceH / h) & ~1L,
                        sourceW,
                        std::min<LONG>(sourceH, ((std::min(h, h - b + 1) * sourceH + h - 1) / h + 1) & ~1)};
        };
        const auto widest = [](const std::vector<int>& counts, int from, int to)
        { return from < to ? *std::max_element(counts.begin() + from, counts.begin() + to) : 0; };
        const auto broad = [&](const std::vector<int>& counts)
        {
            return int(std::find_if(counts.begin(), counts.end(), [&](int n) { return n >= w * .6; }) - counts.begin());
        };
        // Text over the picture edge may hide one of the two edges.
        int edgeTop = broad(rows), edgeBottom = broad(rr);
        const bool cleanTop = top >= edgeTop - 3, cleanBottom = bottom >= edgeBottom - 3;
        bool straight = solid && edgeTop && edgeBottom && edgeTop < h * .35 && edgeBottom < h * .35 &&
                        std::abs(edgeTop - edgeBottom) <= slack && (cleanTop || cleanBottom) &&
                        (cleanTop || widest(rows, top, edgeTop - 3) < w * .45) &&
                        (cleanBottom || widest(rr, bottom, edgeBottom - 3) < w * .45);
        // Curved edges are cropped at their outermost row.
        bool arc = false;
        if (solid && bowed && std::abs(top - bottom) <= slack && top < h * .35 && bottom < h * .35)
        {
            straight = true;
            edgeTop = top;
            edgeBottom = bottom;
            arc = true;
        }
        // The middle of a known arc may look like a straight edge.
        for (const auto& k : arcs)
        {
            const int t = int(k.top * h / sourceH) + 1, b = int((sourceH - k.bottom) * h / sourceH) + 1;
            if (straight && !arc && edgeTop >= t - 1 && edgeTop <= t + h / 25 && edgeBottom >= b - 1 &&
                edgeBottom <= b + h / 25 && top >= t - 2 && bottom >= b - 2)
            {
                edgeTop = t;
                edgeBottom = b;
                arc = true;
            }
        }
        // A dark scene in a format known from before: a sudden start of the
        // picture in the same rows is enough.
        for (const auto& k : known)
        {
            const int t = int(k.top * h / sourceH) + 1, b = int((sourceH - k.bottom) * h / sourceH) + 1;
            if (straight || !solid || std::abs(top - t) > 2 || std::abs(bottom - b) > 2 ||
                widest(rows, t, std::min(h, t + 4)) < w * .25 || widest(rr, b, std::min(h, b + 4)) < w * .25)
                continue;
            straight = true;
            edgeTop = t;
            edgeBottom = b;
        }
        // Picture beyond the bars: on both sides, or wide on one. Anything else
        // there is text. 2: without doubt.
        const auto beyond = [&](const RECT& bars, int margin)
        {
            const int t = int(bars.top * h / sourceH) - margin, b = int((sourceH - bars.bottom) * h / sourceH) - margin;
            const bool wideTop = widest(rows, top, t) >= w * .5, wideBottom = widest(rr, bottom, b) >= w * .5;
            return wideTop && wideBottom                                                                           ? 2
                   : wideTop || wideBottom || (top < t && bottom < b) || (anyLight && litTop < t && litBottom < b) ? 1
                                                                                                                   : 0;
        };

        if (!measured && solid)
        {
            confirmations = top <= slack || bottom <= slack ? confirmations + 1 : 0;
            if (confirmations >= 3)
            {
                crop = {0, 0, sourceW, sourceH};
                measured = true;
            }
        }
        if (proofs && beyond(proof, slack))
            proofs = 0;
        bool proven = false;
        if (straight)
        {
            const RECT bars = rect(edgeTop, edgeBottom);
            const bool unmoved = proofs && Near(proof, bars, still);
            if (!proofs || (!unmoved && now - proofLast > ProofGapMs))
            {
                proof = bars;
                proofSince = now;
                proofs = cuts = 0;
            }
            if (!proofs || unmoved)
            {
                ++proofs;
                proofLast = now;
                const bool seen =
                    std::any_of(known.begin(), known.end(), [&](const RECT& k) { return Near(k, proof, same); });
                const uint64_t needed = seen || !measured ? KnownBarsMs : cuts ? NewBarsMs : StillBarsMs;
                proven = proofs >= (needed == KnownBarsMs ? 3u : 10u) && now - proofSince >= needed;
                if (proven && !seen && known.size() < 8)
                    known.push_back(proof);
                if (proven && arc &&
                    !std::any_of(arcs.begin(), arcs.end(), [&](const RECT& k) { return Near(k, proof, same); }) &&
                    arcs.size() < 8)
                    arcs.push_back(proof);
            }
        }
        // A dark edge row now and then: no jump for less than one percent.
        const bool trifle = measured && proof.top >= crop.top && proof.bottom <= crop.bottom &&
                            Near(crop, proof, std::max(same, sourceH / 100));
        if (proven && !trifle && (!measured || !Near(crop, proof, same) || fineSeen >= FineSamples))
        {
            crop = proof;
            measured = true;
            growSeen = fineSeen = 0;
            return;
        }
        // A few rows too much cut off: two formats that are almost the same.
        fineSeen = measured && beyond(crop, 0) == 2 ? fineSeen + 1 : 0;
        int more = !measured ? 0 : fineSeen >= FineSamples ? 2 : beyond(crop, slack);
        // An arc that starts a little outside the crop: opening loses nothing.
        if (measured && !more && arc && edgeTop < int(crop.top * h / sourceH) &&
            edgeBottom < int((sourceH - crop.bottom) * h / sourceH))
            more = 1;
        // Too dark to prove its arc, but the light starts above and below where a
        // known arc does.
        const RECT* reopened = nullptr;
        if (measured && !more)
            for (const auto& k : arcs)
                if (k.top < crop.top && k.bottom > crop.bottom && std::abs(top - int(k.top * h / sourceH) - 1) <= 1 &&
                    std::abs(bottom - int((sourceH - k.bottom) * h / sourceH) - 1) <= 1)
                {
                    more = 1;
                    reopened = &k;
                }
        if (!more)
        {
            growSeen = 0;
            return;
        }
        // Open to the new edges, or without clear ones to a known format; end
        // credits always open completely.
        RECT wanted = {0, 0, sourceW, sourceH};
        if (reopened)
            wanted = *reopened;
        else if (straight)
            wanted = rect(edgeTop, edgeBottom);
        else if (solid)
            for (const auto& k : known)
                if (k.top > wanted.top && k.top * h / sourceH <= std::min(litTop, litBottom) + slack)
                    wanted = k;
        const bool settledEdge = growSeen && Near(opening, wanted, same);
        // Bars sliding out: open completely at once instead of cutting picture
        // off until they stand still.
        const bool sliding = growSeen && !settledEdge && more == 2 && wanted.top <= opening.top;
        if (sliding)
            wanted = {0, 0, sourceW, sourceH};
        opening = wanted;
        if (!growSeen++)
            growSince = now;
        if (sliding || (settledEdge && (more == 2 || now - growSince >= PersistMs)) || now - growSince >= SlideMs)
        {
            crop = wanted;
            growSeen = fineSeen = 0;
        }
    }

    // The crop without settings.dynamic. False until the bars are confirmed.
    bool Measure(const RECT& next, int tolerance, uint64_t now)
    {
        if (!Near(candidate, next, tolerance))
        {
            candidate = next;
            since = now;
            confirmations = 1;
        }
        else
            ++confirmations;
        if (!measured)
        {
            if (confirmations < 3)
                return false;
            crop = candidate;
            measured = true;
            settled = 0;
        }
        else
        {
            // Playback time since the first measurement; pauses do not count.
            settled += std::min<uint64_t>(now - lastGood, 1000);
            const bool corrected = settled < CorrectionMs && confirmations >= 3 && now - since >= StableMs &&
                                   !Near(crop, candidate, tolerance);
            if (corrected)
            {
                crop = candidate;
                growSeen = 0;
            }
            else
            {
                // More picture than the crop shows: follow it once it stays.
                const RECT expanded = Union(crop, next);
                if (Near(crop, expanded, tolerance))
                    growSeen = 0;
                else
                {
                    if (!growSeen)
                    {
                        grow = expanded;
                        growSince = now;
                    }
                    else
                        grow = Union(grow, expanded);
                    if (++growSeen >= 2 && now - growSince >= PersistMs)
                    {
                        crop = grow;
                        growSeen = 0;
                    }
                }
            }
        }
        return true;
    }

    static RECT Union(const RECT& a, const RECT& b)
    {
        return {
            std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom)};
    }

    static bool Near(const RECT& a, const RECT& b, int t = 2)
    {
        return std::abs(a.left - b.left) <= t && std::abs(a.top - b.top) <= t && std::abs(a.right - b.right) <= t &&
               std::abs(a.bottom - b.bottom) <= t;
    }

  public:
    bool measured = false, subtitleProtection = false;
    uint64_t lastTrace = 0;
    uint64_t samples = 0;

    void Reset()
    {
        crop = candidate = grow = text = {};
        since = growSince = lastGood = settled = 0;
        confirmations = growSeen = 0;
        measured = subtitleProtection = false;
        samples = 0;
        proofs = cuts = fineSeen = 0;
        known.clear();
        arcs.clear();
        scene.clear();
    }

    // A seek keeps the crop; only observations in flight are dropped.
    void Discontinuity()
    {
        candidate = {};
        since = 0;
        confirmations = growSeen = proofs = 0;
        subtitleProtection = false;
    }

    // The crop, extended over a bar while it shows text.
    RECT Bounds(int w, int h) const
    {
        return !measured ? RECT{0, 0, w, h} : subtitleProtection ? text : crop;
    }

    // The movie picture without the bars.
    RECT ContentBounds(int w, int h) const
    {
        return measured ? crop : RECT{0, 0, w, h};
    }

    // Rows or columns of bar the crop can leave at a cropped edge: the safety
    // margin and the partly lit probe pixel, plus the rounding.
    static float SafetyMargin(int source, int probe)
    {
        return 2.f * source / std::max(1, std::min(source, probe)) + 1.f;
    }

    bool Observe(const uint8_t* pixels,
                 int w,
                 int h,
                 size_t pitch,
                 int sourceW,
                 int sourceH,
                 const BlackBarSettings& settings,
                 uint64_t now)
    {
        ++samples;
        if (!pixels || w < 16 || h < 16 || sourceW < 16 || sourceH < 16 || pitch < size_t(w) * 4)
            return false;
        const int limit = static_cast<int>(settings.threshold * 2.55f);
        // Edges a few pixels apart (compression noise, soft bar edges) are the
        // same crop: half a percent of the height, 5 pixels at 1080p.
        const int tolerance = std::max(2, sourceH / 200);
        if (settings.dynamic && SceneCut(pixels, w, h, pitch))
            ++cuts;
        std::vector<int> rows(h), cols(w);
        const int bright = CountBlackBarPixels(pixels, w, h, pitch, limit, rows.data(), cols.data());
        const auto report = [&](const char* verdict, const RECT& found)
        {
            if (!TraceEnabled() || now - lastTrace < 1000)
                return;
            lastTrace = now;
            int first = 0, last = h - 1;
            while (first < h - 1 && !rows[first])
                ++first;
            while (last > 0 && !rows[last])
                --last;
            const auto pixel = [&](int x, int y) { return pixels + size_t(y) * pitch + size_t(x) * 4; };
            const auto *top = pixel(w / 2, 1), *middle = pixel(w / 2, h / 2), *bottom = pixel(w / 2, h - 2);
            Trace(
                "Black bars %s: probe %dx%d limit %d bright %d, lit rows %d-%d, top row %d/%d, rgb top %d,%d,%d middle "
                "%d,%d,%d bottom %d,%d,%d, found L%ld T%ld R%ld B%ld of %dx%d, keepSubtitles %d",
                verdict,
                w,
                h,
                limit,
                bright,
                first,
                last,
                rows[0],
                w,
                top[0],
                top[1],
                top[2],
                middle[0],
                middle[1],
                middle[2],
                bottom[0],
                bottom[1],
                bottom[2],
                found.left,
                found.top,
                found.right,
                found.bottom,
                sourceW,
                sourceH,
                int(settings.keepSubtitles));
        };
        // Skip short isolated bands only when separated by black space from
        // the main picture. Never ignore a continuous picture reaching an edge.
        auto edge = [](const std::vector<int>& counts)
        {
            int at = 0;
            const int n = static_cast<int>(counts.size());
            while (at < n && !counts[at])
                ++at;
            for (int attempt = 0; attempt < 3 && at < n * .35; attempt++)
            {
                int end = at;
                while (end < n && counts[end])
                    ++end;
                int after = end;
                while (after < n && !counts[after])
                    ++after;
                if (end - at <= std::max(2, n / 18) && after - end >= std::max(2, n / 100) && after < n * .35)
                    at = after;
                else
                    break;
            }
            return at;
        };
        const std::vector<int> rr(rows.rbegin(), rows.rend()), cc(cols.rbegin(), cols.rend());
        // Only letterbox bars (top and bottom) are cropped. A dark left or
        // right part of a scene looks like a side bar and would zoom in;
        // side bars need no crop, the picture is fitted to the window anyway.
        const int left = 0, right = 0;
        auto bounds = [&](bool ignoreText)
        {
            int top = 0, bottom = 0;
            if (ignoreText)
            {
                top = edge(rows);
                bottom = edge(rr);
                // Letterbox bars are equally high above and below. A dark
                // part of the picture on one side only (a night sky) is no
                // bar: each side is cropped at most as far as the other,
                // and not at all when the other side reaches the edge.
                const int slack = std::max(2, h / 100);
                const int t = top, b = bottom;
                top = b ? std::min(t, b + slack) : 0;
                bottom = t ? std::min(b, t + slack) : 0;
            }
            else
            {
                // Data lines on the outermost rows (line 21 captions of DVDs)
                // are no subtitles: a thin lit band touching the frame edge,
                // with black after it, is left out. Text never touches the edge.
                auto firstLit = [&](const std::vector<int>& counts)
                {
                    const int n = static_cast<int>(counts.size()), thin = std::max(2, n / 100);
                    int at = 0;
                    if (counts[0])
                    {
                        int end = 0;
                        while (end < n && counts[end])
                            ++end;
                        int after = end;
                        while (after < n && !counts[after])
                            ++after;
                        if (end <= thin && after - end >= thin)
                            at = end;
                    }
                    while (at < n && !counts[at])
                        ++at;
                    return at;
                };
                top = firstLit(rows);
                bottom = firstLit(rr);
            }
            // One probe-pixel safety margin; chroma-safe outward rounding.
            return RECT{LONG(std::max(0, left - 1) * sourceW / w) & ~1L,
                        LONG(std::max(0, top - 1) * sourceH / h) & ~1L,
                        std::min<LONG>(sourceW, ((std::min(w, w - right + 1) * sourceW + w - 1) / w + 1) & ~1),
                        std::min<LONG>(sourceH, ((std::min(h, h - bottom + 1) * sourceH + h - 1) / h + 1) & ~1)};
        };
        RECT next = bounds(true), visible = bounds(false);
        const RECT old = Bounds(sourceW, sourceH), oldCrop = crop;
        const bool wasMeasured = measured;
        const auto changed = [&]
        {
            return wasMeasured != measured || !Near(old, Bounds(sourceW, sourceH), tolerance) ||
                   !Near(oldCrop, crop, tolerance);
        };
        const auto edges = [&](bool solid)
        {
            return Edges{rows,
                         rr,
                         edge(rows),
                         edge(rr),
                         int(visible.top * h / sourceH) + 1, // without the safety margin
                         int((sourceH - visible.bottom) * h / sourceH) + 1,
                         solid,
                         !solid || settings.keepSubtitles};
        };
        // Text in a bar never changes the crop; the bar is shown over it.
        // Light reaching only a few rows into a bar is compression noise at
        // the picture edge, not text. Each bar is decided on its own.
        const auto protect = [&]
        {
            const int reach = std::max(tolerance, sourceH / 50);
            RECT seen = crop;
            if (settings.keepSubtitles && crop.top - visible.top > reach)
                seen.top = visible.top;
            if (settings.keepSubtitles && visible.bottom - crop.bottom > reach)
                seen.bottom = visible.bottom;
            const bool shown = seen.top != crop.top || seen.bottom != crop.bottom;
            if (shown && (!subtitleProtection || !Near(text, seen, tolerance)))
                text = seen;
            subtitleProtection = shown;
        };
        // Too little picture to measure bars, but maybe outside the crop.
        const auto sparse = [&](const char* verdict)
        {
            report(verdict, next);
            confirmations = 0;
            if (settings.dynamic)
            {
                Follow(edges(false), w, sourceW, sourceH, now);
                protect();
            }
            else
                growSeen = 0;
            return changed();
        };
        if (bright < std::max(16, w * h / 100))
            return sparse("too little picture");
        if (next.left > sourceW * .35 || sourceW - next.right > sourceW * .35 || next.top > sourceH * .35 ||
            sourceH - next.bottom > sourceH * .35 || next.right - next.left < sourceW / 3 ||
            next.bottom - next.top < sourceH / 3)
        {
            return sparse("implausible bounds");
        }
        // Sparse title cards and small illuminated objects do not establish
        // movie boundaries. Require substantial picture coverage on both axes.
        // Keep the known crop through ambiguous frames instead of cropping text.
        const int contentW = std::max(1, int(next.right - next.left) * w / sourceW);
        const int contentH = std::max(1, int(next.bottom - next.top) * h / sourceH);
        if (*std::max_element(rows.begin(), rows.end()) < contentW * .65 ||
            *std::max_element(cols.begin(), cols.end()) < contentH * .65)
        {
            return sparse("sparse picture");
        }
        // A picture fills its bounds; text on black (end credits, title cards)
        // spans a wide box but lights only part of it, even when the probe
        // downscale blurs its lines into near-solid rows.
        {
            // The lit width counts here (4:3 between side bars), not the crop.
            const int top = edge(rows), bottom = edge(rr), litLeft = edge(cols), litRight = edge(cc);
            long long lit = 0;
            for (int y = top; y < h - bottom; ++y)
                lit += rows[y];
            const double area = double(std::max(1, w - litLeft - litRight)) * std::max(1, h - top - bottom);
            // Measured: film frames, dark scenes included, fill >= 0.5 of their
            // bounds; end credits 0.15-0.25.
            if (lit < area * .4)
            {
                return sparse("low fill");
            }
        }
        if (settings.dynamic)
        {
            bowed = Bowed(pixels, w, h, pitch, limit, edge(rows), edge(rr));
            Follow(edges(true), w, sourceW, sourceH, now);
        }
        else if (!Measure(next, tolerance, now))
        {
            lastGood = now;
            report("waiting for confirmation", next);
            return false;
        }
        lastGood = now;
        protect();
        report(subtitleProtection ? "subtitle protection" : "bars", Bounds(sourceW, sourceH));
        return changed();
    }
};
