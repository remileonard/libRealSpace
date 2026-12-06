#include "PSConvplayer.h"
#include "PSConvAssetManager.h"

PSConvPlayer::PSConvPlayer() {
}

PSConvPlayer::~PSConvPlayer() {
}

void PSConvPlayer::SetArchive(PakEntry *convPakEntry) {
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
    PSConvData script(convPakEntry->data, convPakEntry->size, this->conversationID);
    script.parse();
    this->commanders = script.commanders();
    this->frame_commanders.clear();
    this->buildFrames(script.records(), ConvFormat::Floppy);
    initialized = true;
}

void PSConvPlayer::applyGroupPalette(void) {
    VGA.setPalette(&this->palette);
}

void PSConvPlayer::pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record) {
    SCConvPlayer::pushFrame(frame, records, record);
    auto found = this->commanders.find(record.offset);
    if (found != this->commanders.end()) {
        this->frame_commanders[frame] = found->second;
    }
}

// image qui couvre l'écran (en-tête 0 à 319 x 0 à 199), placée comme un élément de décor
void PSConvPlayer::drawFullScreenImage(RLEShape *shape) {
    if (shape == nullptr) {
        return;
    }
    Point2D saved = shape->position;
    Point2D position;
    position.x = -shape->GetLeft();
    position.y = CONV_TOP_BAR_HEIGHT + 1 - shape->GetTop();
    shape->SetPosition(&position);
    VGA.getFrameBuffer()->drawShape(shape);
    shape->SetPosition(&saved);
}

// PointerLayer_Draw_62EF2 : la baguette (PointerLayer_DrawStick_630DA), l'image 0, puis l'image courante. Scène à 10
// images par seconde (LayerGroup_Construct_66650) : l'image courante avance d'une étape toutes les 6 tics
// (PointerLayer_Advance_62F57) et reste sur la dernière.
void PSConvPlayer::drawCommander(const PSConvData::Commander &commander) {
    std::vector<Point2D> &hand_points = static_cast<PSConvAssetManager &>(ConvAssetManager::getInstance()).pointer.hand_points;
    CharFigure *figure = ConvAssetManager::getInstance().GetFigure(PSGameState.getFlag(2128) != 0 ? "yucmndr" : "commndr");
    if (figure == nullptr || figure->appearances == nullptr) {
        return;
    }
    uint32_t ticks = (SDL_GetTicks() - this->current_frame->creationTime) * 60 / 1000;
    size_t last = commander.images.size() - 1;
    size_t step = (std::min)((size_t)(ticks / 6), last);
    uint16_t image = commander.images[step];
    int top = CONV_TOP_BAR_HEIGHT + 1;
    if (image < hand_points.size() && commander.images[last] < hand_points.size()) {
        Point2D hand = hand_points[image];
        Point2D last_hand = hand_points[commander.images[last]];
        int end_x = commander.x;
        int end_y = commander.y;
        if (step != last) {
            end_x = hand.x - std::abs(last_hand.x - commander.x);
            end_y = hand.y - std::abs(last_hand.y - commander.y);
        }
        VGA.getFrameBuffer()->line(hand.x, hand.y + top, end_x, end_y + top, 15);
    }
    // image n du jeu = entrée n + image_offset du jeu d'images (entrée 0 vide quand il porte une palette)
    this->drawFullScreenImage(figure->appearances->GetShape(figure->image_offset));
    this->drawFullScreenImage(figure->appearances->GetShape(image + figure->image_offset));
}

void PSConvPlayer::drawGroupScene(void) {
    SCConvPlayer::drawGroupScene();
    auto found = this->frame_commanders.find(this->current_frame);
    if (found == this->frame_commanders.end()) {
        return;
    }
    this->drawCommander(found->second);
    for (size_t i = 0; i < CONV_TOP_BAR_HEIGHT + 1; i++) {
        VGA.getFrameBuffer()->fillLineColor(i, 0x00);
    }
    for (size_t i = 0; i < CONV_BOTTOM_BAR_HEIGHT; i++) {
        VGA.getFrameBuffer()->fillLineColor(199 - i, 0x00);
    }
}
