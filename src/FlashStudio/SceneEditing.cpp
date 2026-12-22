#include "UiStyle.hpp"
#include "../FlashCore/ClassEditing.hpp"

#include <cmath>

namespace studio
{
using namespace ui;
namespace
{
NumberBox field(const wchar_t* caption, double value, double minimum, double maximum)
{
    NumberBox result;
    result.Header(box_value(tr(caption)));
    result.MinWidth(146);
    result.Minimum(minimum);
    result.Maximum(maximum);
    result.Value(value);
    return result;
}

struct StageForm
{
    StackPanel content;
    NumberBox width, height, fps, left, top;
    ColorPicker background;
    ComboBox language;

    StageForm(const flash::StageSettings& stage, bool creating)
        : width(field(L"Largeur (px)", (static_cast<double>(stage.right) - stage.left) / 20, .05, 100000000)),
          height(field(L"Hauteur (px)", (static_cast<double>(stage.bottom) - stage.top) / 20, .05, 100000000)),
          fps(field(L"Images par seconde", stage.fps > 0 ? stage.fps : 24, 1.0 / 256, UINT16_MAX / 256.0)),
          left(field(L"Origine X (px)", stage.left / 20.0, -53700000, 53700000)),
          top(field(L"Origine Y (px)", stage.top / 20.0, -53700000, 53700000))
    {
        content.Spacing(12);
        auto dimensions = horizontal(10);
        dimensions.Children().Append(width);
        dimensions.Children().Append(height);
        content.Children().Append(dimensions);
        content.Children().Append(fps);
        if (creating)
        {
            language.Header(box_value(L"ActionScript"));
            language.HorizontalAlignment(HorizontalAlignment::Stretch);
            language.Items().Append(box_value(L"ActionScript 3 · AVM2"));
            language.Items().Append(box_value(L"ActionScript 2 · AVM1"));
            language.SelectedIndex(0);
            content.Children().Append(language);
        }
        else
        {
            Expander origin;
            origin.Header(box_value(tr(L"Origine de la scène")));
            origin.HorizontalAlignment(HorizontalAlignment::Stretch);
            auto coordinates = horizontal(10);
            coordinates.Children().Append(left);
            coordinates.Children().Append(top);
            origin.Content(coordinates);
            content.Children().Append(origin);
        }
        background.Color({255, stage.background[0], stage.background[1], stage.background[2]});
        Expander color_options;
        color_options.Header(box_value(tr(L"Couleur de fond")));
        color_options.HorizontalAlignment(HorizontalAlignment::Stretch);
        color_options.Content(background);
        content.Children().Append(color_options);
    }

    flash::StageSettings settings() const
    {
        const auto value = [](const NumberBox& field)
        {
            const auto v = field.Value();
            if (!std::isfinite(v) || v < field.Minimum() || v > field.Maximum())
                throw std::runtime_error("Dimensions ou cadence de scène invalides.");
            return v;
        };
        const auto origin_x = std::llround(value(left) * 20), origin_y = std::llround(value(top) * 20);
        const auto right = origin_x + std::llround(value(width) * 20), bottom = origin_y + std::llround(value(height) * 20);
        if (right >= (1ll << 30) || bottom >= (1ll << 30))
            throw std::runtime_error("Dimensions ou cadence de scène invalides.");
        const auto color = background.Color();
        return {static_cast<std::int32_t>(origin_x), static_cast<std::int32_t>(right), static_cast<std::int32_t>(origin_y),
            static_cast<std::int32_t>(bottom), value(fps), {color.R, color.G, color.B}};
    }
};

ContentDialog stage_prompt(const XamlRoot& root, StageForm& form, bool creating)
{
    ContentDialog dialog;
    dialog.XamlRoot(root);
    dialog.Title(box_value(tr(creating ? L"Créer un SWF" : L"Propriétés de la scène")));
    dialog.PrimaryButtonText(tr(creating ? L"Créer" : L"Appliquer"));
    dialog.CloseButtonText(tr(L"Annuler"));
    dialog.DefaultButton(ContentDialogButton::Primary);
    ScrollViewer viewport;
    viewport.MaxHeight(425);
    viewport.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    viewport.Content(form.content);
    dialog.Content(viewport);
    return dialog;
}
}

void Workspace::build_stage_workspace(const Grid& sidebar)
{
    stage_workspace_ = StackPanel();
    stage_workspace_.Visibility(Visibility::Collapsed);
    stage_workspace_.Spacing(10);
    stage_workspace_.Margin(pad(7, 0, 7, 0));
    StackPanel stats;
    stats.Spacing(7);
    stage_dimensions_ = label(L"", 19, primary, true);
    stage_timing_ = label(L"", 12, secondary);
    stage_vm_ = label(L"", 12, secondary);
    stats.Children().Append(stage_dimensions_);
    stats.Children().Append(stage_timing_);
    stats.Children().Append(stage_vm_);
    Border card;
    card.Background(brush(surface));
    card.BorderBrush(brush(stroke));
    card.BorderThickness(pad(1));
    card.CornerRadius({8, 8, 8, 8});
    card.Padding(pad(12));
    card.Child(stats);
    stage_workspace_.Children().Append(card);
    Button properties;
    properties.HorizontalAlignment(HorizontalAlignment::Stretch);
    properties.Content(icon_label(L'\uE713', tr(L"Propriétés de la scène"), primary, 13));
    properties.Click([this](auto&&, auto&&) { edit_stage_settings(); });
    stage_workspace_.Children().Append(properties);
    Button edit;
    edit.HorizontalAlignment(HorizontalAlignment::Stretch);
    edit.Content(icon_label(L'\uE70F', tr(L"Éditer la scène"), primary, 13));
    edit.Click([this](auto&&, auto&&)
    {
        if (!movie_ || movie_->header().version < 3)
            status(tr(L"L’édition des instances nécessite un SWF de version 3 ou supérieure."), true);
        else
            edit_shape(displayed_frame(), true);
    });
    editing_controls_.insert(editing_controls_.end(), {properties, edit});
    stage_workspace_.Children().Append(edit);
    place(sidebar, stage_workspace_, 1);
}

void Workspace::refresh_stage_workspace()
{
    if (!movie_)
        return;
    const auto& header = movie_->header();
    stage_dimensions_.Text(std::format(L"{:g} × {:g} px", (static_cast<double>(header.right) - header.left) / 20,
        (static_cast<double>(header.bottom) - header.top) / 20));
    stage_timing_.Text(format_message(header.frame_count == 1 ? L"{:g} i/s · {} image" : L"{:g} i/s · {} images",
        header.frames_per_second, header.frame_count));
    stage_vm_.Text(flash::supports_as3_class_creation(*movie_) ? L"ActionScript 3 · AVM2" : L"ActionScript 1/2 · AVM1");
}

fire_and_forget Workspace::new_movie()
{
    if (busy_ || closed_ || close_prompt_ || source_session_ || source_preparing_)
        co_return;
    const auto lifetime = shared_from_this();
    try
    {
        StageForm form({}, true);
        auto dialog = stage_prompt(root_.XamlRoot(), form, true);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || closed_ || busy_)
            co_return;
        const auto movie = std::make_shared<const flash::Movie>(flash::Movie::create(form.settings(), form.language.SelectedIndex() == 0));
        add_document({}, movie, index_rows(*movie), {});
        status(tr(L"Nouveau SWF créé"));
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}

fire_and_forget Workspace::edit_stage_settings()
{
    if (!can_edit()) co_return;
    if (!movie_ || busy_ || closed_ || source_session_)
        co_return;
    if (shape_session_)
    {
        status(tr(L"Fermez l’éditeur de timeline avant de modifier les propriétés de la scène."), true);
        co_return;
    }
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto frame = displayed_frame();
    try
    {
        StageForm form(movie->stage_settings(), false);
        auto dialog = stage_prompt(root_.XamlRoot(), form, false);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || closed_ || movie_ != movie)
            co_return;
        const auto edited = form.settings();
        const auto old = movie->stage_settings();
        if (edited.left == old.left && edited.right == old.right && edited.top == old.top && edited.bottom == old.bottom &&
            std::lround(edited.fps * 256) == std::lround(old.fps * 256) && edited.background == old.background)
            co_return;
        apply_creation(movie, [edited](const auto& input)
        {
            std::optional<std::size_t> insertion;
            auto result = input.replace_stage_settings(edited, insertion);
            return flash::ResourceEdit{std::move(result), 0, insertion ? std::vector<std::size_t>{*insertion} : std::vector<std::size_t>{}};
        }, AfterCreation::timeline, {}, frame);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}

fire_and_forget Workspace::replace_raw_data()
{
    if (!can_edit()) co_return;
    if (!movie_ || !selected_ || mode_ != Mode::tags || busy_ || closed_ || source_session_ || shape_session_ ||
        !flash::can_replace_raw_data(movie_->tags()[*selected_].code))
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto tag = *selected_;
    try
    {
        ContentDialog prompt;
        prompt.XamlRoot(root_.XamlRoot());
        prompt.Title(box_value(tr(L"Importer le contenu du tag…")));
        prompt.PrimaryButtonText(tr(L"Choisir un fichier…"));
        prompt.CloseButtonText(tr(L"Annuler"));
        auto text = label(format_message(L"Importez le contenu brut de {} sans son en-tête de tag.", widen(flash::tag_name(movie->tags()[tag].code))));
        text.TextWrapping(TextWrapping::Wrap);
        prompt.Content(text);
        if (co_await prompt.ShowAsync() != ContentDialogResult::Primary || movie_ != movie || closed_)
            co_return;
        if (const auto path = pick_creation_file(Creation::binary_file))
            apply_creation(movie, [tag, path = *path](const auto& input)
            {
                return flash::replace_raw_data(input, tag, flash::read_file(path));
            }, AfterCreation::keep_selection);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}
}
