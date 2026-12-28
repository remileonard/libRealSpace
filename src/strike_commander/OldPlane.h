#pragma once

int mrandom(int maxr);
void gl_sincos(float a, float *b, float *c);

static float ro[75] = {
    .0023081f,                                                  /* 1000 feet	*/
    .0022409f,  .0021752f,  .0021110f,  .0020482f,              /* 5000 feet	*/
    .0019869f,  .0019270f,  .0018685f,  .0018113f,  .0017556f,  /* 10000 feet	*/
    .0017011f,  .0016480f,  .0015961f,  .0015455f,  .0014962f,  /* 15000 feet	*/
    .0014480f,  .0014011f,  .0013553f,  .0013107f,  .0012673f,  /* 20000 feet	*/
    .0012249f,  .0011836f,  .0011435f,  .0011043f,  .0010663f,  /* 25000 feet	*/
    .0010292f,  .00099311f, .00095801f, .00092387f, .00089068f, /* 30000 feet	*/
    .00085841f, .00082704f, .00079656f, .00076696f, .00073820f, /* 35000 feet	*/
    .00071028f, .00067800f, .00064629f, .00061608f, .00058727f, /* 40000 feet	*/
    .00055982f, .00053365f, .00050871f, .00048493f, .00046227f, /* 45000 feet	*/
    .00044067f, .00042008f, .00040045f, .00038175f, .00036391f, /* 50000 feet	*/
    .00034692f, .00033072f, .00031527f, .00030055f, .00028652f, /* 55000 feet	*/
    .00027314f, .00026039f, .00024824f, .00023665f, .00022561f, /* 60000 feet	*/
    .00021508f, .00020505f, .00019548f, .00018336f, .00017767f, /* 65000 feet	*/
    .00016938f, .00016148f, .00015395f, .00014678f, .00013993f, /* 70000 feet	*/
    .00013341f, .00012719f, .00012126f, .00011561f, .00011022f, /* 75000 feet	*/
};

class OldPlane : public SCPlane {
    friend class DebugStrike;
    friend class R4DebugFlight;

protected:
    float ELEVF_CSTE{0.0f};
    float ROLLFF_CSTE{0.0f};
    float LminDEF{0.0f};
    float LmaxDEF{0.0f};
    float fuel_rate{0.0f};
    float gefy{0.0f};
    float Splf{0.0f};
    float Spdf{0.0f};
    float fuel_weight{0.0f};
    float ipi_AR{0.0f};
    float ELEVF{0.0f};
    float ROLLF{0.0f};
    /* TRUE if wing g-limit is hit	*/
    short g_limit{0};
    /* upper limit on engines	*/
    short max_throttle{0};
    /* lower limit on engines	*/
    short min_throttle{0};
    /* minimum lift-up speed fps	*/
    short MIN_LIFT_SPEED{0};
    int nocrash{1};
    uint32_t last_time{0};
    uint32_t last_tick{0};

    void initFlightModel();
    int report_card(int descent, float roll, int vx, int vz, int wheels);
    float fuel_consump(float f, float b);

    void updatePosition() override;
    void updateAcceleration() override;
    void updateVelocity() override;
    void updateForces() override;
    void updateSpeedOfSound() override;
    void checkStatus() override;
    void computeLift() override;
    void computeDrag() override;
    void computeGravity() override;
    void computeThrust() override;
    void processInput() override;
    void updatePlaneStatus() override;
    void onPlaneWreck(const PlaneWreckEvent &event) override;

public:
    float mcc{0.0f};
    float mratio{0.0f};
    float ie_pi_AR{0.0f};
    float Cdp{0.0f};
    float s{0.0f};
    float b{0.0f};
    float W{0.0f};
    float Mthrust{0.0f};
    float gravity_drag_force {0.0f};
    float lift_drag_force {0.0f};
    /* max and min coefficient of lift	*/
    float max_cl{0.0f};
    float min_cl{0.0f};
    /* wing angle tilt due to flaps		*/
    float tilt_factor{0.0f};
    float drag{0.0f};
    float uCl{0.0f};
    float Cl{0.0f};
    float Cdc{0.0f};
    float kl{0.0f};
    /* ground effect, ro/2*Vz*s		*/
    float qs{0.0f};
    float ro2{0.0f};
    float lift{0.0f};

    OldPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, MISN_PART *part);
    ~OldPlane();
    void init() override;
    void Simulate() override;
};
