//
//  SCZone.h
//  libRealSpace
//
//  Created by Rémi LEONARD on 22/08/2024.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "SCZone.h"

SCZone::SCZone():
    enabled(true){
        this->label = nullptr;
        this->quad = nullptr;
        this->onclick = nullptr;
        this->dimension = {0,0};
        this->position  = {0,0};
        this->id = 0;
        this->fps = SDL_GetTicks() / 10;
}

SCZone::~SCZone(){
    
}

void SCZone::onAction(void){
    if (this->sprite != nullptr && this->sprite->cliked) {
        this->sprite->active = true;
    } else if (this->onclick != nullptr) {
        if (this->sprite != nullptr) {
            this->onclick(this->sprite->efect, this->sprite->id);
        } else {
            this->onclick(nullptr, this->id);
        }
    }
}

bool  SCZone::isActive(std::unordered_map<uint8_t, bool> *requierd_flags) {
    if (this->sprite == nullptr || this->sprite->requ == nullptr) {
        this->active = true;
        return this->active;
    }
    bool isActive = true;
    bool nextOpIsOr = false;
    bool isFirst = true;
    for (auto requ_flag: *this->sprite->requ) {
        switch (requ_flag->op) {
            case 0:
                if (requierd_flags->find(requ_flag->value) != requierd_flags->end()) {
                    if (isFirst) {
                        isActive = !requierd_flags->at(requ_flag->value);
                        isFirst = false;
                    } else {
                        if (nextOpIsOr) {
                            isActive = isActive || !requierd_flags->at(requ_flag->value);
                        } else {
                            isActive = isActive && !requierd_flags->at(requ_flag->value);
                        }
                    }
                    nextOpIsOr = false;
                }
                break;
            case 1:
                if (requierd_flags->find(requ_flag->value) != requierd_flags->end()) {
                    if (isFirst) {
                        isActive = requierd_flags->at(requ_flag->value);
                        isFirst = false;
                    } else {
                        if (nextOpIsOr) {
                            isActive = isActive || requierd_flags->at(requ_flag->value);
                        } else {
                            isActive = isActive && requierd_flags->at(requ_flag->value);
                        }
                    }
                    nextOpIsOr = false;
                }
                break;
            case 2:
                if (requierd_flags->find(requ_flag->value) != requierd_flags->end()) {
                    if (isFirst) {
                        isActive = !requierd_flags->at(requ_flag->value);
                        isFirst = false;
                    } else {
                        if (nextOpIsOr) {
                            isActive = isActive || !requierd_flags->at(requ_flag->value);
                        } else {
                            isActive = isActive && !requierd_flags->at(requ_flag->value);
                        }
                    }
                    nextOpIsOr = true;
                }
                break;
            case 3:
                if (requierd_flags->find(requ_flag->value) != requierd_flags->end()) {
                    if (isFirst) {
                        isActive = requierd_flags->at(requ_flag->value);
                        isFirst = false;
                    } else {
                        if (nextOpIsOr) {
                            isActive = isActive || requierd_flags->at(requ_flag->value);
                        } else {
                            isActive = isActive && requierd_flags->at(requ_flag->value);
                        }
                    }
                    nextOpIsOr = true;
                }
                break;
            default:
                break;
        }
        if (!isActive && !nextOpIsOr) {
            // Not sure about it
            break;
        }
    }
    this->active = isActive;
    return this->active;
}
void SCZone::draw(void) {
    if (this->hovered && this->hover_shape != nullptr) {
        this->hover_shape->SetPosition(&this->hover_position);
        VGA.getFrameBuffer()->drawShape(this->hover_shape);
    }
    int fpsupdate = 0;
    fpsupdate = (SDL_GetTicks() / 10) - this->fps > 12;
    if (fpsupdate) {
        this->fps = (SDL_GetTicks() / 10);
    }
    
    if (this->sprite != nullptr) {
        RLEShape *spr_shape = this->sprite->img->GetShape(0);
        Point2D spr_pos = {0,0};
        // image recadrée : son en-tête porte le décalage (gauche ou haut négatif)
        if (spr_shape->leftDist < 0 || spr_shape->topDist < 0) {
            spr_pos = {-spr_shape->leftDist, -spr_shape->topDist};
        }
        if (!this->position_traced) {
            printf("SCZone %d: sprite %d, %zu images, image 0 gauche %d haut %d largeur %d hauteur %d, position (%d, %d), zone (%d, %d) %dx%d\n", this->id, this->sprite->id, this->sprite->img->GetNumImages(), spr_shape->leftDist, spr_shape->topDist, spr_shape->GetWidth(), spr_shape->GetHeight(), spr_pos.x, spr_pos.y, this->position.x, this->position.y, this->dimension.x, this->dimension.y);
            this->position_traced = true;
        }
        
        bool animated = this->sprite->img->GetNumImages() > 1 && (this->sprite->frames != nullptr || this->sprite->img->sequence.size() > 1);
        if (!animated || !this->sprite->full_frames) {
            spr_shape->SetPosition(&spr_pos);
            VGA.getFrameBuffer()->drawShape(spr_shape);
        }
        if (this->sprite->img->GetNumImages() > 1 && this->sprite->frames != nullptr) {
            RLEShape *spr_frame = this->sprite->img->GetShape(this->sprite->frames->at(this->sprite->frameCounter));
            spr_frame->SetPosition(&spr_pos);
            VGA.getFrameBuffer()->drawShape(spr_frame);
            this->sprite->frameCounter =
                (this->sprite->frameCounter + fpsupdate) % static_cast<uint8_t>(this->sprite->frames->size());

        } else if (this->sprite->img->sequence.size() > 1 && this->sprite->frames == nullptr &&
                    this->sprite->cliked == false) {

            if (this->sprite->frameCounter >= this->sprite->img->sequence.size()) {
                this->sprite->frameCounter = 1;
            }
            RLEShape *spr_frame = this->sprite->img->GetShape(this->sprite->img->sequence[this->sprite->frameCounter]);
            spr_frame->SetPosition(&spr_pos);
            VGA.getFrameBuffer()->drawShape(spr_frame);
            this->sprite->frameCounter += fpsupdate;
        } else if (this->sprite->img->sequence.size() > 1 && this->sprite->frames == nullptr &&
                    this->sprite->cliked == true && this->sprite->frameCounter < this->sprite->img->sequence.size()) {
            RLEShape *spr_frame = this->sprite->img->GetShape(this->sprite->img->sequence[this->sprite->frameCounter]);
            VGA.getFrameBuffer()->drawShape(spr_frame);
            if (this->sprite->active == true) {
                this->sprite->frameCounter += fpsupdate;
                if (this->sprite->frameCounter >= this->sprite->img->sequence.size()-1) {
                    if (this->onclick != nullptr) {
                        this->onclick(this->sprite->efect, this->sprite->id);
                    }
                }
            }
        }
    }
}
void SCZone::drawQuad() {
    if (this->quad != nullptr) {
        VGA.getFrameBuffer()->line(
            this->quad->at(0)->x,
            this->quad->at(0)->y,
            this->quad->at(1)->x,
            this->quad->at(1)->y,
            8
        );
        VGA.getFrameBuffer()->line(
            this->quad->at(1)->x,
            this->quad->at(1)->y,
            this->quad->at(2)->x,
            this->quad->at(2)->y,
            8
        );
        VGA.getFrameBuffer()->line(
            this->quad->at(2)->x,
            this->quad->at(2)->y,
            this->quad->at(3)->x,
            this->quad->at(3)->y,
            8
        );

        VGA.getFrameBuffer()->line(
            this->quad->at(3)->x,
            this->quad->at(3)->y,
            this->quad->at(0)->x,
            this->quad->at(0)->y,
            25
        );
    } else {
        VGA.getFrameBuffer()->rect_slow(
            this->position.x,
            this->position.y,
            this->position.x + this->dimension.x,
            this->position.y + this->dimension.y,
            8
        );
    }
}
