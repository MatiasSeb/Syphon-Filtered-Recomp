/* Tests del módulo de mouse aim con una RAM falsa. No depende de PSXRecomp ni de los discos. */
#include "sf_mouse_aim.h"

#include <stdio.h>
#include <string.h>

static uint8_t ram[0x200000]; /* 2 MB, como la PS1 */
static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static uint32_t phys(uint32_t addr) { return addr & 0x1FFFFF; }
static uint8_t r8(void *u, uint32_t a) { (void)u; return ram[phys(a)]; }
static uint16_t r16(void *u, uint32_t a) { (void)u; uint32_t p = phys(a);
    return (uint16_t)(ram[p] | (ram[p + 1] << 8)); }
static void w8(void *u, uint32_t a, uint8_t v) { (void)u; ram[phys(a)] = v; }
static void w16(void *u, uint32_t a, uint16_t v) { (void)u; uint32_t p = phys(a);
    ram[p] = (uint8_t)v; ram[p + 1] = (uint8_t)(v >> 8); }

static const sf_mem_ops MEM = { NULL, r8, r16, w8, w16 };

static sf_game_profile test_profile(void)
{
    sf_game_profile p = {0};
    p.serial = "TEST-00000";
    p.aim_yaw_addr = 0x80100000;
    p.aim_pitch_addr = 0x80100002;
    p.cam_yaw_addr = 0x80100004;
    p.manual_aim_flag_addr = 0x80100010;
    p.autoaim_flag_addr = 0x80100011;
    p.angle_units_per_rev = 4096;
    p.pitch_min = -512;
    p.pitch_max = 512;
    return p;
}

static void test_conversion(void)
{
    double frac = 0.0;
    /* 360° / (0.022 °/cuenta) = 16363.6 cuentas para una vuelta completa a sens 1 */
    int32_t u = sf_counts_to_units(16364, 0.022f, 1.0f, 4096, &frac);
    CHECK(u >= 4095 && u <= 4096);

    /* Movimientos lentos no se pierden: 1 cuenta = 0.25 unidades -> 4 cuentas = 1 unidad */
    frac = 0.0;
    int32_t total = 0;
    for (int i = 0; i < 400; i++)
        total += sf_counts_to_units(1, 0.022f, 1.0f, 4096, &frac);
    CHECK(total == 100);

    /* Simetría izquierda/derecha */
    double f1 = 0.0, f2 = 0.0;
    CHECK(sf_counts_to_units(37, 0.022f, 2.5f, 4096, &f1)
          == -sf_counts_to_units(-37, 0.022f, 2.5f, 4096, &f2));
}

static void test_manual_aim(void)
{
    memset(ram, 0, sizeof ram);
    sf_game_profile p = test_profile();
    sf_mouse_settings s; sf_mouse_settings_default(&s);
    sf_mouse_state st; sf_mouse_state_reset(&st);

    /* Fuera de apuntado manual y sin free look: no toca nada */
    CHECK(!sf_mouse_aim_frame(&p, &s, &st, &MEM, 100, 100) || ram[phys(p.autoaim_flag_addr)] == 0);
    CHECK(r16(NULL, p.aim_yaw_addr) == 0);

    /* En apuntado manual: yaw envuelve en 4096 y pitch se limita */
    w8(NULL, p.manual_aim_flag_addr, 1);
    w8(NULL, p.autoaim_flag_addr, 1);
    w16(NULL, p.aim_yaw_addr, 4090);
    sf_mouse_state_reset(&st);
    CHECK(sf_mouse_aim_frame(&p, &s, &st, &MEM, 100, 100000));
    CHECK(r16(NULL, p.aim_yaw_addr) < 100);                 /* 4090 + ~25 -> envolvió */
    CHECK((int16_t)r16(NULL, p.aim_pitch_addr) == 512);    /* clamp a pitch_max */
    CHECK(ram[phys(p.autoaim_flag_addr)] == 0);            /* autoaim apagado al mover */

    /* invert_y */
    s.invert_y = true;
    w16(NULL, p.aim_pitch_addr, 0);
    sf_mouse_state_reset(&st);
    sf_mouse_aim_frame(&p, &s, &st, &MEM, 0, 400);
    CHECK((int16_t)r16(NULL, p.aim_pitch_addr) < 0);
}

static void test_free_look(void)
{
    memset(ram, 0, sizeof ram);
    sf_game_profile p = test_profile();
    sf_mouse_settings s; sf_mouse_settings_default(&s);
    s.camera_free_look = true;
    sf_mouse_state st; sf_mouse_state_reset(&st);
    w16(NULL, p.cam_yaw_addr, 10);
    CHECK(sf_mouse_aim_frame(&p, &s, &st, &MEM, -400, 0));
    CHECK(r16(NULL, p.cam_yaw_addr) == 4096 - 90);         /* 10 - 100, envuelve */
    CHECK(r16(NULL, p.aim_yaw_addr) == 0);                 /* la mira no se toca */
}

int main(void)
{
    test_conversion();
    test_manual_aim();
    test_free_look();
    if (failures == 0) printf("OK: todos los tests de mouse aim pasaron\n");
    return failures == 0 ? 0 : 1;
}
