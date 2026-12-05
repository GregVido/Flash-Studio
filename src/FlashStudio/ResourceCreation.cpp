#include "UiStyle.hpp"
#include "../FlashCore/Avm1Editing.hpp"
#include "../FlashCore/ClassEditing.hpp"

#include <algorithm>
#include <cmath>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace studio
{
using namespace ui;
using Windows::Foundation::IInspectable;
namespace
{
ContentDialog creation_dialog(const XamlRoot& root, const wchar_t* title, const wchar_t* submit = L"Créer")
{
    ContentDialog dialog;
    dialog.XamlRoot(root);
    dialog.Title(box_value(tr(title)));
    dialog.PrimaryButtonText(tr(submit));
    dialog.CloseButtonText(tr(L"Annuler"));
    dialog.DefaultButton(ContentDialogButton::Primary);
    return dialog;
}

NumberBox number_field(const wchar_t* title, double value, double minimum, double maximum)
{
    NumberBox field;
    field.Header(box_value(tr(title)));
    field.Minimum(minimum);
    field.Maximum(maximum);
    field.Value(value);
    field.MinWidth(120);
    field.SpinButtonPlacementMode(NumberBoxSpinButtonPlacementMode::Inline);
    return field;
}

unsigned positive_int(const NumberBox& field)
{
    const auto value = field.Value();
    if (!std::isfinite(value) || value != std::trunc(value) || value < field.Minimum() || value > field.Maximum())
        throw std::runtime_error("Saisissez un nombre entier dans les limites indiquées.");
    return static_cast<unsigned>(value);
}

std::int32_t twips(const NumberBox& field)
{
    const auto value = field.Value();
    if (!std::isfinite(value) || value < field.Minimum() || value > field.Maximum())
        throw std::runtime_error("Position d’instance invalide.");
    return static_cast<std::int32_t>(std::lround(value * 20));
}

MenuFlyoutItem command(const wchar_t* title, std::function<void()> run)
{
    MenuFlyoutItem item;
    item.Text(tr(title));
    item.Click([run = std::move(run)](auto&&, auto&&) { run(); });
    return item;
}
}

void Workspace::build_creation_menu()
{
    create_ = DropDownButton();
    create_.Content(icon_label(L'\uE710', tr(L"Créer")));
    create_.IsEnabled(false);
    MenuFlyout menu;
    const auto image = command(L"Importer une image…", [this] { create_resource(Creation::image); });
    const auto bitmap = command(L"Nouveau bitmap…", [this] { create_resource(Creation::bitmap); });
    const auto shape = command(L"Nouvelle forme…", [this] { create_resource(Creation::shape); });
    const auto clip = command(L"Nouveau clip MovieClip", [this] { create_resource(Creation::clip); });
    const auto text = command(L"Nouveau champ de texte…", [this] { create_resource(Creation::text); });
    const auto sound = command(L"Importer un son…", [this] { create_resource(Creation::sound); });
    MenuFlyoutSubItem binary;
    binary.Text(tr(L"Données binaires"));
    binary.Items().Append(command(L"Importer un fichier…", [this] { create_resource(Creation::binary_file); }));
    binary.Items().Append(command(L"Nouvelle ressource binaire vide", [this] { create_resource(Creation::binary_empty); }));
    for (const auto& item : {image, bitmap, shape, clip, text, sound})
        menu.Items().Append(item);
    menu.Items().Append(binary);
    menu.Items().Append(MenuFlyoutSeparator());
    const auto script = command(L"Nouvelle classe ActionScript…", [this]
    {
        if (!movie_ || busy_ || source_session_ || source_preparing_ || shape_session_)
            return;
        if (mode_ != Mode::scripts)
            switch_mode(Mode::scripts);
        create_class();
    });
    const auto frames = command(L"Ajouter des images à la timeline…", [this] { create_resource(Creation::frames); });
    const auto placement = command(L"Placer une ressource…", [this] { create_resource(Creation::placement); });
    const auto frame_script = command(L"Nouveau script d’image AVM1…", [this] { create_resource(Creation::frame_script); });
    menu.Items().Append(script);
    menu.Items().Append(frame_script);
    menu.Items().Append(frames);
    menu.Items().Append(placement);
    menu.Opening([this, image, bitmap, clip, text, sound, binary, script, frame_script](auto&&, auto&&)
    {
        const auto version = movie_ ? movie_->header().version : 0;
        const auto as3 = movie_ && flash::supports_as3_class_creation(*movie_);
        image.IsEnabled(version >= 2);
        bitmap.IsEnabled(version >= 2);
        clip.IsEnabled(version >= 3);
        sound.IsEnabled(version >= 4);
        text.IsEnabled(version >= 4);
        binary.IsEnabled(version >= 9);
        script.IsEnabled(movie_ && (as3 || flash::supports_avm1_classes(*movie_)));
        frame_script.IsEnabled(version >= 3 && !as3);
    });
    create_.Flyout(menu);
}

MenuFlyout Workspace::timeline_creation_menu()
{
    MenuFlyout menu;
    menu.Items().Append(command(L"Ajouter des images à la timeline…", [this] { create_resource(Creation::frames); }));
    menu.Items().Append(command(L"Placer une ressource…", [this] { create_resource(Creation::placement); }));
    const auto script = command(L"Nouveau script d’image AVM1…", [this] { create_resource(Creation::frame_script); });
    menu.Items().Append(script);
    menu.Opening([this, script](auto&&, auto&&)
    {
        script.IsEnabled(movie_ && movie_->header().version >= 3 && !flash::supports_as3_class_creation(*movie_));
    });
    return menu;
}

fire_and_forget Workspace::create_resource(Creation kind)
{
    if (!movie_ || busy_ || source_session_ || source_preparing_ || shape_session_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto sprite = selected_ && movie->tags()[*selected_].code == 39 ? selected_ : std::nullopt;
    const auto frame = view_ == View::frame ? displayed_frame() : 1u;
    const auto version = movie->header().version;
    try
    {
        if (kind == Creation::clip)
        {
            apply_creation(movie, flash::create_sprite, AfterCreation::resource);
            co_return;
        }
        if (kind == Creation::binary_empty)
        {
            apply_creation(movie, [](const auto& input) { return flash::create_binary(input, {}); }, AfterCreation::resource);
            co_return;
        }
        if (kind == Creation::image || kind == Creation::sound || kind == Creation::binary_file)
        {
            if (const auto path = pick_creation_file(kind); path && movie_ == movie && !closed_)
                apply_creation(movie, [kind, path = *path](const auto& input)
                {
                    if (kind == Creation::sound)
                        return flash::import_sound(input, path);
                    const auto bytes = flash::read_file(path);
                    return kind == Creation::image ? flash::import_bitmap(input, bytes) : flash::create_binary(input, bytes);
                }, AfterCreation::resource);
            co_return;
        }

        StackPanel fields;
        fields.Spacing(10);
        if (kind == Creation::frames)
        {
            const auto existing = flash::frame_count(*movie, sprite);
            if (existing >= UINT16_MAX)
                throw std::runtime_error("Cette timeline a atteint la limite de 65 535 images.");
            auto dialog = creation_dialog(root_.XamlRoot(), L"Ajouter des images à la timeline…", L"Ajouter");
            const auto count = number_field(L"Nombre d’images", 1, 1, UINT16_MAX - existing);
            CheckBox blank;
            blank.Content(box_value(tr(L"Commencer avec une image vide")));
            TextBox name;
            name.Header(box_value(tr(L"Étiquette de la première image (facultative)")));
            name.MaxLength(120);
            fields.Children().Append(label(tr(sprite ? L"À la fin du clip sélectionné" : L"À la fin de la scène principale"), 13, secondary));
            fields.Children().Append(count);
            fields.Children().Append(blank);
            if (version >= 3)
                fields.Children().Append(name);
            dialog.Content(fields);
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || movie_ != movie || closed_)
                co_return;
            const auto added = positive_int(count);
            apply_creation(movie, [sprite, added, clear = blank.IsChecked().Value(), text = to_string(name.Text())](const auto& input)
            {
                return flash::append_timeline_frames(input, sprite, added, clear, text);
            }, AfterCreation::timeline, sprite, 0, added);
            co_return;
        }

        if (kind == Creation::placement)
        {
            struct Choice { unsigned id; std::wstring caption, search; };
            std::vector<Choice> choices;
            for (std::size_t i = 0; i < movie->tags().size(); ++i)
            {
                const auto& tag = movie->tags()[i];
                if (!tag.character_id || tag.parent || !flash::can_place_character(tag.code) || i == sprite ||
                    (sprite && i >= *sprite) || tag.name.starts_with("__Packages."))
                    continue;
                const auto caption = std::format(L"{} #{}{}{}", widen(flash::tag_name(tag.code)), *tag.character_id,
                    tag.name.empty() ? L"" : L" · ", widen(tag.name));
                choices.push_back({*tag.character_id, caption, lower(caption)});
            }
            auto dialog = creation_dialog(root_.XamlRoot(), L"Placer une ressource…", L"Placer");
            auto available = std::make_shared<const std::vector<Choice>>(std::move(choices));
            TextBox query;
            query.PlaceholderText(tr(L"Nom, type ou identifiant de ressource…"));
            ListView list;
            list.Height(192);
            list.SelectionMode(ListViewSelectionMode::Single);
            TextBlock results = label(L"", 12, secondary);
            const auto refresh = [available, list, results](std::wstring_view search)
            {
                const auto key = lower(std::wstring(search));
                list.Items().Clear();
                std::size_t count = 0;
                for (const auto& choice : *available)
                    if (choice.search.find(key) != std::wstring::npos && ++count <= 200)
                    {
                        ListViewItem item;
                        item.Content(box_value(hstring(choice.caption)));
                        item.Tag(box_value(choice.id));
                        list.Items().Append(item);
                    }
                results.Text(count > 200 ? format_message(L"{} résultats · affinez la recherche", count) :
                    format_message(L"{} ressources", count));
                if (list.Items().Size() == 1)
                    list.SelectedIndex(0);
            };
            query.TextChanged([refresh](const IInspectable& sender, const TextChangedEventArgs&)
            {
                refresh(sender.as<TextBox>().Text());
            });
            dialog.IsPrimaryButtonEnabled(false);
            list.SelectionChanged([weak = make_weak(dialog)](const IInspectable& sender, const SelectionChangedEventArgs&)
            {
                if (const auto live = weak.get())
                    live.IsPrimaryButtonEnabled(sender.as<ListView>().SelectedIndex() >= 0);
            });
            refresh(L"");
            TextBox name;
            name.Header(box_value(tr(L"Nom d’instance (facultatif)")));
            name.MaxLength(120);
            auto coordinates = horizontal(8);
            const auto x = number_field(L"X (px)", 0, -32768, 32767);
            const auto y = number_field(L"Y (px)", 0, -32768, 32767);
            coordinates.Children().Append(x);
            coordinates.Children().Append(y);
            fields.Children().Append(label(format_message(sprite ? L"Clip sélectionné · image {}" : L"Scène principale · image {}", frame), 13, secondary));
            fields.Children().Append(query);
            fields.Children().Append(list);
            fields.Children().Append(results);
            if (version >= 3)
                fields.Children().Append(name);
            fields.Children().Append(coordinates);
            dialog.Content(fields);
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || movie_ != movie || closed_)
                co_return;
            if (const auto item = list.SelectedItem().try_as<ListViewItem>())
                apply_creation(movie, [sprite, frame, id = unbox_value<unsigned>(item.Tag()), dx = twips(x), dy = twips(y),
                    instance = to_string(name.Text())](const auto& input)
                {
                    return flash::place_timeline_character(input, sprite, frame, id, dx, dy, instance);
                }, AfterCreation::timeline, sprite, frame);
            co_return;
        }

        if (kind == Creation::frame_script)
        {
            auto dialog = creation_dialog(root_.XamlRoot(), L"Nouveau script d’image AVM1…");
            dialog.SecondaryButtonText(tr(L"Importer le bytecode…"));
            TextBox editor;
            editor.Text(L"stop();");
            editor.AcceptsReturn(true);
            editor.Height(140);
            editor.Header(box_value(tr(L"Une commande par ligne")));
            editor.MaxLength(65535);
            fields.Children().Append(label(format_message(sprite ? L"Clip sélectionné · image {}" : L"Scène principale · image {}", frame), 13, secondary));
            auto supported = label(L"stop(), play(), nextFrame(), prevFrame(), stopAllSounds(), gotoAndStop(), gotoAndPlay(), trace()", 12, secondary);
            supported.TextWrapping(TextWrapping::Wrap);
            fields.Children().Append(supported);
            fields.Children().Append(editor);
            dialog.Content(fields);
            const auto action = co_await dialog.ShowAsync();
            if (closed_ || movie_ != movie || action == ContentDialogResult::None)
                co_return;
            auto file = action == ContentDialogResult::Secondary ? pick_creation_file(kind) : std::nullopt;
            if (action == ContentDialogResult::Secondary && !file)
                co_return;
            auto source = to_string(editor.Text());
            // TextBox uses CR for some caret and paste operations on Windows.
            for (std::size_t i = 0; i < source.size(); ++i)
                if (source[i] == '\r' && (i + 1 == source.size() || source[i + 1] != '\n'))
                    source[i] = '\n';
            apply_creation(movie, [sprite, frame, source = std::move(source), file = std::move(file)](const auto& input)
            {
                const auto bytes = file ? flash::read_file(*file) : flash::compile_frame_commands(source, input.header().version);
                return flash::add_avm1_frame_script(input, sprite, frame, bytes);
            }, AfterCreation::script);
            co_return;
        }

        const bool drawing = kind == Creation::shape;
        const bool lettering = kind == Creation::text;
        auto dialog = creation_dialog(root_.XamlRoot(), drawing ? L"Nouvelle forme…" : lettering ? L"Nouveau champ de texte…" : L"Nouveau bitmap…");
        const auto width = number_field(L"Largeur (px)", lettering ? 250 : 128, 1, drawing || lettering ? 16384 : 4096);
        const auto height = number_field(L"Hauteur (px)", lettering ? 64 : 128, 1, drawing || lettering ? 16384 : 4096);
        auto dimensions = horizontal(8);
        dimensions.Children().Append(width);
        dimensions.Children().Append(height);
        fields.Children().Append(dimensions);
        ComboBox shape;
        if (drawing)
        {
            shape.Header(box_value(tr(L"Forme")));
            for (const auto title : {L"Rectangle", L"Ellipse", L"Triangle"})
                shape.Items().Append(box_value(tr(title)));
            shape.SelectedIndex(0);
            fields.Children().Append(shape);
        }
        TextBox text;
        ColorPicker color;
        if (lettering)
        {
            text.Header(box_value(tr(L"Texte initial")));
            text.AcceptsReturn(true);
            text.TextWrapping(TextWrapping::Wrap);
            text.MaxLength(50'000);
            text.Height(140);
            fields.Children().Append(text);
        }
        else
        {
            color.Color({255, 66, 177, 251});
            color.IsAlphaEnabled(version >= 3);
            color.IsAlphaSliderVisible(version >= 3);
            Expander options;
            options.Header(box_value(tr(L"Couleur")));
            options.HorizontalAlignment(HorizontalAlignment::Stretch);
            options.Content(color);
            fields.Children().Append(options);
        }
        ScrollViewer viewport;
        viewport.MaxHeight(410);
        viewport.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
        viewport.Content(fields);
        dialog.Content(viewport);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || closed_ || movie_ != movie)
            co_return;
        const auto rgba = color.Color();
        apply_creation(movie, [drawing, lettering, w = positive_int(width), h = positive_int(height), value = to_string(text.Text()),
            preset = static_cast<flash::ShapePreset>(std::max(0, shape.SelectedIndex())),
            fill = flash::ResourceColor{rgba.R, rgba.G, rgba.B, rgba.A}](const auto& input)
        {
            if (lettering)
                return flash::create_text(input, w, h, value);
            return drawing ? flash::create_shape(input, preset, w, h, fill) : flash::create_bitmap(input, w, h, fill);
        }, AfterCreation::resource);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}

fire_and_forget Workspace::assign_export_name()
{
    if (!selected_ || !movie_ || busy_ || source_session_ || shape_session_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto character = movie->tags()[*selected_].character_id;
    if (!character)
        co_return;
    try
    {
        const auto current = flash::export_identifier(*movie, *character);
        auto dialog = creation_dialog(root_.XamlRoot(), L"Identifiant d’export…", L"Lier");
        TextBox name;
        name.Header(box_value(tr(L"Identifiant utilisable depuis ActionScript 1/2")));
        name.MaxLength(255);
        name.PlaceholderText(L"MonSymbole");
        if (current)
        {
            name.Text(widen(*current));
            name.IsReadOnly(true);
            dialog.PrimaryButtonText(L"");
            dialog.CloseButtonText(tr(L"Fermer"));
        }
        dialog.Content(name);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || movie_ != movie || closed_)
            co_return;
        apply_creation(movie, [id = *character, alias = to_string(name.Text())](const auto& input)
        {
            return flash::assign_export_identifier(input, id, alias);
        }, AfterCreation::identifier);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}

fire_and_forget Workspace::apply_creation(std::shared_ptr<const flash::Movie> movie,
    std::function<flash::ResourceEdit(const flash::Movie&)> operation, AfterCreation destination,
    std::optional<std::size_t> sprite, unsigned frame, unsigned appended)
{
    if (busy_ || movie_ != movie || source_session_ || shape_session_ || closed_)
        co_return;
    const auto lifetime = shared_from_this();
    const apartment_context ui;
    busy_ = true;
    create_.IsEnabled(false);
    status(tr(L"Modification du SWF…"));
    std::shared_ptr<const flash::Movie> updated;
    std::vector<std::size_t> insertions;
    std::vector<Row> rows;
    std::size_t tag = 0;
    std::wstring problem;
    try
    {
        co_await resume_background();
        auto result = operation(*movie);
        tag = result.tag;
        insertions = std::move(result.insertions);
        if (sprite)
            *sprite += static_cast<std::size_t>(std::ranges::upper_bound(insertions, *sprite) - insertions.begin());
        if (appended)
            frame = flash::frame_count(result.movie, sprite) - appended + 1;
        updated = std::make_shared<const flash::Movie>(std::move(result.movie));
        rows = index_rows(*updated);
    }
    catch (const std::exception& error) { problem = widen(error.what()); }
    co_await ui;
    if (closed_)
        co_return;
    busy_ = false;
    create_.IsEnabled(movie_ && !source_session_);
    if (!problem.empty())
    {
        status(localized_error(problem), true);
        co_return;
    }
    const auto active = movie_ == movie;
    const auto selected = destination == AfterCreation::timeline ? sprite : std::optional{tag};
    if (!apply_document_edit(movie, std::move(updated), std::move(rows), selected, false, insertions) || !active)
        co_return;
    if (destination == AfterCreation::script)
        open_script_target({tag, {}, std::format(L"DoAction #{}", tag), {}, {}, View::source});
    else if (destination == AfterCreation::timeline)
    {
        if (!sprite && mode_ != Mode::tags)
            switch_mode(Mode::tags);
        else if (sprite && mode_ == Mode::scripts)
            switch_mode(Mode::resources);
        select_tag(sprite, View::frame);
        seek_frame(frame);
    }
    else if (destination == AfterCreation::resource)
    {
        if (mode_ != Mode::resources)
            switch_mode(Mode::resources);
        select_tag(tag, movie_->tags()[tag].code == 39 ? View::frame : View::details);
    }
    status(tr(destination == AfterCreation::identifier ? L"Identifiant d’export attribué" :
        destination == AfterCreation::script ? L"Script d’image créé" : L"Modifications appliquées au SWF"));
}
}
