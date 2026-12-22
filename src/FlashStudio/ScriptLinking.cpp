#include "UiStyle.hpp"
#include "../FlashCore/Avm1Editing.hpp"
#include "../FlashCore/ClassEditing.hpp"

#include <algorithm>
#include <format>

namespace studio
{
using namespace ui;
using Windows::Foundation::IInspectable;

namespace
{
struct Choice
{
    std::wstring caption, search;
    std::size_t value;
};

struct LinkPicker
{
    explicit LinkPicker(const XamlRoot& root, std::wstring_view title, std::wstring_view description,
        std::vector<Choice> choices, std::optional<std::size_t> current = {})
    {
        dialog.XamlRoot(root);
        dialog.Title(box_value(title));
        dialog.PrimaryButtonText(tr(L"Lier"));
        dialog.IsPrimaryButtonEnabled(false);
        dialog.CloseButtonText(tr(L"Annuler"));
        dialog.DefaultButton(ContentDialogButton::Primary);
        fields.Spacing(10);
        fields.MinWidth(340);
        auto summary = label(description, 13, secondary);
        summary.TextWrapping(TextWrapping::WrapWholeWords);
        summary.TextTrimming(TextTrimming::None);
        fields.Children().Append(summary);
        TextBox search;
        search.PlaceholderText(tr(L"Filtrer les résultats…"));
        search.MaxLength(256);
        fields.Children().Append(search);
        list.MaxHeight(278);
        list.SelectionMode(ListViewSelectionMode::Single);
        fields.Children().Append(list);
        auto empty = label(tr(L"Aucun résultat compatible"), 13, secondary);
        empty.Visibility(Visibility::Collapsed);
        fields.Children().Append(empty);
        dialog.Content(fields);
        list.SelectionChanged([owner = make_weak(dialog), control = make_weak(list)](auto&&, auto&&)
        {
            if (const auto prompt = owner.get())
                if (const auto items = control.get())
                    prompt.IsPrimaryButtonEnabled(items.SelectedIndex() >= 0);
        });
        const auto refresh = [choices = std::move(choices), matched = matches, owner = make_weak(list), empty, current](
            std::wstring query)
        {
            const auto items = owner.get();
            if (!items)
                return;
            query = lower(std::move(query));
            const auto current_index = items.SelectedIndex();
            const auto previous = current_index >= 0 && static_cast<std::size_t>(current_index) < matched->size() ?
                std::optional((*matched)[current_index]) : current;
            std::vector<IInspectable> rows;
            matched->clear();
            int selected = -1;
            for (const auto& choice : choices)
            {
                if (choice.search.find(query) == std::wstring::npos)
                    continue;
                if (choice.value == previous)
                    selected = static_cast<int>(rows.size());
                matched->push_back(choice.value);
                rows.push_back(box_value(hstring(choice.caption)));
            }
            empty.Visibility(rows.empty() ? Visibility::Visible : Visibility::Collapsed);
            items.Visibility(rows.empty() ? Visibility::Collapsed : Visibility::Visible);
            items.ItemsSource(single_threaded_observable_vector<IInspectable>(std::move(rows)));
            items.SelectedIndex(selected);
            if (selected >= 0)
                items.ScrollIntoView(items.SelectedItem());
        };
        search.TextChanged([refresh](const IInspectable& sender, auto&&)
        {
            refresh(std::wstring(sender.as<TextBox>().Text()));
        });
        refresh(L"");
    }

    std::optional<std::size_t> selection() const
    {
        const auto index = list.SelectedIndex();
        return index >= 0 && static_cast<std::size_t>(index) < matches->size() ?
            std::optional((*matches)[index]) : std::nullopt;
    }

    ContentDialog dialog;
    StackPanel fields;
    ListView list;
    std::shared_ptr<std::vector<std::size_t>> matches = std::make_shared<std::vector<std::size_t>>();
};

std::wstring resource_caption(const flash::Tag& tag)
{
    auto label = std::format(L"{} #{}", widen(flash::tag_name(tag.code)), tag.character_id.value_or(0));
    if (!tag.name.empty())
        label += L" · " + widen(tag.name);
    return label;
}

bool linkable_class(const flash::AbcClass& type)
{
    return !type.interface_type && type.declaration.starts_with("public ");
}

auto class_base_lookup(const auto& scripts)
{
    std::map<std::string_view, std::string_view, std::less<>> bases;
    for (const auto& script : scripts)
        if (script.type)
        {
            const auto& node = script.module->classes()[*script.type];
            bases.try_emplace(node.qualified, node.base);
        }
    return [bases = std::move(bases)](std::string_view name) -> std::string_view
    {
        const auto found = bases.find(name);
        return found == bases.end() ? std::string_view{} : found->second;
    };
}
}

fire_and_forget Workspace::link_selected_class()
{
    if (!can_edit()) co_return;
    if (busy_ || source_preparing_ || !movie_ || mode_ != Mode::scripts || !selected_script_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto& entry = script_entries_[*selected_script_];
    const auto legacy = !flash::avm1_class_name(*movie, entry.tag).empty() && flash::supports_avm1_classes(*movie);
    if (!legacy && (!entry.type || !flash::supports_as3_class_creation(*movie)))
        co_return;
    const auto* type = entry.type ? &entry.module->classes()[*entry.type] : nullptr;
    if (!legacy && !linkable_class(*type))
        co_return;
    const auto qualified = to_string(entry.qualified);
    try
    {
        const auto lookup = class_base_lookup(script_entries_);
        const auto linked = movie->script_resources(flash::ResourceScript{qualified});
        const auto current = linked.size() == 1 ? movie->tags()[linked.front()].character_id : std::nullopt;
        std::vector<Choice> choices;
        std::map<unsigned, bool> compatible;
        for (const auto& resource : movie->tags())
        {
            if (!resource.character_id || (current && resource.character_id != current))
                continue;
            const auto [item, inserted] = compatible.try_emplace(resource.code);
            if (inserted)
                item->second = legacy ? resource.code == 39 : flash::inherits_resource_base(resource.code, type->base, lookup);
            if (item->second && (!legacy || (!resource.parent && !resource.name.starts_with("__Packages."))))
            {
                auto caption = resource_caption(resource);
                choices.push_back({caption, lower(caption), *resource.character_id});
            }
        }
        auto summary = std::wstring(entry.qualified);
        if (current)
            summary += L"\n" + format_message(L"Liaison actuelle : {}", resource_caption(movie->tags()[linked.front()]));
        LinkPicker picker(root_.XamlRoot(), tr(L"Lier une ressource à la classe"), summary, std::move(choices), current);
        if (current)
        {
            picker.dialog.PrimaryButtonText(L"");
            picker.dialog.SecondaryButtonText(tr(L"Retirer la liaison"));
            picker.dialog.DefaultButton(ContentDialogButton::Close);
        }
        const auto action = co_await picker.dialog.ShowAsync();
        if (closed_ || movie_ != movie || busy_)
            co_return;
        if (action == ContentDialogResult::Primary)
        {
            if (const auto selection = picker.selection())
                edit_resource_link(static_cast<unsigned>(*selection), qualified);
        }
        else if (action == ContentDialogResult::Secondary && current)
            edit_resource_link(*current, std::nullopt);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}

fire_and_forget Workspace::link_selected_resource()
{
    if (!can_edit()) co_return;
    if (busy_ || source_preparing_ || !movie_ || !selected_ || mode_ == Mode::scripts)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto tag = *selected_;
    const auto& resource = movie->tags()[tag];
    const auto legacy = flash::supports_avm1_classes(*movie);
    const auto parent_type = legacy ? std::string_view("MovieClip") : flash::as3_resource_base(resource.code);
    if (!resource.character_id || (legacy ? resource.code != 39 || resource.parent || resource.name.starts_with("__Packages.") :
        parent_type.empty() || !flash::supports_as3_class_creation(*movie)))
        co_return;
    const auto character = *resource.character_id;
    try
    {
        if (!scripts_indexed_)
            co_await index_scripts();
        if (closed_ || movie_ != movie || selected_ != tag || busy_)
            co_return;
        auto current = legacy ? flash::avm1_resource_class(*movie, character) : std::nullopt;
        if (!legacy)
            for (const auto& link : movie->resource_scripts(tag))
                if (const auto name = std::get_if<std::string>(&link))
                {
                    current = *name;
                    break;
                }
        const auto lookup = class_base_lookup(script_entries_);
        std::optional<std::size_t> selected;
        std::vector<Choice> choices;
        for (std::size_t i = 0; i < script_entries_.size(); ++i)
        {
            const auto& entry = script_entries_[i];
            if (legacy)
            {
                if (const auto name = flash::avm1_class_name(*movie, entry.tag); !name.empty())
                {
                    choices.push_back({entry.qualified, entry.search_key, i});
                    if (current == name)
                        selected = i;
                }
                continue;
            }
            if (!entry.type)
                continue;
            const auto& type = entry.module->classes()[*entry.type];
            if (!linkable_class(type) || !flash::inherits_resource_base(resource.code, type.base, lookup))
                continue;
            const auto links = movie->script_resources(flash::ResourceScript{type.qualified});
            if ((!links.empty() && std::ranges::find(links, tag) == links.end()) ||
                (movie->document_class() && *movie->document_class() == type.qualified))
                continue;
            choices.push_back({entry.qualified, entry.search_key, i});
            if (current == type.qualified)
                selected = i;
        }
        auto summary = resource_caption(resource) + L"\n" + format_message(L"Classe de base : {}", widen(parent_type));
        if (current)
            summary += L"\n" + format_message(L"Liaison actuelle : {}", widen(*current));
        LinkPicker picker(root_.XamlRoot(), tr(L"Lier une classe à la ressource"), summary, std::move(choices), selected);
        if (current)
            picker.dialog.SecondaryButtonText(tr(L"Retirer la liaison"));
        Button create;
        create.Content(icon_label(L'\uE710', tr(L"Créer une classe liée…")));
        const auto create_requested = std::make_shared<bool>(false);
        create.Click([dialog = make_weak(picker.dialog), create_requested](auto&&, auto&&)
        {
            if (const auto prompt = dialog.get())
            {
                *create_requested = true;
                prompt.Hide();
            }
        });
        picker.fields.Children().Append(create);
        const auto action = co_await picker.dialog.ShowAsync();
        if (closed_ || movie_ != movie || busy_)
            co_return;
        if (*create_requested)
            create_class(character);
        else if (action == ContentDialogResult::Primary)
        {
            if (const auto choice = picker.selection(); choice && *choice < script_entries_.size())
                edit_resource_link(character, to_string(script_entries_[*choice].qualified));
        }
        else if (action == ContentDialogResult::Secondary && current)
            edit_resource_link(character, std::nullopt);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(localized_error(widen(error.what())), true); }
}

fire_and_forget Workspace::edit_resource_link(unsigned character, std::optional<std::string> qualified)
{
    if (!can_edit()) co_return;
    if (busy_ || !movie_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const apartment_context ui;
    busy_ = true;
    status(tr(L"Mise à jour de la liaison ActionScript…"));
    std::shared_ptr<const flash::Movie> edited;
    std::vector<Row> rows;
    std::vector<std::size_t> insertions;
    std::wstring problem;
    try
    {
        co_await resume_background();
        const auto name = qualified ? std::optional<std::string_view>(*qualified) : std::nullopt;
        auto result = flash::supports_avm1_classes(*movie) ? flash::set_avm1_resource_class(*movie, character, name, insertions) :
            flash::set_as3_resource_class(*movie, character, name, insertions);
        if (result)
        {
            edited = std::make_shared<flash::Movie>(std::move(*result));
            rows = index_rows(*edited);
        }
    }
    catch (const std::exception& error) { problem = widen(error.what()); }
    co_await ui;
    if (closed_)
        co_return;
    busy_ = false;
    if (!problem.empty())
        status(localized_error(problem), true);
    else if (!edited)
        status(tr(L"Liaison ActionScript inchangée"));
    else if (apply_document_edit(movie, std::move(edited), std::move(rows), {}, false, insertions))
        status(tr(qualified ? L"Classe liée à la ressource" : L"Liaison ActionScript retirée"));
}
}
