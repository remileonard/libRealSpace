//
//  WOGConvPlayer.cpp
//  libRealSpace

#include "WOGConvPlayer.h"
#include "WOGConvAssetManager.h"
#include "WOGConvData.h"
#include "WOGState.h"

WOGConvPlayer::WOGConvPlayer() {
}

WOGConvPlayer::~WOGConvPlayer() {
}

void WOGConvPlayer::SetArchive(PakEntry *convPakEntry) {
    if (convPakEntry->size == 0) {
        Game->log("Conversation entry is empty: Unable to load it.\n");
        stop();
        return;
    }
    if (this->conversation_frames.size() > 0) {
        for (auto frame : this->conversation_frames) {
            delete frame;
        }
        this->conversation_frames.clear();
        this->conversation_frames.shrink_to_fit();
    }
    WOGConvData script(convPakEntry->data, convPakEntry->size, this->conversationID);
    script.parse();
    this->buildFrames(script.records(), ConvFormat::Floppy);
    initialized = true;
}

void WOGConvPlayer::startVoice(void) {
    if (WOGState::getInstance().isSpeechOn()) {
        SCConvPlayer::startVoice();
        return;
    }
    delete this->current_frame->sound_file_name;
    this->current_frame->sound_file_name = nullptr;
}

void WOGConvPlayer::DrawText(void) {
    if (!WOGState::getInstance().isTextOn() && !this->current_frame->voice_mouths.empty()) {
        return;
    }
    SCConvPlayer::DrawText();
}

void WOGConvPlayer::applyGroupPalette(void) {
    VGA.setPalette(&this->palette);
}

void WOGConvPlayer::drawFaceImage(int image) {
    ConvFrame *frame = this->current_frame;
    RLEShape *shape = frame->face->appearances->GetShape(image + 1);
    if (shape == nullptr) {
        return;
    }
    Point2D saved = shape->position;
    Point2D position;
    position.x = frame->face_position.x - shape->GetLeft();
    position.y = frame->face_position.y + CONV_TOP_BAR_HEIGHT + 1 - shape->GetTop();
    shape->SetPosition(&position);
    VGA.getFrameBuffer()->drawShape(shape);
    shape->SetPosition(&saved);
}

void WOGConvPlayer::drawCloseUpFace(int mouth) {
    ConvFrame *frame = this->current_frame;
    this->drawFaceImage(0);
    if (frame->face_expression != 0 && frame->face_expression != 255) {
        this->drawFaceImage(frame->face_expression);
    }
    if (mouth > 0) {
        this->drawFaceImage(mouth);
    }
}
