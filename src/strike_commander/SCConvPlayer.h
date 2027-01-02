//
//  SCConvPlayer.h
//  libRealSpace
//
//  Created by Fabien Sanglard on 1/31/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#pragma once
#include "../realspace/ConvAssetManager.h"
#include "../realspace/ConvData.h"
#include "../realspace/RSGameflow.h"

class SCConvPlayer;
class ConvFrame {

public:
    ~ConvFrame();
    RSFont *font{nullptr};
    char *text{nullptr};
    std::string sentence;
    uint8_t textColor;
    uint8_t conversationID{0};
    enum ConvMode { CONV_WIDE, CONV_CLOSEUP, CONV_WINGMAN_CHOICE, CONV_CONTRACT_CHOICE, CONV_SHOW_TEXT };
    ConvMode mode;

    enum FacePos { FACE_DEF = 0x0, FACE_LEFT = 0x82, FACE_RIGHT = 0xBE, FACE_CENTER = 0xA0 };
    FacePos facePosition;
    uint8_t face_expression;
    Point2D face_position{};
    // If we are in a wide of chose wingman mode
    std::vector<CharFigure *> participants;
    std::vector<Point2D> participant_positions;
    bool group_scene{false};
    int talker{-1};
    std::string lip_text;
    int figure_palette{-1};
    uint32_t duration{0};
    bool game_positions{false};
    bool cd_format{false};
    std::vector<int16_t> voice_mouths;
    int voice_index{-1};
    int voice_mouth{-1};
    std::string *sound_file_name{nullptr};
    // If we are in close up mode
    CharFace *face{nullptr};
    int8_t facePaletteID;
    bool do_not_add{false};
    std::vector<RLEShape *> *bgLayers{nullptr};
    std::vector<uint8_t *> *bgPalettes{nullptr};
    std::vector<int16_t> *bgYs{nullptr};
    std::vector<uint8_t> pilots;
    int choice{-1};
    uint32_t choice_time{0};

    uint32_t creationTime; // Used to check when a frame expires.

    inline void SetExpired(bool exp) { this->expired = exp; }
    inline bool IsExpired(void) { return this->expired; }
    void setGroupShot(const ConvRecord &record);
    void addFigure(const ConvRecord &record);
    void setTalk(const ConvRecord &record);
    void copyScene(const ConvFrame *previous);
    void setNarration(const ConvRecord &record);
    void setCloseUp(const ConvRecord &record);
    void setSentence(const ConvRecord &record);
    void copyCloseUp(const ConvFrame *previous);
    int yes_no_path{0}; // current path taken for yes/no choice
protected:
    bool expired;
    SCState &GameState = SCState::getInstance();
    ConvAssetManager &ConvAssets = ConvAssetManager::getInstance();
};

class SCConvPlayer : public IActivity, public Creatable<SCConvPlayer> {
protected:
    int32_t conversationID;
    bool initialized;
    ByteStream conv;
    size_t size;  // In bytes
    uint8_t *end; // In bytes
    RSFont *font{nullptr};
    uint8_t wing_screen{0};
    uint8_t wing_number{0};
    PakArchive convPak;
    PakArchive convPals;
    std::vector<uint8_t *> unpacked_convs;
    void releaseFrames(void);
    ConvFrame *current_frame{nullptr};

    virtual void CheckFrameExpired(void);
    virtual void SetArchive(PakEntry *conv);
    void buildFrames(const std::vector<ConvRecord> &records, ConvFormat format);
    size_t buildGroupShot(const std::vector<ConvRecord> &records, size_t index, ConvFormat format);
    ConvFrame *newFrame(void);
    void addFrame(ConvFrame *frame);
    virtual void pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record);
    virtual void applyGroupPalette(void);
    virtual void drawGroupScene(void);
    void applyFacePalette(void);
    virtual void startVoice(void);
    // virtuelle : WOGConvPlayer (Wings of Glory) dessine la tête, l'image de base et la bouche seulement
    virtual void drawCloseUpFace(int mouth);
    void drawCloseUp(bool lips);
    uint32_t blink_tick{0};
    bool blinking{false};
    void selectWing(const ConvRecord &record);
    // Écran de choix de l'équipier : le joueur, puis chaque pilote de candidates, dans l'ordre des numéros.
    void setWingmanChoice(ConvFrame *frame, const std::vector<uint8_t> &candidates);
    // Pilotes proposés par une commande de choix de l'équipier (CHOOSE_WINGMAN : ceux de l'escadre).
    virtual std::vector<uint8_t> wingmanCandidates(uint8_t command);
    // Commande sans traitement ici ; un autre jeu y ajoute les siennes. Renvoie la scène à jouer, ou nullptr.
    virtual ConvFrame *buildOtherCommand(const ConvRecord &record);
    // Prénoms et figures des pilotes, par numéro (0 = le joueur) ; emplacement de l'écran de choix d'un pilote.
    virtual const std::vector<std::string> &pilotNames(void);
    virtual const std::vector<std::string> &pilotFigures(void);
    virtual uint8_t pilotSlot(uint8_t pilot);
    std::string pilotWingmanName(uint8_t pilot);
    void answerQuestion(bool accepted);
    int layerOffset(size_t index);
    void runChoice(void);
    void clearZones(void);
    void addContractChoiceZones(void);
    void addWingmanZones(ConvFrame *frame);
    void prepareZones(void);
    SCZone *CheckZones(void);
    std::vector<uint8_t> wing_pilots;
    WingType wing_type{WingType::CHOSEN_ONLY};
    std::vector<uint8_t> wing_order;
    size_t wingOrderIndex(uint8_t pilot, size_t skip);
    std::string wingOrderName(size_t index);
    std::string speakerName(uint8_t speaker);
    void applyWingType(uint8_t pilot);
    virtual void DrawText(void);
    // une ligne de texte déjà coupée, centrée sur l'écran
    virtual void drawTextLine(const std::string &line, int y);
    // nombre d'images de visage jouées en elapsed ms (10 par seconde)
    virtual uint32_t faceImages(uint32_t elapsed);
    virtual std::string expandTextCodes(const std::string &raw);
    int txt_color{0};
    SCState &GameState = SCState::getInstance();
public:
    std::vector<SCZone *> zones;
    std::vector<ConvFrame *> conversation_frames;
    SCConvPlayer();
    ~SCConvPlayer();

    // nombre de bouches lues dans un texte de gros plan
    static uint32_t countMouths(const std::string &text);
    void init();
    void runFrame(void);
    void SetID(int32_t id);
    virtual void focus(void);
    void clicked(void *none, uint8_t id);
    void selectWingMan(void *none, uint8_t id);
};
