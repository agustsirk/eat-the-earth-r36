#include "game.h"
#include "font.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

/* ---------------- Color utilities ---------------- */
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

static inline uint32_t vox_hash(int x, int y, int z) {
    uint32_t h = (uint32_t)(x * 374761393u + y * 668265263u + z * 1274126177u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* ---------------- Persistent Worker Thread Pool (4-core RK3326 friendly) ---------------- */
#define MAX_WORKERS 3

typedef struct {
    const Game *g;
    float cam_x, cam_y, cam_z;
    float fwd_x, fwd_y, fwd_z;
    float right_x, right_y, right_z;
    float up_x, up_y, up_z;
    uint32_t *out_buf;
    int stage;
    float anim_time;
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

static void render_scanlines(const RenderJob *job, int y0, int y1) {
    const VoxelWorld *w = &job->g->world;
    const StageDef *st = &STAGES[job->stage];
    const float fov = 0.78f;
    const float max_dist = st->is_space ? 96.0f : 78.0f;

    /* Face shading multipliers: 0:-X, 1:+X, 2:-Y(bottom), 3:+Y(top), 4:-Z, 5:+Z */
    static const float FACE_SHADE[6] = { 0.82f, 0.90f, 0.62f, 1.08f, 0.76f, 0.94f };

    for (int py = y0; py < y1; py++) {
        float ny = (1.0f - 2.0f * ((py + 0.5f) / (float)RENDER_H)) * fov;
        uint32_t *row = job->out_buf + py * RENDER_W;

        for (int px = 0; px < RENDER_W; px++) {
            float nx = (2.0f * ((px + 0.5f) / (float)RENDER_W) - 1.0f) * fov;

            float dx = job->fwd_x + job->right_x * nx + job->up_x * ny;
            float dy = job->fwd_y + job->right_y * nx + job->up_y * ny;
            float dz = job->fwd_z + job->right_z * nx + job->up_z * ny;
            float inv_len = 1.0f / sqrtf(dx*dx + dy*dy + dz*dz);
            dx *= inv_len; dy *= inv_len; dz *= inv_len;

            /* Sky color */
            float sky_t = 0.5f - dy * 0.65f;
            if (sky_t < 0.0f) sky_t = 0.0f;
            if (sky_t > 1.0f) sky_t = 1.0f;
            uint32_t sky_col = lerp_rgb(st->sky_top, st->sky_bot, sky_t);

            if (st->is_space) {
                /* Twinkling starfield in space! */
                int sx = (int)floorf(dx * 55.0f);
                int sy = (int)floorf(dy * 55.0f);
                int sz = (int)floorf(dz * 55.0f);
                uint32_t sh = vox_hash(sx, sy, sz);
                if ((sh & 0xFF) == 0) {
                    uint32_t star = ((sh >> 8) & 1) ? 0xFFF2CC : 0xCCE6FF;
                    sky_col = 0xFF000000u | star;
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
                if (flg & 1) {
                    /* Original exterior crust (looks like car, grass, ocean, planet surface) */
                    base_rgb = FLAVORS[fi].crust_rgb;
                    /* Subtle organic shimmer on exterior */
                    uint32_t h = vox_hash(hx, hy, hz);
                    float grain = 0.94f + ((h & 0x1F) / 31.0f) * 0.12f;
                    base_rgb = scale_rgb(base_rgb, grain);
                } else {
                    /* CARVED INTERIOR: delicious multi-layered cake sponge + frosting stripes! */
                    uint32_t h = vox_hash(hx, hy, hz);
                    bool is_cream = ((hy & 1) == 0);
                    if (fi == 8) {
                        /* Funfetti Birthday: rainbow sprinkles in cream/sponge! */
                        static const uint32_t SPRINKLES[4] = {0xFF4488, 0x44CCFF, 0xFFDD33, 0x55EE66};
                        base_rgb = ((h & 7) == 0) ? SPRINKLES[(h >> 3) & 3] :
                                   (is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb);
                    } else if (fi == 17) {
                        /* Mint Chip: chocolate chips inside mint sponge! */
                        base_rgb = ((h & 7) == 0) ? 0x2B1B14 :
                                   (is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb);
                    } else if (fi == 19) {
                        /* Molten Lava Ganache: glowing caramel/lava veins! */
                        float glow = 0.85f + 0.25f * sinf(job->anim_time * 4.0f + (hx + hy + hz) * 0.5f);
                        base_rgb = scale_rgb(is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].crust_rgb, glow);
                    } else {
                        base_rgb = is_cream ? FLAVORS[fi].cream_rgb : FLAVORS[fi].sponge_rgb;
                        float crumb = 0.90f + ((h & 0x1F) / 31.0f) * 0.18f;
                        base_rgb = scale_rgb(base_rgb, crumb);
                    }
                }

                float shade = FACE_SHADE[hface % 6];
                /* Subtle ambient occlusion on lower crevices */
                if (hy > 0 && hy < WORLD_Y - 1 && !st->is_space) {
                    if (hface != 3 && w->voxels[vox_idx(hx, hy + 1, hz)] != 0) shade *= 0.92f;
                }
                /* Highlight targeted cake voxel gently */
                if (job->highlight_target && abs(hx - job->tx) <= 1 && abs(hy - job->ty) <= 1 && abs(hz - job->tz) <= 1) {
                    shade *= 1.16f;
                }

                uint32_t lit = scale_rgb(base_rgb, shade);

                /* Atmospheric fog blend (very gentle in space) */
                float fog_start = st->is_space ? 64.0f : 38.0f;
                if (hdist > fog_start) {
                    float ft = (hdist - fog_start) / (max_dist - fog_start);
                    lit = lerp_rgb(lit, sky_col, ft * (st->is_space ? 0.55f : 0.80f));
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

        int band = RENDER_H / (MAX_WORKERS + 1);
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

/* Render 3D scene from arbitrary camera into g->render_buf and upscale 2x into g->ui_buf */
static void render_3d_scene(Game *g, float cx, float cy, float cz, float yaw, float pitch, bool show_target) {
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
    g_cur_job.stage = g->save.stage;
    g_cur_job.anim_time = g->state_timer;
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

        /* Main thread renders the last band */
        int band = RENDER_H / (MAX_WORKERS + 1);
        render_scanlines(&g_cur_job, MAX_WORKERS * band, RENDER_H);

        pthread_mutex_lock(&g_mutex);
        while (g_workers_done < MAX_WORKERS) {
            pthread_cond_wait(&g_cond_done, &g_mutex);
        }
        pthread_mutex_unlock(&g_mutex);
    } else {
        render_scanlines(&g_cur_job, 0, RENDER_H);
    }

    /* Fast exact 2x nearest upscale from 180x180 -> 360x360 */
    for (int y = 0; y < RENDER_H; y++) {
        const uint32_t *src = g->render_buf + y * RENDER_W;
        uint32_t *dst0 = g->ui_buf + (y * 2) * SCREEN_W;
        uint32_t *dst1 = dst0 + SCREEN_W;
        for (int x = 0; x < RENDER_W; x++) {
            uint32_t c = src[x];
            dst0[x * 2]     = c;
            dst0[x * 2 + 1] = c;
            dst1[x * 2]     = c;
            dst1[x * 2 + 1] = c;
        }
    }
}

/* Project 3D world point to 360x360 screen coordinates for crumbs & UFO */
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

/* Draw hovering Alien UFO watching the player eat the planet! */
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

    /* Tractor beam shimmer */
    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, sx - rad / 2, sy + 2, rad, rad * 2, 0x55FF99, 55);
    /* Saucer dome */
    draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, sx, sy - rad / 4, rad / 2, 0x88FFBB);
    /* Metallic saucer disc */
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx - rad, sy - 3, rad * 2, 7, 0x99AACC);
    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx - rad + 2, sy - 1, rad * 2 - 4, 3, 0xDDE6F5);
    /* Blinking rim lights */
    for (int i = -2; i <= 2; i++) {
        uint32_t lc = (((int)(t * 6.0f) + i) & 1) ? 0xFF4488 : 0xFFEE44;
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, sx + i * (rad / 3) - 1, sy, 3, 3, lc);
    }
}

/* Draw first-person pixel-art utensil in bottom-right hand! */
static void draw_utensil_viewmodel(Game *g) {
    const UtensilDef *u = &UTENSILS[g->save.equipped_utensil];
    float bob_x = cosf(g->bob_phase) * 5.0f;
    float bob_y = fabsf(sinf(g->bob_phase)) * 6.0f;
    float swing = sinf(g->swing_anim * 3.14159f);

    int bx = 278 + (int)(bob_x - swing * 64.0f);
    int by = 290 + (int)(bob_y - swing * 48.0f);

    uint32_t main_c = u->color_main;
    uint32_t acc_c  = u->color_accent;
    uint32_t dark_c = scale_rgb(main_c, 0.55f);

    /* Handle angled diagonally from bottom-right */
    for (int i = 0; i < 66; i++) {
        int hx = bx + i;
        int hy = by + i;
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, hx - 5, hy - 5, 11, 11, acc_c);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, hx - 3, hy - 3, 7, 7, main_c);
    }

    /* Tool head based on BiteShape */
    switch (u->shape) {
        case SHAPE_SPHERE: /* Fork tines or Melon Baller */
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 16, by - 16, 22, 22, dark_c);
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 14, by - 14, 18, 18, main_c);
            /* 3 tines pointing up-left */
            for (int t = -1; t <= 1; t++) {
                int ox = t * 8;
                int oy = -t * 8;
                for (int k = 0; k < 26; k++) {
                    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 10 + ox - k, by - 10 + oy - k, 5, 5, main_c);
                }
            }
            break;

        case SHAPE_RIBBON: /* Butter Knife / Spatula / Bakery Paddle */
            for (int k = 0; k < 44; k++) {
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 6 - k, by - 6 - k, 16, 10, dark_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 4 - k, by - 5 - k, 13, 7, main_c);
            }
            break;

        case SHAPE_OVAL: /* Tablespoon / Ladle / Giant Ice Scoop */
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 22, by - 22, 22, dark_c);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 22, by - 22, 18, main_c);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 25, by - 25, 11, scale_rgb(main_c, 0.80f));
            break;

        case SHAPE_WEDGE: /* Cake Server / Pie Cutter / Tectonic Trowel */
            for (int k = 0; k < 40; k++) {
                int w = 4 + (40 - k) / 2;
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - w/2, by - k - 6, w, 12, main_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - w/2, by - k + 4, w, 3, acc_c);
            }
            break;

        case SHAPE_DOUBLE: /* Serving Tongs */
            for (int k = 0; k < 38; k++) {
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k - 12, by - k + 4, 8, 8, main_c);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - k + 4,  by - k - 12, 8, 8, main_c);
            }
            break;

        case SHAPE_COLOSSAL: /* Orbital Spoon / Golden Fork! */
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 20, by - 20, 24, acc_c);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 20, by - 20, 19, main_c);
            for (int t = -2; t <= 2; t++) {
                for (int k = 0; k < 32; k++) {
                    draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 16 + t*7 - k, by - 16 - t*7 - k, 5, 5, main_c);
                }
            }
            /* Golden sparkles! */
            if (((int)(g->state_timer * 10.0f)) & 1) {
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 44, by - 46, 5, 5, 0xFFFFFF);
                draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 12, by - 50, 4, 4, 0xFFFF99);
            }
            break;
    }

    /* Cake crumb stuck on tip right after a bite! */
    if (g->swing_anim > 0.15f && g->target_flavor >= 1 && g->target_flavor <= NUM_FLAVORS) {
        const FlavorDef *f = &FLAVORS[g->target_flavor - 1];
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, bx - 30, by - 30, 8, f->sponge_rgb);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, bx - 35, by - 31, 10, 3, f->cream_rgb);
    }
}

/* ---------------- HUD & Overlay Menus ---------------- */
static void draw_hud(Game *g) {
    /* Draw projected 3D cake crumbs */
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

    /* First-person utensil */
    draw_utensil_viewmodel(g);

    /* Floating +CAL popups */
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (g->popups[i].timer > 0.0f) {
            draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, (int)g->popups[i].x, (int)g->popups[i].y,
                               g->popups[i].text, g->popups[i].color, 1);
        }
    }

    /* Center Crosshair & Targeting Ring (just like original Eat the Earth!) */
    int cx = SCREEN_W / 2, cy = SCREEN_H / 2;
    draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy, 2, 0xFFFFFF);
    if (g->has_target && g->target_flavor >= 1 && g->target_flavor <= NUM_FLAVORS) {
        const FlavorDef *f = &FLAVORS[g->target_flavor - 1];
        int ring_r = 11 + (int)(sinf(g->state_timer * 8.0f) * 1.5f);
        draw_circle_outline(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy, ring_r, 0xFFEE55);
        draw_circle_outline(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy, ring_r + 1, f->cream_rgb);
        /* Show flavor badge under crosshair */
        char tag[48];
        snprintf(tag, sizeof(tag), "%s%s", f->name, g->save.flavor_found[g->target_flavor - 1] ? "" : " [NEW!]");
        int tw = text_width(tag, 1) + 10;
        draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, cx - tw/2, cy + 16, tw, 13, 0x101220, 185);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, cy + 19, tag,
                           g->save.flavor_found[g->target_flavor - 1] ? 0xFFF2CC : 0xFF88DD, 1);
    }

    /* Top HUD Bar */
    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 6, 6, SCREEN_W - 12, 42, 0x121526, 200);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 6, 6, SCREEN_W - 12, 42, 0xFFCC44);

    char cal_str[32], hud_line[64];
    game_format_calories(g->save.calories, cal_str, sizeof(cal_str));
    snprintf(hud_line, sizeof(hud_line), "CAL: %s", cal_str);
    draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, 14, 12, hud_line, 0xFFE466, 2);

    /* Stage & scale on right side of top bar */
    const StageDef *st = &STAGES[g->save.stage];
    draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, 212, 11, st->name, 0x88EEFF, 1);
    float eaten_pct = g->world.initial_solid_voxels > 0 ?
        (100.0f * (1.0f - (float)g->world.remaining_solid_voxels / (float)g->world.initial_solid_voxels)) : 0.0f;
    char pct_str[32];
    snprintf(pct_str, sizeof(pct_str), "EATEN: %.1f%%", eaten_pct);
    draw_text_shadow(g->ui_buf, SCREEN_W, SCREEN_H, 212, 22, pct_str, 0xFF99CC, 1);

    /* Next milestone progress bar (next utensil or next stage) */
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

    /* Toast banner (new utensil / flavor / stage!) */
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

    /* Bottom Controls & Status Strip */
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
    /* Live spinning 3D Cake Planet Earth preview! */
    float a = g->state_timer * 0.45f;
    float cx = 32.0f + cosf(a) * 44.0f;
    float cz = 32.0f + sinf(a) * 44.0f;
    float cy = 36.0f + sinf(a * 0.7f) * 6.0f;
    float yaw = atan2f(32.0f - cz, 32.0f - cx);
    float pitch = atan2f(32.0f - cy, 44.0f);

    /* Ensure title shows the orbital planet cake */
    int saved_stage = g->save.stage;
    if (saved_stage != 4) {
        g->save.stage = 4;
        world_generate(&g->world, 4);
        /* Carve one iconic slice out of Earth on title screen to reveal cake layers! */
        uint8_t dummy_f; double dummy_c;
        world_carve(g, 48, 36, 44, 11.0f, SHAPE_WEDGE, &dummy_f, &dummy_c);
    }
    render_3d_scene(g, cx, cy, cz, yaw, pitch, false);

    /* Banner */
    draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, 24, 24, SCREEN_W - 48, 72, 0x180C24, 210);
    draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 24, 24, SCREEN_W - 48, 72, 0xFF88CC);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 34, "EAT THE EARTH", 0xFFE455, 3);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 64, "CAKE PLANET - R36 ULTRA EDITION", 0xFF99DD, 1);
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 78, "NATIVE C/SDL2 3D VOXEL ENGINE", 0x88EEFF, 1);

    /* Menu Box */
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
    /* Space/party sky gradient */
    for (int y = 0; y < SCREEN_H; y++) {
        uint32_t col = lerp_rgb(0x160B2E, 0x351854, (float)y / (float)SCREEN_H);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 0, y, SCREEN_W, 1, col);
    }

    /* Draw comic illustration for current intro panel */
    int cx = SCREEN_W / 2;
    if (g->intro_step == 0) {
        /* Birthday cake on table! */
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 80, 175, 200, 14, 0x8F5A2B);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 125, 125, 110, 50, 0xFFF2CC);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 125, 125, 110, 16, 0xFF77BB);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 125, 148, 110, 8, 0xFF4488);
        /* Candles */
        for (int i = -1; i <= 1; i++) {
            draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx + i*26 - 3, 102, 6, 23, 0x66CCFF);
            draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + i*26, 96, 5, 0xFFEE33);
        }
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 36, "SYCAMORE LANE - YOUR BIRTHDAY!", 0xFFEE66, 1);
    } else if (g->intro_step == 1) {
        /* Alien UFO zapping Earth into Cake! */
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, 78, 22, 0x88FFAA);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 50, 74, 100, 14, 0x99AACC);
        /* Tractor beam */
        draw_rect_alpha(g->ui_buf, SCREEN_W, SCREEN_H, cx - 28, 88, 56, 110, 0xFF66CC, 130);
        /* Earth turning into layered cake */
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx, 178, 42, 0x1E6BB8);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 32, 164, 64, 10, 0xFF88AA);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 28, 174, 56, 10, 0xFFF2CC);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, cx - 24, 184, 48, 10, 0xA81828);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 24, "ZAP!! EVERYTHING IS CAKE!", 0xFF77CC, 2);
    } else {
        /* Two goofy aliens Zorp & Blip */
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx - 45, 135, 32, 0x55DD77);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx - 56, 130, 8, 0x111111);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx - 34, 130, 8, 0x111111);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + 45, 135, 32, 0x66BBFF);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + 34, 130, 8, 0x111111);
        draw_circle(g->ui_buf, SCREEN_W, SCREEN_H, cx + 56, 130, 8, 0x111111);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, cx, 32, "ZORP & BLIP'S ONE RULE:", 0x66FF99, 2);
    }

    /* Dialogue panel */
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

        /* Level pips */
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

        /* Color swatch */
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

        /* Cake slice swatch: sponge + cream stripe! */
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
    draw_menu_backdrop(g, "PAUSED", 0x88EEFF);
    char items[6][48];
    snprintf(items[0], sizeof(items[0]), "RESUME EATING");
    snprintf(items[1], sizeof(items[1]), "STAGE: %s (%d/%d)",
             STAGES[g->save.stage].name, g->save.stage + 1, g->save.max_stage_unlocked + 1);
    snprintf(items[2], sizeof(items[2]), "GROWTH SPEED: %dX", g->save.speed_mult);
    snprintf(items[3], sizeof(items[3]), "FPS COUNTER: %s", g->show_fps ? "ON" : "OFF");
    snprintf(items[4], sizeof(items[4]), "SAVE PROGRESS");
    snprintf(items[5], sizeof(items[5]), "SAVE & QUIT");

    for (int i = 0; i < 6; i++) {
        int y = 76 + i * 36;
        bool sel = (g->menu_cursor == i);
        draw_rect(g->ui_buf, SCREEN_W, SCREEN_H, 36, y, SCREEN_W - 72, 28, sel ? 0x244266 : 0x181D34);
        draw_rect_outline(g->ui_buf, SCREEN_W, SCREEN_H, 36, y, SCREEN_W - 72, 28, sel ? 0x88EEFF : 0x3A4568);
        draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, y + 10, items[i],
                           sel ? 0xFFFFFF : 0xB8C6E0, 1);
    }
    draw_text_centered(g->ui_buf, SCREEN_W, SCREEN_H, SCREEN_W / 2, 318, "SELECT+START: INSTANT SAVE & EXIT", 0xFFEE88, 1);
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

    /* Cosmic Crown */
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

    /* Render 3D voxel cake world first */
    float bob_y = (g->state == STATE_PLAYING && !STAGES[g->save.stage].is_space) ?
                  sinf(g->bob_phase * 2.0f) * 0.08f : 0.0f;
    render_3d_scene(g, g->save.px, g->save.py + bob_y, g->save.pz,
                    g->save.yaw, g->save.pitch, g->state == STATE_PLAYING);

    /* Hovering Alien UFO in Sycamore Lane & Space */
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
