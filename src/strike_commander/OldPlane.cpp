#include "precomp.h"

/**
 * \brief Computes sine and cosine of angle a, given in 10th of degree.
 *
 * \param a angle in 10th of degree.
 * \param b pointer to float where the sine of a will be stored (if not null).
 * \param c pointer to float where the cosine of a will be stored (if not null).
 */
void gl_sincos(float a, float *b, float *c) {
    if (b != NULL) {
        *b = sinf(tenthOfDegreeToRad(a));
    }
    if (c != NULL) {
        *c = cosf(tenthOfDegreeToRad(a));
    }
}

/**
 * Constructor for OldPlane.
 *
 * @param LmaxDEF the maximum lift coefficient.
 * @param LminDEF the minimum lift coefficient.
 * @param Fmax the maximum flap deflection.
 * @param Smax the maximum spoiler deflection.
 * @param ELEVF_CSTE the elevator rate in degrees per second.
 * @param ROLLFF_CSTE the roll rate in degrees per second.
 * @param s the wing span.
 * @param W the plane weight.
 * @param fuel_weight the fuel weight.
 * @param Mthrust the maximum thrust.
 * @param b the wing aspect ratio.
 * @param ie_pi_AR the inverse of the aspect ratio times pi.
 * @param MIN_LIFT_SPEED the minimum lift speed.
 * @param area the terrain area.
 * @param part the mission object: entity and initial position.
 */
OldPlane::OldPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, MISN_PART *part) : SCPlane(area, part) {
    this->LmaxDEF = LmaxDEF;
    this->LminDEF = LminDEF;
    this->Fmax = Fmax;
    this->Smax = Smax;
    this->ELEVF_CSTE = ELEVF_CSTE;
    this->ROLLFF_CSTE = ROLLFF_CSTE;
    this->s = s;
    this->W = W;
    this->fuel_weight = fuel_weight;
    this->Mthrust = Mthrust;
    this->b = b;
    this->ie_pi_AR = ie_pi_AR;
    this->MIN_LIFT_SPEED = MIN_LIFT_SPEED;
    this->last_time = SDL_GetTicks();
    this->last_tick = 0;
    this->ro2 = .5f * ro[0];
    this->initFlightModel();
}

OldPlane::~OldPlane() {
}

void OldPlane::init() {
    SCPlane::init();
    this->initFlightModel();
}

void OldPlane::initFlightModel() {
    /* elevator rate in degrees/sec	*/
    this->ELEVF = this->ELEVF_CSTE * 10.0f / (20.0f * 400.0f);
    /* roll rate (both at 300 mph)	*/
    this->ROLLF = this->ROLLFF_CSTE * 10.0f / (30.0f * 400.0f);
    /* coefficient of parasitic drag*/
    this->Cdp = .015f;
    /* 1.0 / pi * wing Aspect Ratio	*/
    this->ipi_AR = 1.0f / ((float)M_PI * this->b * this->b / this->s);
    /* 1.0 / pi * AR * efficiency	*/
    this->ie_pi_AR = this->ipi_AR / this->ie_pi_AR;
    this->Lmax = this->LmaxDEF * this->gravity;
    this->Lmin = this->LminDEF * this->gravity;
    this->Cdp *= 2.0;
    this->fuel = 100 << 7;
    this->gefy = .7f * this->b;
    this->tilt_factor = 0.17f;
    this->inverse_mass = G_ACC / (this->W + this->fuel / 12800.0f * this->fuel_weight);
}

void OldPlane::Simulate() {
    int itemp;
    float elevtemp = 0.0f;

    uint32_t current_time = SDL_GetTicks();
    uint32_t elapsed_time = (current_time - this->last_time) / 1000;
    int newtps = 0;
    if (elapsed_time > 1) {
        uint32_t ticks = this->tick_counter - this->last_tick;
        newtps = ticks / elapsed_time;
        this->last_time = current_time;
        this->last_tick = this->tick_counter;
        if (newtps > this->tps / 2) {    
            this->tps = newtps;
        }
    }
    this->fps_knots = this->tps * (3600.0f / 6082.0f);

    this->computeGravity();
    this->processInput();
    this->updatePosition();
    this->updateSpeedOfSound();
    this->checkStatus();
    this->computeLift();
    this->computeThrust();
    this->computeDrag();
    this->updateForces();
    this->updateAcceleration();
    this->updateVelocity();
    this->updatePlaneStatus();
    
    if (this->thrust > 0) {
        itemp = this->thrust;
    } else {
        itemp = -this->thrust;
    }
    if (this->tick_counter % (100 * TPS) == 1) {
        this->fuel_rate = fuel_consump(this->Mthrust, this->W);
        this->fuel -= (int)(itemp * this->fuel_rate);
        this->inverse_mass = G_ACC / (this->W + this->fuel / 12800.0f * this->fuel_weight);
    }
    if (this->wheels) {
        this->wheel_anim --;
        if (this->wheel_anim == 0) {
            this->wheel_index ++;
            if (this->wheel_index > 5) {
                this->wheel_index = 5;
            }
            this->wheel_anim = 10;
        }
    } else {
        if (this->wheel_index>=1) {
            this->wheel_anim --;
            if (this->wheel_anim == 0) {
                this->wheel_index --;
                if (this->wheel_index < 1) {
                    this->wheel_index = 0;
                }
                this->wheel_anim = 10;
            }
        } else {
            this->wheel_index = 0;
        }
        
    }
    for (auto sim_obj: this->weaps_object) {
        sim_obj->Simulate(this->tps);
    }
    // remove dead objects
    for (auto sim_obj: this->weaps_object) {
        if (!sim_obj->alive) {
            this->pilot->mission->keepRemovedWeapon(sim_obj);
        }
    }
    this->weaps_object.erase(std::remove_if(this->weaps_object.begin(), this->weaps_object.end(), [](SCSimulatedObject *obj) {
        return obj->alive == false;
    }), this->weaps_object.end());
    this->object->entity->position.x = this->x;
    this->object->entity->position.y = this->y;
    this->object->entity->position.z = this->z;
    this->updateSmoke();
    this->updateEngineSound();
    this->tick_counter++;
    this->azimuthf = this->yaw;
    this->elevationf = this->pitch;
    this->twist = this->roll;
}

void OldPlane::updatePlaneStatus() {
    this->airspeed = -(int)(this->fps_knots * this->vz);
    this->climbspeed = (short)(this->tps * (this->y - this->last_py));
    this->g_load = (this->lift_force*this->inverse_mass) / this->gravity;
    this->ax = this->acceleration.x;
    this->ay = this->acceleration.y;
    this->az = this->acceleration.z;
}

void OldPlane::updatePosition() {
    float temp{0.0f};
    
    this->ptw.Identity();
    this->ptw.translateM(this->x, this->y, this->z);

    this->ptw.rotateM(tenthOfDegreeToRad(this->yaw), 0, 1, 0);
    this->ptw.rotateM(tenthOfDegreeToRad(this->pitch), 1, 0, 0);
    this->ptw.rotateM(tenthOfDegreeToRad(this->roll), 0, 0, 1);
    
    this->ptw.translateM(this->vx/3.2808399f, this->vy/3.2808399f, this->vz/3.2808399f);
    if (round(this->yaw_speed) != 0)
        this->ptw.rotateM(tenthOfDegreeToRad(roundf(this->yaw_speed)), 0, 1, 0);
    if (round(this->pitch_speed) != 0)
        this->ptw.rotateM(tenthOfDegreeToRad(roundf(this->pitch_speed)), 1, 0, 0);
    if (round(this->roll_speed) != 0)
        this->ptw.rotateM(tenthOfDegreeToRad((float)this->roll_speed), 0, 0, 1);

    temp = 0.0f;
    this->m_old_pitch = this->pitch;
    this->pitch = (-asinf(this->ptw.v[2][1]) * 180.0f / (float)M_PI) * 10;
    this->m_pitch_var = this->m_old_pitch - this->pitch;

    float ascos = 0.0f;

    temp = cosf(tenthOfDegreeToRad(this->pitch));

    if (temp != 0.0) {

        float sincosas = this->ptw.v[2][0] / temp;

        if (sincosas > 1) {
            sincosas = 1.0f;
        } else if (sincosas < -1) {
            sincosas = -1;
        }
        this->m_old_yaw = this->yaw;
        this->yaw = asinf(sincosas) / (float)M_PI * 1800.0f;
        if (this->ptw.v[2][2] < 0.0) {
            /* if heading into z	*/
            this->yaw = 1800 - this->yaw;
        }
        if (this->yaw < 0) {
            /* then adjust		*/
            this->yaw += 3600;
        }
        this->m_yaw_var = this->m_old_yaw - this->yaw;
        float a = this->ptw.v[0][1] / temp;
        if (a > 1.0f) {
            a = 1.0f;
        } else if (a < -1.0f) {
            a = -1.0f;
        }
        this->roll = (asinf(a) / (float)M_PI) * 1800.0f;
        if (this->ptw.v[1][1] < 0.0) {
            /* if upside down	*/
            this->roll = 1800.0f - this->roll;
        }
        if (this->roll < 0) {
            this->roll += 3600.0f;
        }
    }
    /* save last position	*/
    this->last_px = this->x;
    this->last_py = this->y;
    this->last_pz = this->z;
    this->x = this->ptw.v[3][0];
    this->y = this->ptw.v[3][1];
    this->z = this->ptw.v[3][2];

    this->groundlevel = this->area->getY(this->x, this->z) + this->ground_clearance;
    
    this->incremental.Identity();
    if (this->roll_speed)
        this->incremental.rotateM(tenthOfDegreeToRad((float)-this->roll_speed), 0, 0, 1);
    if (this->pitch_speed)
        this->incremental.rotateM(tenthOfDegreeToRad(-this->pitch_speed), 1, 0, 0);
    if (this->yaw_speed)
        this->incremental.rotateM(tenthOfDegreeToRad(-this->yaw_speed), 0, 1, 0);
    this->incremental.translateM(this->vx, this->vy, this->vz);

    this->vx = this->incremental.v[3][0];
    this->vy = this->incremental.v[3][1];
    this->vz = this->incremental.v[3][2];

    this->forward = {
        -this->ptw.v[2][0],
        -this->ptw.v[2][1],
        -this->ptw.v[2][2],
    };
    this->position = {
        this->x,
        this->y,
        this->z
    };
}

void OldPlane::processInput() {
    int itemp {0};
    float temp {0.0f};
    float elevtemp{0.0f};
    int DELAY = this->tps/4;
    float DELAYF = this->tps/4.0f;

    /* tenths of degrees per tick	*/
    this->rollers = (this->ROLLF * ((this->control_stick_x + 8) >> 4));
    /* delta */
    itemp = (int)(this->rollers * this->vz - this->roll_speed);
    if (itemp != 0) {
        if (itemp >= DELAY || itemp <= -DELAY) {
            itemp /= DELAY;
        } else {
            itemp = itemp > 0 ? 1 : -1;
        }
    }
    if (this->wing_stall > 0) {
        itemp >>= this->wing_stall;
        itemp += mrandom(this->wing_stall << 3);
    }
    this->roll_speed += itemp;
    this->elevator = -1.0f * (this->ELEVF * ((this->control_stick_y + 8) >> 4));
    itemp = (int)(this->elevator * this->vz + this->vy - this->pitch_speed);
    elevtemp = this->elevator * this->vz + this->vy - this->pitch_speed;
    if (itemp != 0) {
        if (itemp >= DELAY || itemp <= -DELAY) {
            itemp /= DELAY;
        } else {
            itemp = itemp > 0 ? 1 : -1;
        }
    }
    if (this->wing_stall > 0) {
        itemp >>= this->wing_stall;
        elevtemp = elevtemp / powf(2, this->wing_stall);
        itemp += mrandom(this->wing_stall * 2);
        elevtemp += mrandom(this->wing_stall * 2);
    }
    this->pitch_speed += itemp;

    float max_turnrate = 0.0f;
    max_turnrate = 600.0f / tps;
    temp = this->rudder * this->vz - (4.0f) * this->vx;
    if (this->on_ground) {
        itemp = (int)(16.0f * temp);
        if (itemp < -max_turnrate || itemp > max_turnrate) {
            /* clip turn rate	*/
            if (itemp < 0) {
                itemp = -(int) max_turnrate;
            } else {
                itemp = (int) max_turnrate;
            }
            /* decrease with velocity */
            if (fabs(this->vz) > 10.0f / this->tps) {
                /* skid effect */
                temp = 0.4f * this->tps * (this->rudder * this->vz - .75f);
                if (temp < -max_turnrate || temp > max_turnrate) {
                    temp = (float)itemp;
                }
                itemp -= (int)temp;
            }
        }
        temp = (float)itemp;
    } else {
        /* itemp is desired azimuth speed	*/
        itemp = (int)temp;
    }

    itemp -= (int)this->yaw_speed;
    if (itemp != 0) {
        if (itemp >= DELAY || itemp <= -DELAY) {
            itemp /= DELAY;
        } else {
            itemp = itemp > 0 ? 1 : -1;
        }
    }
    
    this->yaw_speed += itemp;

    if (this->on_ground) {
        /* dont allow negative pitch unless positive elevation	*/
        if (this->pitch_speed < 0) {
            if (this->pitch <= 0) {
                this->pitch_speed = 0;
            }
        } else {
            /* mimic gravitational torque	*/
            elevtemp = -(this->vz * this->tps + this->MIN_LIFT_SPEED) / 4.0f;
            if (elevtemp < 0 && this->pitch <= 0) {
                elevtemp = 0.0f;
            }
            if (this->pitch_speed > elevtemp) {
                this->pitch_speed = elevtemp;
            }
        }
        this->roll_speed = 0;
    }
    this->elevation_speedf = this->pitch_speed;
    this->azimuth_speedf = this->yaw_speed;
}

void OldPlane::updateSpeedOfSound() {
    int itemp {0};
    /* compute speed of sound	*/
    if (this->y <= 36000.0f) {
        this->sos = -1116.0f / this->tps + (1116.0f - 968.0f) / this->tps / 36000.0f * this->y;
    } else {
        this->sos = -968.0f / this->tps;
    }
    itemp = ((int)this->y) >> 10;
    if (itemp > 74) {
        itemp = 74;
    } else if (itemp < 0) {
        itemp = 0;
    }
    this->ro2 = .5f * ro[itemp];
    if (this->Cl < .2) {
        this->mcc = .7166666f + .1666667f * this->Cl;
    } else {
        this->mcc = .7833333f - .1666667f * this->Cl;
    }
    /* and current mach number	*/
    this->mach = this->vz / this->sos;
    this->mratio = this->mach / this->mcc;
}

void OldPlane::checkStatus() {
    
    /****************************************************************/
    /*	check altitude for too high, and landing/takeoff            */
    /****************************************************************/
    /* flame out		*/
    if (this->y > 50000.0)
        this->thrust = 0;
    else if (this->y > this->groundlevel + 4.0) {
        /* not on ground	*/
        if (!this->takeoff) {
            this->takeoff = true;
            this->landed = false;
        }
        if (this->on_ground) {
            this->Cdp /= 3.0;
            this->min_throttle = 0;
        }
        this->on_ground = FALSE;
    } else if ((int) this->y <= this->groundlevel+2) {
        /* check for on the ground */
        if (this->object->alive == 0) {
            this->status = MEXPLODE;
        }
        
        if (this->isOnRunWay()) {
            /* and not on ground before */
            if (!this->on_ground) {
                int rating;
                /* increase drag	*/
                this->Cdp *= 3.0;
                /* allow reverse engines*/
                this->min_throttle = -this->max_throttle;
                rating = report_card(-this->climbspeed, this->roll, (int)(this->vx * this->tps),
                                        (int)(-this->vz * this->fps_knots), this->wheels);
                if (rating != -1) {
                    this->playTouchDown();
                }
                /* oops - you crashed	*/
                if (this->nocrash) {
                    if (rating == -1) {
                        /* set to exploding	*/
                        this->status = MEXPLODE;
                    } else {
                        this->fuel += rating << 7;
                        if (this->fuel > (100 << 7))
                            this->fuel = 100 << 7;
                        this->max_throttle = 100;
                    }
                }
            } else {
                if (this->nocrash == 0) {
                    this->status = MEXPLODE;
                }
            }
        }
        //this->ptw.v[3][1] = this->y = groundlevel;
        this->on_ground = TRUE;
        if (this->airspeed < 30 && this->thrust < 20) {
            this->thrust = 0;
            this->vx = 0.0f;
            this->vy = 0.0f;
            this->vz = 0.0f;
            this->airspeed = 0;
            if (this->takeoff) {
                this->landed = true;
            }
        }
        if (this->status > MEXPLODE) {
            /* kill negative elevation */
            if (this->pitch < 0) {
                this->pitch = 0;
            }
            /* kill any roll	*/
            if (this->roll != 0) {
                this->roll = 0;
            }
        }
    }
    if (this->fuel <= 0) {
        this->thrust = 0;
        this->max_throttle = 0;
        this->min_throttle = 0;
    }
}

void OldPlane::computeLift() {
    int itemp {0};
    this->Lmax = this->LmaxDEF * this->gravity;
    this->Lmin = this->LminDEF * this->gravity;

    this->max_cl = 1.5f + this->flaps / 62.5f;
    this->min_cl = this->flaps / 62.5f - 1.5f;
    this->tilt_factor = .005f * this->flaps + .017f;

    this->Spdf = .0025f * this->spoilers;
    this->Splf = 1.0f - .005f * this->spoilers;
    float ground_level = this->area->getY(this->x, this->z);
    if (this->y > this->gefy+ground_level) {
        // ground effect factor
        this->kl = 1.0f;
    } else {
        this->kl = ((this->y-ground_level) / this->b);
        if (this->kl > .225f) {
            this->kl = .484f * this->kl + .661f;
        } else {
            this->kl = 2.533f * this->kl + .20f;
        }
    }

    /* compute new accelerations, lift: only if vz is negative	*/
    if (this->vz < 0.0f) {
        this->ae = this->vy / this->vz + this->tilt_factor;
        this->Cl = this->uCl = this->ae / (.17f + this->kl * this->ipi_AR);
        /* check for positive stall	*/
        if (this->Cl > this->max_cl) {
            this->Cl = 3.0f * this->max_cl - 2.0f * this->Cl;
            this->wing_stall = 1;
            if (this->Cl < 0.0f) {
                this->wing_stall += 1 - (int)(this->Cl / this->max_cl);
                this->Cl = 0.0f;
            }
            if (this->uCl > 5.0f) {
                this->uCl = 5.0f;
            }
        } else if (this->Cl < this->min_cl) {
            /* check for negative stall	*/
            this->Cl = 3.0f * this->min_cl - 2.0f * this->Cl;
            this->wing_stall = 1;
            if (this->Cl > 0.0f) {
                this->wing_stall += 1 - (int)(this->Cl / this->min_cl);
                this->Cl = 0.0f;
            }
            if (this->uCl < -5.0f) {
                this->uCl = -5.0f;
            }
        } else {
            this->wing_stall = FALSE;
        }
    } else {
        this->Cl = this->uCl = 0.0f;
        this->wing_stall = this->on_ground ? 0 : (int)this->vz;
        this->ae = 0.0f;
    }
    if (this->wing_stall > 64) {
        this->wing_stall = 64;
    }

    /* assume V approx = vz	*/
    this->qs = this->ro2 * this->vz * this->s;

    this->lift = this->Cl * this->qs;
    this->g_limit = FALSE;
    if (this->spoilers > 0) {
        this->lift *= this->Splf;
    }
    this->lift_drag_force = -this->vy * this->lift;
    this->lift_force = this->vz * this->lift;
    /* save for wing loading meter	*/
    this->lift = this->lift_force * this->inverse_mass;
    if (this->vz == 0.0f) {
        /* if no vertical speed, then no lift	*/
        this->lift = 0.0f;
        this->lift_drag_force = 0.0f;
        this->lift_force = 0.0f;
    }
    while (this->lift > this->Lmax || this->lift < this->Lmin) {
        /* if lift is out of bounds, adjust it	*/
        if (this->lift > this->Lmax) {
            this->lift = .99f * this->Lmax / this->inverse_mass / this->vz;
        } else if (this->lift < this->Lmin) {
            this->lift = .99f * this->Lmin / this->inverse_mass / this->vz;
        }
        this->g_limit = TRUE;
        this->lift_drag_force = -this->vy * this->lift;
        this->lift_force = this->vz * this->lift;
        this->lift = this->lift_force * this->inverse_mass;
    }
}

void OldPlane::computeDrag() {
    if (this->mratio < 1.034f) {
        this->Cdc = 0.0f;
    } else {
        this->Cdc = .082f * this->mratio - 0.084788f;
        if (this->Cdc > .03f)
            this->Cdc = .03f;
    }
    if (this->spoilers > 0.0f) {
        this->Cdc += this->Spdf;
    }
    this->Cd = this->Cdp + this->kl * this->uCl * this->uCl * this->ie_pi_AR + this->Cdc;
    this->drag = this->Cd * this->qs;
    this->gravity_drag_force = this->vy * this->drag ;
    this->drag_force = this->vz * this->drag ;
}

void OldPlane::computeGravity() {
    this->gravity = G_ACC / this->tps / this->tps;
    this->gravity_force = this->gravity * this->W;
}

void OldPlane::computeThrust() {
    this->thrust_force = .01f / this->tps / this->tps * this->thrust * this->Mthrust;
    
}

void OldPlane::updateAcceleration() {
    
    this->acceleration.y *= this->inverse_mass;
    this->acceleration.z *= this->inverse_mass;

    this->acceleration.x -= this->ptw.v[0][1] * this->gravity;
    this->acceleration.y -= this->ptw.v[1][1] * this->gravity;
    this->acceleration.z -= this->ptw.v[2][1] * this->gravity;
}

void OldPlane::updateForces() {
    int vz_sign = (this->vz < 0.0f) ? 1 : -1;
    this->acceleration.x = 0.0f;
    this->acceleration.y = this->lift_force + (vz_sign * this->gravity_drag_force);
    this->acceleration.z = this->lift_drag_force - this->thrust_force + (vz_sign * this->drag_force);
}

void OldPlane::updateVelocity() {
    float temp{0.0f};
    this->vx += this->acceleration.x;
    this->vz += this->acceleration.z;
    if (this->on_ground && this->status > MEXPLODE) {
        temp = 0.0f;
        float mcos;
        this->vx = 0.0;
        gl_sincos(this->pitch, &temp, &mcos);
        temp = this->vz * temp / mcos;
        if (this->vy + this->acceleration.y < temp) {
            this->acceleration.y = temp - this->vy;
        }
    }
    this->vy += this->acceleration.y;
}

float OldPlane::fuel_consump(float f, float b) { return 0.3f * f / b; }

/**
 * report_card: Evaluate the landing quality of the plane.
 *
 * @param descent_rate Vertical speed of the plane at landing.
 * @param roll_angle Angle of roll at landing.
 * @param velocity_x Horizontal speed of the plane at landing.
 * @param velocity_z Vertical speed of the plane at landing.
 * @param wheels_down Is the landing gear down?
 *
 * @return A score indicating the quality of the landing:
 *         1: Good
 *         0: Fair
 *        -1: Bad
 */
int OldPlane::report_card(int descent_rate, float roll_angle, int velocity_x, int velocity_z, int wheels_down) {
    int on_runway = isOnRunWay();
    int rating = 1;

    roll_angle /= 10;
    if (roll_angle > 180)
        roll_angle -= 360;

    if (!wheels_down)
        rating = 0;
    if (descent_rate > 100)
        rating = 0;
    if (roll_angle < 0)
        roll_angle = -roll_angle;
    if (roll_angle > 10)
        rating = 0;
    if (!on_runway)
        rating = 0;
    else if (velocity_x > 10 || velocity_x < -10)
        rating = 0;

    if (roll_angle > 20 || descent_rate > 20 || velocity_x > 20 || velocity_x < -20)
        rating = -1;

    return rating;
}

void OldPlane::onPlaneWreck(const PlaneWreckEvent &event) {
    if (event.plane != this) {
        return;
    }
    SCPlane::onPlaneWreck(event);
    this->Mthrust = 0;
    this->s = 0.001f;
    this->b = 0.001f;
}
