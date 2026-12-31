#include "PSLandingOfficer.h"

PSLandingOfficer::PSLandingOfficer(PSEntity *entity, SCMissionActors *carrier, SCMissionActors *pilot) {
    this->entity = entity;
    this->carrier = carrier;
    this->pilot = pilot;
}

// Repère du navire : x = droite, y = haut, z = arrière.
Vector3D PSLandingOfficer::toShip(Vector3D world) {
    float heading = (float)this->carrier->object->azymuth * (float)M_PI / 180.0f;
    return Vector3D(world.x * cosf(heading) + world.z * sinf(heading), world.y, world.z * cosf(heading) - world.x * sinf(heading));
}

Vector3D PSLandingOfficer::standPosition() {
    float heading = (float)this->carrier->object->azymuth * (float)M_PI / 180.0f;
    const Vector3D &stand = this->entity->officer_data.stand;
    Vector3D offset(stand.x * cosf(heading) - stand.z * sinf(heading), stand.y, stand.x * sinf(heading) + stand.z * cosf(heading));
    return this->carrier->object->position + offset;
}

// Au-delà de 1000 m : écart de direction avec la pente d'approche. En deçà : écart de cap.
PSLandingOfficer::Signal PSLandingOfficer::chooseSignal() {
    const PSEntity::LandingOfficerData &data = this->entity->officer_data;
    const float to_rad = (float)M_PI / 180.0f;
    SCPlane *plane = this->pilot->plane;
    Vector3D offset = this->toShip(Vector3D(plane->x, plane->y, plane->z) - this->carrier->object->position);
    this->distance = offset.Length();
    Vector3D direction = offset - static_cast<PSEntity *>(this->carrier->object->entity)->deck_point_a;
    direction.Normalize();
    Vector3D path = data.path;
    path.Normalize();
    Vector3D gap = direction - path;
    float height_gap = fabsf(gap.y);
    float side_gap = fabsf(gap.x);
    float limit = sinf(data.glide_deg * to_rad);
    float wave_off = sinf(WAVE_OFF_DEG * to_rad);
    Signal chosen = this->signal;
    if (height_gap > wave_off || side_gap > wave_off) {
        chosen = SIGNAL_WAVE_OFF;
    }
    if (this->distance > data.range) {
        float cosine = (std::max)(-1.0f, (std::min)(1.0f, direction.x * path.x + direction.y * path.y + direction.z * path.z));
        if (acosf(cosine) < data.glide_deg * to_rad) {
            return SIGNAL_GOOD;
        }
        if (height_gap > limit && height_gap > side_gap) {
            return gap.y > 0.0f ? SIGNAL_HIGH : SIGNAL_LOW;
        }
        if (side_gap > limit) {
            return gap.x < 0.0f ? SIGNAL_LEFT : SIGNAL_RIGHT;
        }
        return chosen;
    }
    float turn = remainderf((float)this->carrier->object->azymuth - (360.0f - plane->yaw / 10.0f), 360.0f);
    if (turn > data.heading_deg) {
        return SIGNAL_LEFT;
    }
    return chosen;
}

void PSLandingOfficer::update() {
    if (this->pilot == nullptr || this->pilot->plane == nullptr) {
        return;
    }
    Signal previous = this->signal;
    this->signal = this->chooseSignal();
    if (this->signal != previous) {
        printf("OFFICIER: %s#%d, signal %d (%s), avion a %.0f m\n", this->carrier->actor_name.c_str(), this->carrier->actor_id, (int)this->signal, signalName(this->signal), this->distance);
    }
}

const char *PSLandingOfficer::signalName(Signal signal) {
    switch (signal) {
    case SIGNAL_GOOD:
        return "bonne approche";
    case SIGNAL_LOW:
        return "trop bas";
    case SIGNAL_WAVE_OFF:
        return "remettre les gaz";
    case SIGNAL_LEFT:
        return "trop a gauche";
    case SIGNAL_RIGHT:
        return "trop a droite";
    case SIGNAL_HIGH:
        return "trop haut";
    }
    return "?";
}

// Image face à la caméra, les pieds sur le pont. Sa taille suit la distance entre l'avion et le navire : le signal reste
// lisible de loin.
void PSLandingOfficer::render() {
    size_t image = (size_t)this->signal;
    if (this->carrier->is_hidden || this->distance <= 0.0f || this->entity->images_set.empty() || image >= this->entity->animations.size()) {
        return;
    }
    SCRenderer &renderer = SCRenderer::getInstance();
    Texture *texture = this->entity->animations[image];
    if (this->textures.find((int)image) == this->textures.end()) {
        this->textures[(int)image] = renderer.createTexture((int)texture->width, (int)texture->height, texture->data, false);
    }
    RLEShape *shape = this->entity->images_set[0]->shapes[image + 1];
    float scale = this->distance * SIZE_PER_METRE / IMAGE_RADIUS;
    Vector3D feet = this->standPosition();
    Vector3D look = renderer.camera.getPosition() - feet;
    look.Normalize();
    Vector3D world_up(0.0f, 1.0f, 0.0f);
    Vector3D right = world_up.CrossProduct(&look);
    right.Normalize();
    Vector3D up = look.CrossProduct(&right);
    Vector3D left_side = right * (-(float)shape->GetLeft() * scale);
    Vector3D right_side = right * ((float)(shape->GetWidth() - shape->GetLeft()) * scale);
    Vector3D top = up * ((float)shape->GetTop() * scale);
    Vector3D bottom = up * (-(float)shape->GetBottom() * scale);
    Vector3D corners[4] = {
        feet + left_side + top,
        feet + right_side + top,
        feet + right_side + bottom,
        feet + left_side + bottom
    };
    const float u[4] = {
        0.0f,
        1.0f,
        1.0f,
        0.0f
    };
    const float v[4] = {
        0.0f,
        0.0f,
        1.0f,
        1.0f
    };
    const int order[6] = {
        0,
        1,
        2,
        0,
        2,
        3
    };
    EffectVertex vertices[6];
    for (int i = 0; i < 6; i++) {
        int corner = order[i];
        vertices[i] = { corners[corner].x, corners[corner].y, corners[corner].z, u[corner], v[corner], 1.0f, 1.0f, 1.0f, 1.0f };
    }
    renderer.drawTriangles(vertices, 6, this->textures[(int)image], BlendMode::Alpha, false);
}
