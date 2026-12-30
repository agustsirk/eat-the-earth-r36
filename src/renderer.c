/*
 * ============================================================================
 *  RENDERIZADOR 3D VOXEL EN C PURO + SDL2 (Sin OpenGL, 100% compatible RK3326)
 * ============================================================================
 *  Guia rapida para aprender como funciona cada tecnica grafica en este archivo:
 *   1. Raycasting DDA: Lanza 1 rayo por pixel desde la camara hacia el mundo
 *      voxel 64x64x64 (world_raycast).
 *   2. Coordenadas UV sub-voxel (0.0 a 1.0 dentro de cada cara del cubo):
 *      Nos permiten dibujar detalles finos (betun ondulado, poros de bizcocho,
 *      ventanas con reflejo, olas en el mar, faros brillantes) sin aumentar
 *      la memoria del mundo.
 *   3. Sombras solares (Shadow Ray): Desde el punto donde golpeo la vista,
 *      lanzamos un rayo cortito hacia el sol. Si choca con un bloque, ese pixel
 *      esta en sombra real!
 *   4. Oclusion Ambiental (AO): Revisamos los bloques vecinos en las esquinas
 *      para oscurecer hendiduras y mordidas, dando profundidad 3D real.
 *   5. Multihilo (4 nucleos): Dividimos la pantalla en 4 franjas horizontales
 *      para aprovechar los 4 nucleos Cortex-A35 de la R36 Ultra.
 * ============================================================================
 */

#include "game.h"
#include "font.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

/* ---------------- Utilidades de color ---------------- */
static inline uint32_t scale_rgb(uint32_t rgb, float f) {
    int r = (int)(((rgb >> 16) & 0xFF) * f);
    int g = (int)(((rgb >> 8) & 0xFF) * f);
    int b = (int)((rgb & 0xFF) * f);
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline uint32_t lerp_rgb(uint32_t a, uint32_t b, float t) {
    if (t <= 0.0f) return 0xFF000000u | a;
    if (t >= 1.0f) return 0xFF000000u | b;
    int r = (int)(((a >> 16) & 0xFF) * (1.0f - t) + ((b >> 16) & 0xFF) * t);
    int g = (int)(((a >> 8) & 0xFF) * (1.0f - t) + ((b >> 8) & 0xFF) * t);
    int bl = (int)((a & 0xFF) * (1.0f - t) + (b & 0xFF) * t);
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

static inline uint32_t add_rgb(uint32_t a, int dr, int dg, int db) {
    int r = (int)((a >> 16) & 0xFF) + dr;
    int g = (int)((a >> 8) & 0xFF) + dg;
    int b = (int)(a & 0xFF) + db;
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline uint32_t vox_hash(int x, int y, int z) {
    uint32_t h = (uint32_t)(x * 374761393u + y * 668265263u + z * 1274126177u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static inline bool solid_safe(const VoxelWorld *w, int x, int y, int z) {
    if ((unsigned)x >= WORLD_X || (unsigned)y >= WORLD_Y || (unsigned)z >= WORLD_Z) return false;
    return w->voxels[vox_idx(x, y, z)] != 0;
}

/* ---------------- Pool de hilos persistente (4 nucleos RK3326) ---------------- */
#define MAX_WORKERS 3

typedef struct {
    const Game *g;
    float cam_x, cam_y, cam_z;
    float fwd_x, fwd_y, fwd_z;
    float right_x, right_y, right_z;
    float up_x, up_y, up_z;
    uint32_t *out_buf;
    int rw, rh;           /* Resolucion 3D actual: 180, 240 o 360 */
    int stage;
    float anim_time;
    bool use_shadows;
    bool highlight_target;
    int tx, ty, tz;
} RenderJob;

static pthread_t g_workers[MAX_WORKERS];
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond_start = PTHREAD_COND_INITIALIZER;
static pthread_cond_t g_cond_done  = PTHREAD_COND_INITIALIZER;
static bool g_pool_init = false;
static bool g_pool_stop = false;
static int g_job_gen = 0;
static int g_workers_done = 0;
static RenderJob g_cur_job;

/* Direccion normalizada del sol (iluminacion calida desde arriba-derecha) */
static const float SUN_X =  0.46f;
static const float SUN_Y =  0.80f;
static const float SUN_Z =  0.38f;

static inline uint32_t avg2_rgb(uint32_t a, uint32_t b) {
    return 0xFF000000u | ((((a & 0xFEFEFEu) + (b & 0xFEFEFEu)) >> 1) & 0xFFFFFFu);
}

/*
 * Calcula la textura procedural sub-voxel usando las coordenadas locales (u, v)
 * de la cara golpeada por el rayo (0.0 .. 1.0) y el vector de vista para brillo solar.
 */
static uint32_t sample_surface_color(int fi, bool is_crust, int hx, int hy, int hz,
                                     int hface, float u, float v, float anim_time,
                                     float rdx, float rdy, float rdz) {
    /* Coordenada discreta 4x4 dentro de cada bloque para detalle pixel-art nitido */
    int tu = (int)(u * 4.0f); if (tu < 0) tu = 0; else if (tu > 3) tu = 3;
    int tv = (int)(v * 4.0f); if (tv < 0) tv = 0; else if (tv > 3) tv = 3;
    uint32_t sub_h = vox_hash(hx * 4 + tu, hy * 4 + tv, hz * 4 + hface);

    if (!is_crust) {
        /* === INTERIOR EXCAVADO: PASTEL CON CAPAS DE BETUN Y BIZCOCHO POROSO === */
        float wave = sinf((u + (float)((hx + hz) & 3)) * 6.28318f) * 0.10f;
        float ly = v + wave;

        bool is_cream;
        if (hface == 2 || hface == 3) {
            is_cream = ((hy & 1) == 0);
        } else {
            is_cream = (ly > 0.34f && ly < 0.64f);
        }

        if (fi == 8) {
            static const uint32_t SPRINKLES[4] = {0xFF4488, 0x33CCFF, 0xFFDD22, 0x44EE66};
            if ((sub_h & 15) == 0) return SPRINKLES[(sub_h >> 4) & 3];
            return is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb;
        }
        if (fi == 17) {
            if ((sub_h & 15) == 0) return 0x261610;
            return is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb;
        }
        if (fi == 19) {
            float glow = 0.85f + 0.25f * sinf(anim_time * 4.0f + (hx + hy + hz) * 0.5f);
            return scale_rgb(is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].crust_rgb, glow);
        }

        if (is_cream) {
            float sheen = (ly > 0.44f && ly < 0.54f) ? 1.05f : 0.96f;
            return scale_rgb(FLAVORS[fi].cream_rgb, sheen);
        } else {
            float pore = ((sub_h & 7) == 0) ? 0.78f : (0.92f + ((sub_h & 0x1F) / 31.0f) * 0.16f);
            return scale_rgb(FLAVORS[fi].sponge_rgb, pore);
        }
    }

    /* === SUPERFICIE EXTERIOR: TEXTURAS PROCEDURALES DEL MUNDO === */
    uint32_t base = FLAVORS[fi].crust_rgb;
    static const float SNX[6] = {-1.0f, 1.0f,  0.0f, 0.0f,  0.0f, 0.0f};
    static const float SNY[6] = { 0.0f, 0.0f, -1.0f, 1.0f,  0.0f, 0.0f};
    static const float SNZ[6] = { 0.0f, 0.0f,  0.0f, 0.0f, -1.0f, 1.0f};

    switch (fi) {
        case 0: { /* RED VELVET CAR: pintura roja brillante con destello especular solar */
            int f6 = hface % 6;
            float hx_v = SUN_X - rdx, hy_v = SUN_Y - rdy, hz_v = SUN_Z - rdz;
            float hinv = 1.0f / sqrtf(hx_v*hx_v + hy_v*hy_v + hz_v*hz_v + 1e-5f);
            float ndoth = (SNX[f6]*hx_v + SNY[f6]*hy_v + SNZ[f6]*hz_v) * hinv;
            float spec = 0.0f;
            if (ndoth > 0.0f) {
                float s2 = ndoth * ndoth;
                float s4 = s2 * s2;
                spec = s4 * s4; /* Destello suave estilo barniz automotriz */
            }
            uint32_t col = base;
            if (hface == 3) {
                col = scale_rgb(base, 1.0f + 0.09f * sinf((u + v) * 3.14159f));
            } else if (v < 0.08f || v > 0.94f) {
                col = scale_rgb(base, 0.84f);
            } else if (v > 0.65f && v < 0.82f) {
                col = scale_rgb(base, 1.12f);
            }
            if (spec > 0.08f) {
                int sp = (int)(spec * 95.0f);
                col = add_rgb(col, sp, sp * 3 / 4, sp * 3 / 4);
            }
            return col;
        }
        case 1: { /* CHOCO ROLL (llantas, parrilla y puertas): labrado oscuro elegante */
            float groove = ((tv & 1) == 0) ? 0.84f : 1.04f;
            float grain = 0.94f + ((sub_h & 7) / 56.0f);
            return scale_rgb(base, groove * grain);
        }
        case 2: { /* DARK FUDGE (asfalto): granulado fino de carretera */
            float grit = 0.88f + ((sub_h & 15) / 15.0f) * 0.22f;
            return scale_rgb(base, grit);
        }
        case 3: { /* COOKIES & CREAM (banqueta y parachoques): losas con junta sutil */
            if (u < 0.05f || v < 0.05f) return scale_rgb(base, 0.84f);
            float speck = ((sub_h & 15) == 0) ? 0.90f : 1.02f;
            return scale_rgb(base, speck);
        }
        case 4:   /* PISTACHIO (pasto) */
        case 5: { /* MATCHA (arboles): textura organica de hojas y briznas */
            float leaf = 0.86f + ((sub_h & 15) / 15.0f) * 0.26f;
            return scale_rgb(base, leaf);
        }
        case 6: { /* VANILLA BEAN (paredes de casa): tablones horizontales */
            if (hface != 2 && hface != 3 && (tv == 0)) return scale_rgb(base, 0.88f);
            return scale_rgb(base, 0.96f + ((sub_h & 7) / 64.0f));
        }
        case 7: { /* STRAWBERRY (techos): tejas escalonadas */
            if (tv == 0 || ((tu + (tv >> 1)) & 3) == 0) return scale_rgb(base, 0.84f);
            return scale_rgb(base, 1.04f);
        }
        case 8: { /* FUNFETTI (pastel de cumpleanos): betun + chispas visibles por fuera! */
            static const uint32_t SP[4] = {0xFF3388, 0x33BBFF, 0xFFEE22, 0x55EE55};
            if ((sub_h & 7) == 0) return SP[(sub_h >> 3) & 3];
            return base;
        }
        case 9: { /* LEMON CURD (faros y velas): cristal ambar luminoso con leve trama */
            float glow = (tv == 1 || tv == 2) ? 1.12f : 0.96f;
            if (u < 0.06f || v < 0.06f) return scale_rgb(base, 0.82f);
            return scale_rgb(0xFFF08A, glow);
        }
        case 10: { /* BLUE SUGAR (ventanas): marco oscuro + destello diagonal en cristal */
            if (u < 0.10f || u > 0.90f || v < 0.10f || v > 0.90f) return 0x2F4A66;
            float diag = fabsf((u - v) - 0.12f);
            if (diag < 0.13f) return 0xDCF4FF; /* Reflejo del cielo en el vidrio */
            return base;
        }
        case 13: { /* BLUEBERRY JELLY (Oceano Pacifico): olas animadas + destello especular solar */
            int f6 = hface % 6;
            float wave = sinf((hx + u) * 1.4f + anim_time * 3.0f) * cosf((hz + v) * 1.2f - anim_time * 2.2f);
            uint32_t col = (wave > 0.72f) ? 0x99D8FF : scale_rgb(base, 0.90f + wave * 0.14f);
            float hx_v = SUN_X - rdx, hy_v = SUN_Y - rdy + wave * 0.15f, hz_v = SUN_Z - rdz;
            float hinv = 1.0f / sqrtf(hx_v*hx_v + hy_v*hy_v + hz_v*hz_v + 1e-5f);
            float ndoth = (SNX[f6]*hx_v + SNY[f6]*hy_v + SNZ[f6]*hz_v) * hinv;
            if (ndoth > 0.75f) {
                float s = (ndoth - 0.75f) * 4.0f;
                int sp = (int)(s * s * 110.0f);
                col = add_rgb(col, sp, sp, sp);
            }
            return col;
        }
        default: {
            float grain = 0.92f + ((sub_h & 0x1F) / 31.0f) * 0.16f;
            return scale_rgb(base, grain);
        }
    }
}

/*
 * Calcula Oclusion Ambiental (AO) suave en bordes y esquinas de la cara golpeada.
 * Hace que cada agujero excavado en el pastel tenga sombra suave y volumen 3D!
 */
static float compute_edge_ao(const VoxelWorld *w, int hx, int hy, int hz, int hface, float u, float v) {
    /* Desplazamiento hacia el voxel vacio frente a la cara */
    static const int NX[6] = {-1, 1,  0, 0,  0, 0};
    static const int NY[6] = { 0, 0, -1, 1,  0, 0};
    static const int NZ[6] = { 0, 0,  0, 0, -1, 1};
    int ax = hx + NX[hface];
    int ay = hy + NY[hface];
    int az = hz + NZ[hface];

    float ao = 1.0f;
    if (hface == 2 || hface == 3) {
        /* Cara horizontal (u=x, v=z): revisa los 4 vecinos laterales */
        if (solid_safe(w, ax - 1, ay, az)) ao -= (1.0f - u) * 0.24f;
        if (solid_safe(w, ax + 1, ay, az)) ao -= u * 0.24f;
        if (solid_safe(w, ax, ay, az - 1)) ao -= (1.0f - v) * 0.24f;
        if (solid_safe(w, ax, ay, az + 1)) ao -= v * 0.24f;
    } else if (hface == 0 || hface == 1) {
        /* Cara X (u=z, v=y): revisa arriba/abajo/izquierda/derecha */
        if (solid_safe(w, ax, ay - 1, az)) ao -= (1.0f - v) * 0.26f;
        if (solid_safe(w, ax, ay + 1, az)) ao -= v * 0.26f;
        if (solid_safe(w, ax, ay, az - 1)) ao -= (1.0f - u) * 0.22f;
        if (solid_safe(w, ax, ay, az + 1)) ao -= u * 0.22f;
    } else {
        /* Cara Z (u=x, v=y): revisa arriba/abajo/izquierda/derecha */
        if (solid_safe(w, ax, ay - 1, az)) ao -= (1.0f - v) * 0.26f;
        if (solid_safe(w, ax, ay + 1, az)) ao -= v * 0.26f;
        if (solid_safe(w, ax - 1, ay, az)) ao -= (1.0f - u) * 0.22f;
        if (solid_safe(w, ax + 1, ay, az)) ao -= u * 0.22f;
    }
    if (ao < 0.52f) ao = 0.52f;
    return ao;
}

static void render_scanlines(const RenderJob *job, int y0, int y1) {
    const VoxelWorld *w = &job->g->world;
    const StageDef *st = &STAGES[job->stage];
    const float fov = 0.78f;
    const float max_dist = st->is_space ? 96.0f : 78.0f;
    const int rw = job->rw, rh = job->rh;
    const float inv_rw = 1.0f / (float)rw;
    const float inv_rh = 1.0f / (float)rh;

    /* Iluminacion direccional segun normal de cara: 0:-X, 1:+X, 2:-Y, 3:+Y(arriba), 4:-Z, 5:+Z */
    static const float FACE_SHADE[6] = { 0.80f, 0.96f, 0.60f, 1.08f, 0.76f, 0.92f };
    static const float NRM_X[6] = {-1.0f, 1.0f,  0.0f, 0.0f,  0.0f, 0.0f};
    static const float NRM_Y[6] = { 0.0f, 0.0f, -1.0f, 1.0f,  0.0f, 0.0f};
    static const float NRM_Z[6] = { 0.0f, 0.0f,  0.0f, 0.0f, -1.0f, 1.0f};

    for (int py = y0; py < y1; py++) {
        float ny = (1.0f - 2.0f * ((py + 0.5f) * inv_rh)) * fov;
        uint32_t *row = job->out_buf + py * rw;

        for (int px = 0; px < rw; px++) {
            float nx = (2.0f * ((px + 0.5f) * inv_rw) - 1.0f) * fov;

            float dx = job->fwd_x + job->right_x * nx + job->up_x * ny;
            float dy = job->fwd_y + job->right_y * nx + job->up_y * ny;
            float dz = job->fwd_z + job->right_z * nx + job->up_z * ny;
            float inv_len = 1.0f / sqrtf(dx*dx + dy*dy + dz*dz);
            dx *= inv_len; dy *= inv_len; dz *= inv_len;

            /* Cielo degradado + sol brillante en etapas diurnas o estrellas en el espacio */
            float sky_t = 0.5f - dy * 0.65f;
            if (sky_t < 0.0f) sky_t = 0.0f;
            if (sky_t > 1.0f) sky_t = 1.0f;
            uint32_t sky_col = lerp_rgb(st->sky_top, st->sky_bot, sky_t);

            if (st->is_space) {
                /* Etapa 4 (Espacio): intacta y probada */
                int sx = (int)floorf(dx * 55.0f);
                int sy = (int)floorf(dy * 55.0f);
                int sz = (int)floorf(dz * 55.0f);
                uint32_t sh = vox_hash(sx, sy, sz);
                if ((sh & 0xFF) == 0) {
                    uint32_t star = ((sh >> 8) & 1) ? 0xFFF2CC : 0xCCE6FF;
                    sky_col = 0xFF000000u | star;
                }
            } else {
                /* Sol calido con halo atmosferico + nubes procedurales suaves en cielo diurno */
                if (dy > 0.06f) {
                    float inv_dy = 1.0f / (dy + 0.12f);
                    float cx_c = dx * inv_dy * 1.9f + job->anim_time * 0.05f;
                    float cz_c = dz * inv_dy * 1.9f - job->anim_time * 0.03f;
                    float cld = sinf(cx_c) * cosf(cz_c) + 0.5f * sinf(cx_c * 2.1f + cz_c * 1.6f);
                    if (cld > 0.38f) {
                        float cm = (cld - 0.38f) * 0.72f;
                        float horizon_fade = (dy - 0.06f) * 3.5f;
                        if (horizon_fade > 1.0f) horizon_fade = 1.0f;
                        if (cm > 0.65f) cm = 0.65f;
                        sky_col = lerp_rgb(sky_col, 0xFFFBF5, cm * horizon_fade);
                    }
                }
                float sun_dot = dx * SUN_X + dy * SUN_Y + dz * SUN_Z;
                if (sun_dot > 0.992f) {
                    sky_col = 0xFFFFFCE0u;
                } else if (sun_dot > 0.92f) {
                    float halo = (sun_dot - 0.92f) / 0.072f;
                    sky_col = lerp_rgb(sky_col, 0xFFF4B8, halo * halo * 0.65f);
                }
            }

            int hx = 0, hy = 0, hz = 0, hface = 3;
            float hdist = 0.0f;
            if (world_raycast(w, job->cam_x, job->cam_y, job->cam_z,
                              dx, dy, dz, max_dist, &hx, &hy, &hz, &hdist, &hface)) {
                int idx = vox_idx(hx, hy, hz);
                uint8_t flv = w->voxels[idx];
                uint8_t flg = w->flags[idx];
                int fi = (flv >= 1 && flv <= NUM_FLAVORS) ? (flv - 1) : 0;

                uint32_t base_rgb;
                float shade = FACE_SHADE[hface % 6];
                bool target_border = false;

                if (st->is_space) {
                    /* Etapa 4 (Planeta Tierra en el espacio): conservamos el shader probado */
                    if (flg & 1) {
                        uint32_t h = vox_hash(hx, hy, hz);
                        base_rgb = scale_rgb(FLAVORS[fi].crust_rgb, 0.94f + ((h & 0x1F) / 31.0f) * 0.12f);
                    } else {
                        uint32_t h = vox_hash(hx, hy, hz);
                        bool is_cream = ((hy & 1) == 0);
                        if (fi == 8) {
                            static const uint32_t SP[4] = {0xFF4488, 0x44CCFF, 0xFFDD33, 0x55EE66};
                            base_rgb = ((h & 7) == 0) ? SP[(h >> 3) & 3] :
                                       (is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb);
                        } else if (fi == 17) {
                            base_rgb = ((h & 7) == 0) ? 0x2B1B14 :
                                       (is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb);
                        } else if (fi == 19) {
                            float glow = 0.85f + 0.25f * sinf(job->anim_time * 4.0f + (hx + hy + hz) * 0.5f);
                            base_rgb = scale_rgb(is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].crust_rgb, glow);
                        } else {
                            base_rgb = is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb;
                            base_rgb = scale_rgb(base_rgb, 0.90f + ((h & 0x1F) / 31.0f) * 0.18f);
                        }
                    }
                } else {
                    /* Etapas 0..3 (especialmente Sycamore Lane):
                       Calculamos el punto exacto de impacto y las coordenadas UV (0..1) */
                    float hit_x = job->cam_x + dx * hdist;
                    float hit_y = job->cam_y + dy * hdist;
                    float hit_z = job->cam_z + dz * hdist;
                    float u, v;
                    if (hface == 2 || hface == 3) {
                        u = hit_x - floorf(hit_x);
                        v = hit_z - floorf(hit_z);
                    } else if (hface == 0 || hface == 1) {
                        u = hit_z - floorf(hit_z);
                        v = hit_y - floorf(hit_y);
                    } else {
                        u = hit_x - floorf(hit_x);
                        v = hit_y - floorf(hit_y);
                    }

                    base_rgb = sample_surface_color(fi, (flg & 1) != 0, hx, hy, hz, hface, u, v, job->anim_time, dx, dy, dz);

                    /* Contorno nitido en los margenes UV del bloque exacto apuntado */
                    if (job->highlight_target && hx == job->tx && hy == job->ty && hz == job->tz) {
                        if (u < 0.06f || u > 0.94f || v < 0.06f || v > 0.94f) {
                            target_border = true;
                        }
                    }

                    /* Sombras reales + Oclusion Ambiental + Luz interior calida dentro de casas */
                    if (job->use_shadows) {
                        /* Revisar si el punto esta bajo techo (cuarto interior de la casa) */
                        bool indoors = false;
                        for (int cy = hy + 2; cy <= hy + 11 && cy < WORLD_Y; cy++) {
                            if (w->voxels[vox_idx(hx, cy, hz)] != 0) { indoors = true; break; }
                        }

                        float ao = compute_edge_ao(w, hx, hy, hz, hface, u, v);
                        if (indoors) {
                            /* Luz acogedora dentro del cuarto para que el dibujo se vea claro */
                            shade = shade * (0.72f + ao * 0.28f);
                            if (shade < 0.78f) shade = 0.78f;
                        } else {
                            shade *= ao;
                            int f6 = hface % 6;
                            float ndotl = NRM_X[f6] * SUN_X + NRM_Y[f6] * SUN_Y + NRM_Z[f6] * SUN_Z;
                            if (ndotl > 0.05f && hdist < 46.0f) {
                                float sox = hit_x + NRM_X[f6] * 0.06f;
                                float soy = hit_y + NRM_Y[f6] * 0.06f;
                                float soz = hit_z + NRM_Z[f6] * 0.06f;
                                if (world_raycast_shadow(w, sox, soy, soz, SUN_X, SUN_Y, SUN_Z, 18)) {
                                    shade *= 0.64f; /* Sombra solar exterior */
                                }
                            }
                        }
                    }
                }

                /* Resalte suave del bloque apuntado por la mira */
                if (job->highlight_target && abs(hx - job->tx) <= 1 && abs(hy - job->ty) <= 1 && abs(hz - job->tz) <= 1) {
                    shade *= 1.12f;
                }

                uint32_t lit = scale_rgb(base_rgb, shade);
                if (target_border) {
                    /* Borde luminoso dorado/oscuro para ver exactamente que bloque vas a morder */
                    lit = lerp_rgb(lit, 0xFFEE55, 0.78f);
                }

                /* Niebla atmosferica a la distancia */
                float fog_start = st->is_space ? 64.0f : 40.0f;
                if (hdist > fog_start) {
                    float ft = (hdist - fog_start) / (max_dist - fog_start);
                    lit = lerp_rgb(lit, sky_col, ft * (st->is_space ? 0.55f : 0.78f));
                }
                row[px] = lit;
            } else {
                row[px] = sky_col;
            }
        }
    }
}

static void *worker_main(void *arg) {
    int tid = *(int *)arg;
    free(arg);
    int my_gen = 0;

    for (;;) {
        pthread_mutex_lock(&g_mutex);
        while (!g_pool_stop && g_job_gen == my_gen) {
            pthread_cond_wait(&g_cond_start, &g_mutex);
        }
        if (g_pool_stop) {
            pthread_mutex_unlock(&g_mutex);
            break;
        }
        my_gen = g_job_gen;
        RenderJob job = g_cur_job;
        pthread_mutex_unlock(&g_mutex);

        int band = job.rh / (MAX_WORKERS + 1);
        int y0 = tid * band;
        int y1 = (tid + 1) * band;
        render_scanlines(&job, y0, y1);

        pthread_mutex_lock(&g_mutex);
        g_workers_done++;
        if (g_workers_done == MAX_WORKERS) {
            pthread_cond_signal(&g_cond_done);
        }
        pthread_mutex_unlock(&g_mutex);
    }
    return NULL;
}

void renderer_init(Game *g) {
    (void)g;
    if (g_pool_init) return;
    g_pool_stop = false;
    g_job_gen = 0;
    for (int i = 0; i < MAX_WORKERS; i++) {
        int *tid = (int *)malloc(sizeof(int));
        *tid = i;
        pthread_create(&g_workers[i], NULL, worker_main, tid);
    }
    g_pool_init = true;
}

void renderer_shutdown(void) {
    if (!g_pool_init) return;
    pthread_mutex_lock(&g_mutex);
    g_pool_stop = true;
    pthread_cond_broadcast(&g_cond_start);
    pthread_mutex_unlock(&g_mutex);
    for (int i = 0; i < MAX_WORKERS; i++) {
        pthread_join(g_workers[i], NULL);
    }
    g_pool_init = false;
}

/* Renderiza la escena 3D a 180p, 240p o 360p y escala rapido al lienzo 360x360 */
static void render_3d_scene(Game *g, float cx, float cy, float cz, float yaw, float pitch, bool show_target) {
    static const int RES_TABLE[3] = { 180, 240, 360 };
    int q = g->gfx_quality;
    if (q < 0) q = 0; else if (q > 2) q = 2;
    /* En el espacio (Etapa 4) mantenemos 180p super fluido si esta en default para no mover lo probado */
    int res = (STAGES[g->save.stage].is_space && q == 1) ? 180 : RES_TABLE[q];

    float cosy = cosf(yaw), siny = sinf(yaw);
    float cosp = cosf(pitch), sinp = sinf(pitch);

    g_cur_job.g = g;
    g_cur_job.cam_x = cx;
    g_cur_job.cam_y = cy;
    g_cur_job.cam_z = cz;
    g_cur_job.fwd_x = cosy * cosp;
    g_cur_job.fwd_y = sinp;
    g_cur_job.fwd_z = siny * cosp;
    g_cur_job.right_x = -siny;
    g_cur_job.right_y = 0.0f;
    g_cur_job.right_z = cosy;
    g_cur_job.up_x = -cosy * sinp;
    g_cur_job.up_y = cosp;
    g_cur_job.up_z = -siny * sinp;
    g_cur_job.out_buf = g->render_buf;
    g_cur_job.rw = res;
    g_cur_job.rh = res;
    g_cur_job.stage = g->save.stage;
    g_cur_job.anim_time = g->state_timer;
    g_cur_job.use_shadows = g->gfx_shadows;
    g_cur_job.highlight_target = show_target && g->has_target;
    g_cur_job.tx = g->target_x;
    g_cur_job.ty = g->target_y;
    g_cur_job.tz = g->target_z;

    if (g_pool_init) {
        pthread_mutex_lock(&g_mutex);
        g_workers_done = 0;
        g_job_gen++;
        pthread_cond_broadcast(&g_cond_start);
        pthread_mutex_unlock(&g_mutex);

        int band = res / (MAX_WORKERS + 1);
        render_scanlines(&g_cur_job, MAX_WORKERS * band, res);

        pthread_mutex_lock(&g_mutex);
        while (g_workers_done < MAX_WORKERS) {
            pthread_cond_wait(&g_cond_done, &g_mutex);
        }
        pthread_mutex_unlock(&g_mutex);
    } else {
        render_scanlines(&g_cur_job, 0, res);
    }

    /* Escalado rapido al framebuffer UI 360x360 */
    if (res == SCREEN_W) {
        memcpy(g->ui_buf, g->render_buf, SCREEN_W * SCREEN_H * sizeof(uint32_t));
    } else if (res == 180) {
        for (int y = 0; y < 180; y++) {
            const uint32_t *src = g->render_buf + y * 180;
            uint32_t *dst0 = g->ui_buf + (y * 2) * SCREEN_W;
            uint32_t *dst1 = dst0 + SCREEN_W;
            for (int x = 0; x < 180; x++) {
                uint32_t c = src[x];
                dst0[x * 2] = c; dst0[x * 2 + 1] = c;
                dst1[x * 2] = c; dst1[x * 2 + 1] = c;
            }
        }
    } else {
        /* 240 -> 360 suave (cada bloque 2x2 se expande a 3x3 mezclando pixeles intermedios con bits!) */
        for (int by = 0; by < 120; by++) {
            const uint32_t *s0 = g->render_buf + (by * 2) * 240;
            const uint32_t *s1 = s0 + 240;
            uint32_t *d0 = g->ui_buf + (by * 3) * SCREEN_W;
            uint32_t *d1 = d0 + SCREEN_W;
            uint32_t *d2 = d1 + SCREEN_W;
            for (int bx = 0; bx < 120; bx++) {
                int sx = bx * 2;
                int dx_i = bx * 3;
                uint32_t a = s0[sx], b = s0[sx + 1];
                uint32_t c = s1[sx], d = s1[sx + 1];
                uint32_t ab = avg2_rgb(a, b);
                uint32_t cd = avg2_rgb(c, d);
                d0[dx_i] = a;           d0[dx_i + 1] = ab;               d0[dx_i + 2] = b;
                d1[dx_i] = avg2_rgb(a, c); d1[dx_i + 1] = avg2_rgb(ab, cd); d1[dx_i + 2] = avg2_rgb(b, d);
                d2[dx_i] = c;           d2[dx_i + 1] = cd;               d2[dx_i + 2] = d;
            }
        }
    }
}

/* Proyecta un punto 3D a pantalla 360x360 (para migas volando y el OVNI) */
static bool project_point(const RenderJob *job, float wx, float wy, float wz, int *sx, int *sy, float *depth) {
    float rx = wx - job->cam_x;
    float ry = wy - job->cam_y;
    float rz = wz - job->cam_z;
    float z = rx * job->fwd_x + ry * job->fwd_y + rz * job->fwd_z;
    if (z <= 0.35f) return false;
    float x = rx * job->right_x + ry * job->right_y + rz * job->right_z;
    float y = rx * job->up_x    + ry * job->up_y    + rz * job->up_z;
    const float inv_fov = 1.0f / 0.78f;
    *sx = (int)((0.5f + 0.5f * (x / z) * inv_fov) * SCREEN_W);
    *sy = (int)((0.5f - 0.5f * (y / z) * inv_fov) * SCREEN_H);
    if (depth) *depth = z;
    return true;
}

static void draw_sky_ufo(Game *g) {
    float t = g->state_timer;
    float ux = 32.0f + cosf(t * 0.45f) * 18.0f;
    float uy = STAGES[g->save.stage].is_space ? (56.0f + sinf(t * 1.1f) * 3.0f) : (34.0f + sinf(t * 1.5f) * 2.0f);
    float uz = 32.0f + sinf(t * 0.45f) * 18.0f;
    int sx, sy;
    float depth;
    if (!project_point(&g_cur_job, ux, uy, uz, &sx, &sy, &depth)) return;
    int rad = (int)(160.0f / depth);
    if (rad < 6) rad = 6;
    if (rad > 36) rad = 36;
    if (sx < -40 || sx > SCREEN_W + 40 || sy < -40 || sy > SCREEN_H + 40) return;

    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, sx - rad / 2, sy + 2, rad, rad * 2, 0x55FF99, 55);
    draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, sx, sy - rad / 4, rad / 2, 0x88FFBB);
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx - rad, sy - 3, rad * 2, 7, 0x99AACC);
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx - rad + 2, sy - 1, rad * 2 - 4, 3, 0xDDE6F5);
    for (int i = -2; i <= 2; i++) {
        uint32_t lc = (((int)(t * 6.0f) + i) & 1) ? 0xFF4488 : 0xFFEE44;
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx + i * (rad / 3) - 1, sy, 3, 3, lc);
    }
}

/* Utensilio en primera persona con brillo metalico y contorno de sombra */
static void draw_utensil_viewmodel(Game *g) {
    const UtensilDef *u = &UTENSILS[g->save.equipped_utensil];
    float bob_x = cosf(g->bob_phase) * 5.0f;
    float bob_y = fabsf(sinf(g->bob_phase)) * 6.0f;
    float swing = sinf(g->swing_anim * 3.14159f);

    int bx = 278 + (int)(bob_x - swing * 64.0f);
    int by = 290 + (int)(bob_y - swing * 48.0f);

    uint32_t main_c  = u->color_main;
    uint32_t acc_c   = u->color_accent;
    uint32_t dark_c  = scale_rgb(main_c, 0.50f);
    uint32_t shine_c = add_rgb(main_c, 42, 42, 48);

    /* Mango diagonal: 1) borde oscuro, 2) cuerpo metalico con brillo */
    for (int i = 0; i < 66; i++) {
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx + i - 6, by + i - 6, 13, 13, 0x1A1E2E);
    }
    for (int i = 0; i < 66; i++) {
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx + i - 5, by + i - 5, 11, 11, acc_c);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx + i - 3, by + i - 3, 7, 7, main_c);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx + i - 3, by + i - 3, 2, 2, shine_c);
    }

    switch (u->shape) {
        case SHAPE_SPHERE: /* Tenedor con brillo metalico */
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 17, by - 17, 24, 24, 0x1A1E2E);
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 16, by - 16, 22, 22, dark_c);
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 14, by - 14, 18, 18, main_c);
            for (int t = -1; t <= 1; t++) {
                int ox = t * 8, oy = -t * 8;
                for (int k = 0; k < 26; k++) {
                    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 11 + ox - k, by - 11 + oy - k, 7, 7, dark_c);
                }
                for (int k = 0; k < 26; k++) {
                    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 10 + ox - k, by - 10 + oy - k, 5, 5, main_c);
                    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 10 + ox - k, by - 10 + oy - k, 2, 2, shine_c);
                }
            }
            break;

        case SHAPE_RIBBON: /* Cuchillo / Espatula */
            for (int k = 0; k < 44; k++) {
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 6 - k, by - 6 - k, 16, 10, dark_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 4 - k, by - 5 - k, 13, 7, main_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 4 - k, by - 5 - k, 12, 2, shine_c);
            }
            break;

        case SHAPE_OVAL: /* Cuchara / Cucharon */
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 22, by - 22, 23, 0x1A1E2E);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 22, by - 22, 21, dark_c);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 22, by - 22, 18, main_c);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 25, by - 25, 11, scale_rgb(main_c, 0.78f));
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 16, by - 28, 4, shine_c);
            break;

        case SHAPE_WEDGE: /* Pala de pastel */
            for (int k = 0; k < 40; k++) {
                int w = 4 + (40 - k) / 2;
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - w/2, by - k - 6, w, 12, main_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - w/2, by - k - 6, w, 2, shine_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - w/2, by - k + 4, w, 3, acc_c);
            }
            break;

        case SHAPE_DOUBLE: /* Pinzas */
            for (int k = 0; k < 38; k++) {
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - 12, by - k + 4, 8, 8, main_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k + 4,  by - k - 12, 8, 8, main_c);
            }
            break;

        case SHAPE_COLOSSAL: /* Cuchara Orbital / Tenedor Dorado */
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 20, by - 20, 24, acc_c);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 20, by - 20, 19, main_c);
            for (int t = -2; t <= 2; t++) {
                for (int k = 0; k < 32; k++) {
                    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 16 + t*7 - k, by - 16 - t*7 - k, 5, 5, main_c);
                }
            }
            if (((int)(g->state_timer * 10.0f)) & 1) {
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 44, by - 46, 5, 5, 0xFFFFFF);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 12, by - 50, 4, 4, 0xFFFF99);
            }
            break;
    }

    /* Trozo de pastel con betun pegado a la punta tras morder */
    if (g->swing_anim > 0.15f && g->target_flavor >= 1 && g->target_flavor <= NUM_FLAVORS) {
        const FlavorDef *f = &FLAVORS[g->target_flavor - 1];
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 30, by - 30, 8, f->sponge_rgb);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 35, by - 31, 10, 3, f->cream_rgb);
    }
}

/* ---------------- HUD y Menus ---------------- */
static void draw_hud(Game *g) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const CrumbParticle *p = &g->particles[i];
        if (p->life <= 0.0f) continue;
        int sx, sy; float d;
        if (project_point(&g_cur_job, p->x, p->y, p->z, &sx, &sy, &d)) {
            int sz = (int)(p->size * 8.0f / (d + 1.0f));
            if (sz < 2) sz = 2;
            if (sz > 9) sz = 9;
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx - sz/2, sy - sz/2, sz, sz, p->color);
        }
    }

    draw_utensil_viewmodel(g);

    for (int i = 0; i < MAX_POPUPS; i++) {
        if (g->popups[i].timer > 0.0f) {
            draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, (int)g->popups[i].x, (int)g->popups[i].y,
                               g->popups[i].text, g->popups[i].color, 1);
        }
    }

    int cx = SCREEN_W / 2, cy = SCREEN_H / 2;
    draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy, 2, 0xFFFFFF);
    if (g->has_target && g->target_flavor >= 1 && g->target_flavor <= NUM_FLAVORS) {
        const FlavorDef *f = &FLAVORS[g->target_flavor - 1];
        int ring_r = 11 + (int)(sinf(g->state_timer * 8.0f) * 1.5f);
        draw_circle_outline(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy, ring_r, 0xFFEE55);
        draw_circle_outline(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy, ring_r + 1, f->cream_rgb);
        char tag[48];
        snprintf(tag, sizeof(tag), "%s%s", f->name, g->save.flavor_found[g->target_flavor - 1] ? "" : " [NEW!]");
        int tw = text_width(tag, 1) + 10;
        draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, cx - tw/2, cy + 16, tw, 13, 0x101220, 185);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy + 19, tag,
                           g->save.flavor_found[g->target_flavor - 1] ? 0xFFF2CC : 0xFF88DD, 1);
    }

    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 6, 6, SCREEN_W - 12, 42, 0x121526, 200);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 6, 6, SCREEN_W - 12, 42, 0xFFCC44);

    char cal_str[32], hud_line[64];
    game_format_calories(g->save.calories, cal_str, sizeof(cal_str));
    snprintf(hud_line, sizeof(hud_line), "CAL: %s", cal_str);
    draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, 14, 12, hud_line, 0xFFE466, 2);

    const StageDef *st = &STAGES[g->save.stage];
    draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, 212, 11, st->name, 0x88EEFF, 1);
    float eaten_pct = g->world.initial_solid_voxels > 0 ?
        (100.0f * (1.0f - (float)g->world.remaining_solid_voxels / (float)g->world.initial_solid_voxels)) : 0.0f;
    char pct_str[32];
    snprintf(pct_str, sizeof(pct_str), "EATEN: %.1f%%", eaten_pct);
    draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, 212, 22, pct_str, 0xFF99CC, 1);

    double next_goal = 0.0;
    const char *next_label = "EAT PLANET EARTH!";
    for (int i = 0; i < NUM_UTENSILS; i++) {
        if (!g->save.utensil_unlocked[i]) {
            next_goal = UTENSILS[i].unlock_calories;
            next_label = UTENSILS[i].name;
            break;
        }
    }
    int bar_x = 14, bar_y = 33, bar_w = SCREEN_W - 28, bar_h = 10;
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bar_x, bar_y, bar_w, bar_h, 0x22263A);
    float prog = (next_goal > 0.0) ? (float)(g->save.calories / next_goal) : (eaten_pct / 93.0f);
    if (prog > 1.0f) prog = 1.0f;
    if (prog < 0.0f) prog = 0.0f;
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bar_x + 1, bar_y + 1, (int)((bar_w - 2) * prog), bar_h - 2, 0xFF66AA);
    char goal_txt[64];
    if (next_goal > 0.0) {
        char gcal[24];
        game_format_calories(next_goal, gcal, sizeof(gcal));
        snprintf(goal_txt, sizeof(goal_txt), "NEXT: %s (%s)", next_label, gcal);
    } else {
        snprintf(goal_txt, sizeof(goal_txt), "EARTH CONSUMED: %.1f%% / 93%%", eaten_pct);
    }
    draw_text(g->ui_buf, SCREEN_W, SCREEN_H, bar_x + 4, bar_y + 2, goal_txt, 0xFFFFFF, 1);

    if (g->toast_timer > 0.0f) {
        draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 40, 56, SCREEN_W - 80, 34, 0x1A1028, 225);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 40, 56, SCREEN_W - 80, 34, g->toast_color);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 62, g->toast_title, g->toast_color, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 75, g->toast_sub, 0xFFFFFF, 1);
    } else if (g->alien_timer > 0.0f) {
        draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 16, 54, SCREEN_W - 32, 18, 0x0E241A, 200);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 16, 54, SCREEN_W - 32, 18, 0x55FF88);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 60, g->alien_msg, 0xAAFFCC, 1);
    }

    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 6, SCREEN_H - 34, SCREEN_W - 12, 28, 0x121526, 205);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 6, SCREEN_H - 34, SCREEN_W - 12, 28, 0x4A5880);

    const UtensilDef *u = &UTENSILS[g->save.equipped_utensil];
    char tool_lbl[48];
    snprintf(tool_lbl, sizeof(tool_lbl), "[L/R] %s", u->name);
    draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 12, SCREEN_H - 29, tool_lbl, u->color_main, 1);

    char btn_lbl[64];
    snprintf(btn_lbl, sizeof(btn_lbl), "A:EAT  X:UPG(%d)  Y:BOOK(%d/20)  SEL:TOOLS",
             g->save.upgrade_points, g->save.flavors_count);
    draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 12, SCREEN_H - 17, btn_lbl,
              g->save.upgrade_points > 0 ? 0xFFEE66 : 0xB8C4DC, 1);

    if (g->show_fps) {
        char fps_s[20];
        snprintf(fps_s, sizeof(fps_s), "%.0f FPS", g->fps);
        draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W - 56, 54, fps_s, 0x66FF88, 1);
    }
}

static void draw_title_screen(Game *g) {
    float a = g->state_timer * 0.45f;
    float cx = 32.0f + cosf(a) * 44.0f;
    float cz = 32.0f + sinf(a) * 44.0f;
    float cy = 36.0f + sinf(a * 0.7f) * 6.0f;
    float yaw = atan2f(32.0f - cz, 32.0f - cx);
    float pitch = atan2f(32.0f - cy, 44.0f);

    if (g->save.stage != 4) {
        g->save.stage = 4;
        world_generate(&g->world, 4);
        uint8_t dummy_f; double dummy_c;
        world_carve(g, 48, 36, 44, 11.0f, SHAPE_WEDGE, &dummy_f, &dummy_c);
    }
    render_3d_scene(g, cx, cy, cz, yaw, pitch, false);

    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 24, 24, SCREEN_W - 48, 72, 0x180C24, 210);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 24, 24, SCREEN_W - 48, 72, 0xFF88CC);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 34, "EAT THE EARTH", 0xFFE455, 3);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 64, "CAKE PLANET V2 - R36 ULTRA", 0xFF99DD, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 78, "NATIVE C/SDL2 HD VOXEL ENGINE", 0x88EEFF, 1);

    const char *items[3] = { "NEW BIRTHDAY RUN", "CONTINUE SAVED EARTH", "QUIT" };
    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 58, 224, SCREEN_W - 116, 86, 0x121528, 225);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 58, 224, SCREEN_W - 116, 86, 0xFFCC44);
    for (int i = 0; i < 3; i++) {
        int y = 236 + i * 24;
        if (g->menu_cursor == i) {
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 68, y - 4, SCREEN_W - 136, 18, 0xFF5599);
        }
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, y, items[i],
                           g->menu_cursor == i ? 0xFFFFFF : 0xCCD4E8, 1);
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 330, "D-PAD/STICK: MOVE  A: SELECT", 0xFFEEAA, 1);
}

static void draw_intro_screen(Game *g) {
    for (int y = 0; y < SCREEN_H; y++) {
        uint32_t col = lerp_rgb(0x160B2E, 0x351854, (float)y / (float)SCREEN_H);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 0, y, SCREEN_W, 1, col);
    }
    int cx = SCREEN_W / 2;
    if (g->intro_step == 0) {
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 80, 175, 200, 14, 0x8F5A2B);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 125, 125, 110, 50, 0xFFF2CC);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 125, 125, 110, 16, 0xFF77BB);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 125, 148, 110, 8, 0xFF4488);
        for (int i = -1; i <= 1; i++) {
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx + i*26 - 3, 102, 6, 23, 0x66CCFF);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + i*26, 96, 5, 0xFFEE33);
        }
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 36, "SYCAMORE LANE - YOUR BIRTHDAY!", 0xFFEE66, 1);
    } else if (g->intro_step == 1) {
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, 78, 22, 0x88FFAA);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 50, 74, 100, 14, 0x99AACC);
        draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, cx - 28, 88, 56, 110, 0xFF66CC, 130);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, 178, 42, 0x1E6BB8);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 32, 164, 64, 10, 0xFF88AA);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 28, 174, 56, 10, 0xFFF2CC);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 24, 184, 48, 10, 0xA81828);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 24, "ZAP!! EVERYTHING IS CAKE!", 0xFF77CC, 2);
    } else {
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx - 45, 135, 32, 0x55DD77);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx - 56, 130, 8, 0x111111);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx - 34, 130, 8, 0x111111);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + 45, 135, 32, 0x66BBFF);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + 34, 130, 8, 0x111111);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + 56, 130, 8, 0x111111);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 32, "ZORP & BLIP'S ONE RULE:", 0x66FF99, 2);
    }

    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 16, 224, SCREEN_W - 32, 108, 0x0F1224, 235);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 16, 224, SCREEN_W - 32, 108, 0xFFCC44);
    if (g->intro_step == 0) {
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 240, "IT WAS A NORMAL BIRTHDAY PARTY", 0xFFFFFF, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 256, "ON SYCAMORE LANE... UNTIL TWO", 0xFFFFFF, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 272, "HUNGRY ALIENS CRASHED THE SKY!", 0xFFEE66, 1);
    } else if (g->intro_step == 1) {
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 240, "ZORP: WE TURNED THE ENTIRE", 0xAAFFCC, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 256, "PLANET EARTH INTO LAYERED CAKE!", 0xFF99DD, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 272, "EVEN YOUR NEIGHBOR'S RED CAR!", 0xFFFFFF, 1);
    } else {
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 238, "EAT THE ENTIRE PLANET EARTH...", 0xFFEE55, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 254, "OR WE EAT YOU INSTEAD!!", 0xFF5566, 1);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 272, "GRAB YOUR DESSERT FORK & DIG IN!", 0x88EEFF, 1);
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 308, "A: NEXT   B/START: SKIP", 0xAABBDD, 1);
}

static void draw_menu_backdrop(Game *g, const char *title, uint32_t border_col) {
    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 12, 12, SCREEN_W - 24, SCREEN_H - 24, 0x101324, 235);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 12, 12, SCREEN_W - 24, SCREEN_H - 24, border_col);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 22, title, border_col, 2);
}

static void draw_upgrades_menu(Game *g) {
    draw_menu_backdrop(g, "BODY UPGRADES", 0x66EE88);
    char pts[48];
    snprintf(pts, sizeof(pts), "AVAILABLE POINTS: %d", g->save.upgrade_points);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 46, pts, 0xFFEE55, 1);

    for (int i = 0; i < NUM_UPGRADES; i++) {
        int y = 68 + i * 48;
        bool sel = (g->menu_cursor == i);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 24, y, SCREEN_W - 48, 42, sel ? 0x263458 : 0x181D34);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 24, y, SCREEN_W - 48, 42, sel ? 0xFFEE55 : 0x3A4568);

        char row[48];
        snprintf(row, sizeof(row), "%s  LV %d/10", UPGRADE_NAMES[i], g->save.upgrade_level[i]);
        draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 32, y + 6, row, sel ? 0xFFFFFF : 0xCCD8EE, 1);
        draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 32, y + 19, UPGRADE_DESCS[i], 0x88CCFF, 1);

        for (int lv = 0; lv < 10; lv++) {
            uint32_t pc = (lv < g->save.upgrade_level[i]) ? 0x66EE88 : 0x2E354E;
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 32 + lv * 14, y + 31, 11, 6, pc);
        }
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 322, "A: SPEND 1 PT   B/X: BACK", 0xAABBDD, 1);
}

static void draw_utensils_menu(Game *g) {
    draw_menu_backdrop(g, "15 UTENSILS", 0xFFCC44);
    int visible = 8;
    int start = g->menu_cursor - visible / 2;
    if (start < 0) start = 0;
    if (start > NUM_UTENSILS - visible) start = NUM_UTENSILS - visible;

    for (int r = 0; r < visible; r++) {
        int i = start + r;
        int y = 52 + r * 32;
        bool sel = (i == g->menu_cursor);
        bool unl = g->save.utensil_unlocked[i];
        bool eqp = (i == g->save.equipped_utensil);

        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 24, y, SCREEN_W - 48, 28, sel ? 0x2D2A4A : 0x181B30);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 24, y, SCREEN_W - 48, 28,
                          eqp ? 0x66EE88 : (sel ? 0xFFCC44 : 0x333B55));
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 30, y + 5, 16, 18, unl ? UTENSILS[i].color_main : 0x333344);

        char line1[48];
        if (unl) {
            snprintf(line1, sizeof(line1), "%d. %s%s", i + 1, UTENSILS[i].name, eqp ? " [ON]" : "");
            draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 52, y + 5, line1, eqp ? 0x66FF99 : 0xFFFFFF, 1);
            draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 52, y + 16, UTENSILS[i].desc, 0x99BBEE, 1);
        } else {
            char cstr[24];
            game_format_calories(UTENSILS[i].unlock_calories, cstr, sizeof(cstr));
            snprintf(line1, sizeof(line1), "%d. ??? (LOCKED)", i + 1);
            draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 52, y + 5, line1, 0x777E96, 1);
            char req[48];
            snprintf(req, sizeof(req), "UNLOCK AT %s CAL", cstr);
            draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 52, y + 16, req, 0xAA8844, 1);
        }
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 322, "A: EQUIP   B: BACK", 0xAABBDD, 1);
}

static void draw_flavors_menu(Game *g) {
    draw_menu_backdrop(g, "FLAVOR BOOK", 0xFF88CC);
    char hdr[48];
    snprintf(hdr, sizeof(hdr), "DISCOVERED: %d / %d CAKE FLAVORS", g->save.flavors_count, NUM_FLAVORS);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 44, hdr, 0xFFEE88, 1);

    int visible = 8;
    int start = g->menu_cursor - visible / 2;
    if (start < 0) start = 0;
    if (start > NUM_FLAVORS - visible) start = NUM_FLAVORS - visible;

    for (int r = 0; r < visible; r++) {
        int i = start + r;
        int y = 60 + r * 31;
        bool sel = (i == g->menu_cursor);
        bool found = g->save.flavor_found[i];

        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 24, y, SCREEN_W - 48, 27, sel ? 0x341E3E : 0x181B30);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 24, y, SCREEN_W - 48, 27,
                          sel ? 0xFF88CC : (found ? 0x554466 : 0x2B3048));
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 30, y + 4, 18, 19, found ? FLAVORS[i].sponge_rgb : 0x2A2D3E);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 30, y + 11, 18, 5, found ? FLAVORS[i].cream_rgb : 0x3A3D52);

        char title[48];
        snprintf(title, sizeof(title), "%02d. %s", i + 1, found ? FLAVORS[i].name : "??? UNDISCOVERED");
        draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 54, y + 4, title, found ? 0xFFFFFF : 0x778099, 1);
        draw_text(g->ui_buf, SCREEN_W, SCREEN_H, 54, y + 15, FLAVORS[i].location_hint, found ? 0xFFBBDD : 0x667799, 1);
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 322, "UP/DOWN: BROWSE   B/Y: BACK", 0xAABBDD, 1);
}

static void draw_pause_menu(Game *g) {
    static const char *Q_NAMES[3] = { "180P FAST", "240P HD", "360P ULTRA" };
    draw_menu_backdrop(g, "PAUSED", 0x88EEFF);
    char items[7][48];
    snprintf(items[0], sizeof(items[0]), "RESUME EATING");
    snprintf(items[1], sizeof(items[1]), "STAGE: %s (%d/%d)",
             STAGES[g->save.stage].name, g->save.stage + 1, g->save.max_stage_unlocked + 1);
    snprintf(items[2], sizeof(items[2]), "GROWTH SPEED: %dX", g->save.speed_mult);
    snprintf(items[3], sizeof(items[3]), "3D QUALITY: %s", Q_NAMES[g->gfx_quality % 3]);
    snprintf(items[4], sizeof(items[4]), "SHADOWS + AO: %s", g->gfx_shadows ? "ON" : "OFF");
    snprintf(items[5], sizeof(items[5]), "FPS COUNTER: %s", g->show_fps ? "ON" : "OFF");
    snprintf(items[6], sizeof(items[6]), "SAVE & QUIT");

    for (int i = 0; i < 7; i++) {
        int y = 58 + i * 34;
        bool sel = (g->menu_cursor == i);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 34, y, SCREEN_W - 68, 28, sel ? 0x244266 : 0x181D34);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 34, y, SCREEN_W - 68, 28, sel ? 0x88EEFF : 0x3A4568);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, y + 10, items[i],
                           sel ? 0xFFFFFF : 0xB8C6E0, 1);
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 314, "SELECT+START: INSTANT SAVE & EXIT", 0xFFEE88, 1);
}

static void draw_stage_transition(Game *g) {
    draw_menu_backdrop(g, "GROWTH SPURT!", 0xFFEE44);
    const StageDef *st = &STAGES[g->next_stage_target];
    int cx = SCREEN_W / 2;
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 78, "YOU GREW HUGE!!", 0xFF88CC, 2);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 118, "NEW SCALE UNLOCKED:", 0xB8C8E8, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 142, st->name, 0x88EEFF, 2);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 170, st->subtitle, 0xFFFFFF, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 188, st->scale_label, 0xFFEE66, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 224, "+3 UPGRADE POINTS!", 0x66FF99, 2);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 286, "A: ZOOM OUT TO NEW STAGE!", 0xFFEE55, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 306, "B: STAY HERE FOR NOW", 0xAABBDD, 1);
}

static void draw_victory_screen(Game *g) {
    for (int y = 0; y < SCREEN_H; y++) {
        uint32_t col = lerp_rgb(0x100828, 0x38124C, (float)y / (float)SCREEN_H);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 0, y, SCREEN_W, 1, col);
    }
    int cx = SCREEN_W / 2;
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 16, 16, SCREEN_W - 32, SCREEN_H - 32, 0xFFD844);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 34, "YOU ATE", 0xFFEE55, 3);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 66, "THE ENTIRE EARTH!", 0xFF88CC, 2);

    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 32, 114, 64, 22, 0xFFD844);
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 32, 98, 12, 18, 0xFFD844);
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 6,  92, 12, 24, 0xFFD844);
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx + 20, 98, 12, 18, 0xFFD844);
    draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, 124, 5, 0xFF4488);

    char cal_s[32], stat1[64], stat2[64], stat3[64];
    game_format_calories(g->save.calories, cal_s, sizeof(cal_s));
    snprintf(stat1, sizeof(stat1), "TOTAL CALORIES: %s", cal_s);
    snprintf(stat2, sizeof(stat2), "FLAVORS FOUND: %d / %d", g->save.flavors_count, NUM_FLAVORS);
    snprintf(stat3, sizeof(stat3), "BITES TAKEN: %u", g->save.bites_taken);

    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 158, "ZORP & BLIP FLED IN TERROR!", 0x66FF99, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 186, stat1, 0xFFEE66, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 206, stat2, 0xFF99DD, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 226, stat3, 0x88EEFF, 1);

    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 278, "A: BAKE ANOTHER EARTH!", 0xFFEE55, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 300, "B: RETURN TO TITLE", 0xAABBDD, 1);
}

void renderer_draw(Game *g) {
    if (g->state == STATE_TITLE) {
        draw_title_screen(g);
        return;
    }
    if (g->state == STATE_INTRO) {
        draw_intro_screen(g);
        return;
    }
    if (g->state == STATE_VICTORY) {
        draw_victory_screen(g);
        return;
    }

    float bob_y = (g->state == STATE_PLAYING && !STAGES[g->save.stage].is_space) ?
                  sinf(g->bob_phase * 2.0f) * 0.08f : 0.0f;
    render_3d_scene(g, g->save.px, g->save.py + bob_y, g->save.pz,
                    g->save.yaw, g->save.pitch, g->state == STATE_PLAYING);

    if (g->save.stage == 0 || g->save.stage == 4) {
        draw_sky_ufo(g);
    }

    if (g->state == STATE_PLAYING) {
        draw_hud(g);
    } else if (g->state == STATE_UPGRADES) {
        draw_upgrades_menu(g);
    } else if (g->state == STATE_UTENSILS) {
        draw_utensils_menu(g);
    } else if (g->state == STATE_FLAVORS) {
        draw_flavors_menu(g);
    } else if (g->state == STATE_PAUSE) {
        draw_pause_menu(g);
    } else if (g->state == STATE_STAGE_TRANSITION) {
        draw_stage_transition(g);
    }
}
