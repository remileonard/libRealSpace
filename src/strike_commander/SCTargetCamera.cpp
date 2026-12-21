#include "precomp.h"
#include "SCTargetCamera.h"

bool SCTargetCamera::s_debug = false;

void SCTargetCamera::activate(SCMissionActors *subject, SCMissionActors *target) {
    this->aimTarget = target;
    SCOrbitCamera::activate(subject, target);
}

Vector3D SCTargetCamera::aimPosition(const Vector3D &subjectPos) const {
    if (this->aimTarget == nullptr) {
        return subjectPos;
    }
    return SCOrbitCamera::actorPosition(this->aimTarget);
}

// Recule le long de l'axe visée->sujet (SCOrbitCamera::tick fait
// desiredPos = subjectPos - axis*dist, donc axis doit pointer DE la visée
// VERS le sujet pour que soustraire l'éloigne de la visée, de l'autre côté
// du sujet) plutôt que du nez du sujet : caméra, sujet (la cible verrouillée)
// et visée (le joueur) restent alignés, donc le joueur reste dans le cadre
// derrière/au-delà de la cible — reculer selon le nez de la cible pourrait
// la placer du mauvais côté et masquer le joueur avec la cible elle-même.
Vector3D SCTargetCamera::backwardAxis(const Vector3D &subjectPos) const {
    if (this->aimTarget == nullptr) {
        return SCOrbitCamera::backwardAxis(subjectPos);
    }
    Vector3D dir = subjectPos - SCOrbitCamera::actorPosition(this->aimTarget);
    if (dir.Length() < 0.001f) {
        return SCOrbitCamera::backwardAxis(subjectPos);
    }
    dir.Normalize();
    Vector3D axis = dir.transformPoint(this->orbit) * -1.0f;

    // desiredPos = subjectPos - axis*dist (SCOrbitCamera::tick), donc
    // desiredPos.y = subjectPos.y - axis.y*dist : un axis.y POSITIF fait
    // DESCENDRE la caméra sous l'altitude du sujet. Si la visée (le joueur)
    // est nettement plus haute que le sujet (la cible au sol), c'est
    // exactement ce qui arrive — la caméra s'enfonce sous le sol. On plafonne
    // axis.y à une petite valeur négative (pas 0) : la caméra reste toujours
    // un peu AU-DESSUS de l'altitude du sujet plutôt que pile dessus, ce qui
    // évite de raser visuellement le sol quand la cible y est posée. Le
    // plafond est une fraction de dist (déjà basé sur la taille du sujet),
    // pas une constante arbitraire, pour rester cohérent avec le reste.
    const float minUpwardAxisY = -0.1f;
    if (axis.y > minUpwardAxisY) {
        axis.y = minUpwardAxisY;
        axis.Normalize();
    }
    return axis;
}

const char *SCTargetCamera::debugLabel() const {
    return "[TARGET]";
}

bool SCTargetCamera::debugEnabled() const {
    return SCTargetCamera::s_debug;
}

float SCPadlockCamera::fov() const {
    return SCOrbitCamera::verticalFov(this->def->fov);
}

void SCPadlockCamera::activate(SCMissionActors *subject, SCMissionActors *target) {
    this->subject = subject;
    this->other = target;
    this->cam_pos = SCOrbitCamera::actorPosition(subject);
    printf("CAMERA: cible, derriere %s, vise %s, rayon %.1f m\n", subject->actor_name.c_str(), target->actor_name.c_str(), SCOrbitCamera::actorRadius(subject));
}

void SCPadlockCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    (void)dt;
    const float back_factor = 3.6f;
    const float side_factor = 1.0f;
    float radius = SCOrbitCamera::actorRadius(this->subject);
    Vector3D subject_pos = SCOrbitCamera::actorPosition(this->subject);
    Vector3D other_pos = SCOrbitCamera::actorPosition(this->other);
    Vector3D look = other_pos - subject_pos;
    look.Normalize();
    Vector3D right(-look.z, 0.0f, look.x);
    right.Normalize();
    Vector3D offset = right * (radius * side_factor) - look * (radius * back_factor);
    offset = SCOrbitCamera::aboveGround(this->area, subject_pos, this->cam_pos, offset, this->def->nearClip * 2.0f);
    this->cam_pos = subject_pos + offset;
    look = other_pos - this->cam_pos;
    look.Normalize();

    out_pos = this->cam_pos;
    out_aim = this->cam_pos + look * 10000.0f;
    out_up = Vector3D(0.0f, 1.0f, 0.0f);
}
