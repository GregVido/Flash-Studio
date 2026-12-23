#include "../FlashCore/Avm1Editing.hpp"
#include "Workspace.hpp"
#include "UiStyle.hpp"

#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Documents.h>
#include <format>
#include <algorithm>

namespace studio
{
using namespace ui;
using namespace winrt::Microsoft::UI::Xaml::Input;
using winrt::Microsoft::UI::Xaml::Documents::Run;

namespace
{
constexpr std::array areas{flash::SearchArea::all, flash::SearchArea::source, flash::SearchArea::instructions,
    flash::SearchArea::text, flash::SearchArea::constants, flash::SearchArea::tags, flash::SearchArea::references};

struct SearchPanel
{
    explicit SearchPanel(std::shared_ptr<const flash::Movie> file) : movie(std::move(file)) {}

    flash::SearchOptions options() const
    {
        const auto index = scope.SelectedIndex();
        return {index >= 0 ? areas.at(static_cast<std::size_t>(index)) : flash::SearchArea::all,
            match_case.IsChecked().Value(), regex.IsChecked().Value()};
    }

    std::shared_ptr<const flash::Movie> movie;
    ContentDialog dialog;
    TextBox query;
    struct File
    {
        std::shared_ptr<const flash::Movie> movie;
        std::wstring name, path;
    };
    std::vector<File> files;
    std::vector<std::size_t> origins;
    ComboBox scope, scope_files;
    Button more;
    std::optional<flash::Symbol> symbol;
    bool open_intent = false;
    void invalidate()
    {
        cancellation.request_stop();
        report = {};
        origins.clear();
        results.Items().Clear();
        dialog.IsPrimaryButtonEnabled(false);
        progress.IsActive(false);
        progress.Visibility(Visibility::Collapsed);
        more.Visibility(Visibility::Collapsed);
        summary.Text(L"");
    }
    CheckBox match_case, regex;
    TextBlock summary;
    ListView results;
    ProgressRing progress;
    flash::SearchReport report;
    std::stop_source cancellation;
    bool visible = true;
};

void append_excerpt(TextBlock line, std::wstring_view text, bool highlighted)
{
    if (text.empty())
        return;
    Run run;
    run.Text(hstring(text));
    if (highlighted)
    {
        run.Foreground(brush(accent));
        run.FontWeight(Windows::UI::Text::FontWeight{600});
    }
    line.Inlines().Append(run);
}

ListViewItem result_row(const flash::SearchHit& hit, const std::wstring& name)
{
    const auto location = (name.empty() ? name : name + L"   /   ") + hit.location + std::format(L"   ·   Tag {}", hit.tag);
    const auto detail = std::wstring(tr(flash::search_area_name(hit.area).data())) +
        (hit.area == flash::SearchArea::tags ? L"" : std::format(L"   ·   L. {}:{}", hit.line, hit.column));
    StackPanel rows;
    rows.Padding(pad(4, 6, 5, 6));
    rows.Spacing(3);
    rows.Children().Append(label(location + L"   ·   " + detail, 12, secondary));
    auto excerpt = label(L"", 13);
    excerpt.FontFamily(FontFamily(L"Consolas"));
    const auto text = std::wstring_view(hit.excerpt);
    append_excerpt(excerpt, text.substr(0, hit.highlight), false);
    append_excerpt(excerpt, text.substr(hit.highlight, hit.length), true);
    append_excerpt(excerpt, text.substr(hit.highlight + hit.length), false);
    rows.Children().Append(excerpt);
    ListViewItem item;
    item.HorizontalContentAlignment(HorizontalAlignment::Stretch);
    item.Content(rows);
    Automation::AutomationProperties::SetName(item, location + L" · " + detail + L" · " + hit.excerpt);
    return item;
}

void more_results(const std::shared_ptr<SearchPanel>& view)
{
    const auto first = view->results.Items().Size();
    const auto end = (std::min)(view->report.hits.size(), static_cast<std::size_t>(first) + 60);
    for (std::size_t i = first; i < end; ++i)
    {
        const auto& file = view->files[view->origins[i]];
        auto item = result_row(view->report.hits[i], file.name);
        ToolTipService::SetToolTip(item, box_value(hstring(file.path)));
        view->results.Items().Append(item);
    }
    view->more.Visibility(end < view->report.hits.size() ? Visibility::Visible : Visibility::Collapsed);
}

fire_and_forget run_search(std::shared_ptr<SearchPanel> view)
{
    const auto query = std::wstring(view->query.Text());
    if (query.empty()) co_return;
    const auto options = view->options();
    const auto symbol = view->symbol;
    view->invalidate();
    view->cancellation = std::stop_source();
    const auto token = view->cancellation.get_token();
    const std::size_t count = view->scope_files.SelectedIndex() == 1 ? view->files.size() : 1;
    view->summary.Text(tr(L"Recherche en cours…"));
    view->summary.Foreground(brush(secondary));
    view->progress.IsActive(true);
    view->progress.Visibility(Visibility::Visible);
    const apartment_context ui;
    try
    {
        std::size_t matches = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (count > 1)
                view->summary.Text(format_message(L"SWF {} / {}   ·   {}", i+1, count, view->files[i].name));
            const auto file = view->files[i].movie;
            co_await resume_background();
            flash::SearchReport report;
            std::wstring failure;
            try { report = symbol ? flash::references(*file, *symbol, token) : flash::search_movie(*file, query, options, token); }
            catch (const std::exception& error) { failure = widen(error.what()); }
            co_await ui;
            if (!view->visible || token.stop_requested()) co_return;
            if (!failure.empty())
            {
                view->summary.Text(localized_error(failure));
                view->summary.Foreground(brush(danger));
                break;
            }
            if (!report.hits.empty()) ++matches;
            view->report.truncated |= report.truncated;
            view->report.skipped += report.skipped;
            view->origins.insert(view->origins.end(), report.hits.size(), i);
            for (auto& hit : report.hits) view->report.hits.emplace_back(std::move(hit));
            if (!view->results.Items().Size() && !view->report.hits.empty())
            {
                more_results(view);
                view->results.SelectedIndex(0);
            }
            if (i + 1 == count)
            {
                const auto n = view->report.hits.size();
                auto status = n ? format_message(L"{} résultat{}", n, n == 1 ? L"" : L"s") : tr(L"Aucun résultat");
                if (count > 1) status += std::format(L"  ·  {} / {} SWF", matches, count);
                if (view->report.truncated) status += tr(L"  ·  limite atteinte");
                if (view->report.skipped) status += format_message(L"  ·  {} non analysés", view->report.skipped);
                view->summary.Text(status);
            }
            if (view->report.hits.size() > view->results.Items().Size())
                view->more.Visibility(Visibility::Visible);
        }
        view->progress.IsActive(false);
        view->progress.Visibility(Visibility::Collapsed);
    }
    catch (const hresult_error&) {}
}
}

fire_and_forget Workspace::symbol_action(bool rename, std::size_t line, std::size_t column)
{
    if (!movie_ || busy_ || global_search_open_ || source_session_ || code_instructions_ ||
        mode_ != Mode::scripts || !selected_script_ || *selected_script_ >= script_entries_.size()) co_return;
    const auto entry = script_entries_[*selected_script_];
    if (!entry.type || (rename && !can_edit())) co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto revision = code_id_;
    const apartment_context ui;
    busy_ = true;
    std::wstring failure;
    std::optional<flash::Symbol> symbol;
    flash::SearchReport preview;
    co_await resume_background();
    try
    {
        symbol = flash::symbol_at(*movie, entry.qualified, line, column);
        if (rename) preview = flash::references(*movie, *symbol);
    }
    catch (const std::exception& e) { failure = widen(e.what()); }
    co_await ui;
    busy_ = false;
    if (closed_ || movie_ != movie || revision != code_id_ || source_session_) co_return;
    if (!failure.empty()) { status(localized_error(failure), true); co_return; }
    if (!rename)
    {
        global_search_term_ = symbol->name;
        global_search_options_.regex = false;
        global_search_options_.match_case = true;
        show_global_search(flash::SearchArea::references, *symbol);
        co_return;
    }
    try
    {
        if (!can_edit()) co_return;
        ContentDialog prompt;
        prompt.XamlRoot(root_.XamlRoot());
        prompt.Title(box_value(tr(L"Renommer le symbole")));
        prompt.PrimaryButtonText(tr(L"Renommer"));
        prompt.CloseButtonText(tr(L"Annuler"));
        prompt.IsPrimaryButtonEnabled(false);
        Grid form;
        form.Width((std::min)(460.,(std::max)(270.,root_.ActualWidth()-120)));
        form.RowSpacing(10);
        row(form); row(form); row(form); row(form); row(form);
        place(form, label(symbol->owner + L"   /   " + symbol->name, 14), 0);
        TextBox input;
        input.Header(box_value(tr(L"Nouveau nom")));
        input.Text(symbol->name);
        input.MaxLength(200);
        input.IsSpellCheckEnabled(false);
        const auto weak = make_weak(prompt);
        input.TextChanged([weak, old = symbol->name](const winrt::Windows::Foundation::IInspectable& sender, auto&&)
        {
            const auto box = sender.as<TextBox>();
            if (const auto dialog = weak.get())
                dialog.IsPrimaryButtonEnabled(!box.Text().empty() && box.Text() != old);
        });
        prompt.Opened([input](auto&&, auto&&) { input.Focus(FocusState::Keyboard); input.SelectAll(); });
        place(form, input, 1);
        auto info = label(format_message(L"SWF actif · {} références · aperçu des 20 premières", preview.hits.size()), 12, secondary);
        info.TextWrapping(TextWrapping::Wrap);
        place(form, info, 2);
        if (!preview.hits.empty())
        {
            ListView hits;
            hits.MaxHeight(180);
            hits.SelectionMode(ListViewSelectionMode::None);
            for (std::size_t i=0; i<(std::min)(preview.hits.size(),std::size_t{20}); ++i)
                hits.Items().Append(result_row(preview.hits[i], L""));
            place(form,hits,3);
        }
        auto note = label(tr(L"Les accès dynamiques et les chaînes de texte ne sont pas renommés. Vérifiez le résultat avant d’enregistrer."),12,secondary);
        note.TextWrapping(TextWrapping::Wrap);
        place(form,note,4);
        prompt.Content(form);
        if (co_await prompt.ShowAsync() != ContentDialogResult::Primary || closed_ || busy_ ||
            movie_ != movie || source_session_ || !can_edit()) co_return;
        const auto replacement = std::wstring(input.Text());
        std::shared_ptr<const flash::Movie> edited;
        std::vector<Row> rows;
        busy_ = true;
        status(tr(L"Renommage en cours…"));
        co_await resume_background();
        try
        {
            edited = std::make_shared<const flash::Movie>(flash::rename_symbol(*movie, *symbol, replacement));
            rows = index_rows(*edited);
        }
        catch (const std::exception& e) { failure = widen(e.what()); }
        co_await ui;
        busy_ = false;
        if (closed_ || movie_ != movie || !can_edit()) co_return;
        if (!failure.empty()) { status(localized_error(failure),true); co_return; }
        auto tabs = documents_[*active_document_].script_tabs;
        if (symbol->kind == flash::SymbolKind::type)
            for (auto& tab : tabs)
                if (tab.script.qualified == symbol->owner)
                {
                    tab.script.qualified = symbol->owner.substr(0, symbol->owner.size()-symbol->name.size()) + replacement;
                    tab.item = nullptr;
                }
        if (apply_document_edit(movie,std::move(edited),std::move(rows),{},true))
        {
            documents_[*active_document_].script_tabs = std::move(tabs);
            refresh_script_tabs();
            open_script_target({entry.tag,entry.type,{},{},line,View::source});
            status(format_message(L"Symbole renommé · {} → {}",symbol->name,replacement));
        }
    }
    catch (const hresult_error& e) { if (!closed_) status(e.message(),true); }
}

fire_and_forget Workspace::show_global_search(std::optional<flash::SearchArea> area, std::optional<flash::Symbol> symbol)
{
    if (!movie_ || !active_document_ || source_session_ || global_search_open_ || busy_)
        co_return;
    auto lifetime = shared_from_this();
    auto search_view = std::make_shared<SearchPanel>(movie_);
    const auto add = [&](const OpenDocument& document)
    {
        const auto name = document.path.empty() ? document.unsaved_name : document.path.filename().wstring();
        search_view->files.push_back({document.movie, name, document.path.empty() ? name : document.path.wstring()});
    };
    add(documents_[*active_document_]);
    search_view->files.front().movie = movie_;
    for (std::size_t i = 0; i < documents_.size(); ++i)
        if (i != *active_document_) add(documents_[i]);
    search_view->symbol = symbol;
    const auto weak = std::weak_ptr<SearchPanel>(search_view);
    global_search_open_ = true;
    try
    {
        search_view->dialog.XamlRoot(root_.XamlRoot());
        search_view->dialog.Title(box_value(tr(L"Recherche")));
        search_view->dialog.PrimaryButtonText(tr(L"Ouvrir le résultat"));
        search_view->dialog.CloseButtonText(tr(L"Fermer"));
        search_view->dialog.IsPrimaryButtonEnabled(false);

        Grid content;
        content.Width((std::min)(482.0, (std::max)(280.0, root_.ActualWidth()-100)));
        content.Height((std::min)(490.0, (std::max)(250.0, root_.ActualHeight()-230)));
        content.RowSpacing(9);
        row(content);
        row(content);
        row(content);
        row(content);
        row(content, 1, GridUnitType::Star);
        row(content);

        Grid entry;
        entry.ColumnSpacing(7);
        column(entry, 1, GridUnitType::Star);
        column(entry, 1, GridUnitType::Auto);
        search_view->query.PlaceholderText(tr(L"Texte, instruction, classe ou constante…"));
        search_view->query.MaxLength(256);
        search_view->query.Text(global_search_term_);
        search_view->query.IsSpellCheckEnabled(false);
        Automation::AutomationProperties::SetName(search_view->query, tr(L"Motif de recherche"));
        search_view->query.KeyDown([weak](auto&&, const KeyRoutedEventArgs& args)
        {
            if (args.Key() == Windows::System::VirtualKey::Enter)
                if (auto live = weak.lock())
                {
                    args.Handled(true);
                    run_search(std::move(live));
                }
        });
        place(entry, search_view->query, 0);
        Button search;
        search.Content(box_value(tr(L"Rechercher")));
        search.Click([weak](auto&&, auto&&) { if (auto live = weak.lock()) run_search(std::move(live)); });
        place(entry, search, 0, 1);
        place(content, entry, 0);

        Grid scopes;
        column(scopes, 1, GridUnitType::Star);
        column(scopes, 1, GridUnitType::Star);
        scopes.ColumnSpacing(8);
        search_view->scope_files.Items().Append(box_value(tr(L"SWF actif")));
        search_view->scope_files.Items().Append(box_value(hstring(format_message(L"Tous les SWF ouverts ({})", search_view->files.size()))));
        search_view->scope_files.IsEnabled(search_view->files.size() > 1);
        search_view->scope_files.SelectedIndex(search_view->files.size() > 1 ? 1 : 0);
        Automation::AutomationProperties::SetName(search_view->scope_files, tr(L"Fichiers à analyser"));
        search_view->scope_files.HorizontalAlignment(HorizontalAlignment::Stretch);
        place(scopes, search_view->scope_files, 0);
        auto filters = horizontal(16);
        search_view->scope.HorizontalAlignment(HorizontalAlignment::Stretch);
        Automation::AutomationProperties::SetName(search_view->scope, tr(L"Champ de recherche"));
        for (const auto option : areas)
            search_view->scope.Items().Append(box_value(option == flash::SearchArea::source ?
                L"ActionScript · AS2 / AS3" : tr(flash::search_area_name(option).data())));
        search_view->scope.SelectedIndex(static_cast<int>(area.value_or(global_search_options_.area)));
        search_view->match_case.Content(box_value(tr(L"Respecter la casse")));
        search_view->match_case.IsChecked(global_search_options_.match_case);
        search_view->regex.Content(box_value(tr(L"Expression régulière")));
        search_view->regex.IsChecked(global_search_options_.regex);
        place(scopes, search_view->scope, 0, 1);
        place(content, scopes, 1);
        filters.Children().Append(search_view->match_case);
        filters.Children().Append(search_view->regex);
        if (symbol)
        {
            search_view->dialog.Title(box_value(tr(L"Références du symbole")));
            search_view->query.IsReadOnly(true);
            search_view->scope.IsEnabled(false);
            if (symbol->scoped())
            {
                search_view->scope_files.SelectedIndex(0);
                search_view->scope_files.IsEnabled(false);
            }
            place(content,label(symbol->owner + L"  /  " + symbol->name, 13, secondary),2);
        }
        else place(content, filters, 2);
        auto changed = [weak](auto&&, auto&&)
        {
            if (const auto view = weak.lock())
            {
                view->invalidate();
                const bool refs = view->options().area == flash::SearchArea::references;
                view->regex.IsEnabled(!refs);
                if (refs) view->regex.IsChecked(false);
                view->query.PlaceholderText(tr(refs ? L"Identifiant exact, par exemple addChild" : L"Texte, instruction, classe ou constante…"));
            }
        };
        search_view->scope.SelectionChanged(changed);
        search_view->scope_files.SelectionChanged(changed);
        search_view->query.TextChanged(changed);
        search_view->regex.Click(changed);
        search_view->match_case.Click(changed);
        changed(nullptr, nullptr);

        auto feedback = horizontal(6);
        search_view->progress.Width(16);
        search_view->progress.Height(16);
        search_view->progress.Visibility(Visibility::Collapsed);
        search_view->summary = label(L"", 12, secondary);
        feedback.Children().Append(search_view->progress);
        feedback.Children().Append(search_view->summary);
        place(content, feedback, 3);

        search_view->results.SelectionMode(ListViewSelectionMode::Single);
        search_view->results.SelectionChanged([weak](auto&&, auto&&)
        {
            if (const auto live = weak.lock())
                live->dialog.IsPrimaryButtonEnabled(live->results.SelectedIndex() >= 0);
        });
        Automation::AutomationProperties::SetName(search_view->results, tr(L"Résultats de recherche"));
        search_view->results.DoubleTapped([weak](auto&&, auto&&)
        {
            if (const auto view = weak.lock(); view && view->results.SelectedIndex() >= 0)
            {
                view->open_intent = true;
                view->dialog.Hide();
            }
        });
        place(content, search_view->results, 4);
        search_view->more.Content(box_value(tr(L"Afficher plus de résultats")));
        search_view->more.HorizontalAlignment(HorizontalAlignment::Stretch);
        search_view->more.Click([weak](auto&&, auto&&) { if (auto view = weak.lock()) more_results(view); });
        place(content, search_view->more, 5);
        search_view->dialog.Opened([weak](auto&&, auto&&)
        {
            if (const auto view = weak.lock())
            {
                view->query.Focus(FocusState::Keyboard);
                view->query.SelectAll();
            }
        });
        search_view->dialog.Content(content);
        if (!global_search_term_.empty())
            run_search(search_view);
        const auto result = co_await search_view->dialog.ShowAsync();
        search_view->visible = false;
        search_view->cancellation.request_stop();
        if (!closed_ && movie_ == search_view->movie)
        {
            global_search_term_ = search_view->query.Text();
            global_search_options_ = search_view->options();
            const auto selection = search_view->results.SelectedIndex();
            if ((result == ContentDialogResult::Primary || search_view->open_intent) && selection >= 0 &&
                static_cast<std::size_t>(selection) < search_view->report.hits.size())
            {
                auto hit = std::move(search_view->report.hits[selection]);
                auto file = search_view->files[search_view->origins[selection]].movie;
                root_.DispatcherQueue().TryEnqueue([this, lifetime, file, hit = std::move(hit)]
                {
                    if (closed_ || busy_ || source_session_) return;
                    const auto it = std::ranges::find(documents_, file, &OpenDocument::movie);
                    if (it == documents_.end()) return;
                    activate_document(static_cast<std::size_t>(it - documents_.begin()));
                    if (movie_ == file) open_search_hit(hit);
                });
            }
        }
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    search_view->visible = false;
    search_view->cancellation.request_stop();
    global_search_open_ = false;
}

void Workspace::open_search_hit(const flash::SearchHit& hit)
{
    if (!movie_ || hit.tag >= movie_->tags().size())
        return;
    if (hit.constant)
    {
        inspect_constant(hit.tag, *hit.constant);
        return;
    }
    const auto view = hit.area == flash::SearchArea::source ? View::source :
        hit.area == flash::SearchArea::instructions ? View::instructions :
        hit.area == flash::SearchArea::tags && (movie_->tags()[hit.tag].code == 39 || flash::is_button_tag(movie_->tags()[hit.tag].code)) ?
            View::frame : View::details;
    if (hit.type)
    {
        open_script_target({hit.tag, hit.type, {}, hit.method, hit.line, view});
        return;
    }
    if ((view == View::source || view == View::instructions) && !hit.method &&
        !flash::avm1_class_name(*movie_, hit.tag).empty())
    {
        open_script_target({hit.tag, {}, widen(flash::avm1_class_name(*movie_, hit.tag)), {}, hit.line, view});
        return;
    }
    if (mode_ != Mode::tags)
        switch_mode(Mode::tags);
    {
        const UpdatingSelection guard(refreshing_);
        categories_.SelectedIndex(0);
        search_.Text(L"");
    }
    if (!hit.method && (view == View::source || view == View::instructions))
        next_code_line_ = hit.line;
    select_tag(hit.tag, view);
    refresh_tags();
    if (hit.method)
    {
        if (abc_)
            configure_abc(abc_, *hit.method);
        abc_method_ = hit.method;
        next_code_line_ = hit.line;
        show_selection();
    }
}

fire_and_forget Workspace::inspect_constant(std::size_t tag, unsigned index)
{
    auto lifetime = shared_from_this();
    const auto movie = movie_;
    const apartment_context ui;
    try
    {
        co_await resume_background();
        std::wstring value, failure;
        try
        {
            const flash::AbcModule module(flash::abc_bytecode(*movie, tag));
            value = widen(module.strings().at(index));
        }
        catch (const std::exception& error) { failure = widen(error.what()); }
        co_await ui;
        if (closed_ || movie_ != movie)
            co_return;
        if (!failure.empty())
        {
            status(failure, true);
            co_return;
        }
        TextBox text;
        text.IsReadOnly(true);
        text.AcceptsReturn(true);
        text.FontFamily(FontFamily(L"Consolas"));
        text.Height(220);
        text.Text(value);
        ContentDialog dialog;
        dialog.XamlRoot(root_.XamlRoot());
        dialog.Title(box_value(hstring(format_message(L"Constante ABC #{} · tag {}", index, tag))));
        dialog.Content(text);
        dialog.CloseButtonText(tr(L"Fermer"));
        co_await dialog.ShowAsync();
    }
    catch (const hresult_error& error)
    {
        if (GetCurrentThreadId() == ui_thread_ && !closed_)
            status(error.message(), true);
    }
}
}
