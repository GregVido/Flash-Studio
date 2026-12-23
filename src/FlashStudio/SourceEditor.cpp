#include "UiStyle.hpp"
#include "../FlashCore/Avm1Editing.hpp"
#include "../FlashCore/Avm2Code.hpp"
#include "../FlashCore/ClassEditing.hpp"

#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.Web.WebView2.Core.h>
#include <mutex>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <stdexcept>
#include <variant>

namespace studio
{
using namespace ui;
using namespace Microsoft::Web::WebView2::Core;
using namespace Windows::Data::Json;

namespace
{
constexpr std::wstring_view editor_host = L"as3-editor.flashstudio.local";
constexpr std::wstring_view editor_url = L"https://as3-editor.flashstudio.local/index.html";
const wchar_t* editor_hint() { return tr(L"Ctrl+Espace pour les suggestions · Ctrl+S pour enregistrer"); }

}

std::filesystem::path Workspace::editor_assets()
{
    std::array<wchar_t, 32768> path{};
    const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size())
        throw std::runtime_error("Le dossier de Flash Studio est introuvable.");
    const auto assets = std::filesystem::path(path.data()).parent_path() / L"Editor";
    for (const auto file : {L"index.html", L"editor.js", L"as3-language.js", L"pcode-language.js",
        L"code-navigation.js", L"platform-symbols.js", L"platform-members.js", L"vendor/codemirror.js"})
        if (!std::filesystem::is_regular_file(assets / file))
            throw std::runtime_error("Les ressources de l’éditeur AS3 sont introuvables.");
    return assets;
}

namespace
{
void put(const JsonObject& target, std::wstring_view key, std::wstring_view text)
{
    target.SetNamedValue(hstring(key), JsonValue::CreateStringValue(hstring(text)));
}

bool identifier(std::string_view name)
{
    const auto letter = [](char value) { return (value >= 'A' && value <= 'Z') ||
        (value >= 'a' && value <= 'z') || value == '$' || value == '_'; };
    return !name.empty() && letter(name.front()) && std::ranges::all_of(name, [&](char value)
    {
        return letter(value) || (value >= '0' && value <= '9');
    });
}

JsonObject completion_class(const flash::AbcClass& type, bool public_only = false)
{
    JsonObject result;
    put(result, L"base", widen(type.base));
    JsonArray interfaces;
    for (const auto& interface_name : type.interfaces)
        interfaces.Append(JsonValue::CreateStringValue(widen(interface_name)));
    result.SetNamedValue(L"interfaces", interfaces);
    JsonArray members;
    for (const auto& member : type.members)
    {
        auto name = std::string_view(member.name);
        const bool getter = name.starts_with("get "), setter = name.starts_with("set ");
        if (getter || setter)
            name.remove_prefix(4);
        const bool public_member = type.interface_type || member.declaration.starts_with("public ");
        if (!identifier(name) || name == type.name || (public_only && !public_member))
            continue;
        JsonObject item;
        put(item, L"label", widen(name));
        put(item, L"detail", widen(member.declaration));
        const auto start = member.declaration.find("function ");
        put(item, L"type", start != std::string::npos && !getter && !setter ? L"method" : L"property");
        item.SetNamedValue(L"isPublic", JsonValue::CreateBooleanValue(public_member));
        const auto modifiers = std::string_view(member.declaration).substr(0, member.declaration.find_first_of(":("));
        item.SetNamedValue(L"isStatic", JsonValue::CreateBooleanValue(modifiers.find("static ") != std::string_view::npos));
        members.Append(item);
    }
    result.SetNamedValue(L"members", members);
    return result;
}

std::shared_ptr<const std::wstring> platform_completion(const std::filesystem::path& compiler)
{
    if (compiler.empty())
        return {};
    const auto folder = compiler.parent_path();
    const auto sdk = folder / L"playerglobal.swc";
    const auto library = std::filesystem::is_regular_file(sdk) ? sdk : folder / L"builtin.abc";
    const auto modified = std::filesystem::last_write_time(library);
    static std::mutex guard;
    static std::filesystem::path cached_file;
    static std::filesystem::file_time_type cached_time{};
    static std::shared_ptr<const std::wstring> cached;
    std::lock_guard lock(guard);
    if (!cached || cached_file != library || cached_time != modified)
    {
        JsonObject api;
        for (const auto& type : flash::read_as3_library(library))
            if (type.declaration.starts_with("public "))
                api.SetNamedValue(widen(type.qualified), completion_class(type, true));
        cached = std::make_shared<const std::wstring>(api.Stringify());
        cached_file = library;
        cached_time = modified;
    }
    return cached;
}
}

struct Workspace::SourceEdit
{
    struct Method
    {
        std::size_t tag;
        unsigned id;
        std::shared_ptr<const flash::AbcModule> abc;
    };

    std::shared_ptr<const flash::Movie> movie;
    std::variant<ScriptEntry, Method> target;
    std::string source;
    std::size_t line;
    View return_view;
    std::optional<std::string> original;
    std::wstring id;
    bool dirty = false;
    bool saving = false;
    std::optional<unsigned> character;
    std::shared_ptr<const std::wstring> platform;

    bool new_class() const
    {
        const auto* script = std::get_if<ScriptEntry>(&target);
        return script && !script->type;
    }
};

void Workspace::build_source_editor(const Grid& preview)
{
    source_editor_ = Grid();
    source_editor_.Margin(pad(12));
    source_editor_.Background(brush(base));
    source_editor_.Visibility(Visibility::Collapsed);
    row(source_editor_, 1, GridUnitType::Star);
    row(source_editor_);
    row(source_editor_);
    place(source_editor_, divider(), 1);

    Grid actions;
    actions.Padding(pad(10, 8, 10, 8));
    actions.Background(brush(panel));
    actions.ColumnSpacing(12);
    column(actions, 1, GridUnitType::Star);
    column(actions, 1, GridUnitType::Auto);
    source_feedback_ = label(editor_hint(), 12, secondary);
    source_feedback_.TextWrapping(TextWrapping::Wrap);
    source_feedback_.TextTrimming(TextTrimming::None);
    source_feedback_.VerticalAlignment(VerticalAlignment::Center);
    Automation::AutomationProperties::SetLiveSetting(source_feedback_, Automation::Peers::AutomationLiveSetting::Polite);
    ScrollViewer diagnostics;
    diagnostics.MaxHeight(100);
    diagnostics.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    diagnostics.Content(source_feedback_);
    place(actions, diagnostics, 0);

    source_save_ = Button();
    source_save_.Content(box_value(tr(L"Appliquer")));
    source_save_.Style(Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
    source_save_.IsEnabled(false);
    source_save_.Click([this](auto&&, auto&&) { post_editor_action(L"save"); });
    source_cancel_ = Button();
    source_cancel_.Content(box_value(tr(L"Annuler")));
    source_cancel_.Click([this](auto&&, auto&&) { end_source_edit(); });
    const auto buttons = horizontal(8);
    buttons.VerticalAlignment(VerticalAlignment::Center);
    buttons.Children().Append(source_save_);
    buttons.Children().Append(source_cancel_);
    place(actions, buttons, 0, 1);
    source_actions_ = actions;
    source_actions_.Visibility(Visibility::Collapsed);
    place(source_editor_, actions, 2);
    preview.Children().Append(source_editor_);
}

void Workspace::set_source_editing(bool editing)
{
    busy_ = editing;
    for (const auto& control : {open_, save_, global_search_, source_edit_, document_class_, gallery_back_, replace_, shape_edit_,
        sprite_edit_, link_class_, link_resource_})
        control.IsEnabled(!editing);
    for (const auto& control : {categories_, tags_})
        control.IsEnabled(!editing);
    search_.IsEnabled(!editing);
    save_as_.IsEnabled(!editing);
    for (const auto& tab : tabs_)
        tab.IsEnabled(!editing);
    for (const auto& mode : mode_tabs_)
        mode.IsEnabled(!editing);
    recent_.IsEnabled(!editing);
    export_.IsEnabled(!editing);
    documents_bar_.IsEnabled(!editing);
    script_tabs_bar_.IsEnabled(!editing);
    script_pin_.IsEnabled(!editing);
    script_search_.IsEnabled(!editing);
    scripts_.IsEnabled(!editing);
    source_create_.IsEnabled(!editing && movie_ &&
        (flash::supports_as3_class_creation(*movie_) || flash::supports_avm1_classes(*movie_)));
    create_.IsEnabled(!editing && movie_);
    members_.IsEnabled(!editing);
    for (const auto& child : abc_tools_.Children())
        if (const auto control = child.try_as<Control>())
            control.IsEnabled(!editing);
    toggle_outline_.IsEnabled(!editing);
    source_cancel_.IsEnabled(true);
    source_save_.IsEnabled(false);
    source_actions_.Visibility(editing ? Visibility::Visible : Visibility::Collapsed);
    if (editing)
    {
        ++preview_version_;
        hide_code();
        hide_resource_preview();
        source_editor_.Visibility(Visibility::Visible);
        output_.Visibility(Visibility::Collapsed);
        preview_error_.Visibility(Visibility::Collapsed);
        progress_.Visibility(Visibility::Collapsed);
        progress_.IsActive(false);
    }
    else
        source_editor_.Visibility(Visibility::Collapsed);
    update_abc_visibility();
    if (editing)
    {
        abc_owner_.IsEnabled(false);
        abc_method_list_.IsEnabled(false);
    }
}

void Workspace::open_editor_source()
{
    if (!source_session_ || !source_ready_)
        return;
    JsonObject message;
    put(message, L"action", L"open");
    put(message, L"id", source_session_->id);
    put(message, L"source", widen(source_session_->source));
    const bool french = language() == Language::french;
    put(message, L"locale", french ? L"fr" : L"en");
    message.SetNamedValue(L"newClass", JsonValue::CreateBooleanValue(source_session_->new_class()));
    message.SetNamedValue(L"dirty", JsonValue::CreateBooleanValue(source_session_->dirty));
    message.SetNamedValue(L"line", JsonValue::CreateNumberValue(static_cast<double>(source_session_->line)));
    if (source_session_->original)
        put(message, L"original", widen(*source_session_->original));
    const auto* script = std::get_if<ScriptEntry>(&source_session_->target);
    if (!script)
    {
        message.SetNamedValue(L"instructions", JsonValue::CreateBooleanValue(true));
        JsonArray instructions;
        for (const auto& op : flash::script::opcodes)
        {
            if (op.name.empty() || op.unknown_operands)
                continue;
            JsonArray item;
            item.Append(JsonValue::CreateStringValue(widen(op.name)));
            item.Append(JsonValue::CreateNumberValue(op.value));
            item.Append(JsonValue::CreateNumberValue(op.count));
            instructions.Append(item);
        }
        message.SetNamedValue(L"opcodes", instructions);
    }
    else
    {
        put(message, L"qualified", script->qualified);
        if (source_session_->platform)
            put(message, L"platform", *source_session_->platform);
        JsonObject classes;
        for (const auto& entry : script_entries_)
        {
            if (!entry.type || classes.HasKey(hstring(entry.qualified)))
                continue;
            classes.SetNamedValue(hstring(entry.qualified), completion_class(entry.module->classes()[*entry.type]));
        }
        message.SetNamedValue(L"classes", classes);
    }
    source_web_.Focus(FocusState::Programmatic);
    source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify());
    set_editor_state(editor_hint());
}

void Workspace::show_code(std::string_view code, bool instructions)
{
    code_text_ = widen(code);
    code_id_ = std::to_wstring(++source_revision_);
    code_line_ = std::exchange(next_code_line_, std::nullopt).value_or(1);
    code_visible_ = true;
    code_instructions_ = instructions;
    preview_reference_ = instructions ? CodeReference{} : code_references(code_text_);
    if (code_unavailable_)
    {
        output_.Text(code_text_);
        return;
    }
    output_.Visibility(Visibility::Collapsed);
    source_editor_.Visibility(Visibility::Visible);
    if (source_ready_)
        open_code_preview();
    else
        initialize_code_view();
}

void Workspace::open_code_preview()
{
    if (!code_visible_ || !source_ready_)
        return;
    JsonObject message;
    put(message, L"action", L"preview");
    const bool semantic = !code_instructions_ && mode_ == Mode::scripts && selected_script_ &&
        *selected_script_ < script_entries_.size() && script_entries_[*selected_script_].type.has_value();
    message.SetNamedValue(L"semantic", JsonValue::CreateBooleanValue(semantic));
    message.SetNamedValue(L"canRename", JsonValue::CreateBooleanValue(semantic && can_edit()));
    put(message, L"id", code_id_);
    put(message, L"source", code_text_);
    put(message, L"locale", language() == Language::french ? L"fr" : L"en");
    message.SetNamedValue(L"instructions", JsonValue::CreateBooleanValue(code_instructions_));
    message.SetNamedValue(L"line", JsonValue::CreateNumberValue(static_cast<double>(code_line_)));
    JsonObject classes;
    if (!code_instructions_)
    {
        for (const auto& entry : script_entries_)
            if (entry.type)
                classes.SetNamedValue(hstring(entry.qualified), JsonValue::CreateNullValue());
        if (selected_script_ && abc_)
            if (const auto type = script_entries_[*selected_script_].type)
            {
                const auto& members = abc_->classes()[*type].members;
                JsonArray ranges;
                for (std::size_t i = 0; i < member_ranges_.size(); ++i)
                {
                    const auto& range = member_ranges_[i];
                    if (!members[i].method || range.first_line >= range.past_last_line)
                        continue;
                    JsonArray item;
                    item.Append(JsonValue::CreateNumberValue(static_cast<double>(i)));
                    item.Append(JsonValue::CreateNumberValue(static_cast<double>(range.first_line)));
                    item.Append(JsonValue::CreateNumberValue(static_cast<double>(range.past_last_line)));
                    ranges.Append(item);
                }
                message.SetNamedValue(L"methodRanges", ranges);
            }
    }
    message.SetNamedValue(L"classes", classes);
    source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify());
}

void Workspace::hide_code()
{
    if (!code_visible_)
        return;
    code_visible_ = false;
    member_ranges_.clear();
    preview_reference_ = {};
    code_text_.clear();
    source_editor_.Visibility(Visibility::Collapsed);
    if (source_ready_)
    {
        JsonObject message;
        put(message, L"action", L"close");
        put(message, L"id", code_id_);
        source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify());
    }
}

void Workspace::jump_to_code_line(std::size_t line)
{
    if (!code_visible_ || !line)
        return;
    code_line_ = line;
    if (source_ready_)
    {
        JsonObject message;
        put(message, L"action", L"goto");
        put(message, L"id", code_id_);
        message.SetNamedValue(L"line", JsonValue::CreateNumberValue(static_cast<double>(line)));
        source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify());
    }
}

void Workspace::code_preview_message(std::wstring_view action, const JsonObject& message)
{
    if (action == L"scroll")
    {
        const auto line = message.GetNamedNumber(L"line", 1);
        if (line >= 1 && line <= code_text_.size() + 1)
            code_line_ = static_cast<std::size_t>(line);
    }
    else if (action == L"shortcut")
        run_shortcut(message.GetNamedString(L"name", L""));
    else if (action == L"symbolReferences" || action == L"renameSymbol")
    {
        const auto line = message.GetNamedNumber(L"line", 0), col = message.GetNamedNumber(L"column", 0);
        if (line > 0 && col > 0 && line <= code_text_.size() && col <= code_text_.size())
            symbol_action(action == L"renameSymbol",static_cast<std::size_t>(line),static_cast<std::size_t>(col));
    }
    else if (action == L"references" || action == L"findInScripts")
    {
        const auto token = message.GetNamedString(L"token", L"");
        if (token.size() > 256 || busy_ || source_session_) return;
        global_search_term_ = token;
        global_search_options_.regex = false;
        global_search_options_.match_case = action == L"references";
        show_global_search(action == L"references" ? flash::SearchArea::references : flash::SearchArea::source);
    }
    else if (action == L"member")
    {
        const auto index = message.GetNamedNumber(L"index", -1);
        if (index >= 0 && index < static_cast<double>(member_ranges_.size()))
            select_source_member(static_cast<std::size_t>(index));
    }
    else if (action == L"file" && !busy_)
        follow_swf_reference(message.GetNamedString(L"path", L""));
    else if (action == L"reference" && !busy_ && preview_reference_)
    {
        const auto kind = message.GetNamedString(L"kind", L"");
        const auto name = message.GetNamedString(L"name", L"");
        const auto receiver = message.GetNamedString(L"receiver", L"");
        if (name.empty() || name.size() > 512 || receiver.size() > 512)
            return;
        auto navigate = preview_reference_(receiver, name, kind == L"type" ? CodeReferenceKind::type :
            kind == L"constructor" ? CodeReferenceKind::constructor : CodeReferenceKind::call);
        if (navigate)
            navigate();
    }
}

void Workspace::post_editor_action(std::wstring_view action)
{
    if (!source_session_ || !source_ready_)
        return;
    JsonObject message;
    put(message, L"action", action);
    put(message, L"id", source_session_->id);
    source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify());
}

void Workspace::set_editor_state(std::wstring_view feedback, bool error)
{
    if (!source_session_)
        return;
    source_feedback_.Foreground(brush(error ? danger : secondary));
    const auto diagnostic = error ? localized_error(feedback) : std::wstring(feedback);
    source_feedback_.Text(diagnostic);
    source_save_.IsEnabled(source_ready_ && source_session_->dirty && !source_session_->saving);
    source_cancel_.IsEnabled(!source_session_->saving);
    if (source_ready_)
    {
        JsonObject message;
        put(message, L"action", L"state");
        put(message, L"id", source_session_->id);
        put(message, L"error", error ? std::wstring_view(diagnostic) : std::wstring_view{});
        message.SetNamedValue(L"locked", JsonValue::CreateBooleanValue(source_session_->saving));
        source_web_.CoreWebView2().PostWebMessageAsJson(message.Stringify());
    }
}

void Workspace::end_source_edit()
{
    if (!source_session_ || source_session_->saving)
        return;
    post_editor_action(L"close");
    next_code_line_ = source_session_->line;
    const auto view = source_session_->return_view;
    const bool creating = source_session_->new_class();
    const bool pcode = std::holds_alternative<SourceEdit::Method>(source_session_->target);
    source_session_.reset();
    set_source_editing(false);
    set_view(view);
    (creating ? source_create_ : source_edit_).Focus(FocusState::Programmatic);
    status(tr(pcode && view == View::instructions ? L"P-code affiché" : L"Source ActionScript affiché"));
}

bool Workspace::has_source_draft() const { return source_session_ && source_session_->dirty; }
bool Workspace::source_save_in_progress() const { return source_session_ && source_session_->saving; }

fire_and_forget Workspace::edit_class()
{
    if (!can_edit()) co_return;
    if (busy_ || source_preparing_ || !movie_ || !selected_script_)
        co_return;
    if (auto script = script_entries_[*selected_script_]; script.type)
        begin_class_source(std::move(script));
}

fire_and_forget Workspace::create_class(std::optional<unsigned> character)
{
    if (!can_edit()) co_return;
    if (busy_ || source_preparing_ || (!character && mode_ != Mode::scripts) || !movie_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto legacy = flash::supports_avm1_classes(*movie);
    if (!legacy && !flash::supports_as3_class_creation(*movie))
        co_return;
    try
    {
        std::string parent_type;
        if (character)
        {
            const auto tag = movie->character(*character);
            if (!tag)
                co_return;
            parent_type = legacy ? "MovieClip" : flash::as3_resource_base(movie->tags()[*tag].code);
            if (parent_type.empty())
                co_return;
        }
        TextBox input;
        input.Header(box_value(tr(L"Nom complet de la classe")));
        input.PlaceholderText(tr(L"exemple.outils.MaClasse"));
        input.MaxLength(240);
        if (!character && selected_script_)
        {
            const auto& entry = script_entries_[*selected_script_];
            if (entry.type && !entry.package.empty())
                input.Text(entry.package + L".");
            else if (!flash::avm1_class_name(*movie, entry.tag).empty())
                if (const auto dot = entry.qualified.rfind(L'.'); dot != std::wstring::npos)
                    input.Text(entry.qualified.substr(0, dot + 1));
        }
        TextBlock feedback = label(L"", 12, danger);
        feedback.TextWrapping(TextWrapping::Wrap);
        StackPanel fields;
        fields.Spacing(8);
        fields.Children().Append(input);
        ComboBox bases;
        if (character)
            fields.Children().Append(label(format_message(L"Ressource #{} · classe de base {}", *character, widen(parent_type)), 12, secondary));
        else if (!legacy)
        {
            bases.Header(box_value(tr(L"Classe de base")));
            bases.HorizontalAlignment(HorizontalAlignment::Stretch);
            for (const auto name : {L"Object", L"flash.display.MovieClip", L"flash.display.Sprite"})
                bases.Items().Append(box_value(name));
            bases.SelectedIndex(0);
            fields.Children().Append(bases);
        }
        else
            fields.Children().Append(label(tr(L"Classe ActionScript 2 dérivée de MovieClip"), 12, secondary));
        fields.Children().Append(feedback);
        ContentDialog prompt;
        prompt.XamlRoot(root_.XamlRoot());
        prompt.Title(box_value(tr(character ? L"Nouvelle classe liée" : L"Nouvelle classe ActionScript")));
        prompt.Content(fields);
        prompt.PrimaryButtonText(tr(L"Créer"));
        prompt.CloseButtonText(tr(L"Annuler"));
        prompt.DefaultButton(ContentDialogButton::Primary);
        prompt.PrimaryButtonClick([this, input, feedback](auto&&, const ContentDialogButtonClickEventArgs& args)
        {
            const auto name = input.Text();
            if (!flash::valid_as3_class_name(to_string(name)))
            {
                feedback.Text(tr(L"Saisissez un nom de classe valide, avec ou sans package."));
                args.Cancel(true);
            }
            else if (std::ranges::any_of(script_entries_, [&](const ScriptEntry& entry)
            {
                return (entry.type || !flash::avm1_class_name(*movie_, entry.tag).empty()) &&
                    entry.qualified == std::wstring_view(name);
            }))
            {
                feedback.Text(tr(L"Cette classe existe déjà dans le SWF."));
                args.Cancel(true);
            }
        });
        if (co_await prompt.ShowAsync() != ContentDialogResult::Primary || closed_ || movie_ != movie)
            co_return;
        const std::wstring qualified(input.Text());
        if (legacy)
        {
            create_legacy_class(to_string(input.Text()), character);
            co_return;
        }
        const auto split = qualified.rfind(L'.');
        const auto package = split == std::wstring::npos ? std::wstring{} : qualified.substr(0, split);
        const auto name = split == std::wstring::npos ? qualified : qualified.substr(split + 1);
        if (character)
        {
            if (mode_ != Mode::scripts)
                switch_mode(Mode::scripts);
        }
        else if (bases.SelectedIndex() > 0)
            parent_type = to_string(unbox_value<hstring>(bases.SelectedItem()));
        begin_class_source({0, {}, {}, package, name, qualified, {}}, std::move(parent_type), character);
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
}

fire_and_forget Workspace::create_legacy_class(std::string qualified, std::optional<unsigned> character)
{
    if (!can_edit()) co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const apartment_context ui;
    busy_ = true;
    status(tr(L"Création de la classe ActionScript 2…"));
    std::shared_ptr<const flash::Movie> edited;
    std::vector<std::size_t> insertions;
    std::vector<Row> rows;
    std::wstring problem;
    co_await resume_background();
    try
    {
        auto result = flash::add_avm1_class(*movie, qualified, insertions);
        if (character)
        {
            std::vector<std::size_t> added;
            if (auto linked = flash::set_avm1_resource_class(result, *character, qualified, added))
                result = std::move(*linked);
            const auto first = insertions.front(), count = insertions.size();
            for (const auto index : added)
                insertions.push_back(index < first ? index : index < first + count ? first : index - count);
            std::ranges::sort(insertions);
        }
        edited = std::make_shared<flash::Movie>(std::move(result));
        rows = index_rows(*edited);
    }
    catch (const std::exception& error) { problem = widen(error.what()); }
    co_await ui;
    if (closed_)
        co_return;
    busy_ = false;
    if (!problem.empty())
    {
        status(localized_error(problem), true);
        co_return;
    }
    const auto active = movie_ == movie;
    if (apply_document_edit(movie, std::move(edited), std::move(rows), {}, false, insertions))
    {
        if (active)
            open_script_target({{}, {}, widen(qualified), {}, {}, View::source});
        status(tr(L"Modifications appliquées au SWF"));
    }
}

fire_and_forget Workspace::begin_class_source(ScriptEntry script, std::string parent_type, std::optional<unsigned> character)
{
    if (!can_edit()) co_return;
    if (busy_ || source_preparing_ || !movie_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto previous_view = view_;
    const auto line = script.type && view_ == View::source ? code_line_ : 1;
    source_preparing_ = true;
    struct Preparing { bool& busy; ~Preparing() { busy = false; } } preparing{source_preparing_};
    const apartment_context ui_thread;
    try
    {
        status(tr(L"Préparation du source ActionScript…"));
        co_await resume_background();
        std::string source, error;
        try
        {
            if (script.type)
                source = script.module->decompile_class(*script.type).text;
            else
            {
                const auto package = script.package.empty() ? std::string{} : " " + to_string(hstring(script.package));
                const auto name = to_string(hstring(script.name));
                const auto imports = parent_type.empty() ? "" : "    import " + parent_type + ";\n\n";
                const auto parent = parent_type.empty() ? "" : " extends " + parent_type.substr(parent_type.rfind('.') + 1);
                const auto super = parent_type.empty() ? "" :
                    parent_type == "flash.display.BitmapData" ? "            super(1, 1);\n" : "            super();\n";
                source = std::format("package{}\n{{\n{}    public class {}{}\n    {{\n        public function {}()\n        {{\n{}        }}\n    }}\n}}\n",
                    package, imports, name, parent, name, super);
            }
        }
        catch (const std::exception& problem) { error = problem.what(); }
        std::shared_ptr<const std::wstring> platform;
        if (error.empty())
            try { platform = platform_completion(find_class_compiler(false)); }
            catch (const std::exception&) {} // The editor still has its built-in API when the SDK is unavailable.
        co_await ui_thread;
        if (closed_ || busy_ || movie_ != movie || (script.type && (!selected_script_ ||
            script_entries_[*selected_script_].qualified != script.qualified ||
            script_entries_[*selected_script_].tag != script.tag)))
            co_return;
        if (!error.empty())
        {
            status(widen(error), true);
            co_return;
        }
        if (script.type && view_ != View::source)
            set_view(View::source);
        start_source_edit({movie, script, std::move(source), line, script.type ? View::source : previous_view,
            {}, {}, !script.type, false, character, std::move(platform)}, script.qualified);
        if (!script.type)
        {
            detail_title_.Text(script.qualified);
            detail_meta_.Text(character ? format_message(L"Nouvelle classe liée à la ressource #{}", *character) :
                tr(L"Nouvelle classe ActionScript"));
        }
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(widen(error.what()), true); }
}

fire_and_forget Workspace::begin_method_source(bool simplify)
{
    if (!can_edit()) co_return;
    if (busy_ || source_preparing_ || !movie_ || !selected_ || !abc_ || !abc_method_)
        co_return;
    const auto lifetime = shared_from_this();
    const auto movie = movie_;
    const auto abc = abc_;
    const auto tag = *selected_;
    const auto method = *abc_method_;
    const auto& info = abc->methods().at(method);
    if (!info.code_size || (simplify && info.handlers))
        co_return;
    source_preparing_ = true;
    const apartment_context ui_thread;
    status(tr(L"Préparation du P-code…"));
    co_await resume_background();
    std::string source, failure;
    std::optional<std::string> original;
    try
    {
        source = abc->pcode(method, simplify);
        if (simplify)
            original = abc->pcode(method);
    }
    catch (const std::exception& error) { failure = error.what(); }
    co_await ui_thread;
    source_preparing_ = false;
    if (closed_ || busy_ || movie_ != movie || selected_ != tag || abc_ != abc || abc_method_ != method)
        co_return;
    if (!failure.empty())
    {
        status(widen(failure), true);
        co_return;
    }
    try
    {
        const auto previous_view = view_;
        const auto line = !simplify && view_ == View::instructions ? code_line_ : 1;
        if (view_ != View::instructions)
            set_view(View::instructions);
        const bool dirty = original && source != *original;
        start_source_edit({movie, SourceEdit::Method{tag, method, abc}, std::move(source), line, previous_view,
            std::move(original), {}, dirty}, widen(info.signature));
    }
    catch (const hresult_error& error) { if (!closed_) status(error.message(), true); }
    catch (const std::exception& error) { if (!closed_) status(widen(error.what()), true); }
}

void Workspace::start_source_edit(SourceEdit session, std::wstring_view title)
{
    session.id = std::to_wstring(++source_revision_);
    source_session_ = std::make_shared<SourceEdit>(std::move(session));
    set_source_editing(true);
    set_editor_state(tr(L"Chargement de l’éditeur…"));
    status(std::wstring(tr(L"Édition de ")) + std::wstring(title));
    if (source_ready_)
        open_editor_source();
    else
    {
        code_unavailable_ = false;
        initialize_code_view();
    }
}

fire_and_forget Workspace::initialize_code_view()
{
    if (code_initializing_ || source_ready_ || closed_)
        co_return;
    const auto lifetime = shared_from_this();
    code_initializing_ = true;
    auto failed = [this](std::wstring_view message)
    {
        if (closed_)
            return;
        code_unavailable_ = true;
        if (source_session_)
            set_editor_state(message, true);
        else if (code_visible_)
        {
            source_editor_.Visibility(Visibility::Collapsed);
            output_.Text(code_text_);
            output_.Visibility(Visibility::Visible);
        }
    };
    try
    {
        const auto assets = editor_assets();
        if (source_web_)
        {
            source_web_.Close();
            const auto children = source_editor_.Children();
            std::uint32_t index{};
            if (children.IndexOf(source_web_, index))
                children.RemoveAt(index);
        }
        source_web_ = WebView2();
        source_web_.DefaultBackgroundColor(color(base));
        Automation::AutomationProperties::SetName(source_web_, tr(L"Éditeur de code"));
        place(source_editor_, source_web_, 0);
        co_await source_web_.EnsureCoreWebView2Async();
        if (closed_)
            co_return;
        const auto web = source_web_.CoreWebView2();
        web.SetVirtualHostNameToFolderMapping(hstring(editor_host), assets.wstring(), CoreWebView2HostResourceAccessKind::Deny);
        web.Settings().AreDevToolsEnabled(false);
        web.Settings().AreDefaultContextMenusEnabled(false);
        web.Settings().AreDefaultScriptDialogsEnabled(false);
        web.Settings().AreBrowserAcceleratorKeysEnabled(false);
        web.NavigationStarting([](auto&&, const CoreWebView2NavigationStartingEventArgs& event)
        {
            event.Cancel(event.Uri() != editor_url);
        });
        web.NewWindowRequested([](auto&&, const CoreWebView2NewWindowRequestedEventArgs& event) { event.Handled(true); });
        const auto weak = weak_from_this();
        web.NavigationCompleted([weak, failed](auto&&, const CoreWebView2NavigationCompletedEventArgs& event)
        {
            if (const auto self = weak.lock(); self && !self->closed_ && !event.IsSuccess())
            {
                self->code_initializing_ = false;
                failed(tr(L"Impossible de charger les ressources de l’éditeur."));
            }
        });
        web.WebMessageReceived([weak](auto&&, const CoreWebView2WebMessageReceivedEventArgs& event)
        {
            const auto self = weak.lock();
            if (!self || self->closed_ || event.Source() != editor_url)
                return;
            try
            {
                const auto message = JsonObject::Parse(event.WebMessageAsJson());
                const auto action = message.GetNamedString(L"action", L"");
                if (action == L"ready")
                {
                    self->code_initializing_ = false;
                    self->source_ready_ = true;
                    self->apply_theme();
                    if (self->source_session_)
                        self->open_editor_source();
                    else
                        self->open_code_preview();
                }
                else if (self->source_session_ && message.GetNamedString(L"id", L"") == self->source_session_->id)
                {
                    if (action == L"changed")
                    {
                        self->source_session_->dirty = message.GetNamedBoolean(L"dirty", false);
                        self->source_save_.IsEnabled(self->source_session_->dirty && !self->source_session_->saving);
                    }
                    else if (action == L"save")
                        self->save_editor_source(to_string(message.GetNamedString(L"source")));
                    else if (action == L"editedAfterError" && !self->source_session_->saving)
                        self->set_editor_state(editor_hint());
                    else if (action == L"cancel")
                        self->end_source_edit();
                }
                else if (self->code_visible_ && !self->source_session_ && message.GetNamedString(L"id", L"") == self->code_id_)
                    self->code_preview_message(action, message);
            }
            catch (const hresult_error& error) { self->status(error.message(), true); }
        });
        web.Navigate(hstring(editor_url));
    }
    catch (const hresult_error& error) { code_initializing_ = false; failed(error.message()); }
    catch (const std::exception& error) { code_initializing_ = false; failed(widen(error.what())); }
}

fire_and_forget Workspace::save_editor_source(std::string source)
{
    if (!can_edit()) co_return;
    const auto session = source_session_;
    if (!session || session->saving || !session->dirty)
        co_return;
    const auto lifetime = shared_from_this();
    const auto* method = std::get_if<SourceEdit::Method>(&session->target);
    const auto* script = std::get_if<ScriptEntry>(&session->target);
    std::wstring problem;
    try
    {
        session->saving = true;
        set_editor_state(tr(method ? L"Assemblage et validation du P-code…" : L"Compilation et validation du bloc ABC…"));
        const auto qualified = script ? to_string(hstring(script->qualified)) : std::string{};
        const auto french = language() == Language::french;
        const apartment_context ui_thread;
        co_await resume_background();
        std::shared_ptr<flash::Movie> edited;
        std::vector<Row> rows;
        std::vector<std::size_t> insertions;
        bool unchanged = false;
        try
        {
            if (method)
            {
                const auto abc = method->abc->replace_method(method->id, source);
                unchanged = std::ranges::equal(abc, flash::abc_bytecode(*session->movie, method->tag));
                if (!unchanged)
                    edited = std::make_shared<flash::Movie>(flash::replace_abc(*session->movie, method->tag, abc));
            }
            else
            {
                auto compiler = find_class_compiler(false);
                if (compiler.empty())
                {
                    co_await ui_thread;
                    if (closed_ || source_session_ != session)
                        co_return;
                    set_editor_state(tr(L"Téléchargement des outils ActionScript 3…"));
                    co_await resume_background();
                    compiler = find_class_compiler(true);
                    co_await ui_thread;
                    if (closed_ || source_session_ != session)
                        co_return;
                    set_editor_state(tr(L"Compilation et validation du bloc ABC…"));
                    co_await resume_background();
                }
                std::size_t abc_insertion{};
                auto result = script->type ?
                    flash::compile_as3_class(*session->movie, script->tag, qualified, source, compiler, french) :
                    flash::add_as3_class(*session->movie, qualified, source, compiler, french, &abc_insertion);
                if (!script->type)
                {
                    insertions.push_back(abc_insertion);
                    if (session->character)
                    {
                        std::vector<std::size_t> links;
                        if (auto linked = flash::set_as3_resource_class(result, *session->character, qualified, links))
                            result = std::move(*linked);
                        for (const auto index : links)
                            insertions.push_back(index - (index > abc_insertion ? 1 : 0));
                        std::ranges::sort(insertions);
                    }
                }
                unchanged = script->type && std::ranges::equal(result.uncompressed(), session->movie->uncompressed());
                if (!unchanged)
                    edited = std::make_shared<flash::Movie>(std::move(result));
            }
            if (edited)
                rows = index_rows(*edited);
        }
        catch (const hresult_error& error) { problem = error.message(); }
        catch (const std::exception& error) { problem = widen(error.what()); }
        co_await ui_thread;
        if (closed_ || source_session_ != session)
            co_return;
        if ((edited || unchanged) && problem.empty())
        {
            session->saving = false;
            if (method)
                session->return_view = View::instructions;
            end_source_edit();
            if (unchanged)
                co_return;
            if (method)
            {
                const auto selected_script = selected_script_ ?
                    std::optional(script_entries_[*selected_script_].qualified) : std::nullopt;
                apply_document_edit(session->movie, std::move(edited), std::move(rows), method->tag);
                if (mode_ == Mode::scripts && selected_script)
                    open_script_target({method->tag, {}, *selected_script, method->id, session->line, View::instructions});
                else if (mode_ == Mode::tags && selected_ == method->tag)
                {
                    abc_method_ = method->id;
                    next_code_line_ = session->line;
                    set_view(View::instructions);
                }
            }
            else
            {
                apply_document_edit(session->movie, std::move(edited), std::move(rows), {}, false, insertions);
                open_script_target({script->type ? std::optional{script->tag} : std::nullopt,
                    {}, script->qualified, {}, session->line, View::source});
            }
            status(tr(L"Modifications appliquées au SWF"));
            co_return;
        }
    }
    catch (const hresult_error& error) { problem = error.message(); }
    catch (const std::exception& error) { problem = widen(error.what()); }
    if (!closed_ && source_session_ == session)
    {
        session->saving = false;
        set_editor_state(localized_error(problem), true);
    }
}
}
