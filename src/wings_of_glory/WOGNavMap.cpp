//
//  WOGNavMap.cpp
//  libRealSpace
//
//  Carte de navigation de Wings of Glory, d'après EGLORY.EXE (analysis/wings, 5604Ch à 57FB8h).

#include "WOGNavMap.h"
#include "WOGMissionParser.h"

// sub_5792C : la carte, les zones, les objets et les noms des zones (sub_571B8), le cadre (chunk SHAP), puis le panneau (sub_56AA4)
void WOGNavMap::runFrame(void) {
    this->loadWorldPalette();
    this->checkKeyboard();
    bool upscaled = VGA.upscale;
    VGA.upscale = false;
    VGA.activate();
    VGA.getFrameBuffer()->clear();
    VGA.setPalette(&this->palette);
    RLEShape *map_shape = nullptr;
    if (this->navMap != nullptr && this->name != nullptr) {
        if (this->navMap->maps.count(*this->name) > 0) {
            map_shape = this->navMap->maps[*this->name];
        } else if (this->navMap->maps.count(this->mission->mission->mission_data.world_filename) > 0) {
            map_shape = this->navMap->maps[this->mission->mission->mission_data.world_filename];
        }
    }
    if (map_shape != nullptr) {
        VGA.getFrameBuffer()->drawShape(map_shape);
        this->label_boxes.clear();
        this->drawAreas();
        this->drawActors();
        this->drawAreaLabels();
        if (this->navMap->background != nullptr) {
            VGA.getFrameBuffer()->drawShape(this->navMap->background);
        }
        this->drawPanel();
    }
    Mouse.draw();
    VGA.vSync();
    VGA.upscale = upscaled;
}

// échelles de sub_56404 : étendue du chunk INFO divisée par la demi-largeur et la demi-hauteur de la carte
float WOGNavMap::scaleX() {
    return this->navMap->world_half_size / (float)(this->navMap->map_width / 2);
}

float WOGNavMap::scaleY() {
    return this->navMap->world_half_size / (float)(this->navMap->map_height / 2);
}

// sub_569BC : c0 = x, c1 = nord ; au nord (c1 > 0) le point est déplacé de +90 000 m en x et -90 000 m vers le nord, sinon de
// -25 000 m en x et +90 000 m vers le nord ; x = gauche + (étendue + 2 c0) / échelle X, y = haut + hauteur - (étendue + 2 c1) /
// échelle Y
Point2D WOGNavMap::wogToMap(float x, float z) {
    float c0 = x;
    float c1 = -z;
    if (c1 > 0.0f) {
        c0 += 90000.0f;
        c1 -= 90000.0f;
    } else {
        c0 -= 25000.0f;
        c1 += 90000.0f;
    }
    float extent = this->navMap->world_half_size;
    Point2D p;
    p.x = this->navMap->map_left + (int)floorf((extent + 2.0f * c0) / this->scaleX());
    p.y = this->navMap->map_top + this->navMap->map_height - (int)floorf((extent + 2.0f * c1) / this->scaleY());
    return p;
}

// bit 0x20 de l'objet de mission (+0x48) : avion de la patrouille du joueur (chunk TEAM)
bool WOGNavMap::inPlayerFlight(SCMissionActors *actor) {
    return std::find(this->mission->friendlies.begin(), this->mission->friendlies.end(), actor) != this->mission->friendlies.end();
}

// nom du pilote (chaîne à +0xDD du pilote dans le jeu) : nom du pilote donné par la mission
std::string WOGNavMap::pilotName(SCMissionActors *actor) {
    // le joueur : son nom (tampon AF550h, « AIRHEAD » sans sauvegarde)
    if (actor == this->mission->player) {
        return "AIRHEAD";
    }
    std::string name = actor->actor_name;
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    return name;
}

// sub_56980 / sub_561F0 : une ligne du panneau, couleur de la police, lettres ramenées aux majuscules ; un retour à la ligne descend
// de la hauteur de la police + 4 ; renvoie le y de la ligne suivante
int WOGNavMap::panelLine(int x, int y, std::string text) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    RSFont *font = this->navMap->font;
    int height = font->GetShapeForChar('A')->GetHeight();
    std::transform(text.begin(), text.end(), text.begin(), ::toupper);
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(start, end - start);
        if (!line.empty()) {
            Point2D origin = {
                x,
                y
            };
            fb->printText(font, &origin, (char *)line.c_str(), 0, 0, (uint32_t)line.size(), 0, 0, TEXT_JUSTIFY_LEFT, 320);
        }
        y += height + 4;
        start = end + 1;
    }
    return y;
}

// sub_571B8, 1re boucle : zone de chaque scène active dont le nom ne commence pas par « . » ; point du centre puis contour en couleur
// 235, 237 pour la zone de l'objectif ; dimensions doublées comme les positions ; boîte : est +0x30, ouest +0x34, nord +0x38,
// sud +0x3C ; sphère : rayon +0x30 ; cylindre : rayon +0x34
void WOGNavMap::drawAreas() {
    FrameBuffer *fb = VGA.getFrameBuffer();
    float sx = this->scaleX();
    float sy = this->scaleY();
    AREA *objective = this->objectiveArea();
    for (auto scene : this->missionObj->mission_data.scenes) {
        AREA *area = this->sceneArea(scene);
        if (area == nullptr) {
            continue;
        }
        uint8_t outline = area == objective ? 237 : 235;
        Point2D p = this->wogToMap(area->position.x, area->position.z);
        fb->plot_pixel(p.x, p.y, outline);
        if (area->AreaType == 'B') {
            int west = 2 * (int)floorf(area->west / sx);
            int east = 2 * (int)floorf(area->east / sx);
            int north = 2 * (int)floorf(area->north / sy);
            int south = 2 * (int)floorf(area->south / sy);
            fb->line(p.x - west, p.y - north, p.x + east, p.y - north, outline);
            fb->line(p.x - west, p.y + south, p.x + east, p.y + south, outline);
            fb->line(p.x - west, p.y - north, p.x - west, p.y + south, outline);
            fb->line(p.x + east, p.y - north, p.x + east, p.y + south, outline);
        } else if (area->AreaType == 'S' || area->AreaType == 'C') {
            int rx = 2 * (int)floorf(area->radius / sx);
            int ry = 2 * (int)floorf(area->radius / sy);
            fb->ellipse(p.x, p.y, rx, ry, outline);
        }
    }
}

// sub_571B8, 2e boucle : objets marqués pour la carte ; point 200 pour un ennemi (camp 255), 31 pour le joueur, 0 pour un objet hors
// de la patrouille du joueur ; les autres avions de la patrouille ne sont pas dessinés ; 3 x 3 pixels réservés ; avion : second point
// à l'opposé de sa vitesse (seuil 0,25) en couleur 8, sinon second point à droite ; étiquette en couleur 0, « FLIGHT » pour le joueur
void WOGNavMap::drawActors() {
    FrameBuffer *fb = VGA.getFrameBuffer();
    for (auto actor : this->mission->actors) {
        if (!actor->on_nav_map) {
            continue;
        }
        if (actor->is_active == 0 && actor != this->mission->player) {
            continue;
        }
        int marker = -1;
        if (actor->team_id == 255) {
            marker = 200;
        } else if (actor == this->mission->player) {
            marker = 31;
        } else if (!this->inPlayerFlight(actor)) {
            marker = 0;
        }
        if (marker < 0) {
            continue;
        }
        Point2D p = this->wogToMap(actor->object->position.x, actor->object->position.z);
        fb->plot_pixel(p.x, p.y, (uint8_t)marker);
        this->reserveBox(p.x - 1, p.y - 1, 3, 3);
        int tail_x = 1;
        int tail_y = 0;
        uint8_t tail = (uint8_t)marker;
        if (actor->plane != nullptr) {
            Vector3D velocity = actor->plane->worldVelocity();
            float east = velocity.x;
            float north = -velocity.z;
            tail_x = 0;
            if (east > 0.25f) {
                tail_x = -1;
            } else if (east < -0.25f) {
                tail_x = 1;
            }
            tail_y = 0;
            if (north > 0.25f) {
                tail_y = 1;
            } else if (north < -0.25f) {
                tail_y = -1;
            }
            tail = 8;
        }
        fb->plot_pixel(p.x + tail_x, p.y + tail_y, tail);
        std::string name = this->pilotName(actor);
        if (actor == this->mission->player) {
            name = "FLIGHT";
        }
        this->label_first_try_only = false;
        this->drawLabel(p.x, p.y, name, 0);
    }
}

// sub_571B8, 3e boucle : nom de chaque zone tracée, couleur 144, 237 pour une zone de point de navigation (sub_5604C), 31 pour la zone
// de l'objectif ; première place sous le point, puis 5 pixels plus bas, puis 5 plus haut, puis toutes les places (byte_AF6B0)
void WOGNavMap::drawAreaLabels() {
    AREA *objective = this->objectiveArea();
    for (auto scene : this->missionObj->mission_data.scenes) {
        AREA *area = this->sceneArea(scene);
        if (area == nullptr) {
            continue;
        }
        uint8_t name_color = 144;
        if (this->isNavigationArea(area)) {
            name_color = 237;
        }
        if (area == objective) {
            name_color = 31;
        }
        Point2D p = this->wogToMap(area->position.x, area->position.z);
        std::string name = area->AreaName;
        this->label_first_try_only = true;
        this->drawLabel(p.x, p.y, name, name_color);
        if (this->label_first_try_only) {
            this->drawLabel(p.x, p.y + 5, name, name_color);
        }
        if (this->label_first_try_only) {
            this->drawLabel(p.x, p.y - 5, name, name_color);
        }
        if (this->label_first_try_only) {
            this->label_first_try_only = false;
            this->drawLabel(p.x, p.y, name, name_color);
        }
    }
}

// sub_56AA4 et sub_56D1C : trois blocs aux positions du chunk TEXT ; chaque ligne descend de la hauteur de la police + 4
// bloc 1 : nom de la mission (MISN/NAME, « UNK » sans lui), « Flight: », le chef de la patrouille (le joueur : son nom, « AIRHEAD »
// sans sauvegarde), son ailier (premier membre de la patrouille qui suit le chef, PART octet 46), puis les autres avions de la
// patrouille ; les noms sont décalés de 8 pixels et coupés à 9 lettres
// bloc 2 : « Mission », « Objective: », texte d'objectif (MISN/OBJM)
// bloc 3 : « Current », « Objective: », message du point de navigation courant
void WOGNavMap::drawPanel() {
    std::vector<Point2D> &blocks = this->navMap->text_positions;
    if (blocks.size() >= 1) {
        int x = blocks[0].x;
        int y = blocks[0].y;
        std::string mission_name = this->missionObj->mission_data.name;
        if (mission_name.empty()) {
            mission_name = "UNK";
        }
        y = this->panelLine(x, y, mission_name);
        y = this->panelLine(x, y, "Flight:");
        std::vector<SCMissionActors *> &team = this->mission->team;
        SCMissionActors *leader = team.empty() ? nullptr : team[0];
        std::string leader_name = "AIRHEAD";
        if (leader != nullptr) {
            leader_name = this->pilotName(leader);
        }
        y = this->panelLine(x + 8, y, leader_name.substr(0, 9));
        SCMissionActors *second = nullptr;
        if (leader != nullptr) {
            for (size_t i = 1; i < team.size(); i++) {
                if (team[i] != nullptr && team[i]->object->follow_ally == leader->object->id) {
                    second = team[i];
                    break;
                }
            }
        }
        if (second != nullptr) {
            y = this->panelLine(x + 8, y, this->pilotName(second).substr(0, 9));
        }
        for (auto actor : this->mission->actors) {
            if (actor == leader || actor == second || actor->plane == nullptr || actor->is_destroyed) {
                continue;
            }
            if (!this->inPlayerFlight(actor)) {
                continue;
            }
            y = this->panelLine(x + 8, y, this->pilotName(actor).substr(0, 9));
        }
    }
    if (blocks.size() >= 2) {
        int x = blocks[1].x;
        int y = blocks[1].y;
        y = this->panelLine(x, y, "Mission");
        y = this->panelLine(x, y, "Objective:");
        WOGMissionParser *parser = dynamic_cast<WOGMissionParser *>(this->missionObj);
        if (parser != nullptr && !parser->objective.empty()) {
            this->panelLine(x + 8, y, parser->objective);
        }
    }
    if (blocks.size() >= 3) {
        int x = blocks[2].x;
        int y = blocks[2].y;
        y = this->panelLine(x, y, "Current");
        y = this->panelLine(x, y, "Objective:");
        if (*this->current_nav_point < this->mission->waypoints.size()) {
            SCMissionWaypoint *wp = this->mission->waypoints[*this->current_nav_point];
            if (wp->message != nullptr) {
                this->panelLine(x + 8, y, *wp->message);
            }
        }
    }
}

// sub_562E0 : la couleur de la police est remplacée (méthode +0Ch de la police) le temps d'écrire, puis rendue
void WOGNavMap::printLabel(int left, int top, std::string text, uint8_t label_color) {
    RSFont *font = this->navMap->font;
    for (char c : text) {
        RLEShape *shape = font->GetShapeForChar(c);
        if (shape != nullptr) {
            shape->SetColorReplacement(label_color);
        }
    }
    Point2D origin = {
        left,
        top
    };
    VGA.getFrameBuffer()->printText(font, &origin, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 0, 0, TEXT_JUSTIFY_LEFT, 320);
    for (char c : text) {
        RLEShape *shape = font->GetShapeForChar(c);
        if (shape != nullptr) {
            shape->SetColorReplacement(0);
        }
    }
}

// sub_57AD0 : la carte rétablit la palette de base du gestionnaire de palette (BD440h), celle du monde : chunk WRLD/PALT,
// PALETTE\<nom>.IFF (sub_0D3BC puis sub_1C780)
void WOGNavMap::loadWorldPalette() {
    if (this->world_palette_loaded || this->mission == nullptr || this->mission->world == nullptr) {
        return;
    }
    this->world_palette_loaded = true;
    std::string name = this->mission->world->palette;
    if (name.empty()) {
        printf("WOGNavMap: pas de chunk WRLD/PALT, palette PALETTE.IFF\n");
        return;
    }
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    std::string path = "..\\..\\DATA\\PALETTE\\" + name + ".IFF";
    TreEntry *entry = Assets.GetEntryByName(path);
    if (entry == nullptr) {
        printf("WOGNavMap: palette du monde %s introuvable, palette PALETTE.IFF\n", path.c_str());
        return;
    }
    RSPalette world_palette;
    world_palette.initFromFileRam(entry->data, entry->size);
    this->palette = *world_palette.GetColorPalette();
    printf("WOGNavMap: palette du monde %s\n", path.c_str());
}
