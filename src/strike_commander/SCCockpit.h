//
//  SCCockpit.h
//  libRealSpace
//
//  Created by Rémi LEONARD on 02/09/2024.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//
#pragma once
#ifndef __libRealSpace__SCCockpit__
#define __libRealSpace__SCCockpit__

#include "precomp.h"
#include "SCCockpitSides.h"


struct HudLine {
    Point2D start;
    Point2D end;
};

class SCCockpit {
protected:

    AssetManager &Assets = AssetManager::getInstance();
    RSFontManager &FontManager = RSFontManager::getInstance();
    RSMixer &Mixer = RSMixer::getInstance();
    RSVGA &VGA = RSVGA::getInstance();
    SCMouse &Mouse = SCMouse::getInstance();

    float radio_mission_timer{0.0f};
    float warning_flash_time{0.0f};
    float overlay_time{0.0f};
    float hit_step_time{0.0f};
    bool betty_missile{false};
    bool betty_pull_up{false};
    bool betty_stall{false};
    bool betty_fuel{false};
    bool hud_pull_up{false};
    std::string status_text;
    float status_timer{0.0f};
    void drawStatus(Point2D pmfd_text, FrameBuffer *fb);
    RLEShape *plaqueFor(int text_width);
    bool hud_stall{false};
    bool hud_fuel{false};
    bool show_ladder{true};
    bool show_tapes{true};
    bool smart_radar{true};
    bool radar_360{true};
    bool smart_raws{true};
    bool g_effects{true};
    bool sun_glare{true};
    bool black_phase{false};
    bool red_phase{false};
    bool glare_visible{false};
    float g_reserve{0.0f};
    bool palette_lut_dirty = true;

    int warnings_frames{0};
    int seeker_tone{-1};
    int current_weapon_id{-1};
    int cpt_x{0};
    int spd_x{0};
    int cpt_y{0};
    int spd_y{0};
    int nbframes{0};

    std::vector<HudLine> horizon;
    RSFont *font;
    RSFont *big_font;
    SCMission *warnings_mission{nullptr};
    std::unordered_map<uint32_t, uint8_t> palette_lut;
    std::unordered_map<std::string, std::string> hud_text_tags;
    
    Camera cockpit_camera;
    MISN_PART *current_target{nullptr};
    SCMissionActors *current_target_actor{nullptr};
    bool hit_animation_playing{false};
    std::map<CockpitFace, SCCockpitSides> cockpit_sides;
    void buildCockpitSides(const std::string &name);
    void showCockpitSides(CockpitFace view, FrameBuffer *fb, int shake_x, int shake_y);
    
    MessageBus::SubscriptionId subscription_id{-1};
    void onEvent(const EventMessage &event);
    void onPlayerHit(const MissionEventActorHit &event);

    bool project_to_screen(Vector3D coord, int &Xout, int &Yout);
    void IdentifyRAWSContact(SCMissionActors *actor, FrameBuffer *fb, float headingRad, Point2D pmfd_left, Point2D raws_size, bool is_zoomed, int rsize);
    void RenderTargetingReticle(FrameBuffer *fb, CHUD_SHAPE *reticleShape, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter);
    bool groundImpact(Vector3D &impact);
    void RenderStraffingReticle(FrameBuffer *fb, CHUD_SHAPE *reticleShape, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter);
    void RenderBombSight(FrameBuffer* fb, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter);
    void RenderMFDS(Point2D mfds, FrameBuffer *fb);
    void RenderMissileHud(Point2D position, FrameBuffer *fb, CHUD *hud, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter);
    void RenderIrTargetHud(Point2D position, FrameBuffer *fb, CHUD *hud, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter);
    void RenderMFDSRadarImplementation(Point2D pmfd_left, float range, const char* mode_name, bool air_mode, FrameBuffer *fb);
    void RenderMFDSRadarSingleTargetImplementation(Point2D pmfd_left, float range, const char *mode_name, bool air_mode, FrameBuffer *fb);
    bool radarContactPosition(MISN_PART *contact, Point2D pmfd_center, float range, bool air_mode, Point2D &position);
    SCMissionActors *radarTargetActor(void);
    int sttRangeNm(float distance);
    int sttAspect(SCMissionActors *target);
    void RenderRadarHorizon(Point2D pmfd_center, FrameBuffer *fb);
    void RenderRadarContact(SCMissionActors *contact, bool friendly, bool air_mode, Point2D pmfd_center, float range, Point2D top_left, Point2D bottom_right, FrameBuffer *fb);
    void RenderGroundContact(SCMissionActors *contact, bool hostile, Point2D position, Point2D top_left, Point2D bottom_right, FrameBuffer *fb);
    bool radar_runway_shown{false};
    void RenderRadarRunways(Point2D pmfd_center, float range, FrameBuffer *fb);
    void BuildPaletteLUT();
    void updateWarnings();
    void updateGEffect(float seconds);
    void updateSunGlare(Vector3D look);
    void showBlackPhase();
    void showRedPhase();
    void recoverReserve(float seconds);
    void sayBetty(size_t entry, const char *reason);
    float pullUpLoadFactor();
    SCMissionActors *targetActor();
    void printTTAG(Point2D pos, HUD_POS &tag, std::string name, FrameBuffer *fb, RSFont *font);
    
public:
    bool isPullUpWarning() const { return this->hud_pull_up; }
    struct ScreenEffect {
        float saturation{1.0f};
        float fade{0.0f};
        Vector3D color{0.0f, 0.0f, 0.0f};
    };
    ScreenEffect screen_effect;
    VGAPalette palette;
    RSCockpit* cockpit{nullptr};
    Vector3D eyePosition();
    bool projectToScreenUnclamped(Vector3D coord, int &Xout, int &Yout);
    RSHud* hud{nullptr};
    FrameBuffer *hud_framebuffer{nullptr};
    FrameBuffer *mfd_right_framebuffer{nullptr};
    FrameBuffer *mfd_left_framebuffer{nullptr};
    FrameBuffer *raws_framebuffer{nullptr};
    FrameBuffer *target_framebuffer{nullptr};
    FrameBuffer *alti_framebuffer{nullptr};
    FrameBuffer *speed_framebuffer{nullptr};
    FrameBuffer *comm_framebuffer{nullptr};
    FrameBuffer *debug_framebuffer{nullptr};

    float pitch{0.0f};
    float roll{0.0f};
    float yaw{0.0f};
    float speed{0.0f};
    float mach{0.0f};
    float altitude{0.0f};
    float heading{0.0f};
    float g_limit{0.0f};
    float g_load{0.0f};
    float pitch_speed{0.0f};
    float yaw_speed{0.0f};
    float roll_speed{0.0f};
    float way_az{0};

    bool gear{false};
    bool flaps{false};
    bool airbrake{false};
    bool mouse_control{false};
    bool show_radars{false};
    bool show_weapons{false};
    bool show_damage{false};
    bool show_comm{false};
    bool show_cam{false};
    bool target_in_range{false};
    bool has_hud_eye_world = false;
    bool debug_print{false};
    bool big_cockpit{false};
    bool is_3d_cockpit{false};
    bool is_f16_cockpit{true};
    bool is_shooting{false};

    int radar_zoom{1};
    int stt_range_nm{10};
    int throttle{0};
    int comm_target{0};
    int frame{0};

    uint8_t *nav_point_id{nullptr};

    RadarMode radar_mode{RadarMode::AARD};
    SCMissionActors *comm_actor{nullptr};
    MISN_PART *target{nullptr};
    MISN_PART *player{nullptr};
    RSProf *player_prof{nullptr};
    std::vector<MISN_PART *> parts;
    Camera *cam;
    CockpitFace face{CockpitFace::CP_FRONT};
    Vector2D weapoint_coords;
    SCPlane *player_plane;
    SCMission *current_mission;
    
    Hud_weapon_mode weapon_mode{Hud_weapon_mode::WM_HUD_LCOS};
    
    
    RSImageSet* crashed_animation_frames_p1{nullptr};
    RSImageSet* crashed_animation_frames_p2{nullptr};
    RSImageSet* eject_animation_frames{nullptr};
    std::vector<uint8_t *> eject_buffers;
    std::vector<PakArchive *> eject_archives;
    void releaseEjectAnimations();
    Vector2D cannonAngularOffset = {0.0f, 0.0f};
    Vector3D targetImpactPointWorld = {0.0f, 0.0f, 0.0f};
    Vector3D hud_eye_world = {0.0f, 0.0f, 0.0f};
    
    SCCockpit();
    virtual ~SCCockpit();
    virtual void init();
    void Update();
    virtual void refreshOptions();
    void updateScreenEffect(Vector3D look, bool cockpit_view, float seconds);
    virtual void Render(CockpitFace face);
    void updateRadarMode();
    void RenderHUD();
    void RenderHUD(Point2D position, FrameBuffer *fb);
    void RenderMFDSWeapon(Point2D pmfd_right, FrameBuffer *fb);
    void RenderMFDSRadar(Point2D pmfd_left, float range, int mode, FrameBuffer *fb);
    void RenderMFDSComm(Point2D pmfd_left, int mode, FrameBuffer *fb);
    void RenderMFDSDamage(Point2D pmfd_left, FrameBuffer *fb);
    void RenderRAWS(Point2D pmfd_left, FrameBuffer *fb);
    void RenderRAWSBig(Point2D pmfd_left, FrameBuffer *fb);
    void RenderTargetWithCam(Point2D top_left, FrameBuffer *fb);
    void RenderAlti(Point2D alti_pos, FrameBuffer *fb);
    void RenderSpeedOmetter(Point2D speed_top_left, FrameBuffer *fb);
    void RenderMasterWarning(Point2D master_warning_pos, FrameBuffer *fb);
    void RenderMasterWarningShapes(Point2D master_warning_pos, FrameBuffer *fb, RLEShape *shape, int ir_warning, int rd_warning);
    // virtuelle : WOGCockpit prend la seule police du PLAQUES.IFF de Wings of Glory
    virtual bool RenderCommMessages(Point2D pmfd_text, FrameBuffer *fb);
    void RenderMFDSCamera(Point2D pmfd_left, FrameBuffer *fb);
    void showStatus(const std::string &text);
    void renderStatusOutside();
    virtual void SetCommActorTarget(int target);
    virtual int CommMessageId(int line);
    void RenderTextTags(Point2D position, FrameBuffer *fb, CHUD *hud, RSFont *font);
    bool projectDirectionToHud(Vector3D direction, Point2D position, CHUD *hud, Vector2D &point);
    void RenderVelocityVector(Point2D position, FrameBuffer *fb, CHUD *hud);
    void RenderHudWarning(Point2D position, FrameBuffer *fb, CHUD *hud, CHUD_SHAPE *warning);
    void RenderAltiBandRoll(Point2D alti_top_left, FrameBuffer *fb, RSFont *font, CHUD_SHAPE *alti_band_roll);
    void RenderSpeedBandRoll(Point2D speed_top_left, FrameBuffer *fb, RSFont *sfont, CHUD_SHAPE *speed_band);
    void RenderHeadingCompas(Point2D heading_top_left, FrameBuffer *fb, RSFont *sfont, CHUD_SHAPE *heading_compas);
    Point2D ladderPoint(Vector2D center, float x, float y, float roll_rad);
    void RenderPitchLadder(Vector2D center, Point2D clip_center, Point2D clip_size, float focal, FrameBuffer *fb, SLADD *ladd, RSFont *ft);
    bool RenderOverlayAnimation(RSImageSet *overlay_animation);
    bool RenderEjectionAnimation();
    bool RenderCrashAnimationP1();
    bool RenderCrashAnimationP2();
};
#endif