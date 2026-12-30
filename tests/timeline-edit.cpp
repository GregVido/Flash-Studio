// Builds all fixtures in memory. In an x64 VS developer shell after a Release build:
// cl /std:c++20 /utf-8 /EHsc /MT /I src\FlashCore /Foartifacts\ /Feartifacts\timeline-edit.exe tests\timeline-edit.cpp artifacts\bin\x64\Release\FlashCore\FlashCore.lib user32.lib
#include "ResourceEditing.hpp"
#include "TimelineData.hpp"
#include <cassert>
#include <iostream>

using namespace flash;

static Movie reopen(const Movie& movie) { return Movie::parse(movie.uncompressed()); }

static void check_timeline(bool nested)
{
    auto shape = create_shape(Movie::create({}, true), ShapePreset::rectangle, 90, 40, {255, 75, 35, 255});
    const auto id = *shape.movie.tags()[shape.tag].character_id;
    auto clip = create_sprite(shape.movie);
    const auto symbol = nested ? std::optional(clip.tag) : std::nullopt;
    auto source = place_timeline_character(clip.movie, symbol, 1, id, 100, 50, "box");
    auto movie = append_timeline_frames(source.movie, symbol, 5, false).movie;
    const auto original = edit_frame_preview(movie, symbol, 1).instances.at(0);
    std::vector<std::size_t> positions;
    const timeline::Retime move{original.depth, 1, 3};
    auto moved = reopen(timeline::retime(movie, symbol, {&move, 1}, positions));
    assert(edit_frame_preview(moved, symbol, 2).instances.empty());
    assert(edit_frame_preview(moved, symbol, 3).instances.at(0).name == "box");
    for (std::size_t i = 0; i < movie.tags().size(); ++i)
        assert(movie.tags()[i].code == moved.tags().at(positions.at(i)).code);
    const timeline::Retime back{original.depth, 3, 1};
    auto restored = reopen(timeline::retime(moved, symbol, {&back, 1}, positions));
    assert(edit_frame_preview(restored, symbol, 2).instances.at(0).x == original.x);
    const timeline::Retime beyond{original.depth, 1, 8};
    auto extended = reopen(timeline::retime(restored, symbol, {&beyond, 1}, positions));
    assert(frame_count(extended, symbol) == 8);
    assert(edit_frame_preview(extended, symbol, 7).instances.empty());
    assert(edit_frame_preview(extended, symbol, 8).instances.at(0).name == "box");
    for (std::size_t i = 0; i < restored.tags().size(); ++i)
        assert(restored.tags()[i].code == extended.tags().at(positions.at(i)).code);
    std::vector<SpriteInstanceEdit> continuation;
    for (unsigned n = 6; n <= 8; ++n)
    {
        SpriteInstanceEdit edit{n, original.depth};
        edit.motion = true;
        if (n > 6) edit.character = id;
        edit.position = {int(n * 90), 40};
        continuation.push_back(edit);
    }
    auto longer = timeline::extend_motion(restored, symbol, 3, continuation);
    auto continued = reopen(replace_timeline_frames(longer.movie, symbol, continuation, positions));
    assert(edit_frame_preview(continued, symbol, 8).instances.at(0).name == "box");
    assert(edit_frame_preview(continued, symbol, 9).instances.empty());
    const timeline::Retime drop{original.depth, 0, 0};
    auto empty = reopen(timeline::retime(moved, symbol, {&drop, 1}, positions));
    assert(edit_frame_preview(empty, symbol, 6).instances.empty());
    assert(empty.character(id));
    std::vector<SpriteInstanceEdit> tween;
    for (unsigned n = 1; n <= 5; ++n)
    {
        SpriteInstanceEdit edit{n, 6};
        edit.motion = true;
        edit.character = id;
        edit.position = {int(n * 120), -50};
        edit.matrix = {0, 1, -1, 0};
        tween.push_back(edit);
    }
    auto animated = reopen(replace_timeline_frames(empty, symbol, tween, positions));
    unsigned starts = 0;
    timeline::visit_placements(animated, symbol, [&](unsigned, unsigned, const timeline::Instance& item)
    {
        if (item.id) { assert(item.id == id); ++starts; }
    }, nullptr);
    assert(starts == 5);
    unsigned placements = 0;
    for (std::size_t i = 0; i < animated.tags().size(); ++i)
        if (animated.tags()[i].code == 26 && (animated.data(i).front() & 2)) ++placements;
    assert(placements == 1); // Subsequent updates must not restart a nested clip.
    for (unsigned n = 1; n <= 5; ++n)
    {
        auto instance = edit_frame_preview(animated, symbol, n).instances.at(0);
        assert(instance.depth == 6 && instance.x == int(n * 120) && instance.y == -50);
        assert(instance.matrix[1] == 1 && instance.matrix[2] == -1);
    }
    assert(edit_frame_preview(animated, symbol, 6).instances.empty());
    const timeline::Retime crossing{6, 1, 4};
    try { (void)timeline::retime(animated, symbol, {&crossing, 1}, positions); assert(false); }
    catch (const std::runtime_error&) {}
}

static void check_button(bool modern)
{
    auto shape = create_shape(Movie::create({}, false), ShapePreset::ellipse, 48, 48, {70, 180, 90, 255});
    const auto id = *shape.movie.tags()[shape.tag].character_id;
    // One shared record for all states, plus an action block after the terminator.
    Bytes data{2, 0};
    if (modern) data.insert(data.end(), {0, 0, 0});
    data.insert(data.end(), {static_cast<std::uint8_t>(modern ? 31 : 15), static_cast<std::uint8_t>(id), 0, 1, 0, 0});
    // Identity CXFORM, one red GlowFilter, radius 5 on each axis, strength 1, two passes.
    if (modern) data.insert(data.end(), {0, 1, 2, 255, 0, 0, 255, 0, 0, 5, 0, 0, 0, 5, 0, 0, 1, 34});
    data.push_back(0);
    if (modern) data[3] = static_cast<std::uint8_t>(data.size() - 3);
    const Bytes actions = modern ? Bytes{0, 0, 8, 0, 7, 0} : Bytes{7, 0};
    data.insert(data.end(), actions.begin(), actions.end());
    auto base = shape.movie.insert_root_tag(shape.tag + 1, modern ? 34 : 7, data);
    const auto index = *base.character(2);
    std::vector<SpriteInstanceEdit> edits{{2, 1}, {3, 1}, {4, 2}};
    edits[0].position = {640, 100};
    edits[1].remove = true;
    edits[2].character = id;
    std::vector<std::size_t> positions;
    auto result = reopen(replace_timeline_frames(base, index, edits, positions));
    assert(edit_frame_preview(result, index, 1).instances.at(0).x == 0);
    assert(edit_frame_preview(result, index, 2).instances.at(0).x == 640);
    assert(edit_frame_preview(result, index, 3).instances.empty());
    assert(edit_frame_preview(result, index, 4).instances.size() == 2);
    const auto bytes = result.data(index);
    assert(std::equal(actions.begin(), actions.end(), bytes.end() - actions.size()));
    if (modern)
    {
        assert(3 + bytes[3] + 256 * bytes[4] == bytes.size() - actions.size());
        const auto over = edit_frame_preview(result, index, 2);
        const auto& svg = over.preview.image.bytes;
        assert(std::string(svg.begin(), svg.end()).find("data:image/png;base64,") != std::string::npos);
        const auto hit = edit_frame_preview(result, index, 4);
        const auto& area = hit.preview.image.bytes;
        assert(std::string(area.begin(), area.end()).find("data:image/png;base64,") == std::string::npos);
    }
}

int main()
{
    check_timeline(false);
    check_timeline(true);
    check_button(false);
    check_button(true);
    std::cout << "Stage, clips, layer edits, tween continuity and both button formats passed.\n";
}
