//
//  SCManeuver.h
//  libRealSpace
//
//  Une manœuvre de l'IA, comme Control du jeu (Pilot::makeControl, pickManoeuvre) : elle se note au tirage (check), démarre
//  si elle gagne (start) et pilote à chaque tick (update). SCAIBrain::makeManeuver la fabrique par son numéro, la table des
//  places du tirage (slots) la porte avec son poids lu dans MVRS. La classe de base est la manœuvre sans effet (numéros 8 à
//  12, 21, inconnus) : note 0, démarrage commun, fin au premier tick.
//
#pragma once
#include <cstdint>
#include <string>

class SCAIBrain;
class SCMissionActors;

class SCManeuver {
public:
    SCManeuver(SCAIBrain *brain, int id);
    virtual ~SCManeuver() = default;
    // note de 0 à 9, 10 = urgence ; 0 = pas candidate
    virtual int check(SCMissionActors *target);
    virtual void start(SCMissionActors *target, uint8_t level);
    // false quand la manœuvre est finie
    virtual bool update();
    int id;
    // nombre de victoires répétées au tirage (champ +02 de Control) : augmenté au démarrage de 1 à 6 et 13, remis à 0
    // quand la manœuvre est notée mais battue
    int uses{ 0 };
    // état commun : minuteur, phase, raison de la dernière fin, cible et niveau de réaction du démarrage
    float timer{ 2.0f };
    int phase{ 0 };
    const char *end_reason{ "" };
    SCMissionActors *target{ nullptr };
    uint8_t level{ 0 };
    // les champs propres à la manœuvre, pour les débogueurs
    virtual std::string describe();

protected:
    SCAIBrain *brain;
};

// une place du tirage : la manœuvre et son poids lu dans MVRS
struct SCManeuverSlot {
    SCManeuver *maneuver;
    int8_t weight;
};
