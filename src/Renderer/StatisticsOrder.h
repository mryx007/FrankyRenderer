#pragma once
// The fixed order of the Ctrl+J statistics. The rows are written where their
// values are known; this sorts the finished text into its sections and order.
// A row the table does not name stays in its section, after the row before it.
#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

namespace StatisticsOrder
{
struct Place
{
    const wchar_t *from, *label, *to;
};

// from: the section the row is written in; to: where it is shown.
inline constexpr Place Table[] = {
    {L"Display", L"Signal", L"Display"},
    {L"Display", L"Output", L"Display"},
    {L"Display", L"Window", L"Display"},
    {L"Display", L"HDR output", L"Display"},
    {L"Video", L"Source", L"Video"},
    {L"Video", L"Format", L"Video"},
    {L"Video", L"HDR", L"Video"},
    {L"Video", L"HDR10+", L"Video"},
    {L"Video", L"Bitrate", L"Video"},
    {L"Video", L"Timing", L"Video"},
    {L"Video", L"Size", L"Video"},
    {L"Processing", L"Black bars", L"Video"},
    {L"Video", L"Crop", L"Video"},
    {L"Processing", L"Anamorphic", L"Video"},
    {L"Video", L"Color", L"Video"},
    {L"Video", L"Gamma", L"Video"},
    {L"Video", L"Dolby Vision", L"Video"},
    {L"Video", L"Output", L"Video"},
    {L"Video", L"Peak", L"Video"},
    {L"Audio", L"Input", L"Audio"},
    {L"Audio", L"Output", L"Audio"},
    {L"Processing", L"Profile", L"Processing"},
    {L"Processing", L"Deinterlacing", L"Processing"},
    {L"Processing", L"Chroma", L"Processing"},
    {L"Processing", L"Image", L"Processing"},
    {L"Video", L"Tone mapping", L"Processing"},
    {L"Processing", L"Shaders", L"Processing"},
    {L"Processing", L"Debanding", L"Processing"},
    {L"Processing", L"Sharpening", L"Processing"},
    {L"Processing", L"RTX Video", L"Processing"},
    {L"Processing", L"Smooth motion", L"Processing"},
    {L"Processing", L"3D LUT", L"Processing"},
    {L"Performance", L"GPU", L"Performance"},
    {L"Processing", L"Transfer", L"Performance"},
    {L"Performance", L"Render", L"Performance"},
    {L"Performance", L"Load", L"Performance"},
    {L"Performance", L"CPU peak work", L"Performance"},
    {L"Performance", L"Present", L"Performance"},
    {L"Performance", L"Queue", L"Performance"},
    {L"Performance", L"Buffers", L"Performance"},
    {L"Video", L"Clock", L"Performance"},
    {L"Performance", L"DXGI timing", L"Performance"},
    {L"Performance", L"Drops", L"Performance"},
};

inline constexpr const wchar_t* Sections[] = {L"Display", L"Video", L"Audio", L"Processing", L"Performance"};

// Statistics markup: "\x01Title" starts a section, "label\tvalue" is a row;
// a line without a label (or without a tab) belongs to the row before it.
inline std::wstring Arrange(const std::wstring& text)
{
    struct Item
    {
        std::wstring section, lines;
        double rank = 0;
    };

    std::vector<std::wstring> seen; // sections in their written order
    std::vector<Item> items;
    std::wstring section;
    double previous = -1;
    bool open = false; // a row of this section takes following lines
    for (size_t at = 0; at <= text.size();)
    {
        auto end = text.find(L'\n', at);
        if (end == std::wstring::npos)
            end = text.size();
        const auto line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line[0] == L'\x01')
        {
            section = line.substr(1);
            seen.push_back(section);
            previous = -1;
            open = false;
            continue;
        }
        if (line.empty())
            continue;
        const auto tab = line.find(L'\t');
        const auto label = tab == std::wstring::npos ? std::wstring() : line.substr(0, tab);
        if (label.empty() && open)
        {
            items.back().lines += L"\n" + line;
            continue;
        }
        Item item{section, line, previous + 1e-3};
        for (size_t i = 0; i < std::size(Table); ++i)
            if (section == Table[i].from && label == Table[i].label)
            {
                item.section = Table[i].to;
                item.rank = double(i);
                break;
            }
        previous = item.rank;
        items.push_back(std::move(item));
        open = true;
    }
    std::vector<std::wstring> order(std::begin(Sections), std::end(Sections));
    for (const auto& name : seen)
        if (std::find(order.begin(), order.end(), name) == order.end())
            order.push_back(name);
    std::wstring out;
    // Lines before the first heading stay first.
    for (const auto& item : items)
        if (item.section.empty())
            out += (out.empty() ? L"" : L"\n") + item.lines;
    for (const auto& name : order)
    {
        std::vector<const Item*> rows;
        for (const auto& item : items)
            if (item.section == name)
                rows.push_back(&item);
        const bool written = std::find(seen.begin(), seen.end(), name) != seen.end();
        if (!written && rows.empty())
            continue;
        std::stable_sort(rows.begin(), rows.end(), [](const Item* a, const Item* b) { return a->rank < b->rank; });
        out += (out.empty() ? L"" : L"\n") + std::wstring(1, L'\x01') + name;
        for (const auto* row : rows)
            out += L"\n" + row->lines;
    }
    return out;
}
} // namespace StatisticsOrder
