#pragma once
#include "../strike_commander/precomp.h"
#include "PSMission.h"
#include "PSCockpit.h"

class PSStrike : public virtual SCStrike {
protected:
public:
    PSStrike();
    ~PSStrike();
    void setMission(char const *missionName) override;
    void start(void) override;
    SCCockpit *createCockpit() override;
    SCVirtualCockpit *createVirtualCockpit(SCCockpit *cockpit) override;
    void firePrimary() override;
    void selectNextWeapon() override;
    void keyEject() override;
    void endMission() override;
    void selectFirstWeapon();
    void placePlayer() override;
    SCMission *createMission(char const *missionName) override;
    SCFlightOptions *createFlightOptions() override;
    void refreshFlightSettings() override;
    void refreshGraphicSettings();
    bool isPilotSeatView();
    void keyInfiniteAmmoToggle() override;
    void keyMfdWeapons() override;
    void keyWeaponModeToggle() override;
    void keyTargetNearest() override;
    void keyMfdRadar() override;
    void keyToggleBrakes() override;
    void keyLandingGear() override;
    void keyToggleFlaps() override;
    void keyThrottleUp() override;
    void keyThrottleDown() override;
    void keyViewBehind() override;
    void keyViewExternal() override;
    void keyViewTarget() override;
    void keyLookForward() override;
    void afterCameraPlaced() override;
    void renderWorld() override;
    void renderLandingOfficers();
    void afterCockpitSceneRendered() override;
    PSMissionActorsTurret *gunnerTurret();
    void leaveTurret();
    void steerTurret();
    void keyViewWeapons() override;
    void keyMfdTargetCamera() override;
    void keySpecKey1() override;
    void afterInput() override;
    void viewNextObject(bool on_ground);
    void showViewedObject(SCMissionActors *actor);
    bool toggleCamera(int option, const char *name);
    void cycleTarget(int direction, bool friends);
    void showStatus(const std::string &text);
    bool isSystemLost(const char *name);
    bool hasTargetLock() override { return false; }

private:
    PSMissionActorsTurret *manned_turret{ nullptr };
};