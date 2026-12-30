#include "precomp.h"
#include <memory>
#include <stdexcept>
#include <string>
#include <algorithm>
#include "SCScene.h"
#include "../engine/gametimer.h"

#pragma warning(disable : 4996)
template <typename... Args> std::string string_format(const std::string &format, Args... args) {
    int size_s = std::snprintf(nullptr, 0, format.c_str(), args...) + 1; // Extra space for '\0'
    if (size_s <= 0) {
        throw std::runtime_error("Error during formatting.");
    }
    auto size = static_cast<size_t>(size_s);
    std::unique_ptr<char[]> buf(new char[size]);
    std::snprintf(buf.get(), size, format.c_str(), args...);
    return std::string(buf.get(), buf.get() + size - 1); // We don't want the '\0' inside
}

SCScene::SCScene(PakArchive *optShps, PakArchive *optPals) {
    this->optShps = optShps;
    this->optPals = optPals;
}

SCScene::~SCScene() {
    for (auto layer : this->layers) {
        SCScene::releaseImages(layer->img);
        delete layer;
    }
    this->layers.clear();
    SCScene::releaseImages(this->chk);
    this->chk = nullptr;
    this->clearZones();
    this->releaseRetiredZones();
}

void SCScene::releaseImages(RSImageSet *images) {
    if (images == nullptr) {
        return;
    }
    images->releaseShapes();
    delete images;
}

void SCScene::deleteZone(SCZone *zone) {
    if (zone->quad != nullptr) {
        for (auto point : *zone->quad) {
            delete point;
        }
        delete zone->quad;
    }
    if (zone->sprite != nullptr) {
        SCScene::releaseImages(zone->sprite->img);
        delete zone->sprite->rect;
        delete zone->sprite;
    } else {
        delete zone->label;
    }
    delete zone;
}

void SCScene::retireZones(std::vector<SCZone *> &list) {
    this->retired_zones.insert(this->retired_zones.end(), list.begin(), list.end());
    list.clear();
}

void SCScene::releaseRetiredZones() {
    for (auto zone : this->retired_zones) {
        SCScene::deleteZone(zone);
    }
    this->retired_zones.clear();
}

void SCScene::clearZones() {
    this->retireZones(this->zones);
}

std::vector<SCZone *> * SCScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->gameflow_scene = gf;
    this->sceneOpts      = sc_opts;

    this->clearZones();

    GameState.aircraftHooks.clear();
    for (auto bg : sceneOpts->background->images) {
        background *tmpbg = new background();
        tmpbg->img        = this->getShape(bg->ID);
        this->layers.push_back(tmpbg);
    }
    uint8_t paltID    = sceneOpts->background->palette->ID;
    uint8_t forPalTID = sceneOpts->foreground->palette->ID;

    this->rawPalette = this->optPals->GetEntry(paltID)->data;
    this->forPalette = this->optPals->GetEntry(forPalTID)->data;

    uint8_t optionScenID = gameflow_scene->info.ID;
    chk = nullptr;
    this->scene_id = optionScenID;
    frame_counter = 1000;
    frame_animation = 0;
    if (optionScenID == 107) {
        AssetManager &ast = AssetManager::getInstance();
        TreEntry *entry = ast.GetEntryByName("..\\..\\DATA\\MIDGAMES\\CHICK.SHP");
        if (entry != nullptr) {
            PakEntry *subPAK;
            subPAK = new PakEntry();
            subPAK->data = entry->data;
            subPAK->size = entry->size;
            chk = new RSImageSet();
            chk->InitFromPakEntry(subPAK);
            delete subPAK;
        }
    }
    for (auto sprite : this->gameflow_scene->sprt) {
        uint8_t sprtId = sprite->info.ID;
        // le clck dans sprite semble indiquer qu'il faut jouer l'animation après avoir cliquer et donc executer le
        // efect à la fin de l'animation.
        uint8_t zone_id = 0;
        if (this->sceneOpts->foreground->sprites.count(sprtId) > 0) {
            uint8_t optsprtId     = this->sceneOpts->foreground->sprites[sprtId]->sprite.SHP_ID;
            animatedSprites *sprt = new animatedSprites();
            SCZone *z             = new SCZone();
            if (this->sceneOpts->foreground->sprites[sprtId]->zone != nullptr) {
                sprt->rect     = new sprtRect();
                sprt->rect->x1 = this->sceneOpts->foreground->sprites[sprtId]->zone->X1;
                sprt->rect->y1 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y1;
                sprt->rect->x2 = this->sceneOpts->foreground->sprites[sprtId]->zone->X2;
                sprt->rect->y2 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y2;

                z->id          = sprtId;
                z->position.x  = sprt->rect->x1;
                z->position.y  = sprt->rect->y1;
                z->dimension.x = sprt->rect->x2 - sprt->rect->x1;
                z->dimension.y = sprt->rect->y2 - sprt->rect->y1;
                z->label       = this->sceneOpts->foreground->sprites[sprtId]->label;
                z->onclick     = onclick;
                z->quad        = nullptr;
            }
            if (sceneOpts->foreground->sprites[sprtId]->quad != nullptr) {
                sprt->quad = new std::vector<Point2D *>();

                Point2D *p;

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa1;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya1;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa2;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya2;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb1;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb1;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb2;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb2;
                sprt->quad->push_back(p);

                z->id      = sprtId;
                z->quad    = sprt->quad;
                z->label   = sceneOpts->foreground->sprites[sprtId]->label;
                z->onclick = onclick;
            }

            sprt->id           = sprite->info.ID;
            
            
            sprt->shapid       = optsprtId;
            sprt->unkown       = sprite->info.UNKOWN;
            sprt->efect        = sprite->efct;
            sprt->img          = this->getShape(optsprtId);
            sprt->img->removeFirstEmptyShape();
            sprt->frameCounter = 0;
            if (this->sceneOpts->foreground->sprites[sprtId]->CLCK == 1) {
                sprt->cliked       = true;
                sprt->frameCounter = 1;
            }
            if (this->sceneOpts->foreground->sprites[sprtId]->SEQU != nullptr) {
                sprt->frames       = this->sceneOpts->foreground->sprites[sprtId]->SEQU;
                sprt->frameCounter = 0;
            }
            sprt->requ = sprite->requ;
            z->sprite  = sprt;
            z->id      = zone_id;
            zone_id++;
            this->zones.push_back(z);
        } else {
            printf("%d, ID Sprite not found !!\n", sprtId);
        }
    }
    for (auto zn : this->zones) {
        zn->isActive(&GameState.requierd_flags);
    }
    return (&this->zones);
}

void SCScene::Render() {
    this->releaseRetiredZones();
    int fpsupdate = 0;
    fpsupdate     = (SDL_GetTicks() / 10) - this->fps > 12;
    if (fpsupdate) {
        this->fps = (SDL_GetTicks() / 10);
    }

    if (this->sceneOpts != nullptr && this->sceneOpts->tune != nullptr && this->music) {
        Mixer.switchBank(1);
        Mixer.playMusic(this->sceneOpts->tune->ID, 1);
    }
    if (this->rawPalette != nullptr) {
        ByteStream paletteReader;
        paletteReader.Set((this->rawPalette), 772);
        this->palette.ReadPatch(&paletteReader);
    }

    for (auto layer : this->layers) {
        VGA.getFrameBuffer()->drawShape(layer->img->GetShape(layer->img->sequence[layer->frameCounter]));
        if (layer->img->sequence.size() > 1) {
            layer->frameCounter = (uint8_t)(layer->frameCounter + fpsupdate) % layer->img->sequence.size();
        }
    }
    if (this->forPalette != nullptr) {
        ByteStream paletteReader;
        paletteReader.Set((this->forPalette), 772);
        this->palette.ReadPatch(&paletteReader);
    }
    if (this->chk != nullptr && this->scene_id == 107) {
        frame_counter--;
        if (frame_counter < 0) {
            if (fpsupdate) {
                frame_animation++;
                if (frame_animation > 8) {
                    frame_animation = 8;
                }
            }
            VGA.getFrameBuffer()->drawShape(this->chk->GetShape(frame_animation));
        }
    }
    VGA.setPalette(&this->palette);
    if (this->zones.size() > 0) {
        for (auto zn : std::vector<SCZone *>(this->zones)) {
            if (zn->active) {
                zn->draw();
            }
        }
    }
}

/**
 * Retrieves an RSImageSet object for the specified shape ID.
 *
 * @param shpid The ID of the shape to retrieve.
 *
 * @return A pointer to the RSImageSet object containing the shape data.
 *
 * @throws None.
 */
RSImageSet *SCScene::getShape(uint8_t shpid) {
    PakEntry *shapeEntry = this->optShps->GetEntry(shpid);
    PakArchive subPAK;

    subPAK.InitFromRAM("", shapeEntry->data, shapeEntry->size);
    RSImageSet *img = new RSImageSet();
    if (!subPAK.IsReady()) {
        img->InitFromPakEntry(this->optShps->GetEntry(shpid));
    } else {
        img->InitFromSubPakEntry(&subPAK);
    }
    subPAK.release();
    return (img);
}

SCZone *SCScene::createZone(SPRT *sprts, uint8_t sprtId) {

    uint8_t optsprtId     = this->sceneOpts->foreground->sprites[sprtId]->sprite.SHP_ID;
    animatedSprites *sprt = new animatedSprites();
    SCZone *z             = new SCZone();
    if (this->sceneOpts->foreground->sprites[sprtId]->zone != nullptr) {
        sprt->rect     = new sprtRect();
        sprt->rect->x1 = this->sceneOpts->foreground->sprites[sprtId]->zone->X1;
        sprt->rect->y1 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y1;
        sprt->rect->x2 = this->sceneOpts->foreground->sprites[sprtId]->zone->X2;
        sprt->rect->y2 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y2;

        z->id          = sprtId;
        z->position.x  = sprt->rect->x1;
        z->position.y  = sprt->rect->y1;
        z->dimension.x = sprt->rect->x2 - sprt->rect->x1;
        z->dimension.y = sprt->rect->y2 - sprt->rect->y1;
        z->label       = this->sceneOpts->foreground->sprites[sprtId]->label;
        z->quad        = nullptr;
    }
    if (sceneOpts->foreground->sprites[sprtId]->quad != nullptr) {
        sprt->quad = new std::vector<Point2D *>();

        Point2D *p;

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa1;
        p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya1;
        sprt->quad->push_back(p);

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa2;
        p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya2;
        sprt->quad->push_back(p);

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb1;
        p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb1;
        sprt->quad->push_back(p);

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb2;
        p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb2;
        sprt->quad->push_back(p);

        z->id    = sprtId;
        z->quad  = sprt->quad;
        z->label = sceneOpts->foreground->sprites[sprtId]->label;
    }

    sprt->id           = sprtId;
    sprt->shapid       = optsprtId;
    sprt->img          = this->getShape(optsprtId);
    sprt->frameCounter = 0;
    if (this->sceneOpts->foreground->sprites[sprtId]->CLCK == 1) {
        sprt->cliked       = true;
        sprt->frameCounter = 1;
    }
    if (this->sceneOpts->foreground->sprites[sprtId]->SEQU != nullptr) {
        sprt->frames       = this->sceneOpts->foreground->sprites[sprtId]->SEQU;
        sprt->frameCounter = 0;
    }
    z->sprite = sprt;
    return (z);
}

WeaponLoadoutScene::~WeaponLoadoutScene() {
    this->retireZones(this->extra_zones);
}

SCZone *WeaponLoadoutScene::addExtraZone(uint8_t id) {
    SCZone *z{nullptr};
    animatedSprites *sprt{nullptr};
    EXTR_SHAP *extr{nullptr};
    extr      = this->sceneOpts->extr[id];
    sprt      = new animatedSprites();
    z         = new SCZone();
    sprt->img = this->getShape(extr->SHAPE_ID);
    sprt->id  = extr->EXTR_ID;
    z->sprite = sprt;
    return (z);
}

SCZone *WeaponLoadoutScene::addNoGfXZone(uint8_t id, std::string label, uint8_t weapon_type_shp_id) {
    SCZone *z{nullptr};
    animatedSprites *sprt{nullptr};
    sprt = new animatedSprites();
    z    = new SCZone();

    if (this->sceneOpts->foreground->sprites[id]->zone != nullptr) {
        sprt->rect     = new sprtRect();
        sprt->rect->x1 = this->sceneOpts->foreground->sprites[id]->zone->X1;
        sprt->rect->y1 = this->sceneOpts->foreground->sprites[id]->zone->Y1;
        sprt->rect->x2 = this->sceneOpts->foreground->sprites[id]->zone->X2;
        sprt->rect->y2 = this->sceneOpts->foreground->sprites[id]->zone->Y2;

        z->position.x  = sprt->rect->x1;
        z->position.y  = sprt->rect->y1;
        z->dimension.x = sprt->rect->x2 - sprt->rect->x1;
        z->dimension.y = sprt->rect->y2 - sprt->rect->y1;
        z->quad        = nullptr;
    }
    if (sceneOpts->foreground->sprites[id]->quad != nullptr) {
        sprt->quad = new std::vector<Point2D *>();

        Point2D *p;

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[id]->quad->xa1;
        p->y = sceneOpts->foreground->sprites[id]->quad->ya1;
        sprt->quad->push_back(p);

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[id]->quad->xa2;
        p->y = sceneOpts->foreground->sprites[id]->quad->ya2;
        sprt->quad->push_back(p);

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[id]->quad->xb1;
        p->y = sceneOpts->foreground->sprites[id]->quad->yb1;
        sprt->quad->push_back(p);

        p    = new Point2D();
        p->x = sceneOpts->foreground->sprites[id]->quad->xb2;
        p->y = sceneOpts->foreground->sprites[id]->quad->yb2;
        sprt->quad->push_back(p);
        z->quad = sprt->quad;
    }
    sprt->id   = id;
    z->id      = weapon_type_shp_id;
    z->sprite  = nullptr;
    z->label   = new std::string(label);
    z->onclick = std::bind(&WeaponLoadoutScene::removeWeapon, this, std::placeholders::_1, std::placeholders::_2);
    delete sprt->rect;
    delete sprt;
    return (z);
}

void WeaponLoadoutScene::addWeapon(std::vector<EFCT *> *script, uint8_t id) {
    // Gameflow_WeaponLoadout_51AB3 : une paire n'est ajoutée que si le stock restant (stock - armes posées) dépasse 1.
    int stock = 0;
    for (auto &weapon : weapon_inv_to_loadout) {
        if (weapon.second == id) {
            stock = GameState.weapon_inventory[weapon.first];
            break;
        }
    }
    int loaded = GameState.weapon_load_out[id];
    if (stock - loaded <= 1) {
        printf("LOADOUT: ajout de l'arme %d refuse, stock %d, deja posees %d\n", id, stock, loaded);
        return;
    }
    // Réinitialiser les zones supplémentaires
    this->retireZones(this->extra_zones);
    this->placeWeapon(id);
    this->updateWeaponDisplay();
}

// Points d'emport du F-16 (écran 15 d'OPTIONS.IFF).
void WeaponLoadoutScene::placeWeapon(uint8_t id) {
    switch (id) {
    case AIM9J:
        if (GameState.weapon_load_out[1] == 0) {
            GameState.weapon_load_out[1] = AIM9J;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[2] == 0) {
            GameState.weapon_load_out[2] = AIM9J;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] = AIM9J;
            GameState.weapon_load_out[id] += 2;
        }
        break;
    case AIM9M:
        if (GameState.weapon_load_out[1] == 0) {
            GameState.weapon_load_out[1] = AIM9M;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[2] == 0) {
            GameState.weapon_load_out[2] = AIM9M;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] = AIM9M;
            GameState.weapon_load_out[id] += 2;
        }
        break;
    case AIM120:
        if (GameState.weapon_load_out[2] == 0) {
            GameState.weapon_load_out[2] = AIM120;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] = AIM120;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == AIM120) {
            if (GameState.weapon_load_out[2] == AIM120 && GameState.weapon_load_out[id] < 6) {
                GameState.weapon_load_out[id] += 2;
            } else if (GameState.weapon_load_out[id] < 4) {
                GameState.weapon_load_out[id] += 2;
            }
        }
        break;
    case AGM65D:
    case DURANDAL:
        if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == id && GameState.weapon_load_out[id] < 6) {
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] != id && GameState.weapon_load_out[4] == 0 &&
                   GameState.weapon_load_out[id] < 6) {
            GameState.weapon_load_out[4] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] != id && GameState.weapon_load_out[4] == id &&
                   GameState.weapon_load_out[id] < 6) {
            GameState.weapon_load_out[4] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == id && GameState.weapon_load_out[4] == 0) {
            GameState.weapon_load_out[4] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == id && GameState.weapon_load_out[4] == id &&
                   GameState.weapon_load_out[id] < 12) {
            GameState.weapon_load_out[id] += 2;
        }
        break;
    case MK20:
    case MK82:
        // Gameflow_ApplyDefaultLoadout_51830 : MK-20 et MK-82, 6 par côté sur les points 2 et 3.
        if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == id && GameState.weapon_load_out[id] < 12) {
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == id && GameState.weapon_load_out[id] == 12 &&
                   GameState.weapon_load_out[4] == 0) {
            GameState.weapon_load_out[4] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == id && GameState.weapon_load_out[4] == id &&
                   GameState.weapon_load_out[id] < 24) {
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] != id && GameState.weapon_load_out[4] == 0 &&
                   GameState.weapon_load_out[id] < 12) {
            GameState.weapon_load_out[4] = id;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] != id && GameState.weapon_load_out[4] == id &&
                   GameState.weapon_load_out[id] < 12) {
            GameState.weapon_load_out[id] += 2;
        }
        break;
    case GBU15:
        if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] += GBU15;
            GameState.weapon_load_out[id] = 2;
        } else if (GameState.weapon_load_out[3] == GBU15 && GameState.weapon_load_out[4] == 0) {
            GameState.weapon_load_out[4] = GBU15;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] != GBU15 && GameState.weapon_load_out[4] == 0) {
            GameState.weapon_load_out[4] = GBU15;
            GameState.weapon_load_out[id] = 2;
        }
        break;
    case LAU3:
        // Gameflow_ApplyDefaultLoadout_51830 : LAU-3, 2 par côté sur les points 2 et 3.
        if (GameState.weapon_load_out[3] == 0) {
            GameState.weapon_load_out[3] = LAU3;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == LAU3 && GameState.weapon_load_out[id] < 4) {
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == LAU3 && GameState.weapon_load_out[id] == 4 &&
                   GameState.weapon_load_out[4] == 0) {
            GameState.weapon_load_out[4] = LAU3;
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] == LAU3 && GameState.weapon_load_out[4] == LAU3 &&
                   GameState.weapon_load_out[id] < 8) {
            GameState.weapon_load_out[id] += 2;
        } else if (GameState.weapon_load_out[3] != LAU3 && GameState.weapon_load_out[4] == 0) {
            GameState.weapon_load_out[4] = LAU3;
            GameState.weapon_load_out[id] = 2;
        } else if (GameState.weapon_load_out[3] != LAU3 && GameState.weapon_load_out[4] == LAU3 && GameState.weapon_load_out[id] < 4) {
            GameState.weapon_load_out[id] += 2;
        }
        break;
    default:
        break;
    }
}

void WeaponLoadoutScene::removeWeapon(std::vector<EFCT *> *script, uint8_t id) {
    this->retireZones(this->extra_zones);
    // L'opérateur [] crée l'entrée si elle n'existe pas et retourne 0 par défaut.
    int nbweap                                        = GameState.weapon_load_out[id];
    std::unordered_map<weapon_type_shp_id, uint8_t> max_weapons = {
        { AIM9J, 6 },
        { AIM9M, 6 },
        { AIM120, 6 },
        { AGM65D, 12 },
        { DURANDAL, 12 },
        { MK20, 24 },
        { MK82, 24 },
        { GBU15, 4 },
        { LAU3, 8 }
    };
    GameState.weapon_load_out[id] = (std::max)(0, GameState.weapon_load_out[id] - 2);
    int last_id                   = 0;
    int nb_pylone                 = 0;
    for (int i = 1; i < 5; i++) {
        if (GameState.weapon_load_out[i] == id) {
            last_id = i;
            nb_pylone++;
        }
    }
    if ((GameState.weapon_load_out[id] <= max_weapons[weapon_type_shp_id(id)] / nb_pylone && nb_pylone > 1) ||
        GameState.weapon_load_out[id] == 0) {
        GameState.weapon_load_out[last_id] = 0;
    }
    this->updateWeaponDisplay();
}

void WeaponLoadoutScene::updateWeaponDisplay() {

    // Réinitialiser la liste des zones
    this->clearZones();

    // Lambda pour créer et ajouter une zone fixe
    auto createAndAddZone = [this](uint8_t spriteId, uint8_t zoneId, auto callback) {
        SCZone *z  = createZone(this->sceneOpts->foreground->sprites[spriteId], zoneId);
        z->active  = true;
        z->onclick = callback;
        this->zones.push_back(z);
    };

    // Ajout des zones fixes
    createAndAddZone(this->gameflow_scene->info.ID, this->gameflow_scene->info.ID, std::bind(&WeaponLoadoutScene::exitClicked, this, std::placeholders::_1, std::placeholders::_2));
    createAndAddZone(FLY_SPRITE, FLY_SPRITE, std::bind(&WeaponLoadoutScene::exitClicked, this, std::placeholders::_1, std::placeholders::_2));
    for (auto weap: GameState.weapon_inventory) {
        // Seules les armes qui ont un sprite dans l'écran sont proposées (l'écran du F-22 n'en a que 3).
        if (weap.second != 0 &&
            this->sceneOpts->foreground->sprites.count(weapon_inv_to_loadout[weapon_ids(weap.first)]) > 0) {
            createAndAddZone(
                weapon_inv_to_loadout[weapon_ids(weap.first)],
                weapon_inv_to_loadout[weapon_ids(weap.first)],
                std::bind(&WeaponLoadoutScene::addWeapon,this, std::placeholders::_1, std::placeholders::_2)
            );
        }
    }
    // Lambda pour ajouter les zones de load-out (extra zones et zones "NoGfX")
    auto addWeaponZones =
        [this](uint8_t weaponType, const std::string &wlabel, uint8_t &extraIds, const std::vector<uint8_t> &noGfxIds) {
            this->extra_zones.push_back(this->addExtraZone(extraIds));
            for (auto nid : noGfxIds)
                this->zones.push_back(this->addNoGfXZone(nid, wlabel, weaponType));
        };

    std::string wlabel;
    // Pour chaque arme présente dans le load-out, ajouter les extra zones correspondantes

    for (int i = 1; i < 5; i++) {
        switch (GameState.weapon_load_out[i]) {
        case AIM9J:
            wlabel = string_format("AIM9J(%d)", GameState.weapon_load_out[AIM9J]);
            addWeaponZones(AIM9J, wlabel, weapon_pylones[i - 1][AIM9J][0][0], weapon_pylones[i - 1][AIM9J][1]);
            break;
        case AIM9M:
            wlabel = string_format("AIM9M(%d)", GameState.weapon_load_out[AIM9M]);
            addWeaponZones(AIM9M, wlabel, weapon_pylones[i - 1][AIM9M][0][0], weapon_pylones[i - 1][AIM9M][1]);
            break;
        case AIM120:
            wlabel = string_format("AIM120(%d)", GameState.weapon_load_out[AIM120]);
            if (i == 3) {
                if (GameState.weapon_load_out[AIM120] > 4 && GameState.weapon_load_out[i - 1] == AIM120) {
                    addWeaponZones( AIM120, wlabel, weapon_pylones[i - 1][AIM120][0][1], weapon_pylones[i - 1][AIM120][1]);
                } if (GameState.weapon_load_out[AIM120] == 4 && GameState.weapon_load_out[i - 1] != AIM120) {
                    addWeaponZones( AIM120, wlabel, weapon_pylones[i - 1][AIM120][0][1], weapon_pylones[i - 1][AIM120][1]);
                } else {
                    addWeaponZones(AIM120, wlabel, weapon_pylones[i - 1][AIM120][0][0], weapon_pylones[i - 1][AIM120][1]);
                }
            } else {
                addWeaponZones(AIM120, wlabel, weapon_pylones[i - 1][AIM120][0][0], weapon_pylones[i - 1][AIM120][1]);
            }
            break;
        case DURANDAL: {
            wlabel                   = string_format("DURANDAL(%d)", GameState.weapon_load_out[DURANDAL]);
            int nbweap               = 0;
            weapon_type_shp_id pylid = weapon_type_shp_id(GameState.weapon_load_out[i]);
            if (i == 3) {
                if (GameState.weapon_load_out[pylid] >= 6) {
                    nbweap = 2;
                } else {
                    nbweap = GameState.weapon_load_out[pylid] / 2;
                    nbweap = nbweap - 1;
                }
            } else if (i == 4) {
                nbweap = GameState.weapon_load_out[pylid];
                if (GameState.weapon_load_out[pylid] > 6) {
                    nbweap = GameState.weapon_load_out[pylid] - 6;
                }
                nbweap = nbweap / 2;
                nbweap = nbweap - 1;
            }
            addWeaponZones(pylid, wlabel, weapon_pylones[i - 1][pylid][0][nbweap], weapon_pylones[i - 1][pylid][1]);
        } break;
        case MK20: {
            wlabel                   = string_format("MK20(%d)", GameState.weapon_load_out[MK20]);
            int nbweap               = 0;
            weapon_type_shp_id pylid = weapon_type_shp_id(GameState.weapon_load_out[i]);
            if (i == 3) {
                if (GameState.weapon_load_out[pylid] >= 6) {
                    nbweap = 2;
                } else {
                    nbweap = GameState.weapon_load_out[pylid] / 2;
                    nbweap = nbweap - 1;
                }
            } else if (i == 4) {
                nbweap = GameState.weapon_load_out[pylid];
                if (GameState.weapon_load_out[pylid] > 12) {
                    nbweap = GameState.weapon_load_out[pylid] - 12;
                }
                if (nbweap > 6) {
                    nbweap = 2;
                } else {
                    nbweap = nbweap / 2;
                    nbweap = nbweap - 1;
                }
            }
            addWeaponZones(pylid, wlabel, weapon_pylones[i - 1][pylid][0][nbweap], weapon_pylones[i - 1][pylid][1]);
        } break;
        case AGM65D: {
            wlabel                   = string_format("AGM65D(%d)", GameState.weapon_load_out[AGM65D]);
            int nbweap               = 0;
            weapon_type_shp_id pylid = weapon_type_shp_id(GameState.weapon_load_out[i]);
            if (i == 3) {
                if (GameState.weapon_load_out[pylid] >= 6) {
                    nbweap = 2;
                } else {
                    nbweap = GameState.weapon_load_out[pylid] / 2;
                    nbweap = nbweap - 1;
                }
            } else if (i == 4) {
                nbweap = GameState.weapon_load_out[pylid];
                if (GameState.weapon_load_out[pylid] > 6) {
                    nbweap = GameState.weapon_load_out[pylid] - 6;
                }
                nbweap = nbweap / 2;
                nbweap = nbweap - 1;
            }
            addWeaponZones(pylid, wlabel, weapon_pylones[i - 1][pylid][0][nbweap], weapon_pylones[i - 1][pylid][1]);
        } break;
        case MK82:
            {
                wlabel = string_format("MK82(%d)", GameState.weapon_load_out[MK82]);
                int nbweap               = 0;
                weapon_type_shp_id pylid = weapon_type_shp_id(GameState.weapon_load_out[i]);
                if (i == 3) {
                    if (GameState.weapon_load_out[pylid] >= 6) {
                        nbweap = 2;
                    } else {
                        nbweap = GameState.weapon_load_out[pylid] / 2;
                        nbweap = nbweap - 1;
                    }
                } else if (i == 4) {
                    nbweap = GameState.weapon_load_out[pylid];
                    if (GameState.weapon_load_out[pylid] > 12) {
                        nbweap = GameState.weapon_load_out[pylid] - 12;
                    }
                    if (nbweap > 6) {
                        nbweap = 2;
                    } else {
                        nbweap = nbweap / 2;
                        nbweap = nbweap - 1;
                    }
                    
                }
                addWeaponZones(pylid, wlabel, weapon_pylones[i - 1][pylid][0][nbweap], weapon_pylones[i - 1][pylid][1]);
            }
            break;
        case GBU15:
            wlabel = string_format("GBU15(%d)", GameState.weapon_load_out[GBU15]);
            addWeaponZones(GBU15, wlabel, weapon_pylones[i - 1][GBU15][0][0], weapon_pylones[i - 1][GBU15][1]);
            break;
        case LAU3: 
            {
                wlabel = string_format("LAU3(%d)", GameState.weapon_load_out[LAU3]);
                int nbweap               = 0;
                weapon_type_shp_id pylid = weapon_type_shp_id(GameState.weapon_load_out[i]);
                if (i == 3) {
                    if (GameState.weapon_load_out[pylid] >= 4) {
                        nbweap = 1;
                    } else {
                        nbweap = GameState.weapon_load_out[pylid] / 2;
                        nbweap = nbweap - 1;
                    }
                } else if (i == 4) {
                    nbweap = GameState.weapon_load_out[pylid];
                    if (GameState.weapon_load_out[pylid] > 4) {
                        nbweap = GameState.weapon_load_out[pylid] - 4;
                    }
                    nbweap = nbweap / 2;
                    nbweap = nbweap - 1;
                }
                if (nbweap >= 0) {
                    addWeaponZones(pylid, wlabel, weapon_pylones[i - 1][pylid][0][nbweap], weapon_pylones[i - 1][pylid][1]);    
                }
            }
            break;
        }
    }
}

// Gameflow_ApplyDefaultLoadout_51830 : plages du F-16.
void WeaponLoadoutScene::loadoutRange(uint8_t weapon, int &first_hp, int &last_hp, int &max_per_side) {
    first_hp = 2;
    last_hp = 3;
    max_per_side = 3;
    switch (weapon) {
    case 0:
    case 1:
        first_hp = 0;
        last_hp = 2;
        max_per_side = 1;
        break;
    case 6:
        max_per_side = 1;
        break;
    case 8:
        first_hp = 1;
        last_hp = 2;
        max_per_side = 2;
        break;
    case 4:
    case 5:
        max_per_side = 6;
        break;
    case 7:
        max_per_side = 2;
        break;
    default:
        break;
    }
}

// Gameflow_ApplyDefaultLoadout_51830 : chunk LOAD dont le 1er octet vaut load_id, puis paires (arme, nombre).
// Points d'emport 0 a 3 du jeu = weapon_load_out[1] a [4] ; nombre par cote, borne par le stock et rendu pair.
void WeaponLoadoutScene::applyDefaultLoadout(const std::vector<LOAD *> &loads, uint8_t load_id) {
    if (load_id == 255) {
        printf("LOADOUT: pas de chargement par defaut (255)\n");
        return;
    }
    LOAD *found = nullptr;
    for (auto load : loads) {
        if (!load->load.empty() && load->load[0] == load_id) {
            found = load;
            break;
        }
    }
    if (found == nullptr) {
        printf("LOADOUT: chargement %d absent du FORM LOAD\n", load_id);
        return;
    }
    for (size_t i = 1; i + 1 < found->load.size(); i += 2) {
        uint8_t weapon = found->load[i];
        int count = found->load[i + 1];
        if (weapon >= 9) {
            printf("LOADOUT: chargement %d, arme %d inconnue, ignoree\n", load_id, weapon);
            continue;
        }
        int first_hp = 0;
        int last_hp = 0;
        int max_per_side = 0;
        this->loadoutRange(weapon, first_hp, last_hp, max_per_side);
        if (max_per_side == 0) {
            printf("LOADOUT: chargement %d, arme %d sans point d'emport sur cet avion, ignoree\n", load_id, weapon);
            continue;
        }
        weapon_ids id = optest_weapon_ids[weapon];
        weapon_type_shp_id shp = weapon_inv_to_loadout[id];
        int stock = GameState.weapon_inventory[id];
        int asked = count;
        if (count > stock) {
            count = stock & 255;
        }
        if (count & 1) {
            count--;
        }
        printf("LOADOUT: chargement %d, %s demande %d, stock %d, retenu %d\n", load_id, weapon_names[id].c_str(), asked,
               stock, count);
        for (int hp = first_hp; hp <= last_hp; hp++) {
            if (count == 0) {
                break;
            }
            if (GameState.weapon_load_out[hp + 1] != 0) {
                continue;
            }
            int per_side = count / 2;
            if (count > 2 * max_per_side) {
                per_side = max_per_side;
            }
            count -= 2 * per_side;
            GameState.weapon_load_out[hp + 1] = shp;
            GameState.weapon_load_out[shp] += 2 * per_side;
            printf("LOADOUT: point d'emport %d, %s %d par cote\n", hp, weapon_names[id].c_str(), per_side);
        }
    }
    this->updateWeaponDisplay();
}

std::vector<SCZone *> *WeaponLoadoutScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(bool fly)> onexit) {
    if (sc_opts == nullptr) {
        return nullptr;
    }
    this->gameflow_scene = gf;
    this->sceneOpts      = sc_opts;
    this->clearZones();
    GameState.weapon_load_out.clear();
    GameState.weapon_load_out[1] = 0;
    GameState.weapon_load_out[2] = 0;
    GameState.weapon_load_out[3] = 0;
    GameState.weapon_load_out[4] = 0;
    GameState.chaff_load_out = 30;
    GameState.flare_load_out = 30;
    printf("LOADOUT: contre-mesures, paillettes %d, fusees %d\n", GameState.chaff_load_out, GameState.flare_load_out);
    for (auto bg : sceneOpts->background->images) {
        background *tmpbg = new background();
        tmpbg->img        = this->getShape(bg->ID);
        this->layers.push_back(tmpbg);
    }
    uint8_t paltID    = sceneOpts->background->palette->ID;
    uint8_t forPalTID = sceneOpts->foreground->palette->ID;

    this->rawPalette = this->optPals->GetEntry(paltID)->data;
    this->forPalette = this->optPals->GetEntry(forPalTID)->data;

    uint8_t optionScenID = gameflow_scene->info.ID;
    if (gameflow_scene->info.ID == 20) {
        background *tmpbg = new background();
        tmpbg->img        = this->getShape(this->sceneOpts->extr[0]->SHAPE_ID);
        this->layers.push_back(tmpbg);
    }

    this->onexit = onexit;
    this->updateWeaponDisplay();
    return (&this->zones);
}

void WeaponLoadoutScene::exitClicked(std::vector<EFCT *> *script, uint8_t id) {
    bool fly = id == FLY_SPRITE;
    printf("LOADOUT: sortie par le sprite %d, %s\n", id, fly ? "depart en vol" : "retour au deroulement");
    this->onexit(fly);
}

void WeaponLoadoutScene::Render() {
    this->releaseRetiredZones();
    int fpsupdate = 0;
    fpsupdate     = (SDL_GetTicks() / 10) - this->fps > 12;
    if (fpsupdate) {
        this->fps = (SDL_GetTicks() / 10);
    }
    // Entraînement : la musique de l'écran d'entraînement continue (OPTEST : byte_43BAA posé, pas de changement d'ambiance).
    if (!this->keep_music && this->sceneOpts->tune != nullptr) {
        if (Mixer.getMusicID() != this->sceneOpts->tune->ID) {
            Mixer.switchBank(1);
            Mixer.playMusic(this->sceneOpts->tune->ID);
        }
    }
    ByteStream paletteReader;
    paletteReader.Set((this->rawPalette), 772);
    this->palette.ReadPatch(&paletteReader);
    VGA.setPalette(&this->palette);
    for (auto layer : this->layers) {
        VGA.getFrameBuffer()->drawShape(layer->img->GetShape(layer->img->sequence[layer->frameCounter]));
        if (layer->img->sequence.size() > 1) {
            layer->frameCounter = (uint8_t)(layer->frameCounter + fpsupdate) % layer->img->sequence.size();
        }
    }

    paletteReader.Set((this->forPalette), 772);
    this->palette.ReadPatch(&paletteReader);
    VGA.setPalette(&this->palette);
    for (auto ezn : this->extra_zones) {
        ezn->draw();
    }
    if (this->zones.size() > 0) {
        for (auto zn : std::vector<SCZone *>(this->zones)) {
            if (zn->active) {
                zn->draw();
            }
        }
    }
}

LedgerScene::~LedgerScene() {
    SCScene::releaseImages(this->turn_page_animation);
}

std::vector<SCZone *> *LedgerScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->gameflow_scene = gf;
    this->sceneOpts      = sc_opts;
    this->font           = FontManager.GetFont("..\\..\\DATA\\FONTS\\LEDGFONT.SHP");
    this->turn_page_animation = this->getShape(41);
    this->clearZones();
    for (auto bg : sceneOpts->background->images) {
        background *tmpbg = new background();
        tmpbg->img        = this->getShape(bg->ID);
        this->layers.push_back(tmpbg);
    }
    uint8_t paltID    = sceneOpts->background->palette->ID;
    uint8_t forPalTID = sceneOpts->foreground->palette->ID;

    this->rawPalette = this->optPals->GetEntry(paltID)->data;
    this->forPalette = this->optPals->GetEntry(forPalTID)->data;

    uint8_t optionScenID = gameflow_scene->info.ID;
    this->onclick        = onclick;
    this->CreateZones();
    return (&this->zones);
}
void LedgerScene::CreateZones() {
    this->clearZones();
    for (auto sprts : this->sceneOpts->foreground->sprites) {
        uint8_t sprtId = sprts.first;
        SPRT *sprite   = sprts.second;
        // le clck dans sprite semble indiquer qu'il faut jouer l'animation après avoir cliquer et donc executer le
        // efect à la fin de l'animation.
        uint8_t zone_id = 0;
        if (this->sceneOpts->foreground->sprites.count(sprtId) > 0) {
            uint8_t optsprtId     = this->sceneOpts->foreground->sprites[sprtId]->sprite.SHP_ID;
            animatedSprites *sprt = new animatedSprites();
            SCZone *z             = new SCZone();
            if (this->sceneOpts->foreground->sprites[sprtId]->zone != nullptr) {
                sprt->rect     = new sprtRect();
                sprt->rect->x1 = this->sceneOpts->foreground->sprites[sprtId]->zone->X1;
                sprt->rect->y1 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y1;
                sprt->rect->x2 = this->sceneOpts->foreground->sprites[sprtId]->zone->X2;
                sprt->rect->y2 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y2;

                z->id          = sprtId;
                z->position.x  = sprt->rect->x1;
                z->position.y  = sprt->rect->y1;
                z->dimension.x = sprt->rect->x2 - sprt->rect->x1;
                z->dimension.y = sprt->rect->y2 - sprt->rect->y1;
                z->label       = this->sceneOpts->foreground->sprites[sprtId]->label;
                z->quad        = nullptr;
            }
            if (sceneOpts->foreground->sprites[sprtId]->quad != nullptr) {
                sprt->quad = new std::vector<Point2D *>();

                Point2D *p;

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa1;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya1;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa2;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya2;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb1;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb1;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb2;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb2;
                sprt->quad->push_back(p);

                z->id    = sprtId;
                z->quad  = sprt->quad;
                z->label = sceneOpts->foreground->sprites[sprtId]->label;
            }

            sprt->id           = sprtId;
            sprt->shapid       = optsprtId;
            sprt->img          = this->getShape(optsprtId);
            sprt->frameCounter = 0;
            if (this->sceneOpts->foreground->sprites[sprtId]->CLCK == 1) {
                sprt->cliked       = true;
                sprt->frameCounter = 1;
            }
            if (this->sceneOpts->foreground->sprites[sprtId]->SEQU != nullptr) {
                sprt->frames       = this->sceneOpts->foreground->sprites[sprtId]->SEQU;
                sprt->frameCounter = 0;
            }
            z->sprite = sprt;
            z->id     = zone_id;
            zone_id++;
            if (this->gameflow_scene->info.ID == sprtId) {
                z->onclick = this->onclick;
                z->active  = true;
                this->zones.push_back(z);
            } else {
                if (page == 0 && sprtId == 126) {
                    z->active  = true;
                    z->onclick = std::bind(&LedgerScene::TurnPage, this, std::placeholders::_1, std::placeholders::_2);
                    this->zones.push_back(z);
                } else if (page == 1 && sprtId == 127) {
                    z->active  = true;
                    z->onclick = std::bind(&LedgerScene::TurnPage, this, std::placeholders::_1, std::placeholders::_2);
                    this->zones.push_back(z);
                } else {
                    SCScene::deleteZone(z);
                }
            }

        } else {
            printf("%d, ID Sprite not found !!\n", sprtId);
        }
    }
}
void LedgerScene::TurnPage(std::vector<EFCT *> *script, uint8_t sprite_id) {
    page = (page + 1) % 2;
    this->turn_page_animation_playing = true;
    if (page == 0) {
        this->turn_page_animation_frame = this->turn_page_animation->GetNumImages() - 1;
    } else {
        this->turn_page_animation_frame = 0;
    }
    this->CreateZones();
}
std::string format_number_grouped(int value, int minDigits = 4) {
    bool negative = value < 0;
    std::string digits = std::to_string(std::abs(value));
    if ((int)digits.size() < minDigits) {
        digits = std::string(minDigits - digits.size(), '0') + digits;
    }
    std::string result;
    int n = (int)digits.size();
    for (int i = 0; i < n; i++) {
        if (i > 0 && (n - i) % 3 == 0) {
            result += ' ';
        }
        result += digits[i];
    }
    return negative ? "-" + result : result;
}
void LedgerScene::Render() {
    SCScene::Render();
    FrameBuffer *fb = VGA.getFrameBuffer();
    std::vector<std::pair<weapon_ids, std::string>> weapon_label = {
        {   ID_AIM9J,   "AIM-9J"},
        {   ID_AIM9M,   "AIM-9M"},
        {  ID_AGM65D,  "AGM-65D"},
        {ID_DURANDAL, "DURANDAL"},
        {    ID_MK20,    "MK-20"},
        {    ID_MK82,    "MK-82"},
        {    ID_LAU3,    "LAU-3"},
        {   ID_GBU15,   "GBU-15"},
        {  ID_AIM120,  "AIM-120"},
        {    ID_20MM,     "20MM"},
    };
    std::vector<int> line_y = {
        65,
        70,
        76,
        82,
        87,
        93,
        99,
        105,
        111,
        116,
        121,
        126,
    };
    int color = 0;
    if (this->turn_page_animation_playing) {
        static float old_time = 0;
        static float acumulated_time = 0;
        acumulated_time += GameTimer::getInstance().getDeltaTime();
        float frame_duration = 1 / 12.f;
        if (acumulated_time - old_time > frame_duration) {
            if (this->page == 1) {
                this->turn_page_animation_frame++;
            } else {
                this->turn_page_animation_frame--;
            }
            
            old_time = acumulated_time;
        }
        if (this->page == 1 && this->turn_page_animation_frame >= this->turn_page_animation->GetNumImages()) {
            this->turn_page_animation_frame = 0;
            this->turn_page_animation_playing = false;
        } else if (this->page == 0 && this->turn_page_animation_frame < 0) {
            this->turn_page_animation_frame = this->turn_page_animation->GetNumImages() - 1;
            this->turn_page_animation_playing = false;
        } else {
            fb->drawShape(this->turn_page_animation->GetShape(this->turn_page_animation_frame));
            return;
        }
    }
    int right_edge = 244;
    if (page == 0) {
        this->turn_page_animation_frame = 0;
        fb->printText(this->font, {67, 65}, std::string("PREVIOUS CASH"), color);
        fb->printText(this->font, {67, 70}, std::string("F-16 REPLACEMENT"), color);
        fb->printText(this->font, {67, 76}, std::string("WEAPONS"), color);
        fb->printText(this->font, {67, 87}, std::string("CURRENT CASH"), color);
        fb->printText(this->font, {67, 99}, std::string("PROJ OVERHEAD"), color);
        fb->printText(this->font, {67, 105}, std::string("PROJ CASH"), color);
        
        std::string proj_cash_str = format_number_grouped(GameState.proj_cash - GameState.weapons_costs - GameState.over_head);
        std::string cash_str = format_number_grouped(GameState.cash);
        std::string f16_replacements_str = format_number_grouped(GameState.f16_replacements);
        std::string weapons_costs_str = format_number_grouped(GameState.weapons_costs);
        std::string current_cash_str = format_number_grouped(GameState.proj_cash - GameState.weapons_costs);
        std::string proj_overhead_str = format_number_grouped(GameState.over_head);

        fb->printText(this->font, {right_edge - fb->getTextWidth(this->font, cash_str), 65}, cash_str, color);
        fb->printText(this->font, {right_edge - fb->getTextWidth(this->font, f16_replacements_str), 70}, f16_replacements_str, color);
        fb->printText(this->font, {right_edge - fb->getTextWidth(this->font, weapons_costs_str), 76}, weapons_costs_str, color);
        fb->printText(this->font, {right_edge - fb->getTextWidth(this->font, current_cash_str), 87}, current_cash_str, color);
        fb->printText(this->font, {right_edge - fb->getTextWidth(this->font, proj_overhead_str), 99}, proj_overhead_str, color);
        fb->printText(this->font, {right_edge - fb->getTextWidth(this->font, proj_cash_str), 105}, proj_cash_str, color);

    } else if (page == 1) {
        int y = 64;
        int i = -1;
        for (auto weap_label: weapon_label) {
            if (GameState.weapon_inventory[weap_label.first] > 0) {
                i++;
                auto weap = std::make_pair(weap_label.first, GameState.weapon_inventory[weap_label.first]);
                y = line_y[i];
                std::string weap_str = std::to_string(weap.second);
                fb->printText(this->font, {67, y}, weap_label.second, color);
                fb->printText(this->font, {220-fb->getTextWidth(this->font, weap_str), y}, weap_str, color);
                
            }
        }
        /*for (auto weap : GameState.weapon_inventory) {
            if (weap.first > 0) {
                y = line_y[i];
                std::string weap_str = std::to_string(weap.second);
                fb->printText(this->font, {67, y}, weapon_label[weapon_ids(weap.first)], color);
                fb->printText(this->font, {220-fb->getTextWidth(this->font, weap_str), y}, weap_str, color);
                
                i++;
            }
        }*/
    }
}

CatalogueScene::~CatalogueScene() {
    SCScene::releaseImages(this->turn_page_animation);
    SCScene::releaseImages(this->order_font);
}

std::vector<SCZone *> *CatalogueScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->gameflow_scene = gf;
    this->sceneOpts      = sc_opts;
    this->clearZones();
    for (auto bg : sceneOpts->background->images) {
        background *tmpbg = new background();
        tmpbg->img        = this->getShape(bg->ID);
        this->layers.push_back(tmpbg);
    }
    uint8_t paltID    = sceneOpts->background->palette->ID;
    uint8_t forPalTID = sceneOpts->foreground->palette->ID;

    this->rawPalette = this->optPals->GetEntry(paltID)->data;
    this->forPalette = this->optPals->GetEntry(forPalTID)->data;

    this->onclick               = onclick;
    this->current_page = 0;
    this->turn_page_animation = this->getShape(154);
    this->pages = {
        {0, {
                {88, std::bind(&CatalogueScene::turnPageForward, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_AIM9J, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_AIM9M, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_AIM120, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_LAU3, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)}
            }},
        {1, {
                {88, std::bind(&CatalogueScene::turnPageForward, this, std::placeholders::_1, std::placeholders::_2)},
                {87, std::bind(&CatalogueScene::turnPageBackward, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_AGM65D, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_GBU15, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_MK20, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_MK82, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)}
            }},
        {2, {
                {88, std::bind(&CatalogueScene::turnPageForward, this, std::placeholders::_1, std::placeholders::_2)},
                {87, std::bind(&CatalogueScene::turnPageBackward, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_DURANDAL, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {82, nullptr}
            }},
        {3, {
                {88, std::bind(&CatalogueScene::turnPageForward, this, std::placeholders::_1, std::placeholders::_2)},
                {87, std::bind(&CatalogueScene::turnPageBackward, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_PACK1, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_PACK2, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)}
                
            }},
        {4, {
                {87, std::bind(&CatalogueScene::turnPageBackward, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_PACK3, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)},
                {CatalogItems::CAT_PACK4, std::bind(&CatalogueScene::orderItem, this, std::placeholders::_1, std::placeholders::_2)}
            }}
    };
    this->shopping_cart = {
        {CatalogItems::CAT_AIM9J, {89, 0, 30000, {35,192}, 155, std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_AIM9M, {90, 0, 60000, {98,174}, 155,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_AIM120, {91, 0, 200000, {94,188}, 155,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_LAU3, {93, 0, 10000, {176,169}, 157,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_AGM65D, {92, 0,100000, {178,155}, 155, std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_GBU15, {97, 0, 100000, {258,148}, 155,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_MK20, {94, 0, 20000, {163,185}, 155,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_MK82, {95, 0, 10000, {260,129}, 155,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_DURANDAL, {96, 0, 30000, {259,137}, 155,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_PACK1, {99, 0, 250000, {255,94}, 156,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_PACK2, {100, 0, 450000, {238,88}, 157,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_PACK3, {101, 0, 800000, {245,78}, 157,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}},
        {CatalogItems::CAT_PACK4, {102, 0, 300000, {235,67}, 157,std::bind(&CatalogueScene::cancelItem, this, std::placeholders::_1, std::placeholders::_2)}}
    };
    this->calcfont = FontManager.GetFont("..\\..\\DATA\\FONTS\\CALCFONT.SHP");
    PakEntry *entry = this->optShps->GetEntry(157);
    this->order_font = new RSImageSet();
    this->order_font->InitFromPakEntry(entry);
    return this->UpdateZones();
}
void CatalogueScene::turnPageForward(std::vector<EFCT *> *script, uint8_t sprite_id) {
    this->current_page = this->current_page + 1;
    if (this->current_page > this->pages.size() - 1) {
        this->current_page = (int) this->pages.size() - 1;
    }
    this->is_turning_page = true;
    this->turn_page_animation_frame = this->turn_page_animation->GetNumImages() - 1;
    this->turning_page_sens = -1;
    this->UpdateZones();
}
void CatalogueScene::turnPageBackward(std::vector<EFCT *> *script, uint8_t sprite_id) {
    this->current_page = this->current_page - 1;
    if (this->current_page < 0) {
        this->current_page = 0;
    }
    this->is_turning_page = true;
    this->turning_page_sens = 1;
    this->turn_page_animation_frame = 0;
    this->UpdateZones();
}
void CatalogueScene::orderItem(std::vector<EFCT *> *script, uint8_t sprite_id) {
    this->shopping_cart[sprite_id].quantity = this->shopping_cart[sprite_id].quantity + 1;
    this->UpdateZones();
}
void CatalogueScene::cancelItem(std::vector<EFCT *> *script, uint8_t sprite_id) {
    for (auto item : this->shopping_cart) {
        if (item.second.id == sprite_id) {
            this->shopping_cart[item.first].quantity = this->shopping_cart[item.first].quantity - 1;
            if (this->shopping_cart[item.first].quantity < 0) {
                this->shopping_cart[item.first].quantity = 0;
            }
            break;
        }
    }
    this->UpdateZones();
}
void CatalogueScene::placeOrder(std::vector<EFCT *> *script, uint8_t sprite_id) {
    int cost = 0;
    for (auto item : this->shopping_cart) {
        cost += item.second.price * item.second.quantity;
        switch (CatalogItems(item.first)) {
            case CatalogItems::CAT_AIM9J:
                GameState.weapon_inventory[weapon_ids::ID_AIM9J] += item.second.quantity;
            break;
            case CatalogItems::CAT_AIM9M:
                GameState.weapon_inventory[weapon_ids::ID_AIM9M] += item.second.quantity;
            break;
            case CatalogItems::CAT_AIM120:
                GameState.weapon_inventory[weapon_ids::ID_AIM120] += item.second.quantity;
            break;
            case CatalogItems::CAT_LAU3:
                GameState.weapon_inventory[weapon_ids::ID_LAU3] += item.second.quantity;
            break;
            case CatalogItems::CAT_AGM65D:
                GameState.weapon_inventory[weapon_ids::ID_AGM65D] += item.second.quantity;
            break;
            case CatalogItems::CAT_GBU15:
                GameState.weapon_inventory[weapon_ids::ID_GBU15] += item.second.quantity;
            break;
            case CatalogItems::CAT_MK20:
                GameState.weapon_inventory[weapon_ids::ID_MK20] += item.second.quantity;
            break;
            case CatalogItems::CAT_MK82:
                GameState.weapon_inventory[weapon_ids::ID_MK82] += item.second.quantity;
            break;
            case CatalogItems::CAT_DURANDAL:
                GameState.weapon_inventory[weapon_ids::ID_DURANDAL] += item.second.quantity;
            break;
            case CatalogItems::CAT_PACK1:
                GameState.weapon_inventory[weapon_ids::ID_GBU15] += item.second.quantity * 2;
                GameState.weapon_inventory[weapon_ids::ID_MK82] += item.second.quantity * 24;
            break;
            case CatalogItems::CAT_PACK2:
                GameState.weapon_inventory[weapon_ids::ID_AIM9J] += item.second.quantity * 6;
                GameState.weapon_inventory[weapon_ids::ID_AIM9M] += item.second.quantity * 6;
            break;
            case CatalogItems::CAT_PACK3:
                GameState.weapon_inventory[weapon_ids::ID_AGM65D] += item.second.quantity * 10;
            break;
            case CatalogItems::CAT_PACK4:
                GameState.weapon_inventory[weapon_ids::ID_AIM9J] += item.second.quantity * 12;
            break;
        }
    }
    // Gameflow_Catalog_52662 : achats ajoutés à [partie+643].
    GameState.weapons_costs += cost;
    printf("CATALOG: commande de %d, achats %d, argent %d\n", cost, GameState.weapons_costs, GameState.proj_cash);
    this->onclick(nullptr, sprite_id);
}
std::vector<SCZone *> * CatalogueScene::UpdateZones() {
    this->clearZones();
    for (auto sprts : this->sceneOpts->foreground->sprites) {
        uint8_t sprtId = sprts.first;
        SPRT *sprite   = sprts.second;
        uint8_t zone_id = 0;
        if (this->sceneOpts->foreground->sprites.count(sprtId) > 0) {
            uint8_t optsprtId     = this->sceneOpts->foreground->sprites[sprtId]->sprite.SHP_ID;
            animatedSprites *sprt = new animatedSprites();
            SCZone *z             = new SCZone();
            if (this->sceneOpts->foreground->sprites[sprtId]->zone != nullptr) {
                sprt->rect     = new sprtRect();
                sprt->rect->x1 = this->sceneOpts->foreground->sprites[sprtId]->zone->X1;
                sprt->rect->y1 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y1;
                sprt->rect->x2 = this->sceneOpts->foreground->sprites[sprtId]->zone->X2;
                sprt->rect->y2 = this->sceneOpts->foreground->sprites[sprtId]->zone->Y2;

                z->id          = sprtId;
                z->position.x  = sprt->rect->x1;
                z->position.y  = sprt->rect->y1;
                z->dimension.x = sprt->rect->x2 - sprt->rect->x1;
                z->dimension.y = sprt->rect->y2 - sprt->rect->y1;
                z->label       = this->sceneOpts->foreground->sprites[sprtId]->label;
                z->quad        = nullptr;
            }
            if (sceneOpts->foreground->sprites[sprtId]->quad != nullptr) {
                sprt->quad = new std::vector<Point2D *>();

                Point2D *p;

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa1;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya1;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xa2;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->ya2;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb1;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb1;
                sprt->quad->push_back(p);

                p    = new Point2D();
                p->x = sceneOpts->foreground->sprites[sprtId]->quad->xb2;
                p->y = sceneOpts->foreground->sprites[sprtId]->quad->yb2;
                sprt->quad->push_back(p);

                z->id    = sprtId;
                z->quad  = sprt->quad;
                z->label = sceneOpts->foreground->sprites[sprtId]->label;
            }

            sprt->id           = sprtId;
            sprt->shapid       = optsprtId;
            sprt->img          = this->getShape(optsprtId);
            sprt->frameCounter = 0;
            
            z->sprite = sprt;
            z->id     = zone_id;
            
            zone_id++;
            if (this->gameflow_scene->info.ID == sprtId) {
                z->onclick = std::bind(&CatalogueScene::placeOrder, this, std::placeholders::_1, std::placeholders::_2);
                z->active  = true;
                this->zones.push_back(z);
            } else {
                bool kept = false;
                for (auto current_page_sprite: this->pages[current_page]) {
                    if (current_page_sprite.first == sprtId) {
                        z->active = true;
                        if (current_page_sprite.second != nullptr) {
                            z->onclick = current_page_sprite.second;
                        }
                        this->zones.push_back(z);
                        kept = true;
                        break;
                    }
                }
                for (auto shopping_item: this->shopping_cart) {
                    if (shopping_item.second.id == sprtId && shopping_item.second.quantity > 0) {
                        z->active = true;
                        if (shopping_item.second.onclick != nullptr) {
                            z->onclick = shopping_item.second.onclick;
                        }
                        this->zones.push_back(z);
                        kept = true;
                        break;
                    }
                }
                if (!kept) {
                    SCScene::deleteZone(z);
                }
            }
        } else {
            printf("%d, ID Sprite not found !!\n", sprtId);
        }
    }
    return (&this->zones);
}
void CatalogueScene::Render() {
    SCScene::Render();
    if (this->is_turning_page) {
        static float old_time = 0;
        static float acumulated_time = 0;
        acumulated_time += GameTimer::getInstance().getDeltaTime();
        float frame_duration = 1 / 12.f;
        if (acumulated_time - old_time > frame_duration) {
            if (this->turning_page_sens == 1) {
                this->turn_page_animation_frame++;
            } else {
                this->turn_page_animation_frame--;
            }
            
            old_time = acumulated_time;
        }
        if (this->turning_page_sens == 1 && this->turn_page_animation_frame >= this->turn_page_animation->GetNumImages()) {
            this->turn_page_animation_frame = 0;
            this->turning_page_sens = 0;
            this->is_turning_page = false;
        } else if (this->turning_page_sens == -1 && this->turn_page_animation_frame < 0) {
            this->turn_page_animation_frame = this->turn_page_animation->GetNumImages() - 1;
            this->is_turning_page = false;
            this->turning_page_sens = 0;
        } else {
            FrameBuffer *fb = VGA.getFrameBuffer();
            fb->drawShape(this->turn_page_animation->GetShape(this->turn_page_animation_frame));
            return;
        }
    }
    
    FrameBuffer *fb = VGA.getFrameBuffer();
    // Argent disponible = argent moins achats déjà commandés ([+635] - [+643]).
    int available_cash = GameState.proj_cash - GameState.weapons_costs;
    std::string current_cash = string_format("%08d", available_cash);
    fb->printTextFixedWidth(this->calcfont, Point2D({257, 33}), current_cash, 1);
    int bascket_total = 0;
    for (auto item: this->shopping_cart) {
        if (item.second.quantity > 0) {
            
            RSImageSet *o_font = new RSImageSet();
            FrameBuffer *fb2 = new FrameBuffer(
                320,
                200
            );

            bascket_total += item.second.price * item.second.quantity;
            o_font->InitFromPakEntry(this->optShps->GetEntry(item.second.font_shape_id));
            
            if (item.second.quantity < 10) {
                fb2->fillWithColor(255);
                fb2->drawShape(o_font->GetShape(item.second.quantity+1));
                fb->blitLargeBuffer(
                    fb2->framebuffer,
                    320,
                    200,
                    0,
                    0,
                    item.second.position.x,
                    item.second.position.y,
                    o_font->GetShape(item.second.quantity+1)->GetWidth(),
                    o_font->GetShape(item.second.quantity+1)->GetHeight()
                );
            } else {
                fb2->fillWithColor(255);
                int digit = item.second.quantity/10;
                int digit2 = item.second.quantity%10;

                fb2->drawShape(o_font->GetShape(digit2+1));
                fb->blitLargeBuffer(
                    fb2->framebuffer,
                    320,
                    200,
                    0,
                    0,
                    item.second.position.x,
                    item.second.position.y,
                    o_font->GetShape(10)->GetWidth(),
                    o_font->GetShape(10)->GetHeight()
                );
                fb2->fillWithColor(255);
                fb2->drawShape(o_font->GetShape(digit+1));
                fb->blitLargeBuffer(
                    fb2->framebuffer,
                    320,
                    200,
                    0,
                    0,
                    item.second.position.x-5,
                    item.second.position.y+1,
                    o_font->GetShape(10)->GetWidth(),
                    o_font->GetShape(10)->GetHeight()
                );
            }
            delete fb2;
            SCScene::releaseImages(o_font);
        }
    }
    if (bascket_total > 0) {
        std::string basket_total = string_format("%08d", bascket_total);
        fb->printTextFixedWidth(this->calcfont, Point2D({257, 40}), basket_total, 1);
        std::string cash_left = string_format("%08d", available_cash - bascket_total);
        fb->printTextFixedWidth(this->calcfont, Point2D({257, 47}), cash_left, 1);
    }
    
}

std::vector<SCZone *> *KillBoardScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->sceneOpts  = sc_opts;
    PakEntry *entry  = this->optShps->GetEntry(123);
    this->rawPalette = nullptr;
    this->forPalette = nullptr;
    if (entry != nullptr) {
        RSImageSet *img = new RSImageSet();
        img->InitFromPakEntry(entry);
        background *tmpbg = new background();
        tmpbg->img        = img;
        this->layers.push_back(tmpbg);
        this->palette = *img->palettes[0]->GetColorPalette();
    }
    SCZone *z = new SCZone();
    z->id     = 0;
    z->active = true;
    z->onclick = onclick;
    z->label  = new std::string("Return to base");
    z->quad = new std::vector<Point2D *>();
    Point2D *p = new Point2D();
    p->x = 0;
    p->y = 0;
    z->quad->push_back(p);
    p = new Point2D();
    p->x = 320;
    p->y = 0;
    z->quad->push_back(p);
    p = new Point2D();
    p->x = 320;
    p->y = 200;
    z->quad->push_back(p);
    p = new Point2D();
    p->x = 0;
    p->y = 200;
    z->quad->push_back(p);
    this->zones.push_back(z);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\BOARDFNT.SHP");
    pilot_names[0] = GameState.player_callsign;
    return (&this->zones);
}

void KillBoardScene::Render() {
    this->palette = *this->layers[0]->img->palettes[0]->GetColorPalette();
    VGA.setPalette(&this->palette);
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    fb->drawShape(this->layers[0]->img->shapes[1]);
    Point2D position = Point2D({80, 72});

    // trier par score total (air + ground) décroissant pour affichage
    std::vector<std::pair<uint8_t, std::unordered_map<uint8_t, int16_t>>> sorted_board(GameState.kill_board.begin(), GameState.kill_board.end());
    std::sort(sorted_board.begin(), sorted_board.end(), [](const auto &a, const auto &b) {
        int scoreA = a.second.at(KillBoardType::AIR_KILL)+a.second.at(KillBoardType::GROUND_KILL);
        int scoreB = b.second.at(KillBoardType::AIR_KILL)+b.second.at(KillBoardType::GROUND_KILL);
        return scoreA > scoreB;
    });
    
    fb->printText(this->font, {152, 60}, std::string("GROUND"), 0);
    fb->printText(this->font, {240, 60}, std::string("AIR"), 0);
    for (auto pil : sorted_board) {
        position.x = 80;
        fb->printText(this->font, position, pilot_names[pil.first], 0);
        position.x += 130;
        fb->printText(this->font, position, std::to_string(pil.second[KillBoardType::GROUND_KILL]), 0);
        position.x += 30;
        fb->printText(this->font, position, std::to_string(pil.second[KillBoardType::AIR_KILL]), 0);
        position.y += 12;
    }
}