//
//  R4DebugMidgameEditor.h
//  libRealSpace
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "r4/gpu/device.h"
#include "R4DebugGame.h"
#include "R4DebugView.h"
#include "R4MidgamePreview.h"

#include <map>
#include <string>
#include <vector>

class R4DebugMidgameEditor : public IActivity, public R4DebugView {
public:
    R4DebugMidgameEditor();
    ~R4DebugMidgameEditor() override;
    void init(void) override;
    void runFrame(void) override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    enum ClipKind {
        CLIP_NONE,
        CLIP_BACKGROUND,
        CLIP_SPRITE,
        CLIP_CHARACTER,
        CLIP_FOREGROUND,
        CLIP_TEXT,
        CLIP_MUSIC,
        CLIP_SOUND
    };
    struct Clip {
        ClipKind kind{CLIP_NONE};
        size_t shot{0};
        size_t index{0};
        int start{0};
        int length{1};
        const void *id{nullptr};
    };
    struct Row {
        ClipKind kind{CLIP_NONE};
        size_t lane{0};
        std::string label;
        float top{0.0f};
        float height{0.0f};
    };
    struct Waveform {
        std::vector<float> peaks;
        float seconds{0.0f};
    };
    struct Thumbnail {
        r4::gpu::TextureHandle texture;
    };

    void listFiles();
    void listArchives();
    void openFile(size_t index);
    void saveFile(const std::string &filename);
    bool readyToSave();
    PakArchive *archive(const std::string &name);
    std::string archiveLabel(PakArchive *pak);
    RSImageSet *loadImage(PakArchive *pak, int entry, MIDGAME_LAYER_COMMON &common);
    bool entryIsArchive(PakArchive *pak, int entry);
    bool openEntryAsArchive(r4::ui::Context &gui, PakArchive *&pak, int &entry, RSImageSet *image);
    void reloadImage(MIDGAME_SHOT_BG *bg);
    void reloadImage(MIDGAME_SHOT_SPRITE *sprite);

    int shotLength(size_t shot) const;
    int shotStart(size_t shot) const;
    int totalFrames() const;
    int globalFrame() const;
    void seek(int global);
    void seekShot(size_t shot, int frame);
    float framesPerSecond(MIDGAME_SHOT *shot) const;
    void edited();
    void editedImage(const void *id);

    std::vector<Clip> clips(std::vector<Row> &rows);
    MIDGAME_LAYER_COMMON *clipCommon(const Clip &clip);
    uint16_t *clipFrameStart(const Clip &clip);
    uint16_t *clipFrameCount(const Clip &clip);
    std::string clipLabel(const Clip &clip);
    r4::ui::Color clipColor(ClipKind kind, bool selected);
    const Waveform &waveform(MIDGAME_SHOT_SOUND *sound);
    int soundFrames(MIDGAME_SHOT_SOUND *sound, MIDGAME_SHOT *shot);
    bool thumbnailOf(const Clip &clip, r4::gpu::TextureHandle &texture);
    void releaseTextures();
    void preloadThumbnails(const std::vector<Clip> &all);
    void uploadPreview();
    r4::gpu::TextureHandle frameTexture(FrameBuffer *fb, VGAPalette *palette);

    void previewPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void transport(r4::ui::Context &gui);
    void timelinePanel(r4::ui::Context &gui, r4::ui::Rect area);
    void scrollBars(r4::ui::Context &gui, r4::ui::Rect canvas, float left, float tracks_height, float rows_height);
    void drawRuler(r4::ui::Context &gui, r4::ui::Rect area, float left);
    void drawRows(r4::ui::Context &gui, r4::ui::Rect area, float left, const std::vector<Row> &rows);
    void drawClip(r4::ui::Context &gui, r4::ui::Rect area, float left, const Row &row, const Clip &clip);
    void dragClip(const Clip &clip, float dx, bool trim);
    void propertiesPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void fileProperties(r4::ui::Context &gui);
    void addProperties(r4::ui::Context &gui);
    void shotProperties(r4::ui::Context &gui, MIDGAME_SHOT *shot);
    void clipProperties(r4::ui::Context &gui);
    void backgroundProperties(r4::ui::Context &gui, MIDGAME_SHOT_BG *bg);
    void spriteProperties(r4::ui::Context &gui, MIDGAME_SHOT_SPRITE *sprite);
    void characterProperties(r4::ui::Context &gui, MIDGAME_SHOT_CHARACTER *chara);
    void textProperties(r4::ui::Context &gui, MIDGAME_TEXT_LINE *line);
    void soundProperties(r4::ui::Context &gui, MIDGAME_SHOT_SOUND *sound);
    void commonProperties(r4::ui::Context &gui, MIDGAME_LAYER_COMMON &common);
    void pointProperties(r4::ui::Context &gui, const char *label, Point2D &point);
    bool pickArchive(r4::ui::Context &gui, const char *label, PakArchive *&pak, bool allow_none);
    bool editValue(r4::ui::Context &gui, const char *label, int &value, int min, int max);
    bool editValue(r4::ui::Context &gui, const char *label, int16_t &value, int min, int max);
    bool editValue(r4::ui::Context &gui, const char *label, uint16_t &value, int min, int max);
    bool editValue(r4::ui::Context &gui, const char *label, uint8_t &value, int min, int max);
    bool editValue(r4::ui::Context &gui, const char *label, int8_t &value, int min, int max);
    void keyboard(r4::ui::Context &gui);
    void wrappedText(r4::ui::Context &gui, const std::string &text);

    void addLayer(ClipKind kind);
    void addSound();
    void deleteSelected();
    void newShot();
    void duplicateShot();
    void deleteShot();
    MIDGAME_SHOT *currentShot();
    void select(ClipKind kind, size_t shot, size_t index);

    R4MidgamePreview *preview_{nullptr};
    r4::gpu::Device *device_{nullptr};
    R4DebugGame::Game game_{R4DebugGame::Game::NONE};
    std::vector<std::string> files_;
    int file_index_{-1};
    std::string file_;
    std::string save_name_;
    std::vector<std::string> archive_names_;
    std::map<std::string, PakArchive *> archives_;
    size_t shot_{0};
    int frame_{0};
    bool playing_{false};
    float play_clock_{0.0f};
    Uint64 last_ticks_{0};
    float zoom_{6.0f};
    float scroll_{0.0f};
    float track_scroll_{0.0f};
    int followed_frame_{-1};
    float scroll_target_{0.0f};
    bool scroll_following_{false};
    bool preload_pending_{false};
    Uint64 timeline_ticks_{0};
    float properties_width_{300.0f};
    ClipKind selected_kind_{CLIP_NONE};
    size_t selected_shot_{0};
    size_t selected_index_{0};
    const void *drag_target_{nullptr};
    float drag_rest_{0.0f};
    bool preview_dirty_{true};
    bool texture_dirty_{true};
    r4::gpu::TextureHandle preview_texture_;
    bool preview_texture_made_{false};
    std::map<const void *, Thumbnail> thumbnails_;
    std::map<const MIDGAME_SOUND *, Waveform> waveforms_;
    int properties_tab_{0};
    int new_sound_archive_{-1};
    int new_sound_entry_{0};
    int palette_archive_{-1};
    int palette_entry_{0};
    const MIDGAME_LAYER_COMMON *edited_common_{nullptr};
    std::string path_text_;
    std::string sequence_text_;
    std::string status_;
    bool space_down_{false};
    bool left_down_{false};
    bool right_down_{false};
};
