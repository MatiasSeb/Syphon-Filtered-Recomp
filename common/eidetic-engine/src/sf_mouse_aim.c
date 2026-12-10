#include "sf_mouse_aim.h"

#include <math.h>
#include <stddef.h>

void sf_mouse_settings_default(sf_mouse_settings *s)
{
    s->sensitivity = 1.0f;
    s->yaw_deg_per_count = 0.022f;
    s->pitch_deg_per_count = 0.022f;
    s->invert_y = false;
    s->disable_autoaim_on_move = true;
    s->camera_free_look = false;
}

void sf_mouse_state_reset(sf_mouse_state *st)
{
    st->yaw_frac = 0.0;
    st->pitch_frac = 0.0;
}

int32_t sf_counts_to_units(int32_t counts, float deg_per_count, float sensitivity,
                           uint16_t units_per_rev, double *frac)
{
    double units = (double)counts * (double)deg_per_count * (double)sensitivity
                 * (double)units_per_rev / 360.0;
    units += *frac;
    double whole = trunc(units);   /* hacia cero: simétrico para izquierda/derecha */
    *frac = units - whole;
    return (int32_t)whole;
}

static int16_t clamp_s16(int32_t v, int16_t lo, int16_t hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return (int16_t)v;
}

bool sf_mouse_aim_frame(const sf_game_profile *p, const sf_mouse_settings *s,
                        sf_mouse_state *st, const sf_mem_ops *mem,
                        int32_t dx, int32_t dy)
{
    if (p == NULL || s == NULL || st == NULL || mem == NULL)
        return false;
    if (dx == 0 && dy == 0)
        return false;

    const uint16_t upr = p->angle_units_per_rev ? p->angle_units_per_rev : 4096;
    const uint16_t wrap_mask = (uint16_t)(upr - 1); /* upr es potencia de 2 en PS1 */

    bool manual = p->manual_aim_flag_addr != 0
               && mem->read8(mem->user, p->manual_aim_flag_addr) != 0;

    /* Mouse a la derecha = yaw positivo en convención de pantalla; si el juego gira al revés
     * se corrige en el perfil invirtiendo el signo de deg_per_count. */
    int32_t dyaw = sf_counts_to_units(dx, s->yaw_deg_per_count, s->sensitivity, upr,
                                      &st->yaw_frac);
    int32_t dpitch = sf_counts_to_units(dy, s->pitch_deg_per_count, s->sensitivity, upr,
                                        &st->pitch_frac);
    if (s->invert_y) dpitch = -dpitch;
    if (p->pitch_inverted_in_game) dpitch = -dpitch;

    bool wrote = false;

    if (manual) {
        if (p->aim_yaw_addr && dyaw != 0) {
            uint16_t yaw = mem->read16(mem->user, p->aim_yaw_addr);
            yaw = (uint16_t)((yaw + dyaw) & wrap_mask);
            mem->write16(mem->user, p->aim_yaw_addr, yaw);
            wrote = true;
        }
        if (p->aim_pitch_addr && dpitch != 0) {
            int16_t pitch = (int16_t)mem->read16(mem->user, p->aim_pitch_addr);
            pitch = clamp_s16((int32_t)pitch + dpitch, p->pitch_min, p->pitch_max);
            mem->write16(mem->user, p->aim_pitch_addr, (uint16_t)pitch);
            wrote = true;
        }
    } else if (s->camera_free_look && p->cam_yaw_addr && dyaw != 0) {
        uint16_t yaw = mem->read16(mem->user, p->cam_yaw_addr);
        yaw = (uint16_t)((yaw + dyaw) & wrap_mask);
        mem->write16(mem->user, p->cam_yaw_addr, yaw);
        wrote = true;
    }

    if (s->disable_autoaim_on_move && p->autoaim_flag_addr && (dyaw != 0 || dpitch != 0)) {
        mem->write8(mem->user, p->autoaim_flag_addr, 0);
        wrote = true;
    }

    return wrote;
}
