#pragma once

#include <array>
#include <functional>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace flash
{
using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;
// A SymbolClass name or the index of a directly associated AVM1 script tag.
using ResourceScript = std::variant<std::string, std::size_t>;

enum class Category { timeline, scripts, images, shapes, sounds, text, fonts, sprites, binary, other, buttons };
std::wstring_view category_name(Category category);
std::string_view tag_name(unsigned code);

struct Tag
{
    unsigned code;
    Category category;
    std::size_t header_offset;
    std::size_t offset;
    std::size_t size;
    std::optional<std::size_t> parent;
    std::optional<unsigned> character_id;
    std::string name;
    std::size_t next_sibling;
};

struct Header
{
    char compression;
    unsigned version;
    std::size_t stored_size;
    std::size_t expanded_size;
    std::int32_t left, right, top, bottom;
    double frames_per_second;
    unsigned frame_count;
};

struct StageSettings
{
    std::int32_t left = 0, right = 12800, top = 0, bottom = 9600;
    double fps = 24;
    std::array<std::uint8_t, 3> background{255, 255, 255};
};

class Movie
{
public:
    static Movie open(const std::filesystem::path& path);
    static Movie open_for_conversion(const std::filesystem::path& path);
    static Movie parse(ByteView bytes);
    static Movie import_xml(ByteView xml);
    static Movie create(const StageSettings& stage, bool action_script_3);
    StageSettings stage_settings() const;
    Movie replace_stage_settings(const StageSettings& stage, std::optional<std::size_t>& insertion) const;

    const Header& header() const noexcept { return header_; }
    const std::vector<Tag>& tags() const noexcept { return tags_; }
    ByteView data(std::size_t index) const;
    std::optional<std::size_t> character(unsigned id) const;
    std::span<const ResourceScript> resource_scripts(std::size_t index) const;
    std::span<const std::size_t> script_resources(const ResourceScript& script) const;
    const std::optional<std::string>& document_class() const noexcept { return document_class_; }
    const std::string& recovery_notice() const noexcept { return recovery_notice_; }
    ByteView uncompressed() const noexcept { return bytes_; }
    Bytes compressed() const;
    std::string export_xml() const;
    Movie replace_tag(std::size_t index, ByteView replacement, std::optional<unsigned> new_code = {}) const;
    Movie insert_root_tag(std::size_t before, unsigned code, ByteView payload) const;
    Movie insert_timeline_records(std::size_t before, ByteView records, std::optional<unsigned> frame_count = {}) const;
    Movie replace_root_records(ByteView records) const;
    Movie replace_binary(std::size_t index, ByteView replacement) const;
    Movie replace_text(std::size_t index, std::string_view utf8) const;
    Movie replace_image(std::size_t index, ByteView encoded) const;
    Movie replace_sound(std::size_t index, const std::filesystem::path& audio) const;

private:
    static Movie decode(ByteView bytes, Bytes&& owned = {}, bool recover = false);
    std::size_t read_tags(std::size_t start, std::size_t end, std::optional<std::size_t> parent, unsigned depth,
        bool recover_tail = false);
    void resolve_names();

    Header header_{};
    std::size_t tag_offset_{};
    Bytes bytes_;
    std::vector<Tag> tags_;
    std::unordered_map<unsigned, std::size_t> characters_;
    std::unordered_map<unsigned, std::vector<ResourceScript>> resource_scripts_;
    std::unordered_map<std::string, std::vector<std::size_t>> class_resources_;
    std::unordered_map<std::size_t, std::vector<std::size_t>> action_resources_;
    std::optional<std::string> document_class_;
    std::string recovery_notice_;
};

struct Asset
{
    std::wstring extension;
    Bytes bytes;
};

struct FramePreview
{
    Asset image;
    unsigned omitted{};
    bool viewport_changed = false;
};

struct SpriteInstance
{
    unsigned depth, character;
    std::string name;
    std::int32_t x, y;
    bool mask, visible;
    std::array<double, 4> matrix;
    unsigned clip_end{};
    unsigned age{}; // Frames elapsed since this placement started.
};

struct TimelineSound
{
    unsigned frame, character;
    unsigned loops = 1;
};

struct EditableSpriteFrame
{
    FramePreview preview;
    std::vector<SpriteInstance> instances;
    std::vector<TimelineSound> sounds;
};

struct PlacementStyle;
struct SpriteInstanceEdit
{
    unsigned frame, depth;
    std::optional<std::array<std::int32_t, 2>> position;
    std::optional<std::string> name;
    std::optional<std::array<double, 4>> matrix;
    std::optional<unsigned> character;
    bool remove{};
    bool motion{};
    bool replace{};
    std::optional<unsigned> morph_target, ratio;
    std::shared_ptr<const PlacementStyle> style;
};

enum class AnimationFormat { gif, apng, svg };

struct SpriteAnimation
{
    Asset image;
    unsigned frames_with_omissions = 0;
};

class TimelinePreview
{
public:
    struct Pose
    {
        unsigned frame = 1;
        std::uint64_t tick = 0, button = 0, button_since = 0;
        bool pressed = false;
        // Only for a standalone button. Zero keeps pointer interaction live.
        unsigned button_state = 0; // 1 up, 2 over, 3 down, 4 hit area
        auto operator<=>(const Pose&) const = default;
    };

    struct HitMap;
    struct Interaction
    {
        std::shared_ptr<const HitMap> hits;
        bool nested_animation = false;
        double aspect_ratio = 1;
        std::uint64_t button_at(double x, double y) const noexcept;
    };

    struct Frame
    {
        FramePreview picture;
        Interaction interaction;
    };

    // The target may be a sprite or a button. An empty target selects the stage.
    TimelinePreview(std::shared_ptr<const Movie> movie, std::optional<std::size_t> target = {});
    ~TimelinePreview();
    Frame render(Pose pose);

private:
    struct State;
    std::unique_ptr<State> state_;
};

struct ExportReport
{
    std::size_t files = 0;
    std::size_t failed = 0;
    std::vector<std::string> errors;
    std::filesystem::path log_file;
    std::vector<std::string> adaptations;
};

unsigned frame_count(const Movie& movie, std::optional<std::size_t> sprite = {});
bool is_button_tag(unsigned code) noexcept;
double playback_fps(const Movie& movie) noexcept;
std::wstring_view animation_extension(AnimationFormat format) noexcept;
FramePreview render_frame(const Movie& movie, unsigned frame, std::optional<std::size_t> sprite = {});
EditableSpriteFrame edit_frame_preview(const Movie& movie, std::optional<std::size_t> sprite, unsigned frame);
Movie replace_timeline_frames(const Movie& movie, std::optional<std::size_t> sprite, std::span<const SpriteInstanceEdit> edits,
    std::vector<std::size_t>& tag_positions, std::span<const TimelineSound> sounds = {});
Asset timeline_symbol_preview(const Movie& movie, std::size_t tag);
void render_sprite_frames(const Movie& movie, std::size_t sprite, const std::function<void(unsigned, FramePreview)>& accept);
SpriteAnimation export_sprite_animation(const Movie& movie, std::size_t sprite, AnimationFormat format, double scale = 1);
ExportReport export_all(const Movie& movie, const std::filesystem::path& destination);
ExportReport export_visuals(const Movie& movie, const std::filesystem::path& destination, std::wstring_view extension);
ExportReport export_project(const Movie& movie, const std::filesystem::path& destination);

enum class WebLanguage { french, english };
enum class WebBackend { javascript, webassembly };
enum class WebExportStage { queued, opening, scripts, timeline, packaging, reuse, page, finished, partial, failed };
struct WebExportUpdate
{
    std::size_t movie;
    WebExportStage stage;
    unsigned percent;
    std::string_view diagnostic{};
    std::size_t issues{};
};
using WebExportDetails = std::function<void(const WebExportUpdate&)>;
ExportReport export_html5(const Movie& movie, const std::filesystem::path& destination, std::string_view title,
    const std::filesystem::path& source = {}, const std::filesystem::path& workspace = {},
    WebLanguage language = WebLanguage::french, WebBackend backend = WebBackend::javascript,
    const WebExportDetails& details = {});
ExportReport export_html5_file(const std::filesystem::path& source, const std::filesystem::path& destination,
    const std::filesystem::path& workspace = {}, WebLanguage language = WebLanguage::french,
    WebBackend backend = WebBackend::javascript);
std::string html5_classes(const Movie& movie);
struct WebWorkspaceReport
{
    std::size_t converted{}, partial{}, failed{};
    std::filesystem::path log_file;
    std::size_t adapted_only{};
};
using WebMovieOverrides = std::vector<std::pair<std::filesystem::path, std::shared_ptr<const Movie>>>;
struct WebWorkspaceMovie
{
    std::filesystem::path path;
    std::vector<std::string> routes;
    std::shared_ptr<const Movie> edited;
};
struct WebWorkspacePlan
{
    std::filesystem::path root, project, public_root;
    std::vector<WebWorkspaceMovie> movies;
    std::vector<std::filesystem::path> public_files;
    std::vector<std::filesystem::path> incomplete_folders;
};
WebWorkspacePlan plan_html5_workspace(const std::filesystem::path& root, const WebMovieOverrides& open_movies = {});
WebWorkspaceReport export_html5_workspace(const WebWorkspacePlan& plan, const std::filesystem::path& destination,
    std::span<const std::size_t> selection, const std::filesystem::path& preferred = {},
    const std::function<void(std::size_t, std::size_t)>& progress = {}, WebLanguage language = WebLanguage::french,
    WebBackend backend = WebBackend::javascript, const WebExportDetails& details = {});
WebWorkspaceReport export_html5_workspace(const std::filesystem::path& root, const std::filesystem::path& destination,
    const std::filesystem::path& preferred = {}, const WebMovieOverrides& open_movies = {},
    const std::function<void(std::size_t, std::size_t)>& progress = {}, WebLanguage language = WebLanguage::french,
    WebBackend backend = WebBackend::javascript);

std::optional<Asset> extract(const Movie& movie, std::size_t index);
bool is_visual_tag(unsigned code) noexcept;
Asset visual_asset(const Movie& movie, std::size_t index);
Asset convert_image(const Asset& image, std::wstring_view extension, double scale = 1);
std::string extract_text(const Movie& movie, std::size_t index);
Asset text_svg(const Movie& movie, std::size_t index);
Asset edit_text_svg(const Movie& movie, std::size_t index);
Asset font_svg(const Movie& movie, std::size_t index);
struct FontPreview
{
    std::string name, full_name, copyright;
    std::vector<wchar_t> characters;
    unsigned units = 1024;
    std::optional<std::array<int, 3>> metrics;
    bool bold{}, italic{}, cff{};
};
FontPreview font_preview(const Movie& movie, std::size_t index);
std::vector<std::string> font_outlines(const Movie& movie, std::size_t index, std::span<const std::size_t> glyphs);
std::string binary_swf_summary(ByteView data);
std::string binary_preview(const Movie& movie, std::size_t index);
bool is_bitmap_tag(unsigned code) noexcept;
bool has_avm1_actions(const Movie& movie, std::size_t index);
std::string disassemble(const Movie& movie, std::size_t index);
std::string decompile(const Movie& movie, std::size_t index);
std::string hex_dump(ByteView bytes, std::size_t limit = 4096);
std::string inspect(const Movie& movie, std::size_t index);
std::string summarize(const Movie& movie);
Bytes read_file(const std::filesystem::path& path);
void write_file(const std::filesystem::path& path, ByteView bytes);
void write_text(const std::filesystem::path& path, std::string_view text);
}
