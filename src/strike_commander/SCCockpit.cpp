//
//  SCCockpit.cpp
//  libRealSpace
//
//  Created by Rémi LEONARD on 02/09/2024.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//
#include "precomp.h"
#include "SCCockpit.h"
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <climits>
#include "../engine/gametimer.h"


static bool projectRealToHUDExact(Vector3D targetWorld, Matrix planeFromWorld, Vector3D eyeLocal, FrameBuffer *fb, float &outX, float &outY) {
    // Transform target into plane local frame (-Z = forward, X = right, Y = up)
    Vector3D targetLocal = targetWorld.transformPoint(planeFromWorld);

    // Direction from eye to target
    Vector3D dir = {
        targetLocal.x - eyeLocal.x,
        targetLocal.y - eyeLocal.y,
        targetLocal.z - eyeLocal.z
    };

    // -Z = devant : dir.z doit être négatif pour que la cible soit devant
    const float forward = -dir.z;
    if (forward <= 0.001f)
        return false;

    // Géométrie du quad HUD dans le repère local (-Z=avant)
    // Le quad est dans le plan Z = -quadDist
    const float quadDist = (5.8f + 6.0f) * 0.5f; // 5.9 unités devant l'œil
    const float quadXmin = -1.22f, quadXmax = 1.35f; // latéral (X_local)
    const float quadYmin = -0.8f,  quadYmax = 2.0f;  // vertical (Y_local)

    // Intersection rayon avec le plan Z = -quadDist
    // eyeLocal.z + t * dir.z = -quadDist  =>  t = (-quadDist - eyeLocal.z) / dir.z
    float t = (-quadDist - eyeLocal.z) / dir.z;

    float xHit = eyeLocal.x + t * dir.x;
    float yHit = eyeLocal.y + t * dir.y;

    // Mapping UV -> pixels HUD
    float u = (xHit - quadXmin) / (quadXmax - quadXmin); // 0=gauche, 1=droite
    float v = (quadYmax - yHit) / (quadYmax - quadYmin); // 0=haut, 1=bas (Y inversé)

    outX = u * (fb->width - 1);
    outY = v * (fb->height - 1);
    return true;
}

static bool projectRealToHUD(Vector3D targetWorld, Matrix planeFromWorld, Vector3D eyeLocal, FrameBuffer *fb, int &outX, int &outY) {
    float exactX = 0.0f;
    float exactY = 0.0f;
    if (!projectRealToHUDExact(targetWorld, planeFromWorld, eyeLocal, fb, exactX, exactY)) {
        return false;
    }
    outX = (int)lroundf(exactX);
    outY = (int)lroundf(exactY);

    return (outX >= 0 && outX < fb->width && outY >= 0 && outY < fb->height);
}

bool SCCockpit::project_to_screen(Vector3D coord, int &Xout, int &Yout) {
    if (this->is_3d_cockpit) {
        Matrix planeFromWorld = this->player_plane->ptw.invertRigidBodyMatrixLocal();
        return projectRealToHUD(coord, planeFromWorld, {0,0,0}, this->hud_framebuffer, Xout, Yout);
    }
    Vector3D campos = this->cockpit_camera.getPosition();
    Vector3DHomogeneous v = {coord.x, coord.y, coord.z, 1.0f};

    Matrix *mproj = this->cockpit_camera.getProjectionMatrix();
    Matrix *mview = this->cockpit_camera.getViewMatrix();

    Vector3DHomogeneous mcombined = mview->multiplyMatrixVector(v);
    Vector3DHomogeneous result = mproj->multiplyMatrixVector(mcombined);
    if (result.z > 0.0f) {
        float x = result.x / result.w;
        float y = result.y / result.w;

        Xout = (int)lroundf((x + 1.0f) * 160.0f);
        Yout = (int)lroundf((1.0f - y - 0.45f) * 100.0f) - 1;
        return true;
    }
    return false;
}
SCCockpit::SCCockpit() {
    this->cockpit_camera.setPersective(45.0f, 320.0f / 200.0f, 0.1f, 10000.0f);
    this->subscription_id = MessageBus::getInstance().subscribeEvent(std::bind(&SCCockpit::onEvent, this, std::placeholders::_1));
}
SCCockpit::~SCCockpit() {
    if (this->subscription_id != -1) {
        MessageBus::getInstance().unsubscribe(this->subscription_id);
    }
    if (this->hud_framebuffer) {
        delete this->hud_framebuffer;
        this->hud_framebuffer = nullptr;
    }
    if (this->mfd_right_framebuffer) {
        delete this->mfd_right_framebuffer;
        this->mfd_right_framebuffer = nullptr;
    }
    if (this->mfd_left_framebuffer) {
        delete this->mfd_left_framebuffer;
        this->mfd_left_framebuffer = nullptr;
    }
    delete this->raws_framebuffer;
    this->raws_framebuffer = nullptr;
    delete this->target_framebuffer;
    this->target_framebuffer = nullptr;
    delete this->alti_framebuffer;
    this->alti_framebuffer = nullptr;
    delete this->speed_framebuffer;
    this->speed_framebuffer = nullptr;
    delete this->comm_framebuffer;
    this->comm_framebuffer = nullptr;
    delete this->debug_framebuffer;
    this->debug_framebuffer = nullptr;
    this->releaseEjectAnimations();
    delete this->hud;
    this->hud = nullptr;
    delete this->cockpit;
    this->cockpit = nullptr;
}
void SCCockpit::releaseEjectAnimations() {
    RSImageSet *sets[] = {
        this->crashed_animation_frames_p1,
        this->crashed_animation_frames_p2,
        this->eject_animation_frames,
    };
    for (auto set : sets) {
        if (set != nullptr) {
            set->releaseShapes();
            delete set;
        }
    }
    this->crashed_animation_frames_p1 = nullptr;
    this->crashed_animation_frames_p2 = nullptr;
    this->eject_animation_frames = nullptr;
    for (auto archive : this->eject_archives) {
        archive->release();
        delete archive;
    }
    this->eject_archives.clear();
    for (auto buffer : this->eject_buffers) {
        free(buffer);
    }
    this->eject_buffers.clear();
}
void SCCockpit::onEvent(const EventMessage &event) {
    if (auto hit = dynamic_cast<const MissionEventActorHit *>(&event)) {
        this->onPlayerHit(*hit);
    }
}

void SCCockpit::onPlayerHit(const MissionEventActorHit &event) {
    if (this->player_plane == nullptr || event.target == nullptr) {
        return;
    }
    if (event.target->plane != this->player_plane) {
        return;
    }
    if (!this->hit_animation_playing) {
        this->cpt_x = 0;
        this->cpt_y = 0;
        this->spd_x = rand() % 2 + 1;
        this->spd_y = rand() % 2 + 1;
        this->nbframes = 20;
        this->hit_animation_playing = true;
    }
}
/**
 * SCCockpit::init
 *
 * Initialize the cockpit object from the standard SC cockpit assets.
 *
 * This function reads the palette from the standard SC palette IFF file,
 * initializes an RSPalette object from it, and assigns the result to the
 * SCCockpit::palette member variable.
 *
 * It also initializes the cockpit object from the F16 cockpit IFF file
 * and assigns the result to the SCCockpit::cockpit member variable.
 */
void SCCockpit::init() {
    RSPalette palette;
    TreEntry *entries = (TreEntry *)Assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (entries != nullptr) {
        palette.initFromFileRam(entries->data, entries->size);
    } else {
        FileData *f = Assets.GetFileData("PALETTE.IFF");
        if (f != nullptr) {
            palette.initFromFileData(f);
        }
    }
    PakArchive *pak_crash{nullptr};
    TreEntry *crashed_animation_entry = (TreEntry *)Assets.GetEntryByName("..\\..\\DATA\\OBJECTS\\EJECT.PAK");
    if (crashed_animation_entry != nullptr) {
        this->releaseEjectAnimations();
        pak_crash = new PakArchive();
        this->eject_archives.push_back(pak_crash);
        pak_crash->InitFromRAM("EJECT", crashed_animation_entry->data, crashed_animation_entry->size);
        this->crashed_animation_frames_p1 = new RSImageSet();
        this->crashed_animation_frames_p2 = new RSImageSet();
        for (size_t i = 0; i < 5; i++) {
            ByteStream reader(pak_crash->GetEntry(i)->data, pak_crash->GetEntry(i)->size);
            uint32_t size = reader.ReadUInt32LE();
            uint8_t *data2 = (uint8_t*) malloc(size);
            this->eject_buffers.push_back(data2);
            memcpy(data2, pak_crash->GetEntry(i)->data, size);
            PakArchive *pak = new PakArchive();
            this->eject_archives.push_back(pak);
            pak->InitFromRAM("EJECT", data2, size);
            this->crashed_animation_frames_p1->InitFromPakArchive(pak,0);
        }
        for (size_t i = 5; i < 8; i++) {
            ByteStream reader(pak_crash->GetEntry(i)->data, pak_crash->GetEntry(i)->size);
            uint32_t size = reader.ReadUInt32LE();
            uint8_t *data2 = (uint8_t*) malloc(size);
            this->eject_buffers.push_back(data2);
            memcpy(data2, pak_crash->GetEntry(i)->data, size);
            PakArchive *pak = new PakArchive();
            this->eject_archives.push_back(pak);
            pak->InitFromRAM("EJECT", data2, size);
            this->crashed_animation_frames_p2->InitFromPakArchive(pak,0);
        }
        this->eject_animation_frames = new RSImageSet();
        this->eject_animation_frames->InitFromPakEntry(pak_crash->GetEntry(8));
    }
    this->palette = *palette.GetColorPalette();
    cockpit = nullptr;
    this->cockpit_sides.clear();
    TreEntry *cockpit_def = nullptr;
    if (player_plane != nullptr) {
        if (player_plane->object->entity != nullptr) {
            RSEntity *e = player_plane->object->entity;
            if (!e->cockpit_name.empty() && e->cockpit_name != "") {
                cockpit_def = Assets.GetEntryByName("..\\..\\DATA\\OBJECTS\\" + e->cockpit_name + ".IFF");
                this->is_f16_cockpit = e->cockpit_name == "F16-CKPT";
                printf("COCKPIT: %s, cockpit %s\n", e->name.c_str(), e->cockpit_name.c_str());
            }
        }
    }
    if (cockpit_def == nullptr) {
        printf("COCKPIT: aucun fichier de cockpit pour l'avion du joueur\n");
    }
    if (cockpit_def != nullptr) {
        cockpit = new RSCockpit();
        cockpit->InitFromRam(cockpit_def->data, cockpit_def->size);
        this->buildCockpitSides(player_plane->object->entity->cockpit_name);
        TreEntry *hud_def = Assets.GetEntryByName("..\\..\\DATA\\OBJECTS\\HUD.IFF");
        if (hud_def != nullptr) {
            hud = new RSHud();
            hud->InitFromRam(hud_def->data, hud_def->size);
            for (int i = 0; i < 36; i++) {
                HudLine line;
                line.start.x = 0;
                line.start.y = 0 + i * 20;
                line.end.x = 70;
                line.end.y = 0 + i * 20;
                horizon.push_back(line);
            }
            hud_framebuffer = new FrameBuffer(150, 128);
            mfd_right_framebuffer = new FrameBuffer(115, 95);
            mfd_left_framebuffer = new FrameBuffer(115, 95);
            Point2D raws_size = {this->cockpit->MONI.INST.RAWS.ZOOM.GetWidth(), this->cockpit->MONI.INST.RAWS.ZOOM.GetHeight()};
            raws_framebuffer = new FrameBuffer(raws_size.x, raws_size.y);
            target_framebuffer = new FrameBuffer(320, 200);
            alti_framebuffer = new FrameBuffer(33, 29);
            speed_framebuffer = new FrameBuffer(36, 29);
            comm_framebuffer = new FrameBuffer(320, 13);
            this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\SHUDFONT.SHP");
            this->big_font = FontManager.GetFont("..\\..\\DATA\\FONTS\\HUDFONT.SHP");
        }
    }
    debug_framebuffer = new FrameBuffer(320, 200);
}
// Une vue de cockpit prolongée par image ARTP (CockpitFace est le numéro de l'image).
void SCCockpit::buildCockpitSides(const std::string &name) {
    for (int index = CockpitFace::CP_FRONT; index <= CockpitFace::CP_BIG; index++) {
        CockpitFace view = (CockpitFace)index;
        if (!this->cockpit_sides[view].build(name, view, this->cockpit->ARTP.GetShape(index))) {
            this->cockpit_sides.erase(view);
        }
    }
}

void SCCockpit::showCockpitSides(CockpitFace view, FrameBuffer *fb, int shake_x, int shake_y) {
    auto found = this->cockpit_sides.find(view);
    if (found == this->cockpit_sides.end()) {
        return;
    }
    found->second.shake(fb, shake_x, shake_y);
    VGA.setSideImages(found->second.leftImage(), found->second.rightImage());
}

void SCCockpit::RenderMFDS(Point2D mfds, FrameBuffer *fb = nullptr) {
    if (this->cockpit->MONI.SHAP.data == nullptr) {
        return;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    this->cockpit->MONI.SHAP.SetPosition(&mfds);
    for (int i = 0; i < this->cockpit->MONI.SHAP.GetHeight(); i++) {
        fb->line(mfds.x, mfds.y + i, mfds.x + this->cockpit->MONI.SHAP.GetWidth(), mfds.y + i, 2);
    }
    fb->drawShape(&this->cockpit->MONI.SHAP);
}
void SCCockpit::RenderTargetWithCam(Point2D top_left = {126, 5}, FrameBuffer *fb = nullptr) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    Point2D hud_size = {68, 85};
    Point2D bottom_right = {top_left.x + hud_size.x, top_left.y + hud_size.y};

    if (this->current_target != nullptr) {
        int Xhud, Yhud;
        if (project_to_screen(this->current_target->position, Xhud, Yhud)) {

            // Check if the target is within HUD boundaries
            bool isInHud = (Xhud >= top_left.x && Xhud < bottom_right.x && Yhud >= top_left.y && Yhud < bottom_right.y);
            int hudX = Xhud - top_left.x;
            int hudY = Yhud - top_left.y;
            isInHud = (hudX >= 0 && hudX < fb->width && hudX >= 0 && hudX < fb->height);
            // If the target is within the HUD boundaries, draw a targeting indicator
            if (isInHud) {
                // Draw a targeting reticle at the position
                Point2D targetPoint = {hudX + top_left.x, hudY + top_left.y};
                RLEShape *targetShape = this->hud->small_hud->TARG->SHAPSET->GetShape(1);
                targetPoint.x = targetPoint.x - targetShape->GetWidth() / 2;
                targetPoint.y = targetPoint.y - targetShape->GetHeight() / 2;
                targetShape->SetPosition(&targetPoint);
                fb->drawShape(targetShape);
                if (this->target_in_range && this->current_weapon_id != weapon_ids::ID_20MM) {
                    RLEShape *inRangeShape = this->hud->small_hud->MISD->SHAP;
                    Point2D inRangePos = {hudX + top_left.x, hudY + top_left.y};
                    inRangePos.x = inRangePos.x - inRangeShape->GetWidth() / 2;
                    inRangePos.y = inRangePos.y - inRangeShape->GetHeight() / 2;
                    inRangeShape->SetPosition(&inRangePos);
                    fb->drawShape(inRangeShape);
                }
            }
        }
    }
}

static bool projectLocalAnglesToHud(const Vector3D &vLocal, FrameBuffer *fb, int &outX, int &outY) {
    // Repère avion/cockpit:
    // -Z = devant
    // +X = droite (supposé)
    // +Y = haut (supposé)
    const float forward = -vLocal.z;
    if (forward <= 0.001f)
        return false; // derrière ou trop proche du plan

    // Angles (radians)
    // az > 0 => à droite si +X est à droite
    const float az = atan2f(vLocal.x, forward);

    // el > 0 => vers le haut si +Y est vers le haut
    // (si ton Y est inversé, enlève le '-' ci-dessous)
    const float el = atan2f(vLocal.y, forward);

    // A TUNER: FOV angulaire du HUD (collimation approximée)
    const float hudFovX = 30.0f * (float)M_PI / 180.0f; // total
    const float hudFovY = 25.0f * (float)M_PI / 180.0f; // total

    const float nx = az / (hudFovX * 0.5f); // [-1..1]
    const float ny = el / (hudFovY * 0.5f); // [-1..1]

    const float cx = (fb->width - 1) * 0.5f;
    const float cy = (fb->height - 1) * 0.5f;

    outX = (int)(cx + nx * cx);
    outY = (int)(cy - ny * cy);
    return (outX >= 0 && outX < fb->width && outY >= 0 && outY < fb->height);
}

void SCCockpit::RenderTargetingReticle(FrameBuffer *fb, CHUD_SHAPE *reticleShape, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter) {
    int hud_width = hudBottomRight.x - hudTopLeft.x;
    int hud_height = hudBottomRight.y - hudTopLeft.y;
    int hud_center_x = hud_width / 2;
    int hud_center_y = hud_height / 2;
    if (reticleShape == nullptr) {
        reticleShape = this->hud->small_hud->LCOS;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    if (!this->player_plane) {
        return;
    }
    float target_distance = 0.0f;
    const float dt = (this->player_plane->tps > 0) ? (1.0f / (float)this->player_plane->tps) : (1.0f / 60.0f);

    Vector3D avion_pos {
        this->player_plane->x,
        this->player_plane->y,
        this->player_plane->z
    };
    Vector3D planeVelWorld = {
        (this->player_plane->x - this->player_plane->last_px),
        (this->player_plane->y - this->player_plane->last_py),
        (this->player_plane->z - this->player_plane->last_pz)
    };
    
    float timeOfFlight = 0.5f;
    float debutTimeOfFlight = timeOfFlight;
    
    float projectile_speed = 1000.0f;
    
    Vector3D initial_trust{0, 0, 0};

    initial_trust = this->player_plane->getWeaponIntialVector(projectile_speed);
    float projectile_speed_world = initial_trust.Length();
    // === LEAD ANGLE: vitesse de la cible ===
    Vector3D targetVelocityWorld = {0.0f, 0.0f, 0.0f};
    Vector3D predictedTargetPos = (this->current_target != nullptr) 
        ? this->current_target->position 
        : avion_pos;
    float newDist = 0.0f;
    if (this->current_target != nullptr) {
        Vector3D toTarget = {
            this->current_target->position.x - avion_pos.x,
            this->current_target->position.y - avion_pos.y,
            this->current_target->position.z - avion_pos.z
        };
        target_distance = toTarget.Length();
        
        // Temps de vol vers la cible courante
        float tof = target_distance / projectile_speed_world;
        int nbsteps_predict = tof * this->player_plane->tps;
        timeOfFlight = tof;
        debutTimeOfFlight = timeOfFlight;
        // Récupérer la vitesse de la cible depuis l'acteur mission
        // On cherche l'acteur correspondant à this->current_target
        SCMissionActors *targetActor = this->current_target_actor;

        if (targetActor != nullptr && targetActor->plane != nullptr) {
            targetVelocityWorld = targetActor->plane->worldVelocity();
        }

        // Position prédite de la cible à l'instant d'impact (lead)
        // On itère: la position prédite change le ToF, qui change la position prédite
        // 2-3 itérations suffisent pour converger
        for (int iter = 0; iter < 3; iter++) {
            predictedTargetPos = {
                this->current_target->position.x + targetVelocityWorld.x * tof,
                this->current_target->position.y + targetVelocityWorld.y * tof,
                this->current_target->position.z + targetVelocityWorld.z * tof
            };
            // Recalcul du ToF avec la nouvelle distance prédite
            Vector3D toPredict = {
                predictedTargetPos.x - avion_pos.x,
                predictedTargetPos.y - avion_pos.y,
                predictedTargetPos.z - avion_pos.z
            };
            newDist = toPredict.Length();
            tof = (projectile_speed_world > 0.0f) ? (newDist / projectile_speed_world) : 0.0f;
            nbsteps_predict = tof * this->player_plane->tps;
        }
        
        timeOfFlight = tof;
    }

    int nbsteps = timeOfFlight * this->player_plane->tps;
    GunSimulatedObject *weap = new GunSimulatedObject();
    
    Vector3D omegaLocal = this->player_plane->angular_velocity;
    
    Matrix &ptw = this->player_plane->ptw;
    Vector3D omegaStep = {
        ptw.v[0][0] * omegaLocal.x + ptw.v[1][0] * omegaLocal.y + ptw.v[2][0] * omegaLocal.z,
        ptw.v[0][1] * omegaLocal.x + ptw.v[1][1] * omegaLocal.y + ptw.v[2][1] * omegaLocal.z,
        ptw.v[0][2] * omegaLocal.x + ptw.v[1][2] * omegaLocal.y + ptw.v[2][2] * omegaLocal.z
    };

    initial_trust = this->player_plane->getWeaponIntialVector(projectile_speed);
    Vector3D planeDispAccum{0, 0, 0};
    
    weap->obj = this->player_plane->weaps_load[0]->objct;
    // l'obus part du point d'emport du canon (SCPlane::launchDirect)
    Vector3D muzzle = this->player_plane->hardpointOffset(0);
    weap->x = this->player_plane->x + muzzle.x + planeDispAccum.x;
    weap->y = this->player_plane->y + muzzle.y + planeDispAccum.y;
    weap->z = this->player_plane->z + muzzle.z + planeDispAccum.z;
    weap->vx = initial_trust.x;
    weap->vy = initial_trust.y;
    weap->vz = initial_trust.z;
    weap->weight = this->player_plane->weaps_load[0]->objct->weight_in_kg;
    weap->azimuthf = this->player_plane->azimuthf;
    weap->elevationf = this->player_plane->elevationf;
    weap->target = nullptr;

    Vector3D impact{0, 0, 0};
    Vector3D velo{0, 0, 0};
    bool firstIter = true;
    float bulletSpeedAfterShot = 0.0f;
    for (int i = 0; i < nbsteps; i++) {
        // 1. Accumuler le déplacement avion
        planeDispAccum = planeDispAccum + planeVelWorld;
        planeVelWorld = planeVelWorld.rotateByAxis(omegaStep);

        std::tie(impact, velo) = weap->ComputeTrajectory(this->player_plane->tps);
        
        Vector3D finalPos = {
            impact.x + planeDispAccum.x,
            impact.y + planeDispAccum.y,
            impact.z + planeDispAccum.z
        };

        weap->x = impact.x;
        weap->y = impact.y;
        weap->z = impact.z;
        
        weap->vx = velo.x;
        weap->vy = velo.y;
        weap->vz = velo.z;

        if (firstIter) {
            bulletSpeedAfterShot = velo.Length();
            firstIter = false;
        }
    }

    const Vector3D impactWorld = {
        impact.x + planeDispAccum.x,
        impact.y + planeDispAccum.y,
        impact.z + planeDispAccum.z
    };
    this->targetImpactPointWorld = impactWorld;

    

    int Xdraw = 0, Ydraw = 0;
    bool onHud = false;
    //if () {
    if (project_to_screen(impactWorld, Xdraw, Ydraw)) {
        if (this->is_3d_cockpit == false) {
            Xdraw = Xdraw - hudCenter.x + hud_center_x + hudTopLeft.x;
            Ydraw = Ydraw - hudCenter.y + hud_center_y + hudTopLeft.y;
        }
        Point2D gun_piper= {Xdraw, Ydraw};
        RLEShape *s = reticleShape->SHAPSET->GetShape(0);
        int shapeWidth = s->GetWidth();
        int shapeHeight = s->GetHeight();
        gun_piper.x -= (1+shapeWidth / 2);
        gun_piper.y -= (-1+shapeHeight / 2);
        s->SetPosition(&gun_piper);
        fb->drawShapeWithBox(s, hudTopLeft.x, hudBottomRight.x, hudTopLeft.y, hudBottomRight.y);
        int distance_to_target_index = target_distance*3.2808399f / 1000;
        if (distance_to_target_index > 12 ) {
            distance_to_target_index = 12;
        }
        std::unordered_map<int, int> distance_to_target_shape = {
            {0, 0},
            {1, 1},
            {2, 2},
            {3, 3},
            {4, 4},
            {5, 5},
            {6, 6},
            {7, 7},
            {8, 8},
            {9, 10},
            {10, 11},
            {11, 12},
            {12, 9},
            {20, 0},
            {21, 1},
            {22, 2},
            {23, 3},
            {24, 6},
            {25, 4},
            {26, 5},
            {27, 7},
            {28, 9},
            {29, 12},
            {30, 10},
            {31, 11},
            {32, 8}
        };
        
        int max_d_width = reticleShape->SHAPSET->GetShape(9)->GetWidth();
        int max_d_height = reticleShape->SHAPSET->GetShape(9)->GetHeight();
        distance_to_target_index += max_d_width == 13 ? 20 : 0;
        int offset_y = shapeHeight / 2 - ((shapeHeight - max_d_height)/2);
        if (distance_to_target_index != 0 && distance_to_target_index != 20) {
            RLEShape *distance = reticleShape->SHAPSET->GetShape(distance_to_target_shape[distance_to_target_index]);
            Point2D anchor = {Xdraw, Ydraw};
            anchor.x -= distance->leftDist+1;
            anchor.y -= offset_y-1;

            distance->SetPosition(&anchor);
            fb->drawShapeWithBox(distance, hudTopLeft.x, hudBottomRight.x, hudTopLeft.y, hudBottomRight.y);
        }
    }

    // === Affichage du LEAD DIAMOND sur la cible prédite ===
    // On projette la position future de la cible (avec lead)
    if (this->current_target != nullptr) {
        int Xlead = 0, Ylead = 0;
        if (project_to_screen(predictedTargetPos, Xlead, Ylead)) {
            if (this->is_3d_cockpit == false) {
                Xlead = Xlead - hudCenter.x + hud_center_x + hudTopLeft.x;
                Ylead = Ylead - hudCenter.y + hud_center_y + hudTopLeft.y;
            }
            // Dessine un losange/diamond autour de la position prédite de la cible
            int diamond_size = 4;
            if (this->face == CP_BIG) {
                diamond_size = 6;
            }
            fb->lineWithBox(Xlead, Ylead - diamond_size, Xlead + diamond_size, Ylead, 223, 0, 320, 0, 200);
            fb->lineWithBox(Xlead + diamond_size, Ylead, Xlead, Ylead + diamond_size, 223, 0, 320, 0, 200);
            fb->lineWithBox(Xlead, Ylead + diamond_size, Xlead - diamond_size, Ylead, 223, 0, 320, 0, 200);
            fb->lineWithBox(Xlead - diamond_size, Ylead, Xlead, Ylead - diamond_size, 223, 0, 320, 0, 200);
        }

        int Xtarget = 0, Ytarget = 0;
        if (project_to_screen(this->current_target->position, Xtarget, Ytarget)) {
            if (this->is_3d_cockpit == false) {
                Xtarget = Xtarget - hudCenter.x + hud_center_x + hudTopLeft.x;
                Ytarget = Ytarget - hudCenter.y + hud_center_y + hudTopLeft.y;
            }
            // Dessine un carré autour de la position actuelle de la cible
            int box_size = 3;
            if (this->face == CP_BIG) {
                box_size = 5;
            }
            fb->lineWithBox(Xtarget - box_size, Ytarget - box_size, Xtarget + box_size, Ytarget - box_size, 223, 0, 320, 0, 200);
            fb->lineWithBox(Xtarget + box_size, Ytarget - box_size, Xtarget + box_size, Ytarget + box_size, 223, 0, 320, 0, 200);
            fb->lineWithBox(Xtarget + box_size, Ytarget + box_size, Xtarget - box_size, Ytarget + box_size, 223, 0, 320, 0, 200);
            fb->lineWithBox(Xtarget - box_size, Ytarget + box_size, Xtarget - box_size, Ytarget - box_size, 223, 0, 320, 0, 200);
        }
    }

    if (debug_print) {
        Point2D debugPos = {5, 10};
        std::string debugTxt5 = "Angular speed: " + std::to_string(this->player_plane->angular_velocity.x) + ", " + std::to_string(this->player_plane->angular_velocity.y) + ", " + std::to_string(this->player_plane->angular_velocity.z);
        debug_framebuffer->printText(this->big_font, &debugPos, (char *)debugTxt5.c_str(), 0, 0, (uint32_t)debugTxt5.length(), 1, 2);

        std::string debugTxt = "TOF: " + std::to_string(timeOfFlight) + "s nbsteps: " + std::to_string(nbsteps);
        debugPos.x = 5;
        debugPos.y += 8;
        debug_framebuffer->printText(this->big_font, &debugPos, (char *)debugTxt.c_str(), 0, 0, (uint32_t)debugTxt.length(), 1, 2);
        std::string debugTxt2 = "Dist: " + std::to_string((int)target_distance) + "m predict: " + std::to_string((int)newDist) + "m";
        debugPos.x = 5;
        debugPos.y += 8;
        debug_framebuffer->printText(this->big_font, &debugPos, (char *)debugTxt2.c_str(), 0, 0, (uint32_t)debugTxt2.length(), 1, 2);
        std::string debugTxt3 = "Debug TOF: " + std::to_string(debutTimeOfFlight) + "s";
        debugPos.x = 5;
        debugPos.y += 8;
        debug_framebuffer->printText(this->big_font, &debugPos, (char *)debugTxt3.c_str(), 0, 0, (uint32_t)debugTxt3.length(), 1, 2);
        float predictedImpactDistance = (this->targetImpactPointWorld - avion_pos).Length();
        std::string debugTxt4 = "Predicted Impact Dist: " + std::to_string((int)predictedImpactDistance) + "m bullet speed: " + std::to_string((int)projectile_speed_world) + " m/s after shot: " + std::to_string((int)bulletSpeedAfterShot) + " m/s";
        debugPos.x = 5;
        debugPos.y += 8;
        debug_framebuffer->printText(this->big_font, &debugPos, (char *)debugTxt4.c_str(), 0, 0, (uint32_t)debugTxt4.length(), 1, 2);
    }
    delete weap;
}
bool SCCockpit::groundImpact(Vector3D &impact) {
    const float shell_speed = 1000.0f;
    const float max_shell_seconds = 30.0f;
    SCPlane *plane = this->player_plane;
    const int tps = 30;
    int station = plane->selected_weapon;
    SCWeaponLoadoutHardPoint *loadout = plane->weaps_load[station];
    bool rocket = loadout->objct->wdat->weapon_id == weapon_ids::ID_LAU3;
    std::unique_ptr<SCSimulatedObject> shot;
    Vector3D velocity;
    float max_seconds = max_shell_seconds;
    if (rocket) {
        if (loadout->objct->weaps.empty()) {
            return false;
        }
        shot = std::make_unique<SCSimulatedObject>();
        shot->obj = loadout->objct->weaps[0]->objct;
        shot->guidance = false;
        shot->no_gravity = false;
        velocity = plane->getWeaponIntialVector(1.0f) * (1.0f / (float)tps);
        max_seconds = (float)shot->obj->missile_flight_time;
    } else {
        shot = std::make_unique<GunSimulatedObject>();
        shot->obj = loadout->objct;
        velocity = plane->getWeaponIntialVector(shell_speed);
    }
    Vector3D offset = plane->hardpointOffset(station);
    shot->is_simulated = true;
    shot->shooter = plane->pilot;
    shot->mission = this->current_mission;
    shot->weight = shot->obj->weight_in_kg;
    shot->azimuthf = plane->yaw;
    shot->elevationf = plane->pitch;
    shot->x = plane->x + offset.x;
    shot->y = plane->y + offset.y;
    shot->z = plane->z + offset.z;
    shot->vx = velocity.x;
    shot->vy = velocity.y;
    shot->vz = velocity.z;

    RSArea *area = this->current_mission->area;
    float height = shot->y - area->getY(shot->x, shot->z);
    if (height <= 0.0f) {
        return false;
    }
    int steps = (int)(max_seconds * (float)tps);
    for (int i = 0; i < steps; i++) {
        Vector3D position;
        std::tie(position, velocity) = shot->ComputeTrajectory(tps);
        float next_height = position.y - area->getY(position.x, position.z);
        if (next_height <= 0.0f) {
            float part = height / (height - next_height);
            Vector3D previous(shot->x, shot->y, shot->z);
            impact = previous + (position - previous) * part;
            return true;
        }
        height = next_height;
        shot->x = position.x;
        shot->y = position.y;
        shot->z = position.z;
        shot->vx = velocity.x;
        shot->vy = velocity.y;
        shot->vz = velocity.z;
    }
    return false;
}

void SCCockpit::RenderStraffingReticle(FrameBuffer *fb, CHUD_SHAPE *reticleShape, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter) {
    int hud_width = hudBottomRight.x - hudTopLeft.x;
    int hud_height = hudBottomRight.y - hudTopLeft.y;
    int hud_center_x = hud_width / 2;
    int hud_center_y = hud_height / 2;
    if (reticleShape == nullptr) {
        reticleShape = this->hud->small_hud->LCOS;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    if (!this->player_plane) {
        return;
    }
    Vector3D impactWorld;
    if (!this->groundImpact(impactWorld)) {
        return;
    }
    this->targetImpactPointWorld = impactWorld;

    int Xdraw = 0, Ydraw = 0;
    if (project_to_screen(impactWorld, Xdraw, Ydraw)) {
        if (this->is_3d_cockpit == false) {
            Xdraw = Xdraw - hudCenter.x + hud_center_x + hudTopLeft.x;
            Ydraw = Ydraw - hudCenter.y + hud_center_y + hudTopLeft.y;
        }
        Point2D gun_piper= {Xdraw, Ydraw};
        RLEShape *s = reticleShape->SHAP;
        int shapeWidth = s->GetWidth();
        int shapeHeight = s->GetHeight();
        gun_piper.x -= (1+shapeWidth / 2);
        gun_piper.y -= (-1+shapeHeight / 2);
        s->SetPosition(&gun_piper);
        fb->drawShapeWithBox(s, hudTopLeft.x, hudBottomRight.x, hudTopLeft.y, hudBottomRight.y);
    }
}

void SCCockpit::RenderBombSight(FrameBuffer *fb, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter) {
    int hud_width = hudBottomRight.x - hudTopLeft.x;
    int hud_height = hudBottomRight.y - hudTopLeft.y;
    int hud_center_x = hud_width / 2;
    int hud_center_y = hud_height / 2;
    // Par défaut, on dessine dans la texture HUD si elle existe
    if (!fb) {
        fb = (this->hud_framebuffer != nullptr) ? this->hud_framebuffer : VGA.getFrameBuffer();
    }
    if (!this->player_plane) {
        return;
    }

    // Zone de visée : le cadre du HUD (la ligne de chute est coupée à son bord)
    const Point2D center{fb->width / 2, fb->height / 2};
    int bx1 = hudTopLeft.x;
    int bx2 = hudBottomRight.x;
    int by1 = hudTopLeft.y;
    int by2 = hudBottomRight.y;
    if (this->is_3d_cockpit) {
        bx1 = 0;
        bx2 = fb->width - 1;
        by1 = 0;
        by2 = fb->height - 1;
    }

    GunSimulatedObject *weap = new GunSimulatedObject();

    
    float thrustMagnitude = 1.0f; // comme avant

    Vector3D initial_trust{0, 0, 0};
    initial_trust = this->player_plane->getWeaponIntialVector(thrustMagnitude);
    weap->obj = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct;

    // la bombe part du pylone choisi (SCPlane::launchDirect)
    Vector3D pylon = this->player_plane->hardpointOffset(this->player_plane->selected_weapon);
    weap->x = this->player_plane->x + pylon.x;
    weap->y = this->player_plane->y + pylon.y;
    weap->z = this->player_plane->z + pylon.z;
    weap->vx = initial_trust.x;
    weap->vy = initial_trust.y;
    weap->vz = initial_trust.z;

    weap->weight = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->weight_in_kg;
    weap->azimuthf = this->player_plane->yaw;
    weap->elevationf = this->player_plane->pitch;
    weap->target = nullptr;
    weap->mission = this->current_mission;

    Vector3D impact{0, 0, 0};
    Vector3D velo{0, 0, 0};
    std::tie(impact, velo) = weap->ComputeTrajectoryUntilGround(this->player_plane->tps);

    Vector3D impactWorld = {impact.x, impact.y, impact.z};
    this->targetImpactPointWorld = impactWorld;
    const Matrix planeFromWorld = this->player_plane->ptw.invertRigidBodyMatrixLocal();

    const Vector2D bombAngularOffset = {0.0f, 0.0f};

    int Xhud = 0, Yhud = 0;
    if (this->projectToScreenUnclamped(impactWorld, Xhud, Yhud)) {
        if (this->is_3d_cockpit == false) {
            Xhud = Xhud - hudCenter.x + hud_center_x + hudTopLeft.x;
            Yhud = Yhud - hudCenter.y + hud_center_y + hudTopLeft.y;
        }
        // ligne de chute toujours tracee : point d'impact hors du cadre de visee -> ligne coupee au bord du cadre
        bool inside = Xhud >= bx1 && Xhud <= bx2 && Yhud >= by1 && Yhud <= by2;
        int endX = Xhud;
        int endY = Yhud;
        if (!inside) {
            float dx = (float) (Xhud - center.x);
            float dy = (float) (Yhud - center.y);
            float t = 1.0f;
            if (dx > 0.0f) {
                t = (std::min)(t, (float) (bx2 - center.x) / dx);
            } else if (dx < 0.0f) {
                t = (std::min)(t, (float) (bx1 - center.x) / dx);
            }
            if (dy > 0.0f) {
                t = (std::min)(t, (float) (by2 - center.y) / dy);
            } else if (dy < 0.0f) {
                t = (std::min)(t, (float) (by1 - center.y) / dy);
            }
            endX = center.x + (int)lroundf(dx * t);
            endY = center.y + (int)lroundf(dy * t);
        }
        fb->plot_pixel(center.x, center.y, 223);
        fb->lineWithBox(center.x, center.y, endX, endY, 223, bx1, bx2, by1, by2);
        if (inside) {
            fb->plot_pixel(Xhud, Yhud, 223);
            fb->circle_slow(Xhud, Yhud, 6, 90);
        }
    }

    delete weap;
}
void SCCockpit::RenderMFDSWeapon(Point2D pmfd_right, FrameBuffer *fb = nullptr) {
    if (this->cockpit->MONI.SHAP.data == nullptr) {
        return;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    std::string txt;
    this->RenderMFDS(pmfd_right, fb);
    Point2D pmfd_right_center = {pmfd_right.x + this->cockpit->MONI.SHAP.GetWidth() / 2,
                                 pmfd_right.y + this->cockpit->MONI.SHAP.GetHeight() / 2};
    Point2D pmfd_right_weapon = {pmfd_right_center.x - this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(0)->GetWidth() / 2,
                                 pmfd_right_center.y - 10 - this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(0)->GetHeight() / 2};
    this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(0)->SetPosition(&pmfd_right_weapon);
    fb->drawShape(this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(0));
    std::unordered_map<int, int> weapons_shape = {
        {1, 1},
        {2, 1},
        {3, 5},
        {4, 7},
        {5, 9},
        {6, 11},
        {7, 13},    
        {8, 15},
        {9, 3}
    };
    if (this->player_plane->object->entity->hpts.size() > 1) {
        for (int indice = 1; indice < this->player_plane->object->entity->hpts.size() / 2 + 1; indice++) {
            if (this->player_plane->weaps_load[indice] == nullptr) {
                continue;
            }
            int weapon_id = this->player_plane->weaps_load[indice]->objct->wdat->weapon_id;
            int nb_weap = this->player_plane->weaps_load[indice]->nb_weap;
            int i = 4 - indice;
            int selected = indice == this->player_plane->selected_weapon;
            RLEShape *shape = this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(weapons_shape[weapon_id] + selected);
            int32_t s_width = shape->GetWidth();
            int32_t s_height = shape->GetHeight();

            if (nb_weap > 0) {
                Point2D pmfd_right_weapon_hp = {pmfd_right_center.x - 15 - s_width / 2 - i * 9,
                                                pmfd_right_center.y - 18 - s_height / 2 + i * 9};
                shape->SetPosition(&pmfd_right_weapon_hp);
                fb->drawShape(shape);
                txt = std::to_string(nb_weap);
                Point2D pmfd_right_weapon_hp_text = {pmfd_right_weapon_hp.x + s_width / 2 + 1,
                                                     pmfd_right_weapon_hp.y + s_height};
                fb->printText(this->big_font, &pmfd_right_weapon_hp_text, (char *)txt.c_str(), 0, 0,
                              (uint32_t)txt.length(), 1, 2);
            }
            if (this->player_plane->weaps_load[this->player_plane->object->entity->hpts.size() - indice] == nullptr) {
                continue;
            }
            nb_weap = this->player_plane->weaps_load[this->player_plane->object->entity->hpts.size() - indice]->nb_weap;
            selected = 9 - indice == this->player_plane->selected_weapon;
            shape = this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(weapons_shape[weapon_id] + selected);
            if (nb_weap > 0) {
                Point2D pmfd_right_weapon_hp_left = {pmfd_right_center.x + 13 - s_width / 2 + i * 9,
                                                     pmfd_right_center.y - 18 - s_height / 2 + i * 9};
                shape->SetPosition(&pmfd_right_weapon_hp_left);
                fb->drawShape(shape);
                txt = std::to_string(nb_weap);
                Point2D pmfd_right_weapon_hp_text_left = {pmfd_right_weapon_hp_left.x + s_width / 2 - 1,
                                                          pmfd_right_weapon_hp_left.y + s_height};
                fb->printText(this->big_font, &pmfd_right_weapon_hp_text_left, (char *)txt.c_str(), 0, 0,
                              (uint32_t)txt.length(), 1, 2);
            }
        }
    }

    int sel_weapon_id = 0;
    int sel_nb_weap = 0;
    if (this->player_plane->weaps_load[this->player_plane->selected_weapon] != nullptr) {
        sel_weapon_id = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id;
        for (auto weap : this->player_plane->weaps_load) {
            if (weap != nullptr && weap->objct->wdat->weapon_id == sel_weapon_id) {
                sel_nb_weap += weap->nb_weap;
            }
        }
    }

    Point2D pmfd_right_weapon_gun{pmfd_right_weapon.x - 8 + this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(0)->GetWidth() / 2,
                                  pmfd_right_weapon.y};
    txt = std::to_string(sel_nb_weap);
    fb->printText(this->big_font, &pmfd_right_weapon_gun, (char *)txt.c_str(), 0, 0, (uint32_t)txt.length(), 1, 2);

    Point2D pmfd_right_weapon_radar{pmfd_right_weapon.x, pmfd_right_weapon.y};
    fb->printText(this->big_font, &pmfd_right_weapon_radar, const_cast<char *>("NORM"), 0, 0, 4, 1, 2);

    Point2D pmfd_right_weapon_selected{pmfd_right_weapon.x + 12 + this->cockpit->MONI.MFDS.WEAP.ARTS.GetShape(0)->GetWidth() / 2,
                                       pmfd_right_weapon.y};
    fb->printText(this->big_font, &pmfd_right_weapon_selected, (char *)weapon_names[static_cast<weapon_ids>(sel_weapon_id)].c_str(), 0, 0, (uint32_t)weapon_names[static_cast<weapon_ids>(sel_weapon_id)].length(), 1, 2);

    MfdWeaponInfo &weap_info = this->cockpit->MONI.MFDS.WEAP_INFO;
    Point2D weap_origin{pmfd_right_weapon.x, pmfd_right_weapon.y - (weap_info.selected_count.y - 1)};
    Point2D pmfd_right_weapon_chaff{weap_origin.x + weap_info.chaff.x, weap_origin.y + weap_info.chaff.y};
    std::string chaff_count = "C:" + std::to_string(this->player_plane->chaffs);
    fb->printText(this->big_font, &pmfd_right_weapon_chaff, (char *)chaff_count.c_str(), 0, 0, (uint32_t)chaff_count.length(), 1, 2);
    Point2D pmfd_right_weapon_flare{weap_origin.x + weap_info.flare.x, weap_origin.y + weap_info.flare.y};
    std::string flare_count = "F:" + std::to_string(this->player_plane->flares);
    fb->printText(this->big_font, &pmfd_right_weapon_flare, (char *)flare_count.c_str(), 0, 0, (uint32_t)flare_count.length(), 1, 2);
}

void SCCockpit::RenderMFDSRadar(Point2D pmfd_left, float range, int mode, FrameBuffer *fb = nullptr) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    switch (mode) {
    case RadarMode::AARD:
        this->RenderMFDSRadarImplementation(pmfd_left, range, "AIR", true, fb);
        break;
    case RadarMode::AGRD:
        this->RenderMFDSRadarImplementation(pmfd_left, range, "GROUND", false, fb);
        break;
    case RadarMode::ASST:
        this->RenderMFDSRadarSingleTargetImplementation(pmfd_left, range, "SINGLE", false, fb);
        break;
    case RadarMode::AFRD:
        break;
    default:
        break;
    }
}

bool SCCockpit::radarContactPosition(MISN_PART *contact, Point2D pmfd_center, float range, bool air_mode, Point2D &position) {
    float east = contact->position.x - this->player->position.x;
    float south = contact->position.z - this->player->position.z;
    if (sqrtf(east * east + south * south) >= range) {
        return false;
    }
    float heading_rad = degreeToRad(this->heading);
    float ahead = east * sinf(heading_rad) - south * cosf(heading_rad);
    float right = east * cosf(heading_rad) + south * sinf(heading_rad);
    if (this->radar_360) {
        float scale = 60.0f / range;
        position.x = pmfd_center.x + (int)lroundf(right * scale);
        position.y = pmfd_center.y - (int)lroundf(ahead * scale);
        return true;
    }
    if (ahead <= 0.0f) {
        return false;
    }
    float scale = 66.0f / range;
    position.y = pmfd_center.y + 32 - (int)lroundf(ahead * scale);
    if (!air_mode) {
        position.x = pmfd_center.x + (int)lroundf(right * scale);
        return abs(position.x - pmfd_center.x) <= 41;
    }
    float angle = radToDegree(atan2f(right, ahead));
    if (fabsf(angle) > 60.0f) {
        return false;
    }
    position.x = pmfd_center.x + (int)lroundf(angle / 2.0f);
    return true;
}

void SCCockpit::RenderRadarHorizon(Point2D pmfd_center, FrameBuffer *fb) {
    const int color = 222;
    const int inner = 11;
    const int outer = 31;
    const int tick = 3;
    const float roll_rad = degreeToRad(this->roll);
    for (int side = -1; side <= 1; side += 2) {
        Point2D start = {pmfd_center.x + side * inner, pmfd_center.y};
        Point2D end = {pmfd_center.x + side * outer, pmfd_center.y};
        Point2D tick_end = {pmfd_center.x + side * outer, pmfd_center.y + tick};
        start = start.rotateAroundPoint(pmfd_center, roll_rad);
        end = end.rotateAroundPoint(pmfd_center, roll_rad);
        tick_end = tick_end.rotateAroundPoint(pmfd_center, roll_rad);
        fb->lineWithBox(start.x, start.y, end.x, end.y, color, pmfd_center.x - 41, pmfd_center.x + 41, pmfd_center.y - 33, pmfd_center.y + 32);
        fb->lineWithBox(end.x, end.y, tick_end.x, tick_end.y, color, pmfd_center.x - 41, pmfd_center.x + 41, pmfd_center.y - 33, pmfd_center.y + 32);
    }
}

void SCCockpit::RenderGroundContact(SCMissionActors *contact, bool hostile, Point2D position, Point2D top_left, Point2D bottom_right, FrameBuffer *fb) {
    const int color = 222;
    RSEntity *entity = contact->object->entity;
    if (this->smart_radar) {
        int image = hostile ? 4 : 3;
        if (entity->entity_type == EntityType::ground) {
            image = hostile ? 5 : 2;
        }
        RLEShape *icon = this->cockpit->MONI.MFDS.AGRD.ARTS.GetShape(image);
        Point2D corner = {position.x - icon->leftDist, position.y - icon->topDist};
        icon->SetPosition(&corner);
        fb->drawShapeWithBox(icon, top_left.x, bottom_right.x, top_left.y, bottom_right.y);
        return;
    }
    BoudingBox *box = entity->GetBoudingBpx();
    float width = fabsf(box->max.x - box->min.x);
    float length = fabsf(box->max.z - box->min.z);
    fb->plot_pixel(position.x, position.y, color);
    if (width > 40.0f || length > 40.0f) {
        fb->plot_pixel(position.x + 1, position.y, color);
        fb->plot_pixel(position.x, position.y + 1, color);
        fb->plot_pixel(position.x + 1, position.y + 1, color);
    }
}

void SCCockpit::RenderRadarRunways(Point2D pmfd_center, float range, FrameBuffer *fb) {
    const int color = 222;
    float heading_rad = degreeToRad(this->heading);
    float heading_sin = sinf(heading_rad);
    float heading_cos = cosf(heading_rad);
    float scale = this->radar_360 ? 60.0f / range : 66.0f / range;
    int origin_y = this->radar_360 ? pmfd_center.y : pmfd_center.y + 32;
    int drawn = 0;
    for (const AreaOverlay &runway : this->current_mission->area->objectOverlay) {
        for (uint16_t index : runway.drawList) {
            const AreaOverlayTriangles &triangle = runway.trianles[index];
            Point2D corners[3];
            for (int i = 0; i < 3; i++) {
                const AoVPoints &vertex = runway.vertices[triangle.verticesIdx[i]];
                float east = vertex.x - this->player->position.x;
                float south = vertex.z - this->player->position.z;
                float ahead = east * heading_sin - south * heading_cos;
                float right = east * heading_cos + south * heading_sin;
                corners[i].x = pmfd_center.x + (int)lroundf(right * scale);
                corners[i].y = origin_y - (int)lroundf(ahead * scale);
            }
            if (fb->fillTriangle(corners[0], corners[1], corners[2], color, pmfd_center.x - 41, pmfd_center.x + 41, pmfd_center.y - 33, pmfd_center.y + 32)) {
                drawn++;
            }
        }
    }
    if ((drawn > 0) != this->radar_runway_shown) {
        this->radar_runway_shown = drawn > 0;
        printf("RADAR: piste %s, %d triangles, portee %.0f m\n", drawn > 0 ? "affichee" : "hors du radar", drawn, range);
    }
}

SCMissionActors *SCCockpit::radarTargetActor(void) {
    for (auto actor : this->current_mission->enemies) {
        if (actor->object == this->current_target) {
            return actor;
        }
    }
    for (auto actor : this->current_mission->friendlies) {
        if (actor->object == this->current_target) {
            return actor;
        }
    }
    return nullptr;
}

int SCCockpit::sttRangeNm(float distance) {
    const int max_range_nm = 80;
    int distance_nm = (int)(distance / 1852.0f);
    if (distance_nm >= max_range_nm) {
        return 0;
    }
    int range_nm = max_range_nm / 8;
    while (range_nm - 2 < distance_nm) {
        range_nm = range_nm * 2;
    }
    return range_nm;
}

int SCCockpit::sttAspect(SCMissionActors *target) {
    Vector3D velocity = target->plane->worldVelocity();
    Vector3D to_player = {
        this->player->position.x - target->object->position.x,
        this->player->position.y - target->object->position.y,
        this->player->position.z - target->object->position.z
    };
    float lengths = velocity.Length() * to_player.Length();
    if (lengths <= 0.0f) {
        return 0;
    }
    float cosine = (velocity.x * to_player.x + velocity.y * to_player.y + velocity.z * to_player.z) / lengths;
    if (cosine > 1.0f) {
        cosine = 1.0f;
    }
    if (cosine < -1.0f) {
        cosine = -1.0f;
    }
    int aspect = (int)radToDegree(acosf(cosine));
    if (this->radar_360) {
        return aspect;
    }
    float velocity_heading = radToDegree(atan2f(velocity.x, -velocity.z));
    float to_player_heading = radToDegree(atan2f(to_player.x, -to_player.z));
    int difference = (int)velocity_heading - (int)to_player_heading;
    if (difference < 0) {
        difference += 360;
    }
    if (difference < 180) {
        aspect = -aspect;
    }
    return aspect;
}

void SCCockpit::RenderMFDSRadarSingleTargetImplementation(Point2D pmfd_left, float range, const char *mode_name, bool air_mode, FrameBuffer *fb = nullptr) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    Point2D pmfd_center = {
        pmfd_left.x + this->cockpit->MONI.SHAP.GetWidth() / 2,
        pmfd_left.y + this->cockpit->MONI.SHAP.GetHeight() / 2,
    };
    this->RenderMFDS(pmfd_left, fb);

    Point2D radar_size = {
        100,
        80
    };
    Point2D bottom_right = {
        pmfd_left.x + radar_size.x,
        pmfd_left.y + radar_size.y
    };
    auto &radar_arts = this->cockpit->MONI.MFDS.AARD.ARTS;
    int bg_shape_index = this->radar_360 ? 4 : 3;
    Point2D radar_bg_pos = pmfd_left;
    radar_bg_pos.x += this->cockpit->MONI.SHAP.GetWidth() / 2 - radar_arts.GetShape(bg_shape_index)->GetWidth() / 2;
    radar_bg_pos.y += this->cockpit->MONI.SHAP.GetHeight() / 2 - radar_arts.GetShape(bg_shape_index)->GetHeight() / 2;
    radar_arts.GetShape(bg_shape_index)->SetPosition(&radar_bg_pos);
    fb->drawShape(radar_arts.GetShape(bg_shape_index));

    if (!this->radar_360) {
        this->RenderRadarHorizon(pmfd_center, fb);
    }

    SCMissionActors *target = this->radarTargetActor();
    bool contact = false;
    Point2D screen_pos;
    if (target != nullptr && target->plane != nullptr) {
        Vector3D offset = {
            target->object->position.x - this->player->position.x,
            target->object->position.y - this->player->position.y,
            target->object->position.z - this->player->position.z
        };
        int range_nm = this->sttRangeNm(offset.Length());
        if (range_nm > 0) {
            if (range_nm != this->stt_range_nm) {
                printf("RADAR STT: portee %d milles, cible a %.0f m\n", range_nm, offset.Length());
            }
            this->stt_range_nm = range_nm;
            contact = this->radarContactPosition(target->object, pmfd_center, range_nm * 1852.0f, true, screen_pos);
        }
    }

    Point2D origin = {
        radar_bg_pos.x,
        radar_bg_pos.y + 2
    };
    std::string range_str = std::to_string(this->stt_range_nm);
    Point2D range_pos = {
        origin.x + 10,
        origin.y
    };
    fb->printText(this->big_font, &range_pos, (char *)range_str.c_str(), 0, 0, (uint32_t)range_str.length(), 1, 2);
    std::string mode_text = "STT";
    Point2D mode_pos = {
        origin.x + 25,
        origin.y
    };
    fb->printText(this->big_font, &mode_pos, (char *)mode_text.c_str(), 0, 0, (uint32_t)mode_text.length(), 1, 2);

    if (!contact) {
        return;
    }
    int altitude = (int)(target->object->position.y * 3.27734375f) / 1000;
    if (altitude < 0) {
        altitude = 0;
    }
    int heading = (int)(360.0f - target->plane->azimuthf / 10.0f);
    heading = heading % 360;
    if (heading < 0) {
        heading += 360;
    }
    int speed = (int)(target->plane->worldVelocity().Length() * 1.94140625f);
    int aspect = this->sttAspect(target);
    char text[16];
    snprintf(text, sizeof(text), "AL%02d", altitude);
    Point2D altitude_pos = {
        origin.x + 60,
        origin.y
    };
    fb->printText(this->big_font, &altitude_pos, text, 0, 0, (uint32_t)strlen(text), 1, 2);
    snprintf(text, sizeof(text), "HD%03d", heading);
    Point2D heading_pos = {
        origin.x + 51,
        origin.y + 34
    };
    fb->printText(this->big_font, &heading_pos, text, 0, 0, (uint32_t)strlen(text), 1, 2);
    snprintf(text, sizeof(text), "SP%03dK", speed);
    Point2D speed_pos = {
        origin.x + 51,
        origin.y + 40
    };
    fb->printText(this->big_font, &speed_pos, text, 0, 0, (uint32_t)strlen(text), 1, 2);
    snprintf(text, sizeof(text), "AS%03d", aspect);
    Point2D aspect_pos = {
        origin.x + 51,
        origin.y + 46
    };
    fb->printText(this->big_font, &aspect_pos, text, 0, 0, (uint32_t)strlen(text), 1, 2);

    int icon_index = target->plane->ejected ? 1 : 10;
    RLEShape *icon = radar_arts.GetShape(icon_index);
    Point2D icon_pos = {
        screen_pos.x - icon->leftDist,
        screen_pos.y - icon->topDist
    };
    icon->SetPosition(&icon_pos);
    fb->drawShapeWithBox(icon, pmfd_left.x, bottom_right.x, pmfd_left.y, bottom_right.y);
}

void SCCockpit::RenderRadarContact(SCMissionActors *contact, bool friendly, bool air_mode, Point2D pmfd_center, float range, Point2D top_left, Point2D bottom_right, FrameBuffer *fb) {
    // Vérifier si l'entité correspond au mode actuel
    bool valid_entity;
    if (!contact->is_active) {
        return;
    }
    if (air_mode) {
        valid_entity = (contact->object->entity->entity_type == EntityType::jet);
    } else {
        valid_entity = (contact->object->entity->entity_type == EntityType::ground ||
                        contact->object->entity->entity_type == EntityType::ornt ||
                        contact->object->entity->entity_type == EntityType::swpn ||
                        contact->object->entity->entity_type == EntityType::ship ||
                        contact->object->entity->entity_type == EntityType::carr ||
                        contact->object->entity->entity_type == EntityType::lson);
    }

    if (!valid_entity) {
        return;
    }

    Point2D screenPos;
    if (!this->radarContactPosition(contact->object, pmfd_center, range, air_mode, screenPos)) {
        return;
    }

    // Vérifie si le contact est dans les limites du MFD
    if (screenPos.x <= top_left.x || screenPos.x >= top_left.x + this->cockpit->MONI.SHAP.GetWidth() ||
        screenPos.y <= top_left.y || screenPos.y >= top_left.y + this->cockpit->MONI.SHAP.GetHeight()) {
        return;
    }

    if (air_mode) {
        int iconIndex = 0;
        if (this->smart_radar) {
            if (friendly) {
                iconIndex = contact->is_destroyed ? 8 : 9;
            } else {
                iconIndex = contact->is_destroyed ? 5 : 0;
            }
        }
        RLEShape *icon = this->cockpit->MONI.MFDS.AARD.ARTS.GetShape(iconIndex);
        Point2D iconPos = {screenPos.x - icon->leftDist, screenPos.y - icon->topDist};
        icon->SetPosition(&iconPos);
        fb->drawShapeWithBox(icon, top_left.x, bottom_right.x, top_left.y, bottom_right.y);
    } else {
        bool hostile = !friendly && contact->team_id != this->current_mission->player->team_id;
        this->RenderGroundContact(contact, hostile, screenPos, top_left, bottom_right, fb);
    }

    // Si c'est la cible actuelle, dessine le marqueur de cible
    if (contact->object == this->current_target) {
        RLEShape *marker = this->cockpit->MONI.MFDS.AARD.ARTS.GetShape(2);
        Point2D targetPos = {screenPos.x - marker->leftDist, screenPos.y - marker->topDist};
        marker->SetPosition(&targetPos);
        fb->drawShapeWithBox(this->cockpit->MONI.MFDS.AARD.ARTS.GetShape(2), top_left.x, bottom_right.x,
                             top_left.y, bottom_right.y);
    }
}

void SCCockpit::RenderMFDSRadarImplementation(Point2D pmfd_left, float range, const char *mode_name, bool air_mode,
                                              FrameBuffer *fb = nullptr) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    // Calcul des positions et dimensions
    Point2D pmfd_center = {
        pmfd_left.x + this->cockpit->MONI.SHAP.GetWidth() / 2,
        pmfd_left.y + this->cockpit->MONI.SHAP.GetHeight() / 2,
    };
    this->RenderMFDS(pmfd_left, fb);

    // Dimensions du radar
    Point2D radar_size = {100, 80};
    Point2D bottom_right = {pmfd_left.x + radar_size.x, pmfd_left.y + radar_size.y};

    // Choisir les ressources en fonction du mode
    auto &radar_arts = air_mode ? this->cockpit->MONI.MFDS.AARD.ARTS : this->cockpit->MONI.MFDS.AGRD.ARTS;
    int bg_shape_index = air_mode ? 4 : 1;
    if (!this->radar_360) {
        bg_shape_index = air_mode ? 3 : 0;
    }

    // Position du fond du radar
    Point2D radar_bg_pos = pmfd_left;

    if (!this->radar_360) {
        radar_bg_pos.x = pmfd_center.x - 41;
    } else if (air_mode) {
        radar_bg_pos.x +=
            -5 + this->cockpit->MONI.SHAP.GetWidth() / 2 - radar_arts.GetShape(bg_shape_index)->GetWidth() / 2;
    } else {
        radar_bg_pos.x += this->cockpit->MONI.SHAP.GetWidth() / 2 - radar_arts.GetShape(bg_shape_index)->GetWidth();
    }

    if (!this->radar_360) {
        radar_bg_pos.y = pmfd_center.y - 33;
    } else {
        radar_bg_pos.y += this->cockpit->MONI.SHAP.GetHeight() / 2 - radar_arts.GetShape(bg_shape_index)->GetHeight() / 2;
    }

    // Dessine le fond du radar
    radar_arts.GetShape(bg_shape_index)->SetPosition(&radar_bg_pos);
    fb->drawShape(radar_arts.GetShape(bg_shape_index));

    // Affiche les infos textuelles
    Point2D pmfd_text = {radar_bg_pos.x + 10, radar_bg_pos.y + 2};
    std::string rzoom_str = "10";
    switch (this->radar_zoom) {
    case 1:
        rzoom_str = "10";
        break;
    case 2:
        rzoom_str = "20";
        break;
    case 3:
        rzoom_str = "40";
        break;
    case 4:
        rzoom_str = "80";
        break;
    default:
        rzoom_str = "10";
        break;
    }
    fb->printText(this->big_font, &pmfd_text, (char *)rzoom_str.c_str(), 0, 0, 2, 1, 2);

    std::string mode_text = " " + std::string(mode_name) + " ";
    fb->printText(this->big_font, &pmfd_text, const_cast<char *>(mode_text.c_str()), 0, 0, (int)mode_text.length(), 2,
                  2);

    if (air_mode && this->radar_360) {
        fb->printText(this->big_font, &pmfd_text, const_cast<char *>("360"), 0, 0, 3, 1, 2);
    }

    if (air_mode && !this->radar_360) {
        this->RenderRadarHorizon(pmfd_center, fb);
    }

    if (!air_mode) {
        this->RenderRadarRunways(pmfd_center, range, fb);
    }

    // Dessine les ennemis 
    for (auto actor : this->current_mission->enemies) {
        this->RenderRadarContact(actor, false, air_mode, pmfd_center, range, pmfd_left, bottom_right, fb);
    }

    // Dessine les alliés (sauf le joueur)
    for (auto actor : this->current_mission->friendlies) {
        if (actor != this->current_mission->player) {
            this->RenderRadarContact(actor, true, air_mode, pmfd_center, range, pmfd_left, bottom_right, fb);
        }
    }
}
void SCCockpit::RenderRAWSBig(Point2D pmfd_left = {84, 112}, FrameBuffer *fb = nullptr) {
    if (this->cockpit->MONI.INST.RAWS.ZOOM.data == nullptr) {
        return;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    Point2D raws_size = {this->cockpit->MONI.INST.RAWS.ZOOM.GetWidth(), this->cockpit->MONI.INST.RAWS.ZOOM.GetHeight()};
    if (this->cockpit->MONI.INST.RAWS.zoom_x != 0 && this->cockpit->MONI.INST.RAWS.zoom_y != 0) {
        if (pmfd_left.x != 0 && pmfd_left.y != 0) {
            pmfd_left.x = this->cockpit->MONI.INST.RAWS.zoom_x;
            pmfd_left.y = this->cockpit->MONI.INST.RAWS.zoom_y;
        }
    }
    Point2D bottom_right = {pmfd_left.x + raws_size.x, pmfd_left.y + raws_size.y};
    this->cockpit->MONI.INST.RAWS.ZOOM.SetPosition(&pmfd_left);
    for (int y = pmfd_left.y; y < bottom_right.y; y++) {
        fb->line(pmfd_left.x, y, bottom_right.x, y, 0);
    }

    float headingRad = degreeToRad(this->heading);
    int rsize = this->cockpit->MONI.INST.RAWS.ZOOM.GetWidth() / 2;
    for (auto contact : this->current_mission->actors) {
        this->IdentifyRAWSContact(contact, fb, headingRad, pmfd_left, raws_size, true, rsize);
    }
    fb->drawShape(&this->cockpit->MONI.INST.RAWS.ZOOM);
}
void SCCockpit::IdentifyRAWSContact(SCMissionActors *contact, FrameBuffer *fb = nullptr, float headingRad = 0.0f, Point2D pmfd_left = {84, 112}, Point2D raws_size = {0, 0}, bool is_zoomed = false, int rsize = 10) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    if (contact->is_active && contact->object->entity->radar_signature != nullptr) {
        EntityType type = contact->object->entity->entity_type;
        if (!this->smart_raws && type != EntityType::swpn && type != EntityType::xmit) {
            float azimuth = degreeToRad((float)contact->object->azymuth);
            Vector3D facing(sinf(azimuth), 0.0f, -cosf(azimuth));
            if (contact->plane != nullptr) {
                facing = contact->plane->forward;
            }
            Vector3D to_player(this->player->position.x - contact->object->position.x, this->player->position.y - contact->object->position.y, this->player->position.z - contact->object->position.z);
            if (facing.AngleBetween(to_player) >= 60.0f) {
                return;
            }
        }
        Vector2D contact_pos = {
            contact->object->position.x,
            contact->object->position.z
        };
        Vector2D center = {
            this->player->position.x,
            this->player->position.z
        };
        Vector2D roa_dir = {
            contact_pos.x - center.x,
            contact_pos.y - center.y
        };

        float distance = roa_dir.Length();
        roa_dir.Normalize();
        const float max_range = 30000.0f; // 30 km
        int radar_index = 29; // Index de l'icône de contact radar
        static std::unordered_map<std::string, int> radar_signature_to_index = {
            {"747", 29},
            {"A-10", 29},
            {"AWACS", 29},
            {"BOATX", 21},
            {"C130DES", 29},
            {"C130GRN", 29},
            {"CARRIERW", 21},
            {"DESTROYS", 23},
            {"F-15", 29},
            {"F-16DES", 29},
            {"F-16GRAY", 29},
            {"F-18", 29},
            {"F-22", 29},
            {"F-4", 29},
            {"LEARJET", 29},
            {"MIG21", 29},
            {"MIG29", 29},
            {"MIRAGE", 29},
            {"MOBSAMLN", 23},
            {"RDRSTL2", 27},
            {"STASAMLN", 23},
            {"SU27", 29},
            {"TORNCG", 29},
            {"TU-20", 29},
            {"YF23", 29},
            {"ZSU-23", 21},
        };
        static std::unordered_map<std::string, int> radar_signature_to_index_zoom = {
            {"747", 11},
            {"A-10", 13},
            {"AWACS", 11},
            {"BOATX", 3},
            {"C130DES", 11},
            {"C130GRN", 11},
            {"CARRIERW", 3},
            {"DESTROYS", 7},
            {"F-15", 17},
            {"F-16DES", 17},
            {"F-16GRAY", 17},
            {"F-18", 17},
            {"F-22", 17},
            {"F-4", 13},
            {"LEARJET", 11},
            {"MIG21", 13},
            {"MIG29", 17},
            {"MIRAGE", 15},
            {"MOBSAMLN", 7},
            {"RDRSTL2", 9},
            {"STASAMLN", 5},
            {"SU27", 17},
            {"TORNCG", 17},
            {"TU-20", 11},
            {"YF23", 17},
            {"ZSU-23", 3},
        };
        if (is_zoomed) {
            if (radar_signature_to_index_zoom.find(contact->object->member_name) != radar_signature_to_index_zoom.end()) {
                radar_index = radar_signature_to_index_zoom[contact->object->member_name];
            }
        } else {
            if (radar_signature_to_index.find(contact->object->member_name) != radar_signature_to_index.end()) {
                radar_index = radar_signature_to_index[contact->object->member_name];
            }
        }
        if (contact->target != this->current_mission->player) {
            radar_index--;
        }
        if (distance < max_range) {
            float scale = (distance / max_range) * rsize;
            float ahead = roa_dir.x * sinf(headingRad) - roa_dir.y * cosf(headingRad);
            float right = roa_dir.x * cosf(headingRad) + roa_dir.y * sinf(headingRad);
            RLEShape *symbol = this->cockpit->MONI.INST.RAWS.SYMB.GetShape(radar_index);
            Point2D raw_pos;
            raw_pos.x = pmfd_left.x + (raws_size.x / 2) + (int)lroundf(right * scale) - symbol->leftDist;
            raw_pos.y = pmfd_left.y + (raws_size.y / 2) - (int)lroundf(ahead * scale) - symbol->topDist;
            symbol->SetPosition(&raw_pos);
            fb->drawShape(symbol);
        }
    }
    
}
void SCCockpit::RenderRAWS(Point2D pmfd_left = {84, 112}, FrameBuffer *fb = nullptr) {
    if (this->cockpit->MONI.INST.RAWS.NORM.data == nullptr) {
        return;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    Point2D raws_size = {this->cockpit->MONI.INST.RAWS.NORM.GetWidth(), this->cockpit->MONI.INST.RAWS.NORM.GetHeight()};
    if (this->cockpit->MONI.INST.RAWS.x != 0 && this->cockpit->MONI.INST.RAWS.y != 0) {
        if (pmfd_left.x != 0 && pmfd_left.y != 0) {
            pmfd_left.x = this->cockpit->MONI.INST.RAWS.x;
            pmfd_left.y = this->cockpit->MONI.INST.RAWS.y;
        }
    }
    Point2D bottom_right = {pmfd_left.x + raws_size.x, pmfd_left.y + raws_size.y};
    this->cockpit->MONI.INST.RAWS.NORM.SetPosition(&pmfd_left);
    for (int y = pmfd_left.y; y < bottom_right.y; y++) {
        fb->line(pmfd_left.x, y, bottom_right.x, y, 0);
    }

    float headingRad = degreeToRad(this->heading);
    int rsize = this->cockpit->MONI.INST.RAWS.NORM.GetWidth() / 2;
    for (auto contact : this->current_mission->actors) {
        this->IdentifyRAWSContact(contact, fb, headingRad, pmfd_left, raws_size, false, rsize);
    }
    fb->drawShape(&this->cockpit->MONI.INST.RAWS.NORM);
}

void SCCockpit::RenderMFDSComm(Point2D pmfd_left, int mode, FrameBuffer *fb = nullptr) {
    if (this->cockpit->MONI.SHAP.data == nullptr) {
        return;
    }
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    for (int i = 0; i < this->cockpit->MONI.SHAP.GetHeight(); i++) {
        fb->line(pmfd_left.x, pmfd_left.y + i, pmfd_left.x + this->cockpit->MONI.SHAP.GetWidth(), pmfd_left.y + i, 2);
    }
    Vector2D center = {this->player->position.x, this->player->position.y};
    Point2D pmfd_text = {pmfd_left.x + 20, pmfd_left.y + 20};
    Point2D pfmd_title = {pmfd_text.x + 12, pmfd_text.y};
    fb->printText(this->big_font, &pfmd_title, const_cast<char *>("Comm mode:"), 120, 0, 10, 1, 2);
    pfmd_title.y += 10;
    pfmd_title.x = pmfd_left.x + 20;
    fb->printText(this->big_font, &pfmd_title, const_cast<char *>("Select frequency"), 0, 0, 16, 1, 2);
    pmfd_text.y += 20;
    if (mode == 0) {
        int cpt = 1;
        for (auto ai : this->current_mission->friendlies) {
            Vector2D ai_position = {ai->object->position.x, ai->object->position.z};
            Vector2D roa_dir = {ai_position.x - center.x, ai_position.y - center.y};

            float distance = sqrtf((float)(roa_dir.x * roa_dir.x) + (float)(roa_dir.y * roa_dir.y));
            if (ai->actor_name != "PLAYER" && ai->is_active && ai->profile != nullptr) {
                std::string name_str = std::to_string(cpt) + ". " + ai->actor_name;
                Point2D pfmd_entry = {pmfd_text.x, pmfd_text.y};
                fb->printText(this->big_font, &pfmd_entry, (char *)name_str.c_str(), 120, 0,
                              (uint32_t)name_str.length(), 1, 2);
                pmfd_text.y += 10;
                cpt++;
            }
        }
        if (cpt == 1) {
            pfmd_title.y += 25;
            pfmd_title.x = pmfd_left.x + 32;
            fb->printText(this->big_font, &pfmd_title, const_cast<char *>("NO RECIVER"), 120, 0, 10, 1, 2);
        }
    } else if (mode > 0) {
        int cpt = 1;
        if (this->comm_actor != nullptr && this->comm_actor->profile != nullptr) {
            auto ai = this->comm_actor;
            int cpt_message = 1;
            for (auto asks : ai->profile->radi.opts) {
                std::string toask = std::string("") + asks;
                std::string request = this->current_mission->player->profile->radi.asks.at(toask);
                Point2D pfmd_entry = {pmfd_text.x, pmfd_text.y};
                std::string asks_str = std::to_string(cpt_message) + ". " + request;
                fb->printText(this->big_font, &pfmd_entry, (char *)asks_str.c_str(), 124, 0,
                              (uint32_t)asks_str.length(), 1, 2);
                pmfd_text.y += 6;
                cpt_message++;
            }
        }
    }
    this->cockpit->MONI.SHAP.SetPosition(&pmfd_left);
    fb->drawShape(&this->cockpit->MONI.SHAP);
}

void SCCockpit::RenderMFDSDamage(Point2D pmfd_left, FrameBuffer *fb) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    this->RenderMFDS(pmfd_left, fb);
    Point2D damage_pos = {pmfd_left.x +25, pmfd_left.y +15};
    RLEShape *damage_shape = this->cockpit->MONI.MFDS.DAMG.ARTS.GetShape(0);
    damage_shape->SetPosition(&damage_pos);
    fb->drawShape(damage_shape);
    for (auto sysm : subsystem_names) {
        auto& subsystem_id = sysm.second;
        for (auto& kv : subsystem_id) {
            std::string main_system = kv.first;
            std::string sub_system = kv.second;
            bool is_damaged = false;
            uint16_t max_health = this->player_plane->object->entity->sysm[main_system][sub_system];
            is_damaged = (this->player_plane->system_health[main_system][sub_system] < max_health);
            if (is_damaged) {
                damage_shape = this->cockpit->MONI.MFDS.DAMG.ARTS.GetShape(sysm.first);
                damage_shape->SetPosition(&damage_pos);
                if (this->player_plane->system_health[main_system][sub_system]!=0) {
                    damage_shape->SetColorReplacement(237);
                }
                fb->drawShape(damage_shape);
            }
        }
    }
    std::string fuel_status = "FUEL:";
    std::string fuel_amount = std::to_string(this->player_plane->fuel);
    Point2D fuel_pos = {pmfd_left.x + 70, pmfd_left.y + 30};
    fb->printText(this->big_font, &fuel_pos, (char *)fuel_status.c_str(), 0, 0, (uint32_t)fuel_status.length(), 1, 2);
    fuel_pos.x = pmfd_left.x + 70;
    fuel_pos.y += 6;
    fb->printText(this->big_font, &fuel_pos, (char *)fuel_amount.c_str(), 0, 0, (uint32_t)fuel_amount.length(), 1, 2);
}

void SCCockpit::updateRadarMode() {
    RadarMode previous = this->radar_mode;
    if (this->player_plane->weaps_load.size() > 0 && this->player_plane->weaps_load[this->player_plane->selected_weapon] != nullptr) {
        if (this->radar_mode != RadarMode::ASST) {
            switch (this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id) {
            case ID_20MM:
                this->radar_mode = RadarMode::AARD;
                if (this->weapon_mode == Hud_weapon_mode::WM_HUD_STRAF) {
                    this->radar_mode = RadarMode::AGRD;
                }
                break;
            case ID_AIM9J:
            case ID_AIM9M:
            case ID_AIM120:
                this->radar_mode = RadarMode::AARD;
                break;
            case ID_MK20:
            case ID_MK82:
            case ID_DURANDAL:
                this->radar_mode = RadarMode::AGRD;
                break;
            case ID_AGM65D:
            case ID_GBU15:
                this->radar_mode = RadarMode::AGRD;
                break;
            case ID_LAU3:
                this->radar_mode = RadarMode::AGRD;
                break;
            }
        }
    }
    if (this->radar_mode != previous) {
        printf("RADAR: mode %d -> %d\n", (int)previous, (int)this->radar_mode);
    }
}

/**
 * Render the cockpit in its current state.
 *
 * If the face number is non-negative, renders the cockpit in its 2D
 * representation using the VGA graphics mode. Otherwise, renders the
 * cockpit in its 3D representation using the OpenGL graphics mode.
 *
 * @param face The face number of the cockpit to render, or -1 to render
 * in 3D.
 */
void SCCockpit::Render(CockpitFace face) {
    this->face = face;
    FrameBuffer *fb{nullptr};
    bool upscale = false;
    bool wide_screen = false;
    VGA.activate();
    VGA.setPalette(&this->palette);
    upscale = VGA.upscale;
    wide_screen = VGA.wide_screen;
    VGA.upscale = false;
    VGA.wide_screen = false;
    static int frame_count = 0;
    fb = VGA.getFrameBuffer();
    fb->clear();
    if (debug_print) {
        debug_framebuffer->clear();
    }
    this->cannonAngularOffset = {0.0f, 0.0f};
    if (cockpit != nullptr) {
        if (this->face  == CockpitFace::CP_FRONT) {
            if (this->hud != nullptr) {
                this->hud_framebuffer->clear();
                this->RenderHUD({this->hud_framebuffer->width/2,this->hud_framebuffer->height/2}, this->hud_framebuffer);
                Point2D hud_pos = {
                    this->hud->small_hud->HINF->center_x - this->hud_framebuffer->width / 2,
                    this->hud->small_hud->HINF->center_y - this->hud_framebuffer->height / 2
                };
                fb->blit(this->hud_framebuffer->framebuffer, hud_pos.x, hud_pos.y , this->hud_framebuffer->width,
                            this->hud_framebuffer->height);
            }

        }
        if (this->face == CockpitFace::CP_BIG) {
            if (this->hud != nullptr) {
                this->hud_framebuffer->clear();
                this->RenderHUD({this->hud_framebuffer->width/2,this->hud_framebuffer->height/2}, this->hud_framebuffer);
                Point2D hud_pos = {
                    this->hud->large_hud->HINF->center_x - this->hud_framebuffer->width / 2,
                    this->hud->large_hud->HINF->center_y - this->hud_framebuffer->height / 2
                };
                fb->blit(this->hud_framebuffer->framebuffer, hud_pos.x, hud_pos.y , this->hud_framebuffer->width, this->hud_framebuffer->height);
            }
        }
        int shake_x = 0;
        int shake_y = 0;
        if (!this->hit_animation_playing) {
            fb->drawShape(this->cockpit->ARTP.GetShape(this->face));
        } else if (this->nbframes > 0) {
            // la secousse avance d'un pas toutes les 1/60 s (20 pas)
            this->hit_step_time += GameTimer::getInstance().getDeltaTime();
            while (this->hit_step_time >= TUNED_FRAME_SECONDS && this->nbframes > 0) {
                this->hit_step_time -= TUNED_FRAME_SECONDS;
                nbframes--;
                cpt_y+=spd_y;
                cpt_x+=spd_x;
                if (cpt_x > 4) {
                    spd_x = -spd_x;
                }
                if (cpt_x < -4) {
                    spd_x = -spd_x;
                }
                if (cpt_y > 4) {
                    spd_y = -spd_y;
                }
                if (cpt_y < -4) {
                    spd_y = -spd_y;
                }
            }
            FrameBuffer *hit_fb = new FrameBuffer(320,200);
            hit_fb->clear();
            hit_fb->drawShape(this->cockpit->ARTP.GetShape(this->face));
            fb->blit(hit_fb->framebuffer, cpt_x, cpt_y, hit_fb->width, hit_fb->height);
            shake_x = cpt_x;
            shake_y = cpt_y;
            delete hit_fb;
            if (nbframes == 0) {
                this->hit_animation_playing = false;
                this->hit_step_time = 0.0f;
            }
        }
        
        this->showCockpitSides(this->face, fb, shake_x, shake_y);
        if (this->face  == CockpitFace::CP_FRONT || this->face  == CockpitFace::CP_BIG) {
            if (this->is_shooting && this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id == ID_20MM) {
                RSImageSet *muzzle_flash_set = nullptr;
                if (this->face == CockpitFace::CP_FRONT) {
                    muzzle_flash_set = &this->cockpit->GUNF;
                } else if (this->face == CockpitFace::CP_BIG) {
                    muzzle_flash_set = &this->cockpit->GHUD;
                }
                if (muzzle_flash_set != nullptr) {
                    int muzzle_index = frame_count % muzzle_flash_set->GetNumImages();
                    static float acumulated_time = 0.0f;
                    float time_per_frame = 1.0f / 12.0f;

                    acumulated_time += GameTimer::getInstance().getDeltaTime();
                    if (acumulated_time >= time_per_frame) {
                        acumulated_time = 0.0f;
                        frame_count++;
                    }
                    RLEShape *muzzle_shape = muzzle_flash_set->GetShape(muzzle_index);
                    
                    fb->drawShape(muzzle_shape);
                }
                    
            }
            this->updateRadarMode();
            if (this->face ==CockpitFace::CP_FRONT) {
                this->RenderRAWS({84, 112}, fb);
                this->RenderAlti({161, 166}, fb);
                this->RenderSpeedOmetter({125, 166}, fb);
                this->RenderMasterWarning({0, 0}, fb);
            } else if (this->face == CockpitFace::CP_BIG) {
                this->RenderRAWSBig({84, 112}, fb);
                this->RenderMasterWarning({0, 0}, fb);
            }
            Point2D pmfd_right = {0, 200 - this->cockpit->MONI.SHAP.GetHeight()};
            Point2D pmfd_left = {320 - this->cockpit->MONI.SHAP.GetWidth() - 1,
                                    200 - this->cockpit->MONI.SHAP.GetHeight()};
            Point2D pmfd;
            bool mfds = false;
            if (this->show_radars) {
                if (!mfds) {
                    pmfd = pmfd_left;
                    mfds = true;
                } else {
                    pmfd = pmfd_right;
                }
                float range = 0.0f;
                switch (this->radar_zoom) {
                case 1:
                    range = 18520.0f;
                    break;
                case 2:
                    range = 18520.0f * 2.0f;
                    break;
                case 3:
                    range = 18520.0f * 4.0f;
                    break;
                case 4:
                    range = 18520.0f * 8.0f;
                    break;
                }
                this->RenderMFDSRadar(pmfd, range, this->radar_mode);
            }
            if (this->show_weapons) {
                if (!mfds) {
                    pmfd = pmfd_left;
                    mfds = true;
                } else {
                    pmfd = pmfd_right;
                }
                this->RenderMFDSWeapon(pmfd);
            }
            if (this->show_comm) {
                if (!mfds) {
                    pmfd = pmfd_left;
                    mfds = true;
                } else {
                    pmfd = pmfd_right;
                }
                this->RenderMFDSComm(pmfd, this->comm_target);
            }
            if (this->show_damage) {
                if (!mfds) {
                    pmfd = pmfd_left;
                    mfds = true;
                } else {
                    pmfd = pmfd_right;
                }
                this->RenderMFDSDamage(pmfd, fb);
            }
            if (this->show_cam) {
                if (!mfds) {
                    pmfd = pmfd_left;
                    mfds = true;
                } else {
                    pmfd = pmfd_right;
                }
                this->RenderMFDSCamera(pmfd, fb);
            }
        }
        this->RenderCommMessages({0,200}, fb);
    }
    if (this->mouse_control) {
        Mouse.draw();
    }
    if (debug_print) {  
        VGA.getFrameBuffer()->blitWithMask(debug_framebuffer->framebuffer, 0, 0, debug_framebuffer->width, debug_framebuffer->height,255);
    }
    VGA.vSync();
    VGA.setSideImages(nullptr, nullptr);
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
}
void SCCockpit::Update() {
    this->yaw_speed = this->yaw - (this->player_plane->azimuthf / 10.0f);
    this->pitch_speed = this->pitch - (this->player_plane->elevationf / 10.0f);
    this->roll_speed = this->roll - (this->player_plane->twist / 10.0f);
    this->pitch = this->player_plane->elevationf / 10.0f;
    this->roll = this->player_plane->twist / 10.0f;
    this->yaw = this->player_plane->azimuthf / 10.0f;
    this->speed = (float)this->player_plane->airspeed;
    this->mach = this->player_plane->mach;
    this->g_limit = this->player_plane->Lmax;
    this->g_load = this->player_plane->g_load;
    this->throttle = this->player_plane->GetThrottle();
    this->altitude = this->player_plane->y;
    this->heading = 360 - (this->player_plane->azimuthf / 10.0f);
    this->gear = this->player_plane->GetWheel();
    this->flaps = this->player_plane->GetFlaps() > 0;
    this->airbrake = this->player_plane->GetSpoilers() > 0;
    this->player = this->player_plane->object;
    // correction : une mission sans point de navigation (le joueur de MISN-1 de Wings of Glory n'a pas de plan de
    // vol) faisait lire waypoints[0] hors du tableau ; le point reste alors sur l'avion
    if (*this->nav_point_id < this->current_mission->waypoints.size()) {
        this->weapoint_coords.x = this->current_mission->waypoints[*this->nav_point_id]->spot->position.x;
        this->weapoint_coords.y = this->current_mission->waypoints[*this->nav_point_id]->spot->position.z;
    } else {
        this->weapoint_coords.x = this->player->position.x;
        this->weapoint_coords.y = this->player->position.z;
    }

    Vector2D weapoint_direction = {this->weapoint_coords.x - this->player->position.x,
                                   this->weapoint_coords.y - this->player->position.z};
    float weapoint_azimut = (atan2f(weapoint_direction.y, weapoint_direction.x) * 180.0f / (float)M_PI);

    this->current_target = nullptr;
    
    if (this->target != nullptr) {
        switch (this->radar_mode) {
        case RadarMode::AFRD:
        case RadarMode::ASST:
        case RadarMode::AARD:
            if (this->target->entity->entity_type == EntityType::jet) {
                this->current_target = this->target;
            }
            break;
        case RadarMode::AGRD:
            if (this->target->entity->entity_type == EntityType::ground || this->target->entity->entity_type == EntityType::ornt || this->target->entity->entity_type == EntityType::swpn ||
                this->target->entity->entity_type == EntityType::ship || this->target->entity->entity_type == EntityType::carr || this->target->entity->entity_type == EntityType::lson) {
                this->current_target = this->target;
            }
            break;
        }
    }
    
    weapoint_azimut -= 360;
    weapoint_azimut += 90;
    if (weapoint_azimut > 360) {
        weapoint_azimut -= 360;
    }
    while (weapoint_azimut < 0) {
        weapoint_azimut += 360;
    }
    this->way_az = weapoint_azimut;
    Vector2D player_position = {this->player->position.x, this->player->position.z};
    float distance_to_waypoint = (this->weapoint_coords - player_position).Length();
    float radar_altitude = (this->player_plane->y - this->player_plane->groundlevel) * 3.28084f;
    std::ostringstream oss;
    
    
    
    std::string txt;
    int weapons_count = 0;
    if (this->player_plane->weaps_load.size() == 0) {
        txt = "NO WEAP";
    } else {
        if (this->player_plane->weaps_load[this->player_plane->selected_weapon] != nullptr) {
            int weapon_id = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id;
            for (auto weap : this->player_plane->weaps_load) {
                if (weap != nullptr && weap->objct->wdat->weapon_id == weapon_id) {
                    // munitions tirables du point d'emport (un panier en contient 19)
                    weapons_count += this->player_plane->loadoutRounds(weap);
                }
            }
            if (this->current_target != nullptr) {
                RSEntity *weapon = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct;
                Vector3D dist_to_target = this->current_target->position - this->player_plane->object->position;
                this->target_in_range = dist_to_target.Length() <= (float) weapon->wdat->target_range;
            } else {
                this->target_in_range = false;
            }
            if (weapon_names.find(static_cast<weapon_ids>(weapon_id)) != weapon_names.end()) {
                txt = weapon_names[static_cast<weapon_ids>(weapon_id)];
            } else {
                txt = "UNKNOWN";
            }
            current_weapon_id = weapon_id;
        } else {
            txt = "NO WEAP";
        }
    }
    this->hud_text_tags["NUMW"]=std::to_string(weapons_count) + " "+txt;
    this->hud_text_tags["HUDM"]=hud_weapon_mode_names[this->weapon_mode];
    
    if (this->current_target != nullptr) {
        Vector3D dist_to_target = this->current_target->position - this->player_plane->position;
        float distance = dist_to_target.Length();

        oss.str("");
        oss << std::setw(3) << std::setfill('0') << std::fixed << std::setprecision(2) << distance / 1000.0f;
        this->hud_text_tags["TARG"]= "R "+oss.str();
        SCMissionActors *targetActor = nullptr;
        for (auto actor : this->current_mission->enemies) {
            if (actor->object == this->current_target && (actor->is_active || actor->is_destroyed)) {
                targetActor = actor;
                break;
            }
        }
        if (targetActor == nullptr) {
            for (auto actor : this->current_mission->friendlies) {
                if (actor->object == this->current_target && (actor->is_active || actor->is_destroyed)) {
                    targetActor = actor;
                    break;
                }
            }
        }
        if (targetActor != nullptr && targetActor->is_destroyed) {
            targetActor = nullptr;
            this->target = nullptr;
            this->current_target = nullptr;
        }
        this->current_target_actor = targetActor;
        float target_velocity = targetActor != nullptr ? targetActor->plane != nullptr ? targetActor->plane->airspeed : 0.0f : 0.0f;
        oss.str("");
        oss << std::setw(3) << std::setfill('0') << std::fixed << std::setprecision(2) << target_velocity;
        this->hud_text_tags["CLSR"]= "C "+oss.str();
        if (this->target_in_range) {
            this->hud_text_tags["IRNG"]= "IN RNG";
        } else {
            this->hud_text_tags["IRNG"]= "";
        }
    } else {
        this->hud_text_tags["TARG"] = "";
        this->hud_text_tags["CLSR"]="";
        this->hud_text_tags["IRNG"]= "";
        
    }
    oss.str("");
    oss << std::setw(2) << std::fixed << std::setprecision(1) << (std::min)(this->g_load, 9.0f);
    this->hud_text_tags["GFRC"]= oss.str()+"G";
    oss.str("");
    oss << std::setw(2) << std::fixed << std::setprecision(1) << (float)this->player_plane->object->entity->jdyn->max_g;
    this->hud_text_tags["MAXG"]= oss.str()+"G";
    oss.str("");
    oss << std::setw(3) << std::fixed << std::setprecision(2) << this->mach;
    std::string speed_buffer = oss.str();
    this->hud_text_tags["MACH"]= oss.str()+"M";
    oss.str("");
    oss.clear();
    oss << std::setw(4) << std::setfill('0') << std::fixed << std::setprecision(1) << distance_to_waypoint / 1000.0f;
    this->hud_text_tags["WAYP"]= "D"+oss.str();
    oss.str("");
    oss.clear();
    oss << std::setw(4) << std::setfill('0') << std::fixed << std::setprecision(1) << radar_altitude / 1000.0f;
    this->hud_text_tags["RALT"]= "R"+oss.str();

    this->hud_text_tags["LNDG"]= this->player_plane->GetWheel() > 0 ? "GEAR" : "";
    this->hud_text_tags["FLAP"]= this->player_plane->GetFlaps() > 0 ? "FLAP" : "";
    this->hud_text_tags["SPDB"]= this->player_plane->GetSpoilers() > 0 ? "BRAKE" : "";
    this->hud_text_tags["THRO"]= std::to_string(this->player_plane->GetThrottle());
    this->hud_text_tags["CALA"]= "T";
    Vector3D camera_position = this->eyePosition();
    this->cockpit_camera.SetPosition(&camera_position);
    this->cockpit_camera.resetRotate();
    this->cockpit_camera.rotate(
        -tenthOfDegreeToRad(this->player_plane->elevationf),
        -tenthOfDegreeToRad(this->player_plane->azimuthf),
        -tenthOfDegreeToRad(this->player_plane->twist)
    );
    if (this->face == CockpitFace::CP_FRONT) {
        this->cockpit_camera.fovy = 45.0f;
    } else if (this->face == CockpitFace::CP_BIG) {
        this->cockpit_camera.fovy = 30.0f;
    }
    this->cockpit_camera.update();

    this->updateWarnings();
}
void SCCockpit::RenderHUD() {
    FrameBuffer *hud = this->hud_framebuffer;
    if (hud == nullptr) {
        return;
    }
    hud->fillWithColor(255);
    Point2D hud_center = {hud->width / 2, hud->height / 2};
    this->RenderHUD(hud_center, hud);
    
}

void SCCockpit::RenderAlti(Point2D pmfd_left = {177, 179}, FrameBuffer *fb = nullptr) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    if (this->cockpit->MONI.INST.ALTI.ARTS.GetNumImages() == 0) {
        return;
    }
    if (this->cockpit->MONI.INST.ALTI.x != 0 && this->cockpit->MONI.INST.ALTI.y != 0) {
        if (pmfd_left.x != 0 && pmfd_left.y != 0) {
            pmfd_left.x = this->cockpit->MONI.INST.ALTI.x;
            pmfd_left.y = this->cockpit->MONI.INST.ALTI.y;
        }
    }
    RLEShape *shape = this->cockpit->MONI.INST.ALTI.ARTS.GetShape(0);
    Point2D raws_size = {shape->GetWidth(), shape->GetHeight()};
    Point2D bottom_right = {pmfd_left.x + raws_size.x, pmfd_left.y + raws_size.y};
    shape->SetPosition(&pmfd_left);
    fb->drawShape(shape);
    // Calculate altitude in feet
    float altiInFeet = this->altitude * 3.28084f;

    // Calculate angles for each needle
    // 1000s needle (full circle = 10,000 feet)
    float thousandsAngle = (altiInFeet / 10000.0f) * 2.0f * (float)M_PI;
    // 100s needle (full circle = 1,000 feet)
    float hundredsAngle = (fmodf(altiInFeet, 1000.0f) / 1000.0f) * 2.0f * (float)M_PI;

    // Calculate center position of the altimeter
    Point2D center = {pmfd_left.x + raws_size.x / 2, pmfd_left.y + raws_size.y / 2};

    // Calculate needle lengths
    int thousandsLength = raws_size.x / 2 - 5;
    int hundredsLength = raws_size.x / 2 - 6;

    // Calculate needle endpoints
    Point2D thousandsEnd = {center.x + (int)(thousandsLength * sinf(thousandsAngle)),
                            center.y - (int)(thousandsLength * cosf(thousandsAngle))};

    Point2D hundredsEnd = {center.x + (int)(hundredsLength * sinf(hundredsAngle)),
                           center.y - (int)(hundredsLength * cosf(hundredsAngle))};

    // Draw needles
    fb->line(center.x, center.y, thousandsEnd.x, thousandsEnd.y, 223); // Thousands needle
    fb->line(center.x, center.y, hundredsEnd.x, hundredsEnd.y, 90);    // Hundreds needle (different color)
}
void SCCockpit::RenderSpeedOmetter(Point2D pmfd_left = {125, 166}, FrameBuffer *fb = nullptr) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    if (this->cockpit->MONI.INST.AIRS.ARTS.GetNumImages() == 0) {
        return;
    }
    if (this->cockpit->MONI.INST.AIRS.x != 0 && this->cockpit->MONI.INST.AIRS.y != 0) {
        if (pmfd_left.x != 0 && pmfd_left.y != 0) {
            pmfd_left.x = this->cockpit->MONI.INST.AIRS.x;
            pmfd_left.y = this->cockpit->MONI.INST.AIRS.y;
        }
    }
    RLEShape *shape = this->cockpit->MONI.INST.AIRS.ARTS.GetShape(0);
    Point2D raws_size = {shape->GetWidth(), shape->GetHeight()};
    Point2D bottom_right = {pmfd_left.x + raws_size.x, pmfd_left.y + raws_size.y};
    shape->SetPosition(&pmfd_left);
    fb->drawShape(shape);
    // Calculate speed in knots
    float speedInKnots = this->speed;
    // Calculate angle for the needle
    float speedAngle = (speedInKnots / 1500.0f) * 2.0f * (float)M_PI; // Assuming max speed is 600 knots
    // Calculate center position of the speedometer
    Point2D center = {pmfd_left.x + raws_size.x / 2, pmfd_left.y + raws_size.y / 2};
    // Calculate needle length
    int needleLength = raws_size.x / 2 - 5; // Adjusted for the size of the speedometer
    // Calculate needle endpoint
    Point2D needleEnd = {center.x + (int)(needleLength * sinf(speedAngle)),
                         center.y - (int)(needleLength * cosf(speedAngle))};
    // Draw the needle
    fb->line(center.x, center.y, needleEnd.x, needleEnd.y, 223); // Draw the speed needle
}

void SCCockpit::RenderMasterWarning(Point2D master_warning_pos, FrameBuffer *fb) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    if (this->cockpit->MONI.INST.MWRN.ARTS.GetNumImages() == 0) {
        return;
    }
    RLEShape *shape{nullptr};
    int ir_warning = 0;
    int rd_warning = 0;
    switch (this->face) {
    case CockpitFace::CP_FRONT:
        master_warning_pos.x = this->cockpit->MONI.INST.MWRN.x;
        master_warning_pos.y = this->cockpit->MONI.INST.MWRN.y;
        shape = this->cockpit->MONI.INST.MWRN.ARTS.GetShape(3);
        ir_warning = 4;
        rd_warning = 5;
        break;
    case CockpitFace::CP_BIG:
        shape = this->cockpit->MONI.INST.MWRN.ARTS.GetShape(0);
        master_warning_pos.x = this->cockpit->MONI.INST.MWRN.zoom_x - shape->GetWidth()+1;
        master_warning_pos.y = this->cockpit->MONI.INST.MWRN.zoom_y - shape->GetHeight()+1;
        ir_warning = 1;
        rd_warning = 2;
        break;
    default:
        return;
    }
    
    this->RenderMasterWarningShapes(master_warning_pos, fb, shape, ir_warning, rd_warning);
}

// Voyant d'alerte : plaque, puis image IR ou radar clignotante quand un missile vise le joueur.
void SCCockpit::RenderMasterWarningShapes(Point2D master_warning_pos, FrameBuffer *fb, RLEShape *shape, int ir_warning, int rd_warning) {
    shape->SetPosition(&master_warning_pos);
    fb->drawShape(shape);
    if (this->current_mission->player->weapon_shooted_at_me != nullptr) {
        if (this->current_mission->player->weapon_shooted_at_me->target == this->current_mission->player) {
            // allumée 1/6 s, éteinte 1/6 s (10 images sur 20 à 60 images/s)
            this->warning_flash_time = fmodf(this->warning_flash_time + GameTimer::getInstance().getDeltaTime(), 20.0f * TUNED_FRAME_SECONDS);
            if (this->warning_flash_time < 10.0f * TUNED_FRAME_SECONDS) {
                RSEntity *weapon_entity = this->current_mission->player->weapon_shooted_at_me->obj;
                int warning_type = 0;
                if (weapon_entity != nullptr && weapon_entity->wdat != nullptr) {
                    switch (weapon_entity->wdat->weapon_id) {
                    case ID_AIM9J:
                    case ID_AIM9M:
                    case ID_SA2:
                        warning_type = ir_warning;
                        break;
                    case ID_SA6:
                    case ID_AIM120:
                        ir_warning = rd_warning;
                        break; 
                    }
                }
                RLEShape *flash_shape = this->cockpit->MONI.INST.MWRN.ARTS.GetShape(ir_warning);
                flash_shape->SetPosition(&master_warning_pos);
                fb->drawShape(flash_shape);
            }
        }
    }
}

void SCCockpit::showStatus(const std::string &text) {
    const float status_seconds = 2.0f;
    this->status_text = text;
    this->status_timer = status_seconds;
    printf("COCKPIT: message \"%s\"\n", text.c_str());
}

void SCCockpit::renderStatusOutside() {
    if (this->status_timer <= 0.0f && this->current_mission->radio_messages.empty()) {
        return;
    }
    bool upscale = VGA.upscale;
    bool wide_screen = VGA.wide_screen;
    VGA.upscale = false;
    VGA.wide_screen = false;
    VGA.activate();
    VGA.setPalette(&this->palette);
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    Point2D position;
    position.x = 0;
    position.y = 200;
    this->RenderCommMessages(position, fb);
    VGA.vSync();
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
}

RLEShape *SCCockpit::plaqueFor(int text_width) {
    RSPlaque &plaque = this->cockpit->PLAQ;
    int wanted = text_width + 2 * plaque.margin_x;
    RLEShape *best = nullptr;
    int best_width = 0;
    for (size_t i = 0; i < plaque.shapes.GetNumImages(); i++) {
        RLEShape *shape = plaque.shapes.GetShape(i);
        int width = shape->GetWidth() + 1;
        bool better = (best_width < wanted && width > best_width) || (best_width > wanted && width < best_width && width >= wanted);
        if (best == nullptr || better) {
            best = shape;
            best_width = width;
        }
    }
    return best;
}

void SCCockpit::drawStatus(Point2D pmfd_text, FrameBuffer *fb) {
    if (this->cockpit == nullptr) {
        return;
    }
    RSPlaque &plaque = this->cockpit->PLAQ;
    RSFont *font = plaque.fontOfSize(PlaqueFontSize::wide);
    std::string text = this->status_text;
    for (char &c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
    }
    int text_width = fb->getJustifiedTextWidth(font, text, 1);
    RLEShape *background = this->plaqueFor(text_width);
    int plaque_height = background->GetHeight() + 1;
    Point2D position;
    position.x = pmfd_text.x + (fb->width - background->GetWidth() - 1) / 2;
    position.y = (std::max)(0, pmfd_text.y - plaque_height - 1);
    background->SetPosition(&position);
    fb->drawShape(background);
    RLEShape *vsmall = font->GetShapeForChar('a');
    RLEShape *capital = font->GetShapeForChar('A');
    int ascent = vsmall != nullptr ? vsmall->GetTop() : capital->GetTop();
    int offset = plaque.margin_y + (plaque_height - 2 * plaque.margin_y - ascent) / 2;
    Point2D text_position;
    text_position.x = pmfd_text.x;
    text_position.y = position.y + offset + ascent - capital->GetTop() - 1;
    fb->printText(font, &text_position, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 1, 2, TEXT_JUSTIFY_CENTER, fb->width);
}

bool SCCockpit::RenderCommMessages(Point2D pmfd_text, FrameBuffer *fb) {
    bool hasMessage = false;
    if (fb == nullptr) {
        fb = VGA.getFrameBuffer();
    }
    if (this->current_mission->radio_messages.size() > 0) {
        hasMessage = true;
        if (this->radio_mission_timer == 0.0f) {
            if (this->current_mission->speech_on && this->current_mission->radio_messages[0]->sound != nullptr) {
                Mixer.playSoundVoc(this->current_mission->radio_messages[0]->sound->data,
                                   this->current_mission->radio_messages[0]->sound->size);
            }
            this->radio_mission_timer = 400.0f * TUNED_FRAME_SECONDS;
        }

        RLEShape *background_message = this->cockpit->PLAQ.shapes.GetShape(2);
        Point2D b_message_pos = {pmfd_text.x, pmfd_text.y - background_message->GetHeight() - 1};
        background_message->SetPosition(&b_message_pos);
        Point2D radio_text = {4, b_message_pos.y+3};
        fb->drawShape(background_message);
        RSFont *fnt = this->cockpit->PLAQ.fonts[1].font;
        std::string radio_message = this->current_mission->radio_messages[0]->message;
        std::transform(radio_message.begin(), radio_message.end(), radio_message.begin(), ::toupper);
        fb->printText(fnt, &radio_text, (char *)radio_message.c_str(), 0, 0, (uint32_t)radio_message.size(), 1, 2);
        if (this->radio_mission_timer > 0.0f) {
            this->radio_mission_timer -= GameTimer::getInstance().getDeltaTime();
        }
        if (this->radio_mission_timer <= 0.0f) {
            this->current_mission->radio_messages.erase(this->current_mission->radio_messages.begin());
            this->radio_mission_timer = 0.0f;
        }
    }
    if (this->status_timer > 0.0f) {
        this->status_timer -= GameTimer::getInstance().getDeltaTime();
        if (!hasMessage) {
            this->drawStatus(pmfd_text, fb);
            hasMessage = true;
        }
    }
    return hasMessage;
}

void SCCockpit::RenderMFDSCamera(Point2D pmfd_left, FrameBuffer *fb) {
    SCRenderer &renderer = SCRenderer::getInstance();
    
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }


    // Récupérer les dimensions de la texture
    int texWidth  = 107;
    int texHeight = 75;

    int mdfs_height = this->cockpit->MONI.SHAP.GetHeight()-20;
    int mdfs_width = this->cockpit->MONI.SHAP.GetWidth()-8;
    if (texWidth <= 0 || texHeight <= 0) {
        return;
    }

    // Lire les pixels RGBA depuis la texture OpenGL
    std::vector<uint8_t> rgbaPixels(texWidth * texHeight * 4);
    
    renderer.readRenderToTexture(rgbaPixels);


    // Construire la LUT si la palette a changé
    if (this->palette_lut_dirty) {
        this->BuildPaletteLUT();
    }

    // Convertir le buffer RGBA redimensionné en buffer indexé palette 8 bits via LUT
    std::vector<uint8_t> indexedBuffer(mdfs_width * mdfs_height);
    int buffer_size = (mdfs_width * mdfs_height)-1;
    for (int i = 0; i < mdfs_width * mdfs_height; i++) {
        uint8_t r = rgbaPixels[i * 4 + 0];
        uint8_t g = rgbaPixels[i * 4 + 1];
        uint8_t b = rgbaPixels[i * 4 + 2];

        // Quantifier sur 5 bits et former la clé
        uint32_t key = (((uint32_t)r >> 3) << 10) | (((uint32_t)g >> 3) << 5) | ((uint32_t)b >> 3);
        indexedBuffer[buffer_size-i] = this->palette_lut[key];
    }

    // Blitter le buffer indexé dans le FrameBuffer à la position pmfd_left
    int decalage_x = 8;
    fb->blit(indexedBuffer.data(), pmfd_left.x+decalage_x, pmfd_left.y+11, mdfs_width, mdfs_height);
    this->cockpit->MONI.SHAP.SetPosition(&pmfd_left);
    fb->drawShape(&this->cockpit->MONI.SHAP);
    Point2D center = {pmfd_left.x + mdfs_width / 2, pmfd_left.y + mdfs_height / 2};
    this->cockpit->MONI.MFDS.GCAM.ARTS.GetShape(0)->SetPosition(&center);
    fb->drawShape(this->cockpit->MONI.MFDS.GCAM.ARTS.GetShape(0));
}
void SCCockpit::BuildPaletteLUT() {
    VGAPalette &pal = this->palette;
    this->palette_lut.clear();
    // Précalcule pour chaque combinaison r,g,b réduite (5 bits par composante = 32768 entrées)
    for (int r = 0; r < 256; r += 8) {
        for (int g = 0; g < 256; g += 8) {
            for (int b = 0; b < 256; b += 8) {
                int bestIndex = 128; // Index de départ dans la plage verte
                int bestDist  = INT_MAX;

                // Convertir RGB en luminosité
                float luminance = 0.299f * r + 0.587f * g + 0.114f * b;

                // Chercher uniquement dans la plage [128-159] (dégradé de vert)
                for (int c = 128; c <= 159; c++) {
                    int dr = r - (int)pal.colors[c].r;
                    int dg = g - (int)pal.colors[c].g;
                    int db = b - (int)pal.colors[c].b;
                    int dist = dr * dr + dg * dg + db * db;
                    if (dist < bestDist) {
                        bestDist  = dist;
                        bestIndex = c;
                        if (dist == 0) break;
                    }
                }
                // Clé = r5g5b5 packed sur 15 bits
                uint32_t key = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
                this->palette_lut[key] = (uint8_t)bestIndex;
            }
        }
    }
    this->palette_lut_dirty = false;
}
void SCCockpit::SetCommActorTarget(int target) {
    if (target == 0) {
        this->comm_actor = nullptr;
    } else {
        int cpt = 1;
        for (auto ai : this->current_mission->friendlies) {
            if (ai->actor_name != "PLAYER" && ai->is_active) {
                if (cpt == target) {
                    this->comm_actor = ai;
                    this->comm_target = cpt;
                    break;
                }
                cpt++;
            }
        }
    }
}
// numéro de message de respondToRadioMessage pour la ligne choisie du menu
int SCCockpit::CommMessageId(int line) {
    return line;
}
void SCCockpit::printTTAG(Point2D pos, HUD_POS &tag, std::string name, FrameBuffer *fb, RSFont *font) {
    Point2D tag_pos = {pos.x+tag.x, pos.y+tag.y};
    if (tag.z == 0) {
        return;
    }
    std::string value = this->hud_text_tags[name];
    fb->printText(font, &tag_pos, (char *)value.c_str(), 0, 0, (uint32_t)value.size(), 1, 2);
}
void SCCockpit::RenderMissileHud(Point2D position, FrameBuffer *fb, CHUD *hud, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    static float msd_x = position.x;
    static float msd_y = position.y;
    int circle_size = hud->CIRC->radius;
    fb->circle_slow(position.x, position.y, circle_size, 223);
    static float x_sign = 0.5f;
    static float y_sign = 0.1f;
    // WeaponSystem_FrameUpdate_3F8C0 : point d'emport accroche (+0x0B) quand WeaponStation_TestTargetLock rend la cible suivie
    bool locked = false;
    if (this->current_target != nullptr && this->current_target_actor != nullptr) {
        SCWeaponLoadoutHardPoint *station = this->player_plane->weaps_load[this->player_plane->selected_weapon];
        if (station != nullptr) {
            locked = this->player_plane->seekerLocks(station->objct, this->current_target_actor);
        }
    }
    if (!locked) {
        msd_x += x_sign;
        if (x_sign == 0.5f && msd_x > circle_size+position.x) {
            x_sign = -0.5f;
        } else if (x_sign == -0.5f && msd_x < (position.x-circle_size)) {
            x_sign = 0.5f;
        }
        if (y_sign == 0.1f && msd_y > circle_size+position.y) {
            y_sign = -0.1f;
        } else if (y_sign == -0.1f && msd_y < (position.y-circle_size)) {
            y_sign = 0.1f;
        }
        msd_y += y_sign;
        Point2D msd_pos = {(int)msd_x, (int)msd_y};
        hud->MISD->SHAP->SetPosition(&msd_pos);
        fb->drawShape(hud->MISD->SHAP);
    }
    if (this->current_target != nullptr) {
        int target_screen_x, target_screen_y;
        int hud_width = hudBottomRight.x - hudTopLeft.x;
        int hud_height = hudBottomRight.y - hudTopLeft.y;
        int hud_center_x = hud_width / 2;
        int hud_center_y = hud_height / 2;
        float target_angle_vs_player = 180-(target->azymuth - this->heading);
        // Angle en radians (attention : target_angle_vs_player semble en degrés ici)
        float angle_rad = target_angle_vs_player * M_PI / 180.0f;

        // Direction radiale (du centre vers px,py) = même direction que x_offset/y_offset
        float radial_x = sinf(angle_rad);
        float radial_y = -cosf(angle_rad);

        // Direction tangentielle (perpendiculaire au rayon)
        float tang_x =  cosf(angle_rad);
        float tang_y =  sinf(angle_rad);
        const int S = 4;

        // Tip : sur le cercle
        int tip_x = (int)lroundf(position.x + radial_x * circle_size);
        int tip_y = (int)lroundf(position.y + radial_y * circle_size);


        // Base : à l'extérieur du cercle, écartée tangentiellement
        int base1_x = tip_x + (int)lroundf(radial_x * S + tang_x * S);
        int base1_y = tip_y + (int)lroundf(radial_y * S + tang_y * S);
        int base2_x = tip_x + (int)lroundf(radial_x * S - tang_x * S);
        int base2_y = tip_y + (int)lroundf(radial_y * S - tang_y * S);

        fb->line(tip_x, tip_y, base1_x, base1_y, 223);
        fb->line(tip_x, tip_y, base2_x, base2_y, 223);
        fb->line(base1_x, base1_y, base2_x, base2_y, 223);
                
        if (project_to_screen(this->current_target->position, target_screen_x, target_screen_y)) {
            if (this->is_3d_cockpit == false) {
                target_screen_x = target_screen_x - hudCenter.x + hud_center_x + hudTopLeft.x;
                target_screen_y = target_screen_y - hudCenter.y + hud_center_y + hudTopLeft.y;
            }
            RLEShape *tg = hud->TARG->SHAPSET->GetShape(1);
            int shape_width = tg->GetWidth();
            int shape_height = tg->GetHeight();
            Point2D target_pos = {target_screen_x, target_screen_y};
            target_pos.x -= shape_width / 2;
            target_pos.y -= shape_height / 2;
            tg->SetPosition(&target_pos);
            fb->drawShapeWithBox(tg, 0,fb->width,0, fb->height);
            if (locked) {
                Point2D tmsd_pos = {target_screen_x, target_screen_y};
                tmsd_pos.x -= hud->MISD->SHAP->GetWidth() / 2;
                tmsd_pos.y -= hud->MISD->SHAP->GetHeight() / 2;
                hud->MISD->SHAP->SetPosition(&tmsd_pos);
                
                fb->drawShapeWithBox(hud->MISD->SHAP, 0,fb->width,0, fb->height);
            }
        }
    }
}
void SCCockpit::RenderIrTargetHud(Point2D position, FrameBuffer *fb, CHUD *hud, Point2D hudTopLeft, Point2D hudBottomRight, Point2D hudCenter) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    static float msd_x = position.x;
    static float msd_y = position.y;
    
    if (this->current_target != nullptr) {
        int target_screen_x, target_screen_y;
        int hud_width = hudBottomRight.x - hudTopLeft.x;
        int hud_height = hudBottomRight.y - hudTopLeft.y;
        int hud_center_x = hud_width / 2;
        int hud_center_y = hud_height / 2;
                
        if (project_to_screen(this->current_target->position, target_screen_x, target_screen_y)) {
            if (this->is_3d_cockpit == false) {
                target_screen_x = target_screen_x - hudCenter.x + hud_center_x + hudTopLeft.x;
                target_screen_y = target_screen_y - hudCenter.y + hud_center_y + hudTopLeft.y;
            }
            RLEShape *tg = hud->CROS->SHAP;
            int shape_width = tg->GetWidth();
            int shape_height = tg->GetHeight();
            Point2D target_pos = {target_screen_x, target_screen_y};
            target_pos.x -= shape_width / 2;
            target_pos.y -= shape_height / 2;
            tg->SetPosition(&target_pos);
            fb->drawShapeWithBox(tg, 0,fb->width,0, fb->height);
        }
    }
}
void SCCockpit::RenderHUD(Point2D position, FrameBuffer *fb) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    Point2D hud_top_left;
    Point2D hud_bottom_right;
    Point2D hud_center;
    CHUD *hud = nullptr;
    switch (this->face) {
        case CockpitFace::CP_FRONT:
            this->RenderTextTags(position, fb, this->hud->small_hud, this->font);
            hud_top_left = {
                position.x + this->hud->small_hud->HINF->left,
                position.y + this->hud->small_hud->HINF->top
            };
            hud_bottom_right = {
                position.x + this->hud->small_hud->HINF->right,
                position.y + this->hud->small_hud->HINF->bottom
            };
            hud_center = {
                this->hud->small_hud->HINF->center_x,
                this->hud->small_hud->HINF->center_y
            };
            hud = this->hud->small_hud;
        break;
        case CockpitFace::CP_BIG:
            this->RenderTextTags(position, fb, this->hud->large_hud, this->big_font);
            hud_top_left = {
                position.x + this->hud->large_hud->HINF->left,
                position.y + this->hud->large_hud->HINF->top
            };
            hud_bottom_right = {
                position.x + this->hud->large_hud->HINF->right,
                position.y + this->hud->large_hud->HINF->bottom
            };
            hud_center = {
                this->hud->large_hud->HINF->center_x,
                this->hud->large_hud->HINF->center_y
            };
            hud = this->hud->large_hud;
        default:
        break;
    }
    if (hud != nullptr) {
        this->RenderVelocityVector(position, fb, hud);
        if (this->hud_pull_up) {
            this->RenderHudWarning(position, fb, hud, hud->COLL);
        }
        if (this->hud_stall) {
            this->RenderHudWarning(position, fb, hud, hud->STAL);
        }
        if (this->hud_fuel) {
            this->RenderHudWarning(position, fb, hud, hud->FUEL);
        }
    }
    if (this->player_plane->weaps_load.size() > 0 &&
        this->player_plane->weaps_load[this->player_plane->selected_weapon] != nullptr) {
        int weapon_id = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id;
        CHUD_SHAPE *lcos = this->hud->small_hud->LCOS;
        CHUD_SHAPE *strf = this->hud->small_hud->STRF;
        if (this->face == CockpitFace::CP_BIG) {
            lcos = this->hud->large_hud->LCOS;
            strf = this->hud->large_hud->STRF;
        }
        switch (this->weapon_mode) {
            case Hud_weapon_mode::WM_HUD_LCOS:
                this->RenderTargetingReticle(fb, lcos, hud_top_left, hud_bottom_right, hud_center);
                break;
            case Hud_weapon_mode::WM_HUD_CCIP:
                this->RenderBombSight(fb,hud_top_left, hud_bottom_right, hud_center);
                break;
            case Hud_weapon_mode::WM_HUD_CCRP:
                // Non implémenté : viseur de type CCRP (pour les bombes guidées)
                break;
            case Hud_weapon_mode::WM_HUD_IRST:
                this->RenderIrTargetHud(position, fb, hud, hud_top_left, hud_bottom_right, hud_center);
                break;
            case Hud_weapon_mode::WM_HUD_SRM:
            case Hud_weapon_mode::WM_HUD_LRM:
                this->RenderMissileHud(position, fb, hud, hud_top_left, hud_bottom_right, hud_center);
                break;
            case Hud_weapon_mode::WM_HUD_STRAF:
                this->RenderStraffingReticle(fb, strf, hud_top_left, hud_bottom_right, hud_center);
                break;
            case Hud_weapon_mode::WM_HUD_NONE:
                break;
            default:
                break;
        }
    }    
}
bool SCCockpit::projectDirectionToHud(Vector3D direction, Point2D position, CHUD *hud, Vector2D &point) {
    direction.Normalize();
    if (this->is_3d_cockpit) {
        Vector3D origin = {this->player_plane->x, this->player_plane->y, this->player_plane->z};
        Matrix planeFromWorld = this->player_plane->ptw.invertRigidBodyMatrixLocal();
        return projectRealToHUDExact(origin + direction * 5000.0f, planeFromWorld, {0, 0, 0}, this->hud_framebuffer, point.x, point.y);
    }
    Vector3D target = this->eyePosition() + direction * 5000.0f;
    Vector3DHomogeneous world = {target.x, target.y, target.z, 1.0f};
    Vector3DHomogeneous seen = this->cockpit_camera.getViewMatrix()->multiplyMatrixVector(world);
    Vector3DHomogeneous projected = this->cockpit_camera.getProjectionMatrix()->multiplyMatrixVector(seen);
    if (projected.z <= 0.0f) {
        return false;
    }
    point.x = (projected.x / projected.w + 1.0f) * 160.0f;
    point.y = (1.0f - projected.y / projected.w - 0.45f) * 100.0f - 1.0f;
    point.x += (float)(position.x + hud->HINF->left - hud->HINF->center_x + (hud->HINF->right - hud->HINF->left) / 2);
    point.y += (float)(position.y + hud->HINF->top - hud->HINF->center_y + (hud->HINF->bottom - hud->HINF->top) / 2);
    return true;
}

void SCCockpit::RenderHudWarning(Point2D position, FrameBuffer *fb, CHUD *hud, CHUD_SHAPE *warning) {
    if (warning == nullptr || warning->SHAP == nullptr) {
        return;
    }
    Point2D corner;
    corner.x = position.x - warning->SHAP->leftDist;
    corner.y = position.y - warning->SHAP->topDist;
    warning->SHAP->SetPosition(&corner);
    fb->drawShapeWithBox(warning->SHAP, position.x + hud->HINF->left, position.x + hud->HINF->right, position.y + hud->HINF->top, position.y + hud->HINF->bottom);
}

void SCCockpit::RenderVelocityVector(Point2D position, FrameBuffer *fb, CHUD *hud) {
    CHUD_SHAPE *vector = hud->LADD->VECT;
    if (vector == nullptr || vector->SHAP == nullptr) {
        return;
    }
    Vector3D direction = this->player_plane->worldVelocity();
    if (direction.Length() < 1.0f) {
        direction = this->player_plane->forward;
    }
    Vector2D projected;
    if (!this->projectDirectionToHud(direction, position, hud, projected)) {
        return;
    }
    Point2D point;
    point.x = (int)lroundf(projected.x);
    point.y = (int)lroundf(projected.y);
    int left = 0;
    int right = fb->width - 1;
    int top = 0;
    int bottom = fb->height - 1;
    if (!this->is_3d_cockpit) {
        left = position.x + hud->HINF->left;
        right = position.x + hud->HINF->right;
        top = position.y + hud->HINF->top;
        bottom = position.y + hud->HINF->bottom;
    }
    if (point.x < left || point.x > right || point.y < top || point.y > bottom) {
        return;
    }
    point.x -= vector->SHAP->leftDist;
    point.y -= vector->SHAP->topDist;
    vector->SHAP->SetPosition(&point);
    fb->drawShapeWithBox(vector->SHAP, left, right, top, bottom);
}

void SCCockpit::RenderTextTags(Point2D position, FrameBuffer *fb, CHUD *hud, RSFont *font) {
    if (!fb) {
        fb = VGA.getFrameBuffer();
    }
    Point2D alti{0,0};

    printTTAG(position, hud->TTAG->CLSR, "CLSR", fb, font);
    printTTAG(position, hud->TTAG->TARG, "TARG", fb, font);
    printTTAG(position, hud->TTAG->NUMW, "NUMW", fb, font);
    printTTAG(position, hud->TTAG->HUDM, "HUDM", fb, font);
    printTTAG(position, hud->TTAG->IRNG, "IRNG", fb, font);
    printTTAG(position, hud->TTAG->GFRC, "GFRC", fb, font);
    printTTAG(position, hud->TTAG->MAXG, "MAXG", fb, font);
    printTTAG(position, hud->TTAG->MACH, "MACH", fb, font);
    printTTAG(position, hud->TTAG->WAYP, "WAYP", fb, font);
    printTTAG(position, hud->TTAG->RALT, "RALT", fb, font);
    printTTAG(position, hud->TTAG->LNDG, "LNDG", fb, font);
    printTTAG(position, hud->TTAG->FLAP, "FLAP", fb, font);
    printTTAG(position, hud->TTAG->SPDB, "SPDB", fb, font);
    printTTAG(position, hud->TTAG->THRO, "THRO", fb, font);
    if (this->show_tapes) {
        printTTAG(position, hud->TTAG->CALA, "CALA", fb, font);
    }
    alti = {position.x+hud->ALTI->x, position.y+hud->ALTI->y};
    
    if (this->show_tapes) {
        this->RenderAltiBandRoll(alti, fb, font, hud->ALTI);
    }
    alti = {position.x+hud->ASPD->x, position.y+hud->ASPD->y};
    
    if (this->show_tapes) {
        this->RenderSpeedBandRoll(alti, fb, font, hud->ASPD);
    }
    alti = {position.x-(hud->HEAD->width/2), position.y+hud->HEAD->y};
    this->RenderHeadingCompas(alti, fb, font,hud->HEAD);
    Point2D pitch_ladder_size = {
        (hud->LADD->ladd_half_width + hud->LADD->ladd_text_spacer)*2+hud->LADD->ladd_space_in_line+20,
        hud->LADD->ladd_height * 5
    };
    const float calibration = tanf(degreeToRad(20.0f));
    Vector3D nose = this->player_plane->forward;
    Vector3D up(this->player_plane->ptw.v[1][0], this->player_plane->ptw.v[1][1], this->player_plane->ptw.v[1][2]);
    Vector2D nose_point;
    Vector2D raised_point;
    if (this->show_ladder && this->projectDirectionToHud(nose, position, hud, nose_point) && this->projectDirectionToHud(nose + up * calibration, position, hud, raised_point)) {
        float focal = (nose_point.y - raised_point.y) / calibration;
        this->RenderPitchLadder(nose_point, position, pitch_ladder_size, focal, fb, hud->LADD, font);
    }
}

void SCCockpit::RenderAltiBandRoll(Point2D alti_top_left, FrameBuffer *fb, RSFont *sfont, CHUD_SHAPE *alti_band) {
    if (!fb) fb = VGA.getFrameBuffer();

    float alti_in_feet = this->altitude * 3.28084f;
    Point2D alti_size = {alti_band->width, alti_band->height};
    Point2D bottom_right = {alti_top_left.x + alti_size.x, alti_top_left.y + alti_size.y};
    int center_y = alti_top_left.y + alti_size.y / 2;

    // Plage d'altitude visible (en pieds) depuis le haut et bas de la fenêtre
    float half_view_feet = ((float)alti_size.y / 2.0f) * (500.0f / alti_band->step);

    // Première graduation en dessous de la zone visible, arrondie à 500 pieds
    int first_grad = (int)floorf((alti_in_feet - half_view_feet) / 500.0f) * 500;

    for (int grad_feet = first_grad; grad_feet <= (int)(alti_in_feet + half_view_feet) + 500; grad_feet += 500) {
        // Conversion altitude → Y pixel
        float y = center_y - (grad_feet - alti_in_feet) / 500.0f * alti_band->step;
        int iy = (int)y;

        if (iy < alti_top_left.y || iy > bottom_right.y+alti_band->step) continue;

        // Tick mark
        Point2D tick = {alti_top_left.x, iy-alti_band->SHAP->GetHeight()};
        alti_band->SHAP->SetPosition(&tick);
        fb->drawShapeWithBox(alti_band->SHAP, alti_top_left.x, bottom_right.x,
                             alti_top_left.y-alti_band->step, bottom_right.y-alti_band->step);
        // Label : valeur en milliers de pieds, 1 décimale (ex: "-02.5")
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << (grad_feet / 1000.0f);
        std::string txt = oss.str();
        Point2D label = {alti_top_left.x + 6, iy};
        if (iy >= alti_top_left.y && iy <= bottom_right.y) {
            fb->printText(sfont, &label, (char *)txt.c_str(), 0, 0, (uint32_t)txt.length(), 1, 2);
        }
    }
    // Flèche centrale (altitude courante)
    Point2D alti_arrow = {alti_top_left.x - 4, center_y};
    fb->line(alti_arrow.x, alti_arrow.y, alti_arrow.x +3, alti_arrow.y, 223);
}

void SCCockpit::RenderSpeedBandRoll(Point2D speed_top_left, FrameBuffer *fb, RSFont *sfont, CHUD_SHAPE *speed_band) {
    if (!fb) fb = VGA.getFrameBuffer();

    float speed_in_knots = this->speed;
    Point2D speed_size = {speed_band->width, speed_band->height};
    Point2D bottom_right = {speed_top_left.x + speed_size.x, speed_top_left.y + speed_size.y};
    int center_y = speed_top_left.y + speed_size.y / 2;

    float half_view_knots = ((float)speed_size.y / 2.0f) * (50.0f / speed_band->step);

    int first_grad = (int)floorf((speed_in_knots - half_view_knots) / 50.0f) * 50;
    if (first_grad < 0) first_grad = 0;
    int txt_width = sfont->GetShapeForChar('0')->GetWidth() * 2 + 4;
    for (int grad_knots = first_grad; grad_knots <= (int)(speed_in_knots + half_view_knots) + 50; grad_knots += 50) {
        float y = center_y - (grad_knots - speed_in_knots) / 50.0f * speed_band->step;
        int iy = (int)y;

        if (iy < speed_top_left.y || iy > bottom_right.y + speed_band->step) continue;

        Point2D tick = {speed_top_left.x+txt_width, iy - speed_band->SHAP->GetHeight()};
        speed_band->SHAP->SetPosition(&tick);
        fb->drawShapeWithBox(speed_band->SHAP, speed_top_left.x, bottom_right.x,
                             speed_top_left.y - speed_band->step, bottom_right.y - speed_band->step);

        std::string txt = std::to_string(grad_knots/10);
        Point2D label = {speed_top_left.x, iy};
        if (iy >= speed_top_left.y && iy <= bottom_right.y) {
            fb->printText(sfont, &label, (char *)txt.c_str(), 0, 0, (uint32_t)txt.length(), 1, 2);
        }
    }

    Point2D speed_arrow = {speed_top_left.x+txt_width+2, center_y};
    fb->line(speed_arrow.x, speed_arrow.y, speed_arrow.x + (txt_width/2), speed_arrow.y, 223);
}
void SCCockpit::RenderHeadingCompas(Point2D heading_top_left, FrameBuffer *fb, RSFont *sfont, CHUD_SHAPE *heading_band) {
    if (!fb) fb = VGA.getFrameBuffer();

    float current_heading = this->heading; // en degrés [0, 360[
    Point2D heading_size = {heading_band->width, heading_band->height};
    Point2D bottom_right = {heading_top_left.x + heading_size.x, heading_top_left.y + heading_size.y};
    int center_x = heading_top_left.x + heading_size.x / 2;

    // Plage de degrés visible depuis le centre jusqu'au bord
    float half_view_deg = ((float)heading_size.x / 2.0f) * (10.0f / heading_band->step);
    int txt_height = -1;
    int first_grad = (int)ceilf((current_heading + half_view_deg) / 10.0f) * 10;

    for (int grad_deg = first_grad; grad_deg >= (int)(current_heading - half_view_deg) - 10; grad_deg -= 10) {
        int display_deg = ((grad_deg % 360) + 360) % 360;

        float x = center_x + (grad_deg - current_heading) / 10.0f * heading_band->step;
        int ix = (int)x;

        if (ix < heading_top_left.x || ix > bottom_right.x + heading_band->step) continue;

        Point2D tick = {ix - heading_band->SHAP->GetWidth() / 2, heading_top_left.y};
        heading_band->SHAP->SetPosition(&tick);
        fb->drawShapeWithBox(heading_band->SHAP, heading_top_left.x, bottom_right.x,
                             heading_top_left.y, bottom_right.y);

        std::string txt = std::to_string(display_deg/10);
        
        Point2D label = {ix - (int)(txt.length()) * 2, heading_top_left.y + heading_band->SHAP->GetHeight() + txt_height};
        if (ix >= heading_top_left.x && ix <= bottom_right.x) {
            fb->printText(sfont, &label, (char *)txt.c_str(), 0, 0, (uint32_t)txt.length(), 1, 2);
        }
    }

    // Flèche centrale (cap courant)
    Point2D heading_arrow = {center_x, heading_top_left.y - 3};
    fb->line(heading_arrow.x, heading_arrow.y, heading_arrow.x, heading_arrow.y + 6, 223);

    // Différence angulaire normalisée [-180, 180]
    float way_diff = fmodf(this->way_az - current_heading + 540.0f, 360.0f) - 180.0f;
    float way_x = center_x + way_diff / 10.0f * heading_band->step;
    int iway_x = (int)way_x;

    // Dessiner l'indicateur seulement s'il est dans la zone visible
    if (iway_x <= heading_top_left.x) {
        iway_x = heading_top_left.x;
    } else if (iway_x >= bottom_right.x) {
        iway_x = bottom_right.x;
    }
    Point2D way_arrow = {iway_x+(heading_band->SHP2->GetWidth() / 2), heading_top_left.y - heading_band->SHP2->GetHeight()};
    heading_band->SHP2->SetPosition(&way_arrow);
    fb->drawShape(heading_band->SHP2);
    //fb->rect_slow(heading_top_left.x, heading_top_left.y, bottom_right.x, bottom_right.y, 223);
}
Point2D SCCockpit::ladderPoint(Vector2D center, float x, float y, float roll_rad) {
    Vector2D rotated = Vector2D(x, y).rotateAroundPoint(center, roll_rad);
    Point2D pixel;
    pixel.x = (int)lroundf(rotated.x);
    pixel.y = (int)lroundf(rotated.y);
    return pixel;
}

void SCCockpit::RenderPitchLadder(Vector2D center, Point2D clip_center, Point2D clip_size, float focal, FrameBuffer *fb, SLADD *ladd, RSFont *ft) {
    if (!fb)   fb = VGA.getFrameBuffer();
    if (!ladd) return;

    const int bx1 = clip_center.x - clip_size.x / 2;
    const int bx2 = clip_center.x + clip_size.x / 2;
    const int by1 = clip_center.y - clip_size.y / 2;
    const int by2 = clip_center.y + clip_size.y / 2;

    const float rollRad   = this->roll * (float)M_PI / 180.0f;
    const float halfGap   = (float)(ladd->ladd_space_in_line / 2);
    const float halfWidth = (float)ladd->ladd_half_width;
    const int   color     = 223;

    std::string txt;

    for (int angle = 90; angle >= -90; angle -= 5) {
        const float offset = this->pitch - (float)angle;
        if (fabsf(offset) > 45.0f) {
            continue;
        }
        const float lineY = center.y + focal * tanf(degreeToRad(offset));

        if (angle == 0) {
            // Horizon line: solid, slightly wider than the other bars
            Point2D hStart = this->ladderPoint(center, center.x - halfWidth - 5.0f, lineY, rollRad);
            Point2D hEnd = this->ladderPoint(center, center.x + halfWidth + 5.0f, lineY, rollRad);
            fb->lineWithBox(hStart.x, hStart.y, hEnd.x, hEnd.y, color, bx1, bx2, by1, by2);
            continue;
        }

        const float tickY = lineY + (float)((angle > 0) ? ladd->ladd_tick_height : -ladd->ladd_tick_height);
        Point2D lStart = this->ladderPoint(center, center.x - halfWidth - halfGap, lineY, rollRad);
        Point2D lEnd = this->ladderPoint(center, center.x - halfGap, lineY, rollRad);
        Point2D rStart = this->ladderPoint(center, center.x + halfGap, lineY, rollRad);
        Point2D rEnd = this->ladderPoint(center, center.x + halfWidth + halfGap, lineY, rollRad);
        Point2D ltTick = this->ladderPoint(center, center.x - halfWidth - halfGap, tickY, rollRad);
        Point2D rtTick = this->ladderPoint(center, center.x + halfWidth + halfGap, tickY, rollRad);

        // Below horizon → dashed lines
        const int skip = (angle < 0) ? 2 : 1;
        fb->lineWithBoxWithSkip(lStart.x, lStart.y, lEnd.x, lEnd.y, color, bx1, bx2, by1, by2, skip);
        fb->lineWithBoxWithSkip(rStart.x, rStart.y, rEnd.x, rEnd.y, color, bx1, bx2, by1, by2, skip);

        // Tick marks at outer ends
        if (ladd->ladd_tick_height != 0) {
            fb->lineWithBox(lStart.x, lStart.y, ltTick.x, ltTick.y, color, bx1, bx2, by1, by2);
            fb->lineWithBox(rEnd.x,   rEnd.y,   rtTick.x, rtTick.y, color, bx1, bx2, by1, by2);
        }

        
        txt = std::to_string(std::abs(angle));
        int txtLen = (int)txt.length();
        int spacer = ladd->ladd_text_spacer;
        float dirX = cosf(rollRad);
        float dirY = sinf(rollRad);

        int char_w = ft->GetShapeForChar('0')->GetWidth();
        int char_h = ft->GetShapeForChar('0')->GetHeight();
        int txt_w  = char_w * txtLen;

        // Label gauche : direction sortante = -dir
        if (lStart.x > bx1 && lStart.x < bx2 && lStart.y > by1 && lStart.y < by2) {
            float outX = -dirX, outY = -dirY;
            Point2D p = {
                (int)lroundf(lStart.x + outX * (spacer + txt_w * 0.5f) - txt_w * 0.5f),
                (int)lroundf(lStart.y + outY * (spacer + char_h * 0.5f) - char_h * 0.5f)
            };
            fb->printText(ft, &p, (char *)txt.c_str(), 0, 0, (uint32_t)txt.length(), 1, 2);
        }
        // Label droit : direction sortante = +dir
        if (rEnd.x > bx1 && rEnd.x < bx2 && rEnd.y > by1 && rEnd.y < by2) {
            float outX = dirX, outY = dirY;
            Point2D p = {
                (int)lroundf(rEnd.x + outX * (spacer + txt_w * 0.5f) - txt_w * 0.5f),
                (int)lroundf(rEnd.y + outY * (spacer + char_h * 0.5f) - char_h * 0.5f)
            };
            fb->printText(ft, &p, (char *)txt.c_str(), 0, 0, (uint32_t)txt.length(), 1, 2);
        }
        
    }
}

bool SCCockpit::RenderOverlayAnimation(RSImageSet *overlay_animation) {
    if (overlay_animation == nullptr) {
        return true;
    }
    // une image toutes les 0,2 s (12 images à 60 images/s)
    if (this->overlay_time <= 0.0f) {
        frame++;
        this->overlay_time += 12.0f * TUNED_FRAME_SECONDS;
    }
    if (frame >= overlay_animation->GetNumImages()) {
        return true;
    }
    this->overlay_time -= GameTimer::getInstance().getDeltaTime();
    FrameBuffer *fb = VGA.getFrameBuffer();
    RLEShape *anframe = overlay_animation->GetShape(frame);
    Point2D pos = {0,0};
    anframe->SetPosition(&pos);
    fb->drawShape(anframe);
    return false;
}

bool SCCockpit::RenderEjectionAnimation() {
    bool upscale = VGA.upscale;
    bool wide_screen = VGA.wide_screen;
    bool is_done = false;
    VGA.upscale = false;
    VGA.wide_screen = false;
    VGA.activate();
    VGA.setPalette(&this->palette);
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    RLEShape *eject_bg = this->cockpit->EJEC.GetShape(1);
    Point2D pos = {0,0};
    eject_bg->SetPosition(&pos);
    fb->drawShape(eject_bg);
    is_done = this->RenderOverlayAnimation(this->eject_animation_frames);
    VGA.vSync();
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
    
    return is_done;
}

bool SCCockpit::RenderCrashAnimationP1() {
    bool upscale = VGA.upscale;
    bool wide_screen = VGA.wide_screen;
    bool is_done = false;
    VGA.upscale = false;
    VGA.wide_screen = false;
    VGA.activate();
    VGA.setPalette(&this->palette);
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    RLEShape *eject_bg = this->cockpit->EJEC.GetShape(2);
    Point2D pos = {0,0};
    eject_bg->SetPosition(&pos);
    fb->drawShape(eject_bg);
    is_done = this->RenderOverlayAnimation(this->crashed_animation_frames_p1);
    VGA.vSync();
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
    
    return is_done;
}

bool SCCockpit::RenderCrashAnimationP2() {
    bool upscale = VGA.upscale;
    bool wide_screen = VGA.wide_screen;
    bool is_done = false;
    VGA.upscale = false;
    VGA.wide_screen = false;
    VGA.activate();
    VGA.setPalette(&this->palette);
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    RLEShape *eject_bg = this->cockpit->ARTP.GetShape(0);
    Point2D pos = {0,0};
    eject_bg->SetPosition(&pos);
    fb->drawShape(eject_bg);
    this->showCockpitSides(CockpitFace::CP_FRONT, fb, 0, 0);
    is_done = this->RenderOverlayAnimation(this->crashed_animation_frames_p2);
    VGA.vSync();
    VGA.setSideImages(nullptr, nullptr);
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
    
    return is_done;
}

// Cockpit_LoadBettyPack : entrée de BETTY.PAK jouée par le lecteur des voix, seulement en vue cockpit.
void SCCockpit::sayBetty(size_t entry, const char *reason) {
    RSSound &sound = this->current_mission->sound;
    if (!this->current_mission->cockpit_view) {
        printf("COCKPIT: Betty %zu (%s) muette hors de la vue cockpit\n", entry, reason);
        return;
    }
    if (!this->current_mission->speech_on) {
        return;
    }
    if (entry >= sound.betty.size()) {
        printf("COCKPIT: Betty %zu (%s), pas de son\n", entry, reason);
        return;
    }
    printf("COCKPIT: Betty %zu (%s)\n", entry, reason);
    Mixer.playSoundVoc(sound.betty[entry]->data, sound.betty[entry]->size);
}

// Physics_AllocGroundConstraintVector : facteur de charge nécessaire pour sortir du piqué avant le sol,
// n = v² · sin θ · tan(θ / 2) / (g · h) + cos θ (θ = piqué de la vitesse, h = hauteur au-dessus du sol) ; 0 en montée,
// 2000 sous le sol.
float SCCockpit::pullUpLoadFactor() {
    Vector3D velocity = this->player_plane->worldVelocity();
    if (velocity.y >= 0.0f) {
        return 0.0f;
    }
    float speed = velocity.Length();
    float height = this->player_plane->y - this->current_mission->area->getY(this->player_plane->x, this->player_plane->z);
    if (height <= 0.0f) {
        return 2000.0f;
    }
    float dive = asinf((std::min)(1.0f, -velocity.y / speed));
    float factor = sinf(dive) * tanf(dive / 2.0f);
    if (factor <= 0.0f) {
        return 0.0f;
    }
    return speed * speed * factor / (9.8f * (std::max)(1.0f, height)) + cosf(dive);
}

// L'acteur de la cible du cockpit.
SCMissionActors *SCCockpit::targetActor() {
    if (this->target == nullptr) {
        return nullptr;
    }
    for (auto actor : this->current_mission->actors) {
        if (actor->object == this->target) {
            return actor;
        }
    }
    return nullptr;
}

// Cockpit_WarningsAndSeekerTone_15FD3 (SOUND_EFFECTS.md § 2.3) : la première alarme vraie parle, une fois tant qu'elle dure ;
// puis la tonalité du missile IR choisi : accrochage (effet 7) ou recherche (effet 6).
void SCCockpit::refreshOptions() {
    Config &config = Config::getInstance();
    this->show_ladder = config.getBool("Cockpit", "ladder", true);
    this->show_tapes = config.getBool("Cockpit", "tapes", true);
    this->g_effects = config.getBool("Cockpit", "g_effects", true);
    this->sun_glare = config.getBool("Cockpit", "sun_glare", true);
    this->radar_360 = config.getBool("Cockpit", "radar_360", true);
    this->smart_radar = this->radar_360 || config.getBool("Cockpit", "smart_radar", true);
    this->smart_raws = config.getBool("Cockpit", "smart_raws", true);
    printf("COCKPIT: radar 360 %d, radar detaille %d, RAWS complet %d\n", this->radar_360, this->smart_radar, this->smart_raws);
    printf("COCKPIT: echelle %d, bandes %d, effets de G %d, soleil %d\n", this->show_ladder, this->show_tapes, this->g_effects, this->sun_glare);
}

void SCCockpit::showBlackPhase() {
    const RSCockpit::FadeSettings &fade = this->cockpit->fade_settings;
    if (this->g_reserve >= fade.grey_end) {
        this->screen_effect.saturation = 1.0f - (fade.reserve - this->g_reserve) / (fade.reserve - fade.grey_end);
        return;
    }
    this->screen_effect.saturation = 0.0f;
    this->screen_effect.fade = 1.0f - this->g_reserve / fade.grey_end;
    this->screen_effect.color = {0.0f, 0.0f, 0.0f};
}

void SCCockpit::showRedPhase() {
    const RSCockpit::FadeSettings &fade = this->cockpit->fade_settings;
    this->screen_effect.fade = (fade.reserve - this->g_reserve) / fade.reserve;
    this->screen_effect.color = fade.negative_color;
}

void SCCockpit::recoverReserve(float seconds) {
    const RSCockpit::FadeSettings &fade = this->cockpit->fade_settings;
    this->g_reserve = (std::min)(fade.reserve, this->g_reserve + fade.recovery_rate * seconds);
}

void SCCockpit::updateGEffect(float seconds) {
    const RSCockpit::FadeSettings &fade = this->cockpit->fade_settings;
    bool was_black = this->black_phase;
    bool was_red = this->red_phase;
    if (!this->black_phase && !this->red_phase) {
        this->g_reserve = fade.reserve;
    }
    if (this->g_load > fade.positive_g && !this->red_phase) {
        this->g_reserve = (std::max)(0.0f, this->g_reserve - fade.positive_rate * (this->g_load - fade.positive_g) * seconds);
        this->black_phase = true;
    } else if (this->g_load < fade.negative_g && !this->black_phase) {
        this->g_reserve = (std::max)(0.0f, this->g_reserve - fade.negative_rate * (this->g_load - fade.negative_g) * seconds);
        this->red_phase = true;
    } else if (this->black_phase || this->red_phase) {
        this->recoverReserve(seconds);
        if (this->g_reserve >= fade.reserve) {
            this->black_phase = false;
            this->red_phase = false;
        }
    }
    if (this->black_phase) {
        this->showBlackPhase();
    }
    if (this->red_phase) {
        this->showRedPhase();
    }
    if (was_black != this->black_phase) {
        printf("COCKPIT: voile noir %s a %.1f g\n", this->black_phase ? "commence" : "termine", this->g_load);
    }
    if (was_red != this->red_phase) {
        printf("COCKPIT: voile rouge %s a %.1f g\n", this->red_phase ? "commence" : "termine", this->g_load);
    }
}

void SCCockpit::updateSunGlare(Vector3D look) {
    const RSCockpit::FadeSettings &fade = this->cockpit->fade_settings;
    Vector3D sun = this->current_mission->world->sun_position;
    sun.Normalize();
    look.Normalize();
    float cosine = look.x * sun.x + look.y * sun.y + look.z * sun.z;
    float angle = radToDegree(acosf((std::max)(-1.0f, (std::min)(1.0f, cosine))));
    bool visible = angle <= fade.glare_angle;
    if (visible) {
        this->screen_effect.fade = fade.glare_level * (1.0f - angle / fade.glare_angle);
        this->screen_effect.color = fade.glare_color;
    }
    if (visible != this->glare_visible) {
        printf("COCKPIT: eblouissement %s, soleil a %.1f degres\n", visible ? "commence" : "termine", angle);
    }
    this->glare_visible = visible;
}

void SCCockpit::updateScreenEffect(Vector3D look, bool cockpit_view, float seconds) {
    this->screen_effect = ScreenEffect();
    if (this->cockpit == nullptr) {
        return;
    }
    if (!this->cockpit->has_fade || !cockpit_view) {
        this->glare_visible = false;
        return;
    }
    if (!this->g_effects) {
        this->black_phase = false;
        this->red_phase = false;
    } else if (!this->glare_visible) {
        this->updateGEffect(seconds);
    }
    if (this->sun_glare && this->current_mission->world->has_sun && !this->black_phase && !this->red_phase) {
        this->updateSunGlare(look);
    } else {
        this->glare_visible = false;
    }
}

void SCCockpit::updateWarnings() {
    if (this->warnings_mission != this->current_mission) {
        this->warnings_mission = this->current_mission;
        this->warnings_frames = 0;
        this->betty_missile = false;
        this->betty_pull_up = false;
        this->betty_stall = false;
        this->betty_fuel = false;
        this->seeker_tone = -1;
    }
    this->warnings_frames++;
    RSEntity *entity = this->player_plane->object->entity;
    float load_factor = this->pullUpLoadFactor();
    this->hud_pull_up = load_factor > 4.0f && this->warnings_frames > 2;
    this->hud_stall = this->player_plane->wing_stall != 0;
    bool low_fuel = entity->jdyn != nullptr && (float)this->player_plane->GetFuel() < (float)entity->jdyn->fuel_capacity / 8.0f;
    this->hud_fuel = low_fuel && !this->hud_stall;
    SCMissionActors *player = this->current_mission->player;
    bool missile_on_player = false;
    for (auto actor : this->current_mission->actors) {
        if (actor->plane != nullptr) {
            for (auto weapon : actor->plane->weaps_object) {
                if (weapon->alive && weapon->target == player && weapon->obj->entity_type == EntityType::missiles) {
                    missile_on_player = true;
                }
            }
        }
        for (auto weapon : actor->weapons_shooted) {
            if (weapon->alive && weapon->target == player && weapon->obj->entity_type == EntityType::missiles) {
                missile_on_player = true;
            }
        }
    }
    if (missile_on_player) {
        if (!this->betty_missile) {
            this->betty_missile = true;
            this->sayBetty(1, "missile sur le joueur");
        }
    } else {
        this->betty_missile = false;
        if (this->hud_pull_up) {
            if (!this->betty_pull_up) {
                this->betty_pull_up = true;
                printf("COCKPIT: sortie de piqué à %.1f g\n", load_factor);
                this->sayBetty(2, "sortie de pique");
            }
        } else {
            this->betty_pull_up = false;
            if (this->hud_stall) {
                if (!this->betty_stall) {
                    this->betty_stall = true;
                    this->sayBetty(0, "decrochage");
                }
            } else {
                this->betty_stall = false;
                if (low_fuel) {
                    if (!this->betty_fuel) {
                        this->betty_fuel = true;
                        printf("COCKPIT: carburant %d sur %u\n", this->player_plane->GetFuel(), entity->jdyn->fuel_capacity);
                        this->sayBetty(0, "carburant bas");
                    }
                } else {
                    this->betty_fuel = false;
                }
            }
        }
    }
    int tone = -1;
    SCWeaponLoadoutHardPoint *station = nullptr;
    if (!this->player_plane->weaps_load.empty()) {
        station = this->player_plane->weaps_load[this->player_plane->selected_weapon];
    }
    // munitions de l'arme choisie sur tous les points d'emport (champ +143 du système d'armes), pas du seul point choisi
    int ammo = 0;
    if (station != nullptr) {
        for (auto hardpoint : this->player_plane->weaps_load) {
            if (hardpoint != nullptr && station->objct->wdat != nullptr && hardpoint->objct->wdat != nullptr && hardpoint->objct->wdat->weapon_id == station->objct->wdat->weapon_id) {
                ammo += hardpoint->nb_weap;
            }
        }
    }
    if (station != nullptr && station->objct->wdat != nullptr && station->objct->wdat->weapon_category == 1 && ammo > 0) {
        SCMissionActors *actor = this->targetActor();
        bool locked = actor != nullptr && this->player_plane->seekerLocks(station->objct, actor);
        tone = locked ? SoundEffectIds::SEEKER_LOCK : SoundEffectIds::SEEKER_SEARCH;
    }
    if (tone != this->seeker_tone) {
        printf("COCKPIT: tonalite du missile %d -> %d (munitions %d)\n", this->seeker_tone, tone, ammo);
        if (this->seeker_tone != -1) {
            this->current_mission->stopEffect((SoundEffectIds)this->seeker_tone, this);
        }
        this->seeker_tone = tone;
    }
    if (tone != -1) {
        Camera *camera = SCRenderer::getInstance().getCamera();
        Point3D position = camera->getPosition();
        this->current_mission->playOrUpdateEffect((SoundEffectIds)tone, this, {position.x, position.y, position.z});
    }
}

// oeil du pilote dans le monde (Cockpit_ApplyViewRecord_84EC0 puis loc_1519E) : avion + oeil de la fiche de vue (CKPT/INFO)
// tourne comme l'avion ; l'oeil est le meme dans toutes les fiches
Vector3D SCCockpit::eyePosition() {
    Vector3D position = {this->player_plane->x, this->player_plane->y, this->player_plane->z};
    if (this->cockpit == nullptr || this->cockpit->views.empty()) {
        return position;
    }
    // axes de l'avion dans le monde, lignes de ptw (meme source que SCPlane::forward = -ligne 2)
    Matrix &ptw = this->player_plane->ptw;
    Vector3D right = {ptw.v[0][0], ptw.v[0][1], ptw.v[0][2]};
    Vector3D up = {ptw.v[1][0], ptw.v[1][1], ptw.v[1][2]};
    Vector3D back = {ptw.v[2][0], ptw.v[2][1], ptw.v[2][2]};
    Vector3D eye = this->cockpit->views[0].eye;
    position = position + right * eye.x + up * eye.y + back * eye.z;
    return position;
}

// projection a l'ecran sans refuser un point hors de l'ecran ; seul un point derriere l'oeil est refuse
bool SCCockpit::projectToScreenUnclamped(Vector3D coord, int &Xout, int &Yout) {
    if (!this->is_3d_cockpit) {
        return this->project_to_screen(coord, Xout, Yout);
    }
    Matrix planeFromWorld = this->player_plane->ptw.invertRigidBodyMatrixLocal();
    Vector3D local = coord.transformPoint(planeFromWorld);
    if (-local.z <= 0.001f) {
        return false;
    }
    projectRealToHUD(coord, planeFromWorld, {0, 0, 0}, this->hud_framebuffer, Xout, Yout);
    return true;
}
