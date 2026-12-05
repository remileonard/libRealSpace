//
//  WOGMission.h
//  libRealSpace
//
//  Mission de Wings of Glory (strike_commander_re/analysis/wings/README.md § 8, IMPL_WOG_VOL.md).
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGIntel.h"

// SCMission avec le fichier de mission (WOGMissionParser), le terrain (WOGArea) et l'avion du joueur de Wings of
// Glory. SCMission est une base virtuelle, comme pour PSMission : R4WOGMission la partage avec R4Mission.
class WOGMission : public virtual SCMission {
public:
    // nom d'objet de l'avion du joueur dans les fichiers de mission
    static const char *PLAYER_PLANE_MARK;
    // avion d'une mission lancée sans OP2MISN.IFF (149E4h de GLORY.EXE)
    static const char *DEFAULT_PLAYER_PLANE;

    WOGMission();
    WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache);
    void loadMission() override;
    void createAiPlane(SCMissionActors *actor) override;
    // objets de Wings of Glory (WOGEntity)
    RSEntity *createEntity() override;
    // l'avion d'un objet : WOGPlane, le modèle de vol d'EGLORY.EXE
    SCPlane *createPlane(MISN_PART *part);
    // la musique du vol de GLORY.EXE n'est pas lue : pas de musique (SCMission prend la banque 2 de RSMixer, la
    // musique de combat de Strike Commander, absente des fichiers de Wings of Glory)
    void startMusic() override;
    // profils de pilotes de Wings of Glory (WOGProf : ATRB de 10 octets, classe d'habileté)
    RSProf *LoadProfile(std::string name) override;
    // chunk TYPE de la mission : chargement des avions (WOGEntity::selectLoadout)
    uint8_t loadout_type{ 0 };
    // INTEL\INTEL.IFF de Wings of Glory
    WOGIntel wog_intel;
    // tables d'INTEL.IFF d'une mission de Wings of Glory ; nul pour une autre mission
    static WOGIntel *intelOf(SCMission *mission);

protected:
    // vitesses de l'IA de chaque avion, dans la structure JDYN lue par SCAIBrain et SCPilot : poursuite (INTEL.IFF,
    // selon la classe d'habileté), minimale = champ 31 de JDYN, croisière = champ 31 + 5 (QuickTurn, vol sur trajet)
    void applyIntel();

    void onMusicUpdate() override;

public:
    // PLCH → l'avion du joueur (bits 760 à 766 du déroulement, ou CAMEL) ; tout autre nom est rendu tel quel
    static std::string playerPlaneName(const std::string &name);
    // le fichier du cockpit d'un avion du joueur (PUP → PUPCKPT…) ; vide pour un autre avion
    static std::string cockpitName(const std::string &plane);
};
