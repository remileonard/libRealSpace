//
//  WOGEntity.h
//  libRealSpace
//
//  Objet de Wings of Glory : chunks JDYN (98 octets, 31 champs) et THRS (puissance en chevaux) de FORM DYNM, lus
//  comme le fait EGLORY.EXE (strike_commander_re/analysis/wings/IMPL_WOG_PHYSIQUE.md).
//
#pragma once
#include "../strike_commander/precomp.h"

// Chunk JDYN d'un avion de Wings of Glory, converti à la lecture en unités réelles (degrés, mètres, secondes, kg).
// Les numéros sont l'ordre des champs dans le chunk ; la lecture est JDYN_ReadChunkFields_7A24C (EGLORY.EXE).
struct WOGJDYN {
    // 1 : carburant (kg)
    float fuel_kg{ 0.0f };
    // 2 : consommation à pleine manette (kg/s)
    float fuel_burn_kg_s{ 0.0f };
    // 3 : huile (quantité pleine = 1) ; le moteur s'arrête à 0
    float oil{ 0.0f };
    // 4 : rangé en mémoire par le chargeur ; rôle non établi
    int32_t field4{ 0 };
    // 5 : frottement au sol (N), × 4 si cran ≤ 5, ÷ 2 au-dessus
    float ground_friction_n{ 0.0f };
    // 6 : écart maximal de vitesse de roulis par tic (°/s)
    float roll_rate_step_dps{ 0.0f };
    // 7 : vitesse de roulis maximale (°/s)
    float max_roll_rate_dps{ 0.0f };
    // 8 : incidence de décrochage (°)
    uint8_t stall_alpha_deg{ 0 };
    // 9 : calage d'aile affiché par l'écran de mise au point (« iaoa ») ; le calcul prend 2,25° fixes
    uint8_t wing_incidence_deg{ 0 };
    // 10 : vitesse verticale maximale au contact du sol (m/s)
    float ground_max_sink_ms{ 0.0f };
    // 11 : vitesse horizontale maximale au contact du sol (m/s)
    float ground_max_speed_ms{ 0.0f };
    // 12 : inclinaison maximale au sol (°)
    uint8_t ground_max_bank_deg{ 0 };
    // 13 : assiette à cabrer maximale au sol (°)
    uint8_t ground_max_nose_up_deg{ 0 };
    // 14 : assiette à piquer maximale au sol (°)
    uint8_t ground_max_nose_down_deg{ 0 };
    // 15 : vitesse de référence du roulis (m/s)
    float roll_reference_speed_ms{ 0.0f };
    // 16 : coefficient de traînée d'incidence (lu × 2,5)
    float incidence_drag_k{ 0.0f };
    // 17 : portance à incidence nulle
    float lift_at_zero{ 0.0f };
    // 18 : pente de portance (par degré)
    float lift_slope{ 0.0f };
    // 19 : incidence maximale commandée au manche (°)
    uint8_t max_alpha_command_deg{ 0 };
    // 20 : dérapage maximal commandé au palonnier (°)
    uint8_t max_beta_command_deg{ 0 };
    // 21 : facteur de charge maximal (G)
    uint8_t max_g{ 0 };
    // 22 : couple moteur, marge de roulis × manette (°/s)
    float torque_roll_margin{ 0.0f };
    // 23 : couple moteur, roulis × manette (°/s)
    float torque_roll{ 0.0f };
    // 24 : effet gyroscopique ajouté au tangage
    float gyroscopic{ 0.0f };
    // 25 : lacet induit par la vitesse de roulis, et terme de vrille
    float roll_yaw_coupling{ 0.0f };
    // 26 : roulis induit par la vitesse latérale (dièdre)
    float dihedral{ 0.0f };
    // 27 : assiette visée au sol à basse vitesse (°)
    float ground_attitude_deg{ 0.0f };
    // 28 : vitesse sous laquelle l'assiette au sol s'applique (m/s)
    float ground_attitude_speed_ms{ 0.0f };
    // 29 : rangé en mémoire par le chargeur ; rôle non établi
    float field29{ 0.0f };
    // 30 : vitesse à ne jamais dépasser (m/s)
    float never_exceed_speed_ms{ 0.0f };
    // 31 : vitesse de l'IA (m/s) : la manœuvre QuickTurn vise cette vitesse + 5 (× 3 pour un pilote d'habileté > 16),
    // le vol sur trajet (77F94) avance à cette vitesse + 5, et une manœuvre de reprise (85208) prend la main en dessous
    uint16_t ai_speed_ms{ 0 };
};

class WOGEntity : public RSEntity {
public:
    // taille du chunk JDYN de Wings of Glory
    static const size_t JDYN_SIZE = 98;

    WOGJDYN *wog_jdyn{ nullptr };
    // chunk THRS : puissance du moteur (chevaux)
    float horsepower{ 0.0f };

    // chargements de FORM WEAP (WeaponSystem_LoadStations_41DF0 d'EGLORY.EXE) : WPNS (mitrailleuses seules), WPNG
    // (bombes, attaque au sol), WPNB (fusées Prieur, ballons) ; même format que WPNS de Strike Commander
    std::vector<WEAPS *> weaps_standard;
    std::vector<WEAPS *> weaps_ground;
    std::vector<WEAPS *> weaps_balloon;

    ~WOGEntity();
    // TYPE de la mission : 0 → WPNS, 1 → WPNG (bombes), 2 → WPNB (fusées) ; WPNS si la liste demandée manque. Remplace weaps, lu par
    // InitLoadout.
    void selectLoadout(uint8_t missionType);

protected:
    void parseREAL_OBJT_JETP_WEAP(uint8_t *data, size_t size) override;
    void parseWPNG(uint8_t *data, size_t size);
    void parseWPNB(uint8_t *data, size_t size);
    void parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) override;
    void parseREAL_OBJT_JETP_DYNM_JDYN(uint8_t *data, size_t size) override;
};
