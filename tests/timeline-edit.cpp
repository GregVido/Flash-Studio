// Builds all fixtures in memory. In an x64 VS developer shell after a Release build:
// cl /std:c++20 /utf-8 /EHsc /MT /I src\FlashCore /Foartifacts\ /Feartifacts\timeline-edit.exe tests\timeline-edit.cpp artifacts\bin\x64\Release\FlashCore\FlashCore.lib user32.lib
#include "ResourceEditing.hpp"
#include "ShapeEditing.hpp"
#include "TimelineData.hpp"
#include <algorithm>
#include <cassert>
#include <cstring>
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

static void check_effects(bool nested)
{
    const auto shape = create_shape(Movie::create({}, true), ShapePreset::rectangle, 110, 30, {40, 130, 170, 255});
    const auto clip = create_sprite(shape.movie);
    const auto target = nested ? std::optional(clip.tag) : std::nullopt;
    const auto movie = nested ? clip.movie : shape.movie;
    auto film = place_timeline_character(movie, target, 1, 1, 450, 820, "visible").movie;
    film = append_timeline_frames(film, target, 6, false).movie;
    const Bytes blur{1,1, 0,0,6,0, 0,0,4,0, 16};
    const auto depth = edit_frame_preview(film, target, 1).instances.at(0).depth;
    std::vector<std::size_t> remap;
    std::vector<SpriteInstanceEdit> edits;
    for (unsigned n = 2; n <= 5; ++n)
    {
        SpriteInstanceEdit edit{n,depth};
        timeline::ColorTransform tint;
        tint.multiplier = {128, 256, -24, int(n-2)*80};
        tint.addition = {42, -50, 20, 0};
        timeline::set_effects(edit,tint,blur,n<4 ? 3 : 8,film.header().version);
        edits.push_back(edit);
    }
    const auto result = reopen(replace_timeline_frames(film,target,edits,remap));
    const auto verify = [&](const Movie& saved,bool reset)
    {
        const auto tracks = timeline::tracks(saved,target);
        const auto& keys = tracks.back().keys;
        for (unsigned n=1; n<=7; ++n)
        {
            const auto& key = *std::prev(std::upper_bound(keys.begin(),keys.end(),n,
                [](unsigned frame,const auto& k){ return frame < k.frame; }));
            const bool styled = n>=2 && n<=5 && !(reset && n==3);
            assert(key.transform.x==450 && key.transform.y==820 && key.name=="visible");
            if (styled)
            {
                assert(key.color.multiplier[3]==int(n-2)*80 && key.color.multiplier[2]==-24);
                assert(key.color.addition[1]==-50 && key.blend==(n<4?3u:8u));
                assert(key.filters && *key.filters==blur);
            }
            else assert(key.color==timeline::ColorTransform{} && key.blend<=1 && (!key.filters || *key.filters==Bytes{0}));
            assert(timeline::raw_frame(saved,target,n).instances.at(0).age==n-1);
        }
    };
    verify(result,false);
    const auto raw=timeline::raw_frame(result,target,2);
    const auto& bytes=raw.preview.image.bytes;
    assert(std::string(bytes.begin(),bytes.end()).find("data-depth")!=std::string::npos);
    SpriteInstanceEdit clear{3,depth};
    timeline::set_effects(clear,{}, {},1,10);
    verify(reopen(replace_timeline_frames(result,target,{&clear,1},remap)),true);

    // An appearance-only tween can outlast the source timeline. The added
    // poses must keep the original placement alive and retain its name.
    std::vector<SpriteInstanceEdit> extension;
    for (unsigned n=7; n<=9; ++n)
    {
        SpriteInstanceEdit edit{n,depth};
        edit.motion=true;
        if (n>7)
        {
            edit.character=1;
            edit.position={450,820};
        }
        timeline::ColorTransform tint;
        tint.multiplier[3]=256-int(n-7)*64;
        timeline::set_effects(edit,tint,blur,4,film.header().version);
        extension.push_back(edit);
    }
    const auto longer=timeline::extend_motion(result,target,2,extension);
    const auto saved=reopen(replace_timeline_frames(longer.movie,target,extension,remap));
    const auto tracks=timeline::tracks(saved,target);
    const auto& finalKey=tracks.back().keys.back();
    assert(finalKey.frame==9 && finalKey.color.multiplier[3]==128 && finalKey.blend==4);
    assert(finalKey.filters && *finalKey.filters==blur && finalKey.name=="visible");
    assert(timeline::raw_frame(saved,target,9).instances.at(0).age==8);

    const auto reject = [&](Bytes filters,unsigned blend,unsigned version)
    {
        try { timeline::set_effects(clear,{},filters,blend,version); }
        catch (const std::runtime_error&) { return true; }
        return false;
    };
    assert(reject({1,1},1,10) && reject({0,0},1,10) && reject({},15,10) && reject(blur,1,7));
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
    {
        SpriteInstanceEdit tint{2,1};
        timeline::ColorTransform cx;
        cx.addition[0]=-100;
        const Bytes blur{1,1, 0,0,4,0, 0,0,3,0, 8};
        timeline::set_effects(tint,cx,blur,4,base.header().version);
        std::vector<std::size_t> remap;
        const auto updated = reopen(replace_timeline_frames(base,index,{&tint,1},remap));
        const auto rows = timeline::tracks(updated,index);
        const auto& over=rows.back().keys.at(1);
        assert(over.blend==4 && over.color==cx && over.filters && *over.filters==blur);
        assert(rows.back().keys.at(0).blend==0 && rows.back().keys.at(2).blend==0);
        const auto out=updated.data(index);
        assert(updated.tags()[index].code==34 && std::equal(actions.begin(),actions.end(),out.end()-actions.size()));
        assert(3 + out[3] + 256*out[4] == out.size() - 6);
    }
    {
        const std::array copies{SymbolDraft{3, "Button copy", true, copy_symbol(base, 2)},
            SymbolDraft{4, "Shape copy", false, copy_symbol(base, id)}};
        const auto cloned = reopen(declare_symbols(base, copies));
        const auto button = *cloned.character(3);
        const auto raw = cloned.data(button);
        assert(std::equal(raw.begin() + 2, raw.end(), data.begin() + 2, data.end()));
        SpriteInstanceEdit swap{2, 1};
        swap.character = 4;
        swap.replace = true;
        const timeline::CopySource source{2, 1, 0};
        timeline::copy_styles(cloned, button, {&source, 1}, {&swap, 1});
        std::vector<std::size_t> remap;
        const auto changed = reopen(replace_timeline_frames(cloned, button, {&swap, 1}, remap));
        assert(edit_frame_preview(changed, changed.character(2), 2).instances.at(0).character == id);
        assert(edit_frame_preview(changed, changed.character(3), 2).instances.at(0).character == 4);
        assert(edit_frame_preview(changed, changed.character(3), 1).instances.at(0).character == id);
        if (modern)
        {
            const auto original = timeline::copy_preview(cloned, button, 2, 1, 4);
            const auto saved = timeline::copy_preview(changed, changed.character(3), 2, 1, 4);
            assert(std::string(original.bytes.begin(), original.bytes.end()).find("data:image/png;base64,") != std::string::npos);
            assert(saved.bytes == original.bytes);
        }
    }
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
        SpriteInstanceEdit copy{2, 2};
        copy.character = id;
        copy.position = {120, 90};
        const timeline::CopySource source{1, 1, 0};
        timeline::copy_styles(base, index, {&source, 1}, {&copy, 1});
        const auto thumb = timeline::copy_preview(base, index, source.frame, source.depth, id);
        assert(std::string(thumb.bytes.begin(), thumb.bytes.end()).find("data:image/png;base64,") != std::string::npos);
        const auto dup = reopen(replace_timeline_frames(base, index, {&copy, 1}, positions));
        const std::array reversed{1u, 2u};
        const auto reordered = reopen(timeline::reorder(dup, index, reversed));
        const auto preview = edit_frame_preview(reordered, index, 2);
        assert(preview.instances.at(0).x == 120);
        const auto& image = preview.preview.image.bytes;
        const std::string markup(image.begin(), image.end());
        const auto first = markup.find("data:image/png;base64,");
        assert(first != std::string::npos && markup.find("data:image/png;base64,", first + 1) != std::string::npos);
        assert(edit_frame_preview(reordered, index, 1).instances.size() == 1);
        // Replacing a button record must not inherit its old filter a second time.
        SpriteInstanceEdit replacement{2, 1};
        replacement.character = id;
        replacement.replace = true;
        const auto clean = reopen(replace_timeline_frames(base, index, {&replacement, 1}, positions));
        const auto clean_state = edit_frame_preview(clean, index, 2);
        const auto& plain = clean_state.preview.image.bytes;
        assert(std::string(plain.begin(), plain.end()).find("data:image/png;base64,") == std::string::npos);
        const auto untouched = edit_frame_preview(clean, index, 1);
        const auto& glow = untouched.preview.image.bytes;
        assert(std::string(glow.begin(), glow.end()).find("data:image/png;base64,") != std::string::npos);
    }
}

static void check_layers_and_morphs(bool nested)
{
    auto rect = create_shape(Movie::create({}, true), ShapePreset::rectangle, 120, 80, {255, 0, 0, 255});
    const auto a = *rect.movie.tags()[rect.tag].character_id;
    auto oval = create_shape(rect.movie, ShapePreset::ellipse, 90, 90, {0, 80, 255, 255});
    const auto b = *oval.movie.tags()[oval.tag].character_id;
    auto clip = create_sprite(oval.movie);
    const auto symbol = nested ? std::optional(clip.tag) : std::nullopt;
    auto first = place_timeline_character(clip.movie, symbol, 1, a, 100, 50, "base");
    auto second = place_timeline_character(first.movie, symbol, 1, b, 40, 35, "top");
    auto source = append_timeline_frames(second.movie, symbol, 5, false).movie;
    const auto items = edit_frame_preview(source, symbol, 1).instances;
    assert(items.size() == 2);
    const auto depth = items[0].depth;
    std::vector<std::size_t> mapping;
    // Distribute a held pair on a single frame. Interleave new tracks with
    // their originals and check the stacking order on both sides of the edit.
    const unsigned top = items[1].depth;
    std::array distribution{SpriteInstanceEdit{2,depth}, SpriteInstanceEdit{2,top},
        SpriteInstanceEdit{2,top+1}, SpriteInstanceEdit{2,top+2}};
    for (unsigned j = 0; j < 2; ++j)
    {
        distribution[j].remove = true;
        auto& copy = distribution[j+2];
        copy.character = items[j].character;
        copy.name = items[j].name;
        copy.position = {items[j].x, items[j].y};
        copy.matrix = items[j].matrix;
    }
    const auto separate = replace_timeline_frames(source, symbol, distribution, mapping);
    const std::array rows{top+2,top,top+1,depth};
    const auto distributed = reopen(timeline::reorder(separate, symbol, rows));
    for (unsigned n : {1u,2u,3u})
    {
        const auto objects = edit_frame_preview(distributed, symbol, n).instances;
        assert(objects.size() == 2);
        assert(objects.front().depth == (n == 2 ? top : depth));
        assert(objects.back().depth == (n == 2 ? top+2 : top+1));
        for (unsigned j = 0; j < 2; ++j)
        {
            assert(objects[j].character == items[j].character && objects[j].name == items[j].name);
            assert(objects[j].x == items[j].x && objects[j].y == items[j].y);
        }
    }
    const std::array group{timeline::Retime{depth, 1, 3}, timeline::Retime{items[1].depth, 1, 3}};
    const auto shifted = reopen(timeline::retime(source, symbol, group, mapping));
    assert(edit_frame_preview(shifted, symbol, 2).instances.empty());
    const auto shifted_items = edit_frame_preview(shifted, symbol, 3).instances;
    assert(shifted_items.size() == 2);
    assert(shifted_items.at(0).name == "base" && shifted_items.at(1).name == "top");
    const std::array back{timeline::Retime{depth, 3, 1}, timeline::Retime{items[1].depth, 3, 1}};
    const auto returned = reopen(timeline::retime(shifted, symbol, back, mapping));
    assert(edit_frame_preview(returned, symbol, 1).instances.size() == 2);
    const std::array reversed{depth, items[1].depth};
    auto swapped = reopen(timeline::reorder(source, symbol, reversed));
    assert(edit_frame_preview(swapped, symbol, 4).instances.at(0).character == b);
    assert(edit_frame_preview(swapped, symbol, 4).instances.at(1).name == "base");
    const timeline::Mask clip_range{depth, items[1].depth};
    const auto clipped = reopen(timeline::set_masks(source, symbol, {&clip_range, 1}));
    assert(edit_frame_preview(clipped, symbol, 5).instances.at(0).mask);
    auto preview = render_frame(clipped, 3, symbol);
    const std::string svg(preview.image.bytes.begin(), preview.image.bytes.end());
    assert(svg.find("clip-path=") != std::string::npos);
    if (nested)
    {
        // Check the actual Direct2D render. A grouped clipPath can silently
        // hide the entire oval even when the SVG markup looks correct.
        const auto bmp = convert_image(preview.image, L".bmp").bytes;
        const auto field = [&](size_t offset) {
            std::uint32_t value{};
            assert(offset + sizeof(value) <= bmp.size());
            std::memcpy(&value, bmp.data() + offset, sizeof(value));
            return value;
        };
        assert(field(18) == 90 && field(22) == 90 && bmp.at(28) == 32);
        const auto pixel = [&](unsigned x, unsigned y) {
            return field(field(10) + ((89 - y) * 90 + x) * 4);
        };
        assert(pixel(45, 45) == 0xff0050ff);
        assert((pixel(45, 85) >> 24) == 0);
        assert((pixel(1, 45) >> 24) == 0);
    }
    const timeline::Mask release{depth, 0};
    const auto unmasked = reopen(timeline::set_masks(clipped, symbol, {&release, 1}));
    assert(!edit_frame_preview(unmasked, symbol, 5).instances.at(0).mask);
    assert(edit_frame_preview(unmasked, symbol, 5).instances.at(0).name == "base");
    assert(source.tags().size() == unmasked.tags().size());
    for (std::size_t i = 0; i < source.tags().size(); ++i)
        assert(std::ranges::equal(source.data(i), unmasked.data(i)));
    if (!nested)
    {
        // Moving the mask above its child would expose content.
        const auto top = items[1].depth;
        const Bytes mask{0x41, static_cast<std::uint8_t>(depth), 0, static_cast<std::uint8_t>(top), 0};
        std::size_t marker = 0;
        while (source.tags().at(marker).code != 1) marker = source.tags()[marker].next_sibling;
        const auto masked = source.insert_root_tag(marker, 26, mask);
        try { (void)timeline::reorder(masked, symbol, reversed); assert(false); }
        catch (const std::runtime_error&) {}
    }
    std::vector<SpriteInstanceEdit> edits;
    for (unsigned i = 0; i <= 2; ++i)
    {
        SpriteInstanceEdit edit{i + 2, depth};
        edit.position = {int(i * 500), 0};
        edit.matrix = {1, 0, 0, 1};
        edit.character = a;
        edit.motion = edit.replace = true;
        edit.morph_target = b;
        edit.ratio = (i * 65535 + 1) / 2;
        edits.push_back(edit);
    }
    std::vector<std::size_t> positions;
    const auto result = reopen(replace_timeline_frames(source, symbol, edits, positions));
    auto target = symbol;
    if (target) target = positions.at(*target);
    assert(positions.size() == source.tags().size());
    assert(edit_frame_preview(result, target, 1).instances.at(0).name == "base");
    const auto middle = edit_frame_preview(result, target, 3);
    assert(middle.preview.omitted == 0);
    const auto id = middle.instances.at(0).character;
    assert(id != a && id != b);
    const auto tag = *result.character(id);
    assert(result.tags()[tag].code == 84);
    const auto mixed = read_morph_drawing(84, result.data(tag), 32768);
    assert(mixed.edges.size() == 8);
    assert(mixed.fills[1].color[2] == 128);
    assert(mixed.edges[0].control);
    unsigned keys = 0;
    timeline::visit_placements(result, target, [&](unsigned, unsigned, const timeline::Instance& instance)
    {
        if (instance.id == id)
        {
            assert(instance.ratio == (keys * 65535 + 1) / 2);
            ++keys;
        }
    }, nullptr);
    assert(keys == 3);
    const auto animated_mask = reopen(timeline::set_masks(result, target, {&clip_range, 1}));
    for (unsigned frame = 1; frame <= 6; ++frame)
    {
        const auto instance = edit_frame_preview(animated_mask, target, frame).instances.at(0);
        assert(instance.mask);
        assert(instance.character == (frame >= 2 && frame <= 4 ? id : a));
        const auto rendered = render_frame(animated_mask, frame, target);
        assert(rendered.omitted == 0);
        const std::string markup(rendered.image.bytes.begin(), rendered.image.bytes.end());
        assert(markup.find("clip-path=") != std::string::npos);
    }
    const auto released = reopen(timeline::set_masks(animated_mask, target, {&release, 1}));
    assert(result.tags().size() == released.tags().size());
    for (std::size_t i = 0; i < result.tags().size(); ++i)
        assert(std::ranges::equal(result.data(i), released.data(i)));
    const auto restored = edit_frame_preview(result, target, 5).instances.at(0);
    assert(restored.character == a && restored.name == "base");
    SpriteInstanceEdit paste{5, depth};
    paste.character = b;
    paste.replace = true;
    paste.position = {250, 400};
    const timeline::CopySource copied{1, items[1].depth, 0};
    timeline::copy_styles(result, target, {&copied, 1}, {&paste, 1});
    auto pasted = reopen(replace_timeline_frames(result, target, {&paste, 1}, positions));
    assert(edit_frame_preview(pasted, target, 5).instances.at(0).character == b);
    assert(edit_frame_preview(pasted, target, 6).instances.at(0).character == a);
}


static void check_nested_instances()
{
    const auto shape = create_shape(Movie::create({}, true), ShapePreset::ellipse, 48, 48, {255, 115, 22, 255});
    const auto disk = *shape.movie.tags()[shape.tag].character_id;
    const auto child = create_sprite(shape.movie);
    const auto id = *child.movie.tags()[child.tag].character_id;
    auto content = place_timeline_character(child.movie, child.tag, 1, disk, 0, 0, "left").movie;
    content = place_timeline_character(content, content.character(id), 1, disk, 1440, 0, "right").movie;
    content = append_timeline_frames(content, content.character(id), 3, false).movie;
    const auto parent = create_sprite(content);
    const auto holder = *parent.movie.tags()[parent.tag].character_id;
    auto film = place_timeline_character(parent.movie, parent.tag, 1, id, 100, 200, "satellite").movie;
    film = append_timeline_frames(film, film.character(holder), 7, false).movie;
    film = place_timeline_character(film, film.character(holder), 2, id, 3400, 1700, "other").movie;
    const auto before = edit_frame_preview(film, film.character(holder), 4).instances;
    assert(before.size() == 2 && before[0].age == 3 && before[1].age == 2);
    {
        const SymbolDraft copy{4, "Orbit", false, copy_symbol(film, id)};
        const auto cloned = reopen(declare_symbols(film, {&copy, 1}));
        const auto raw = cloned.data(*cloned.character(4)), original = cloned.data(*cloned.character(id));
        assert(std::equal(raw.begin() + 2, raw.end(), original.begin() + 2, original.end()));
        SpriteInstanceEdit childEdit{2, 1};
        childEdit.position = {45, 70};
        std::vector<std::size_t> positions;
        auto modified = replace_timeline_frames(cloned, cloned.character(4), {&childEdit, 1}, positions);
        std::vector<SpriteInstanceEdit> swaps;
        for (unsigned n = 3; n <= 6; ++n)
        {
            SpriteInstanceEdit swap{n, before[0].depth};
            swap.character = 4;
            swap.replace = swap.motion = true;
            swap.position = {100, 200};
            swap.matrix = {-1, .25, .5, 2};
            swap.name = "satellite";
            swaps.push_back(swap);
        }
        const auto saved = reopen(replace_timeline_frames(modified, modified.character(holder), swaps, positions));
        assert(edit_frame_preview(saved, saved.character(4), 2).instances[0].x == 45);
        assert(edit_frame_preview(saved, saved.character(id), 2).instances[0].x == 0);
        for (unsigned n = 1; n <= 8; ++n)
        {
            const auto row = edit_frame_preview(saved, saved.character(holder), n).instances;
            const bool inside = n >= 3 && n <= 6;
            assert(row[0].character == (inside ? 4 : id) && row[0].name == "satellite");
            assert(row[0].x == 100 && row[0].y == 200 && row[0].matrix[0] == (inside ? -1 : 1));
            if (inside) assert(row[0].age == n - 3 && row[0].matrix[1] == .25 && row[0].matrix[2] == .5);
            if (n >= 2) assert(row[1].character == id && row[1].age == n - 2 && row[1].x == 3400);
        }
    }
    const auto pair = edit_frame_preview(film, film.character(id), 3).instances;
    std::vector<SpriteInstanceEdit> edits;
    for (const auto& item : pair)
    {
        SpriteInstanceEdit edit{3, item.depth};
        edit.position = {960, item.x + 480};
        edit.matrix = {0, 1, -1, 0};
        edits.push_back(edit);
    }
    std::vector<std::size_t> remap;
    auto updated = replace_timeline_frames(film, film.character(id), edits, remap);
    assert(updated.character(holder) == remap.at(*film.character(holder)));
    SpriteInstanceEdit translated{4, before[0].depth};
    translated.position = {500, 300};
    const auto saved = reopen(replace_timeline_frames(updated, updated.character(holder), {&translated, 1}, remap));
    const auto instances = edit_frame_preview(saved, saved.character(holder), 4).instances;
    assert(instances[0].character == id && instances[1].character == id);
    assert(instances[0].x == 500 && instances[1].x == before[1].x);
    const auto turned = edit_frame_preview(saved, saved.character(id), 3).instances;
    assert(turned.size() == 2 && turned[0].matrix[1] == 1 && turned[1].matrix[2] == -1);
    assert(turned[1].y - turned[0].y == 1440);
    assert(edit_frame_preview(saved, saved.character(id), 4).instances[1].x == 1440);
}

static void check_symbol_conversion(bool as3)
{
    const auto shape = create_shape(Movie::create({}, as3), ShapePreset::ellipse, 48, 48, {240, 110, 22, 255});
    const auto disk = *shape.movie.tags()[shape.tag].character_id;
    auto film = place_timeline_character(shape.movie, {}, 1, disk, 100, 200, "left").movie;
    film = place_timeline_character(film, {}, 1, disk, 1700, 100, "right").movie;
    film = append_timeline_frames(film, {}, 2, false).movie;
    const unsigned clip = available_character_ranges(film).front().first;
    const unsigned button = clip + 1;
    const std::array drafts{SymbolDraft{clip,"Orbit",false}, SymbolDraft{button,"Launch",true}};
    film = declare_symbols(film, drafts);
    assert(available_character_id(film) == button + 1);
    bool rejected = false;
    try { (void)declare_symbols(film, drafts); }
    catch (const std::runtime_error&) { rejected = true; }
    assert(rejected);

    std::vector<std::size_t> positions;
    std::array children{SpriteInstanceEdit{1,1},SpriteInstanceEdit{1,2}};
    children[0].position = {-800, 50};
    children[1].position = {800, -50};
    children[0].character = children[1].character = disk;
    children[0].name = "left";
    children[1].name = "right";
    children[1].matrix = {0, 1, -1, 0};
    film = replace_timeline_frames(film, film.character(clip), children, positions);
    std::vector<SpriteInstanceEdit> states;
    for (unsigned n = 1; n <= 4; ++n)
    {
        SpriteInstanceEdit child{n,1};
        child.character = clip;
        child.position = {n == 2 ? 80 : 0, 0};
        states.push_back(child);
    }
    film = replace_timeline_frames(film, film.character(button), states, positions);
    std::array edits{SpriteInstanceEdit{2,1},SpriteInstanceEdit{2,2}};
    edits[0].remove = true;
    edits[1].character = button;
    edits[1].position = {900,150};
    edits[1].replace = true;
    film = reopen(replace_timeline_frames(film, {}, edits, positions));
    const auto c = *film.character(clip), b = *film.character(button);
    assert(c < b && film.tags()[c].name == "Orbit" && film.tags()[b].name == "Launch");
    assert(!export_identifier(film, clip) && !export_identifier(film, button));
    for (unsigned n = 1; n <= 4; ++n)
    {
        const auto state = edit_frame_preview(film, b, n).instances;
        assert(state.size() == 1 && state[0].character == clip && state[0].x == (n == 2 ? 80 : 0));
    }
    const auto parent = edit_frame_preview(film, {}, 2).instances;
    const auto parts = edit_frame_preview(film, c, 1).instances;
    assert(parent.size() == 1 && parent[0].character == button && parts.size() == 2);
    assert(parts[0].name == "left" && parts[1].name == "right" && parts[1].matrix[2] == -1);
    for (const unsigned n : {1u,3u})
    {
        const auto original = edit_frame_preview(film, {}, n).instances;
        assert(original.size() == 2);
        for (std::size_t i = 0; i < parts.size(); ++i)
        {
            assert(parent[0].x + parts[i].x == original[i].x && parent[0].y + parts[i].y == original[i].y);
            assert(parts[i].character == original[i].character && parts[i].name == original[i].name);
        }
    }
}

int main()
{
    check_symbol_conversion(false);
    check_symbol_conversion(true);
    check_nested_instances();
    check_effects(false);
    check_effects(true);
    check_timeline(false);
    check_timeline(true);
    check_button(false);
    check_button(true);
    check_layers_and_morphs(false);
    check_layers_and_morphs(true);
    std::cout << "Stage, clips, layer edits, tween continuity and both button formats passed.\n";
}
