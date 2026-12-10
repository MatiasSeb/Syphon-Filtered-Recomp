/*
 * sf_mouse_aim.h — mira con mouse compartida por SF1, SF2 y SF3.
 *
 * Diseño:
 *  - Este módulo NO conoce PSXRecomp. Recibe el delta del mouse y accede a la RAM de PS1 a
 *    través de callbacks (sf_mem_ops). El plugin de cada juego (games/sfN/) conecta estos
 *    callbacks con el runtime real de PSXRecomp y llama a sf_mouse_aim_frame() una vez por
 *    frame, idealmente desde el hook de la función que lee el pad.
 *  - Todo lo que cambia entre juegos vive en sf_game_profile (direcciones y constantes).
 *  - Ángulos PS1: 4096 unidades = 360° (formato de la GTE). Confirmar por juego.
 */
#ifndef SF_MOUSE_AIM_H
#define SF_MOUSE_AIM_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Acceso a la RAM de PS1 (direcciones KSEG0 tipo 0x800xxxxx). Los provee el plugin. */
typedef struct sf_mem_ops {
    void    *user;
    uint8_t  (*read8)(void *user, uint32_t addr);
    uint16_t (*read16)(void *user, uint32_t addr);
    void     (*write8)(void *user, uint32_t addr, uint8_t value);
    void     (*write16)(void *user, uint32_t addr, uint16_t value);
} sf_mem_ops;

/* Direcciones y constantes de un juego concreto. 0 = no aplica / no encontrado aún.
 * Cada campo debe documentarse en games/sfN/profile.c con serial y método de hallazgo. */
typedef struct sf_game_profile {
    const char *serial;            /* "SCUS-94240" */
    uint32_t aim_yaw_addr;         /* s16/u16: yaw de la mira en modo apuntado manual */
    uint32_t aim_pitch_addr;       /* s16: pitch de la mira */
    uint32_t cam_yaw_addr;         /* u16: yaw de la cámara/jugador fuera de apuntado */
    uint32_t manual_aim_flag_addr; /* u8: !=0 cuando el juego está en apuntado manual */
    uint32_t autoaim_flag_addr;    /* u8: !=0 cuando hay lock-on automático */
    uint16_t angle_units_per_rev;  /* normalmente 4096 */
    int16_t  pitch_min;            /* límite inferior de pitch en unidades */
    int16_t  pitch_max;            /* límite superior de pitch en unidades */
    bool     pitch_inverted_in_game;/* true si el juego suma pitch hacia abajo */
} sf_game_profile;

/* Ajustes del jugador (vienen del launcher). */
typedef struct sf_mouse_settings {
    float sensitivity;    /* multiplicador, estilo Source: grados = cuentas * sens * yaw_deg_per_count */
    float yaw_deg_per_count;   /* por defecto 0.022 (igual que m_yaw de Source/CS2) */
    float pitch_deg_per_count; /* por defecto 0.022 */
    bool  invert_y;
    bool  disable_autoaim_on_move;
    bool  camera_free_look;    /* mover la cámara con el mouse fuera de apuntado manual */
} sf_mouse_settings;

/* Estado entre frames: acumula fracciones de unidad para no perder movimientos lentos. */
typedef struct sf_mouse_state {
    double yaw_frac;
    double pitch_frac;
} sf_mouse_state;

void sf_mouse_settings_default(sf_mouse_settings *s);
void sf_mouse_state_reset(sf_mouse_state *st);

/* Convierte cuentas crudas de mouse a unidades de ángulo PS1 enteras, guardando el resto
 * en *frac. Expuesta para tests. */
int32_t sf_counts_to_units(int32_t counts, float deg_per_count, float sensitivity,
                           uint16_t units_per_rev, double *frac);

/* Aplica un frame de movimiento. dx/dy = delta crudo acumulado desde el frame anterior
 * (raw input, sin aceleración del SO). Devuelve true si escribió algo en la RAM. */
bool sf_mouse_aim_frame(const sf_game_profile *p, const sf_mouse_settings *s,
                        sf_mouse_state *st, const sf_mem_ops *mem,
                        int32_t dx, int32_t dy);

#ifdef __cplusplus
}
#endif

#endif /* SF_MOUSE_AIM_H */
