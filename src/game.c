#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const FlavorDef FLAVORS[NUM_FLAVORS] = {
    {"RED VELVET",      "RED CAR ON SYCAMORE LN",   0xD8262A, 0x9E1422, 0xFFF5E6, 42.0,  0},
    {"CHOCO ROLL",      "CAR TIRES & DOORS",        0x26262C, 0x4A2816, 0xF5E6D0, 38.0,  0},
    {"DARK FUDGE",      "SYCAMORE ASPHALT ROAD",    0x3A3D45, 0x3A1E12, 0x6B3A22, 32.0,  0},
    {"COOKIES & CREAM", "SIDEWALKS & CURBS",        0xBDBBB5, 0xEAE4D8, 0x2B2523, 35.0,  0},
    {"PISTACHIO",       "GRASS LAWNS & LAND",       0x4CA64C, 0x86C96E, 0xE6F7D4, 30.0,  0},
    {"MATCHA SPONGE",   "NEIGHBORHOOD TREES",       0x2E7D32, 0x64A847, 0xF2F7E4, 48.0,  0},
    {"VANILLA BEAN",    "HOUSE WALLS & PEAKS",      0xEFE6D5, 0xF7E3B5, 0xFFFDF5, 40.0,  0},
    {"STRAWBERRY",      "HOUSE ROOFS & MANTLE",     0xB8443C, 0xF08CA0, 0xFFE8EE, 46.0,  0},
    {"FUNFETTI BDAY",   "BIRTHDAY TABLE & SIGNS",   0xF5D0E6, 0xFFF3C4, 0xFF66AA, 95.0,  0},
    {"LEMON CURD",      "HEADLIGHTS & SCHOOL BUS",  0xF4C828, 0xFFE46B, 0xFFF9D6, 65.0,  0},
    {"BLUE SUGAR",      "WINDOWS & GLASS TOWERS",   0x7CC4EA, 0xA8E0FF, 0xFFFFFF, 55.0,  0},
    {"TIRAMISU",        "DOWNTOWN SKYSCRAPERS",     0x8F8A82, 0xB88B5A, 0xF2E5CE, 62.0,  1},
    {"CARAMEL CRUNCH",  "BRIDGES & TREE TRUNKS",    0x8C5630, 0xD48838, 0xFCE0A2, 58.0,  1},
    {"BLUEBERRY JELLY", "RIVER & PACIFIC OCEAN",    0x1E6BB8, 0x4552C4, 0xC8DCFF, 52.0,  1},
    {"MANGO SORBET",    "PACIFIC GOLDEN BEACHES",   0xE8C872, 0xFFAE34, 0xFFE699, 64.0,  2},
    {"PRETZEL CHOCO",   "MOUNTAIN RANGES",          0x6E645C, 0x7A4B2A, 0xD9B382, 70.0,  2},
    {"CHURRO CINN",     "SUNNY DESERTS",            0xD4A15E, 0xC97D38, 0xF7DFB2, 68.0,  2},
    {"MINT CHIP",       "GLACIERS & POLAR CAPS",    0xD8F2F6, 0x7AE5C2, 0x2B221E, 75.0,  2},
    {"COTTON CANDY",    "FLUFFY SKY CLOUDS",        0xF5F8FF, 0xFFB0DD, 0xB8E4FF, 88.0,  0},
    {"MOLTEN GANACHE",  "VOLCANO & EARTH CORE",     0xFF521B, 0x3D1308, 0xFF9933, 180.0, 2}
};

const UtensilDef UTENSILS[NUM_UTENSILS] = {
    {"DESSERT FORK",   "TINY STARTER FORK",       0.0,       1.10f, 9.0f,  0.28f, 1.0f,  SHAPE_SPHERE,   0xD8DDE6, 0x8B95A8},
    {"BUTTER KNIFE",   "WIDE FLAT CAKE SKIM",     0.0,       1.28f, 9.5f,  0.31f, 1.15f, SHAPE_RIBBON,   0xE2E6EE, 0xC9955A},
    {"TABLESPOON",     "FAST OVAL SCOOP",         2.5e4,     1.65f, 11.0f, 0.22f, 1.5f,  SHAPE_OVAL,     0xE8EEF5, 0x99AACC},
    {"CAKE SERVER",    "DEEP WEDGE SLICER",       1.25e5,    2.25f, 12.5f, 0.19f, 2.0f,  SHAPE_WEDGE,    0xF0E6C8, 0xC89D48},
    {"CARVING FORK",   "LONG REACH TINES",        2.0e6,     2.55f, 16.0f, 0.17f, 2.6f,  SHAPE_SPHERE,   0xC8D4E0, 0x7A4828},
    {"SERVING TONGS",  "TWIN CRUNCH GRAB",        6.0e6,     2.85f, 15.0f, 0.15f, 3.3f,  SHAPE_DOUBLE,   0xDCE3EB, 0xE05555},
    {"STEEL SPATULA",  "MEGA WIDE SWEEP",         2.0e7,     3.15f, 16.5f, 0.16f, 4.2f,  SHAPE_RIBBON,   0xCED6E0, 0x334455},
    {"MELON BALLER",   "CLEAN SPHERE CRATER",     5.2e7,     3.45f, 17.5f, 0.14f, 5.5f,  SHAPE_SPHERE,   0xE6ECF2, 0x44BB77},
    {"SOUP LADLE",     "DEEP OCEAN SCOOP",        2.5e8,     3.85f, 19.0f, 0.14f, 7.2f,  SHAPE_OVAL,     0xCFD8E3, 0x3377CC},
    {"PIE CUTTER",     "SKYSCRAPER SLICER",       1.5e9,     4.25f, 20.5f, 0.13f, 9.5f,  SHAPE_WEDGE,    0xF0D28C, 0xCC4444},
    {"BAKERY PADDLE",  "BLOCK-BUSTER PEEL",       1.2e10,    4.65f, 22.0f, 0.12f, 13.0f, SHAPE_RIBBON,   0xD4A26A, 0x8F5A2B},
    {"GIANT ICE SCOOP","CITY-SIZED BITE",         1.5e11,    5.10f, 24.0f, 0.11f, 18.0f, SHAPE_OVAL,     0xB8E6FF, 0x4488CC},
    {"TECTONIC TROWEL","MOUNTAIN CARVER",         2.0e12,    5.60f, 26.0f, 0.10f, 26.0f, SHAPE_WEDGE,    0xA8B4C2, 0xE67E22},
    {"ORBITAL SPOON",  "CONTINENT DEVOURER",      2.5e13,    6.30f, 30.0f, 0.09f, 40.0f, SHAPE_COLOSSAL, 0xB8B8FF, 0x6644EE},
    {"GOLDEN FORK",    "EAT THE WHOLE EARTH!",    1.5e14,    7.40f, 36.0f, 0.08f, 75.0f, SHAPE_COLOSSAL, 0xFFD844, 0xFF8800}
};

const StageDef STAGES[NUM_STAGES] = {
    {"SYCAMORE LANE", "NEIGHBORHOOD CAKE",   "1.7M STREET",    0.0,     12.0,     0x5CA8F5, 0xCBE8FF, false, 17.5f, 11.2f, 20.5f,  0.52f, -0.10f},
    {"SWEETVILLE",    "DOWNTOWN DELIGHT",    "25M CITY",       6.5e5,   1.2e3,    0x4C8CE8, 0xFFD8B8, false, 16.0f, 10.0f, 31.0f,  0.15f,  0.08f},
    {"PACIFIC COAST", "OCEAN & VOLCANO",     "4KM REGION",     1.2e8,   2.4e5,    0x2E74D6, 0x99DCFF, false, 24.0f, 15.0f, 34.0f, -0.25f, -0.10f},
    {"CONTINENTS",    "HEMISPHERE CRUST",    "600KM ORBIT",    8.0e10,  9.0e7,    0x1B3678, 0x6EA8E8, false, 32.0f, 22.0f, 32.0f,  0.40f, -0.25f},
    {"PLANET EARTH",  "FINAL COURSE: SPACE", "12,742KM EARTH", 1.5e13,  3.5e10,   0x050818, 0x101838, true,  32.0f, 32.0f,  2.5f,  1.57f,  0.00f}
};

const char *UPGRADE_NAMES[NUM_UPGRADES] = {
    "JAW SIZE",
    "WRIST SPEED",
    "ARM REACH",
    "SWEET PALATE",
    "SUPER GRIP"
};

const char *UPGRADE_DESCS[NUM_UPGRADES] = {
    "+18% BIGGER BITE RADIUS",
    "+16% FASTER EATING RATE",
    "+20% LONGER UTENSIL REACH",
    "+35% MORE CALORIES / BITE",
    "+15% MOVE & FLIGHT SPEED"
};

static const char *ALIEN_QUIPS[] = {
    "ZORP: EAT THE RED CAR FIRST, EARTHLING!",
    "BLIP: MMMM... RED VELVET HATCHBACK!",
    "ZORP: FINISH EARTH OR YOU ARE DESSERT!",
    "BLIP: CHECK YOUR FLAVOR BOOK! 20 TASTES!",
    "ZORP: WHOA! YOU ARE GROWING HUGE!",
    "BLIP: TRY SCOOPING THE PACIFIC OCEAN!",
    "ZORP: NO WAY YOU CAN EAT THE WHOLE PLANET!",
    "BLIP: WAIT... YOU'RE IN OUTER SPACE NOW?!"
};

void game_format_calories(double cal, char *out, int out_len) {
    if (cal >= 1e15)      snprintf(out, (size_t)out_len, "%.2fQ", cal / 1e15);
    else if (cal >= 1e12) snprintf(out, (size_t)out_len, "%.2fT", cal / 1e12);
    else if (cal >= 1e9)  snprintf(out, (size_t)out_len, "%.2fB", cal / 1e9);
    else if (cal >= 1e6)  snprintf(out, (size_t)out_len, "%.2fM", cal / 1e6);
    else if (cal >= 1e3)  snprintf(out, (size_t)out_len, "%.1fK", cal / 1e3);
    else                  snprintf(out, (size_t)out_len, "%.0f", cal);
}

void game_show_toast(Game *g, const char *title, const char *sub, uint32_t color) {
    snprintf(g->toast_title, sizeof(g->toast_title), "%s", title ? title : "");
    snprintf(g->toast_sub, sizeof(g->toast_sub), "%s", sub ? sub : "");
    g->toast_color = color;
    g->toast_timer = 3.2f;
}

static void spawn_popup(Game *g, const char *text, uint32_t color) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (g->popups[i].timer <= 0.0f) {
            snprintf(g->popups[i].text, sizeof(g->popups[i].text), "%s", text);
            g->popups[i].color = color;
            g->popups[i].x = SCREEN_W * 0.5f + ((rand() % 41) - 20);
            g->popups[i].y = SCREEN_H * 0.44f + ((rand() % 17) - 8);
            g->popups[i].max_timer = 0.95f;
            g->popups[i].timer = 0.95f;
            return;
        }
    }
}

static void spawn_crumbs(Game *g, float wx, float wy, float wz, uint32_t c1, uint32_t c2, int count) {
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
        if (g->particles[i].life <= 0.0f) {
            CrumbParticle *p = &g->particles[i];
            p->x = wx + ((rand() % 100) / 100.0f - 0.5f) * 1.5f;
            p->y = wy + ((rand() % 100) / 100.0f - 0.5f) * 1.5f;
            p->z = wz + ((rand() % 100) / 100.0f - 0.5f) * 1.5f;
            /* Pull crumbs slightly toward player mouth! */
            float dx = g->save.px - wx;
            float dy = g->save.py - wy;
            float dz = g->save.pz - wz;
            float len = sqrtf(dx*dx + dy*dy + dz*dz);
            if (len < 0.1f) len = 1.0f;
            p->vx = (dx / len) * 6.5f + ((rand() % 100) / 100.0f - 0.5f) * 4.5f;
            p->vy = (dy / len) * 4.5f + 2.5f + ((rand() % 100) / 100.0f) * 3.0f;
            p->vz = (dz / len) * 6.5f + ((rand() % 100) / 100.0f - 0.5f) * 4.5f;
            p->color = (spawned & 1) ? c1 : c2;
            p->max_life = 0.45f + (rand() % 30) / 100.0f;
            p->life = p->max_life;
            p->size = 2.0f + (rand() % 3);
            spawned++;
        }
    }
}

void game_enter_stage(Game *g, int stage_idx) {
    if (stage_idx < 0) stage_idx = 0;
    if (stage_idx >= NUM_STAGES) stage_idx = NUM_STAGES - 1;
    g->save.stage = stage_idx;
    if (stage_idx > g->save.max_stage_unlocked) g->save.max_stage_unlocked = stage_idx;
    world_generate(&g->world, stage_idx);

    const StageDef *st = &STAGES[stage_idx];
    g->save.px = st->spawn_x;
    g->save.py = st->spawn_y;
    g->save.pz = st->spawn_z;
    g->save.vx = g->save.vy = g->save.vz = 0.0f;
    g->save.yaw = st->spawn_yaw;
    g->save.pitch = st->spawn_pitch;
    g->save.on_ground = !st->is_space;

    memset(g->particles, 0, sizeof(g->particles));
    memset(g->popups, 0, sizeof(g->popups));
    game_show_toast(g, st->name, st->subtitle, 0xFFCC44);
    if (stage_idx < 5) {
        snprintf(g->alien_msg, sizeof(g->alien_msg), "%s", ALIEN_QUIPS[(stage_idx * 2) % 8]);
        g->alien_timer = 5.0f;
    }
}

void game_new_run(Game *g) {
    memset(&g->save, 0, sizeof(g->save));
    g->save.utensil_unlocked[0] = true; /* Dessert Fork */
    g->save.utensil_unlocked[1] = true; /* Butter Knife */
    g->save.equipped_utensil = 0;
    g->save.speed_mult = 1;
    g->save.upgrade_points = 1; /* Give 1 starter point so upgrades feel inviting */
    g->save.total_points_earned = 1;
    g->intro_step = 0;
    g->state_timer = 0.0f;
    game_enter_stage(g, 0);
}

void game_init(Game *g) {
    memset(g, 0, sizeof(*g));
    g->state = STATE_TITLE;
    g->num_threads = 4;
    g->gfx_quality = 1;      /* 240x240 HD por defecto (escala 3x exacta a 720x720 en R36 Ultra) */
    g->gfx_shadows = true;   /* Sombras solares reales + profundidad AO en mordidas */
    game_new_run(g);
}

static bool is_solid_at(const VoxelWorld *w, float x, float y, float z) {
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    if (!vox_in_bounds(ix, iy, iz)) return false;
    return w->voxels[vox_idx(ix, iy, iz)] != 0;
}

static void check_milestones(Game *g) {
    /* Unlock utensils */
    for (int i = 0; i < NUM_UTENSILS; i++) {
        if (!g->save.utensil_unlocked[i] && g->save.calories >= UTENSILS[i].unlock_calories) {
            g->save.utensil_unlocked[i] = true;
            g->save.equipped_utensil = i; /* Auto-equip shiny new utensil! */
            g->save.upgrade_points += 2;
            g->save.total_points_earned += 2;
            game_show_toast(g, "NEW UTENSIL!", UTENSILS[i].name, 0xFFD94A);
            audio_play_unlock();
        }
    }

    /* Unlock next scale stage (sin forzar salida: el jugador cambia cuando quiera con START) */
    for (int s = g->save.max_stage_unlocked + 1; s < NUM_STAGES; s++) {
        if (g->save.calories >= STAGES[s].unlock_calories) {
            g->save.max_stage_unlocked = s;
            g->save.upgrade_points += 3;
            g->save.total_points_earned += 3;
            g->next_stage_target = s;
            game_show_toast(g, "NEW WORLD READY!", "PRESS START TO ZOOM OUT", 0x66FF99);
            audio_play_unlock();
            break;
        }
    }

    /* Periodic extra upgrade points via log10(calories) */
    if (g->save.calories >= 500.0) {
        int log_pts = (int)(log10(g->save.calories) * 2.2) - 4;
        if (log_pts < 0) log_pts = 0;
        int expected_min = 1 + log_pts;
        if (g->save.total_points_earned < expected_min) {
            int diff = expected_min - g->save.total_points_earned;
            g->save.upgrade_points += diff;
            g->save.total_points_earned += diff;
        }
    }

    /* Victory check on final stage (Planet Earth in Space): >= 93% eaten! */
    if (g->save.stage == NUM_STAGES - 1 && g->world.initial_solid_voxels > 0) {
        float pct = 1.0f - (float)g->world.remaining_solid_voxels / (float)g->world.initial_solid_voxels;
        if (pct >= 0.93f) {
            g->state = STATE_VICTORY;
            g->state_timer = 0.0f;
            audio_play_victory();
            game_save(g, "save.dat");
        }
    }
}

static void perform_bite(Game *g) {
    if (!g->has_target) return;

    const UtensilDef *u = &UTENSILS[g->save.equipped_utensil];
    float jaw_mult   = 1.0f + g->save.upgrade_level[0] * 0.18f;
    float wrist_mult = 1.0f + g->save.upgrade_level[1] * 0.16f;
    float pal_mult   = 1.0f + g->save.upgrade_level[3] * 0.35f;

    float bite_radius = u->radius * jaw_mult;
    if (bite_radius > 10.5f) bite_radius = 10.5f;

    uint8_t first_flv = 0;
    double raw_cal = 0.0;
    int eaten = world_carve(g, g->target_x, g->target_y, g->target_z,
                            bite_radius, u->shape, &first_flv, &raw_cal);
    if (eaten <= 0) return;

    double stage_mult = STAGES[g->save.stage].stage_cal_mult;
    double gain = raw_cal * u->cal_mult * pal_mult * stage_mult * (double)g->save.speed_mult;

    g->save.calories += gain;
    g->save.total_voxels_eaten += eaten;
    g->save.bites_taken++;
    g->swing_anim = 1.0f;
    g->eat_cooldown = u->cooldown / wrist_mult;
    if (g->eat_cooldown < 0.055f) g->eat_cooldown = 0.055f;

    int fi = (first_flv >= 1 && first_flv <= NUM_FLAVORS) ? (first_flv - 1) : 0;
    audio_play_chomp(fi);

    /* Spawn delicious cake crumbs + frosting particles */
    spawn_crumbs(g, (float)g->target_x + 0.5f, (float)g->target_y + 0.5f, (float)g->target_z + 0.5f,
                 FLAVORS[fi].sponge_rgb, FLAVORS[fi].cream_rgb, 10);

    /* Floating calorie popup */
    char cal_str[32], pop_str[48];
    game_format_calories(gain, cal_str, sizeof(cal_str));
    snprintf(pop_str, sizeof(pop_str), "+%s CAL", cal_str);
    spawn_popup(g, pop_str, FLAVORS[fi].cream_rgb);

    /* Discover flavor in Flavor Book! */
    if (!g->save.flavor_found[fi]) {
        g->save.flavor_found[fi] = true;
        g->save.flavors_count++;
        g->save.upgrade_points += 1;
        g->save.total_points_earned += 1;
        char sub[64];
        snprintf(sub, sizeof(sub), "%s (%d/%d) +1 PT", FLAVORS[fi].name, g->save.flavors_count, NUM_FLAVORS);
        game_show_toast(g, "FLAVOR FOUND!", sub, 0xFF88CC);
        audio_play_flavor();
    }

    if (g->save.bites_taken == 1) {
        snprintf(g->alien_msg, sizeof(g->alien_msg), "ZORP: HA! YES! IT'S RED VELVET CAKE!");
        g->alien_timer = 4.5f;
    }

    check_milestones(g);
}

static void update_playing(Game *g, float dt) {
    g->save.play_time += dt;

    /* Menu hotkeys */
    if (g->btn_pause_just) {
        g->state = STATE_PAUSE;
        g->menu_cursor = 0;
        audio_play_ui(true);
        return;
    }
    if (g->btn_upgrades_just) {
        g->state = STATE_UPGRADES;
        g->menu_cursor = 0;
        audio_play_ui(true);
        return;
    }
    if (g->btn_utensils_just) {
        g->state = STATE_UTENSILS;
        g->menu_cursor = g->save.equipped_utensil;
        audio_play_ui(true);
        return;
    }
    if (g->btn_flavors_just) {
        g->state = STATE_FLAVORS;
        g->menu_cursor = 0;
        audio_play_ui(true);
        return;
    }
    if (g->btn_undo_just) {
        world_undo(g);
        audio_play_ui(false);
    }

    /* Quick cycle unlocked utensils with L1 / R1 */
    if (g->btn_next_tool_just) {
        for (int k = 1; k <= NUM_UTENSILS; k++) {
            int idx = (g->save.equipped_utensil + k) % NUM_UTENSILS;
            if (g->save.utensil_unlocked[idx]) {
                g->save.equipped_utensil = idx;
                game_show_toast(g, UTENSILS[idx].name, UTENSILS[idx].desc, UTENSILS[idx].color_main);
                audio_play_ui(true);
                break;
            }
        }
    }
    if (g->btn_prev_tool_just) {
        for (int k = 1; k <= NUM_UTENSILS; k++) {
            int idx = (g->save.equipped_utensil - k + NUM_UTENSILS) % NUM_UTENSILS;
            if (g->save.utensil_unlocked[idx]) {
                g->save.equipped_utensil = idx;
                game_show_toast(g, UTENSILS[idx].name, UTENSILS[idx].desc, UTENSILS[idx].color_main);
                audio_play_ui(true);
                break;
            }
        }
    }

    /* Camera look (Right Stick / Arrow keys / Mouse) */
    const float look_speed = 2.35f;
    g->save.yaw   += g->look_x * look_speed * dt;
    g->save.pitch -= g->look_y * look_speed * dt;
    if (g->save.pitch >  1.35f) g->save.pitch =  1.35f;
    if (g->save.pitch < -1.35f) g->save.pitch = -1.35f;

    /* Movement vectors */
    float cy = cosf(g->save.yaw), sy = sinf(g->save.yaw);
    float cp = cosf(g->save.pitch), sp = sinf(g->save.pitch);

    float grip_mult = 1.0f + g->save.upgrade_level[4] * 0.15f;
    float base_speed = (STAGES[g->save.stage].is_space ? 16.0f : 11.5f) * grip_mult;
    if (g->btn_sprint) base_speed *= 1.65f;
    if (g->btn_crouch && !STAGES[g->save.stage].is_space) base_speed *= 0.55f;

    float fwd = g->move_y;   /* +1 forward */
    float str = g->move_x;   /* +1 right */

    if (STAGES[g->save.stage].is_space) {
        /* Smooth 3D orbital flight around Planet Earth! */
        float fx = cy * cp, fy = sp, fz = sy * cp;
        float rx = -sy, rz = cy;
        float mx = (fx * fwd + rx * str) * base_speed;
        float my = (fy * fwd) * base_speed;
        float mz = (fz * fwd + rz * str) * base_speed;
        if (g->btn_jump)   my += base_speed * 0.85f;
        if (g->btn_crouch) my -= base_speed * 0.85f;

        float nx = g->save.px + mx * dt;
        float ny = g->save.py + my * dt;
        float nz = g->save.pz + mz * dt;
        if (!is_solid_at(&g->world, nx, g->save.py, g->save.pz)) g->save.px = nx;
        if (!is_solid_at(&g->world, g->save.px, ny, g->save.pz)) g->save.py = ny;
        if (!is_solid_at(&g->world, g->save.px, g->save.py, nz)) g->save.pz = nz;

        /* Keep within orbital space box around Earth */
        if (g->save.px < -10.0f) g->save.px = -10.0f;
        if (g->save.px >  74.0f) g->save.px =  74.0f;
        if (g->save.py < -10.0f) g->save.py = -10.0f;
        if (g->save.py >  74.0f) g->save.py =  74.0f;
        if (g->save.pz < -10.0f) g->save.pz = -10.0f;
        if (g->save.pz >  74.0f) g->save.pz =  74.0f;
    } else {
        /* Ground walking + auto-step + jumping + gravity */
        float mx = (cy * fwd - sy * str) * base_speed;
        float mz = (sy * fwd + cy * str) * base_speed;

        float eye_h = g->btn_crouch ? 1.5f : 2.5f;
        float foot_y = g->save.py - eye_h;

        /* X axis collision with 1-voxel auto-step */
        float nx = g->save.px + mx * dt;
        if (nx > 1.0f && nx < WORLD_X - 1.0f) {
            if (!is_solid_at(&g->world, nx, foot_y + 0.4f, g->save.pz) &&
                !is_solid_at(&g->world, nx, foot_y + 1.8f, g->save.pz)) {
                g->save.px = nx;
            } else if (!is_solid_at(&g->world, nx, foot_y + 1.4f, g->save.pz) &&
                       !is_solid_at(&g->world, nx, foot_y + 2.8f, g->save.pz)) {
                g->save.px = nx;
                g->save.py += 1.0f;
            }
        }
        /* Z axis collision with 1-voxel auto-step */
        float nz = g->save.pz + mz * dt;
        if (nz > 1.0f && nz < WORLD_Z - 1.0f) {
            if (!is_solid_at(&g->world, g->save.px, foot_y + 0.4f, nz) &&
                !is_solid_at(&g->world, g->save.px, foot_y + 1.8f, nz)) {
                g->save.pz = nz;
            } else if (!is_solid_at(&g->world, g->save.px, foot_y + 1.4f, nz) &&
                       !is_solid_at(&g->world, g->save.px, foot_y + 2.8f, nz)) {
                g->save.pz = nz;
                g->save.py += 1.0f;
            }
        }

        /* Jump & Gravity (with jet-hop if you dig too deep!) */
        if (g->btn_jump_just && g->save.on_ground) {
            g->save.vy = 11.5f;
            g->save.on_ground = false;
        } else if (g->btn_jump && !g->save.on_ground && g->save.vy < 4.5f) {
            /* Gentle float/climb boost so you never get permanently stuck in a cake hole! */
            g->save.vy += 26.0f * dt;
        }

        g->save.vy -= 26.0f * dt;
        if (g->save.vy < -24.0f) g->save.vy = -24.0f;

        float ny = g->save.py + g->save.vy * dt;
        float nfoot = ny - eye_h;
        if (g->save.vy <= 0.0f) {
            if (is_solid_at(&g->world, g->save.px, nfoot, g->save.pz)) {
                g->save.py = floorf(nfoot) + 1.0f + eye_h;
                g->save.vy = 0.0f;
                g->save.on_ground = true;
            } else if (nfoot < 0.5f) {
                /* Safety floor if player eats straight through bedrock */
                g->save.py = 0.5f + eye_h;
                g->save.vy = 0.0f;
                g->save.on_ground = true;
            } else {
                g->save.py = ny;
                g->save.on_ground = false;
            }
        } else {
            if (!is_solid_at(&g->world, g->save.px, ny + 0.4f, g->save.pz)) {
                g->save.py = ny;
            } else {
                g->save.vy = 0.0f;
            }
        }
        if (g->save.py > WORLD_Y - 2.0f) g->save.py = WORLD_Y - 2.0f;

        /* Walk bob */
        float speed2d = sqrtf(mx*mx + mz*mz);
        if (g->save.on_ground && speed2d > 0.5f) g->bob_phase += dt * 9.5f;
    }

    /* Aim raycast to detect edible cake within utensil reach */
    float dirx = cy * cp;
    float diry = sp;
    float dirz = sy * cp;
    const UtensilDef *u = &UTENSILS[g->save.equipped_utensil];
    float reach = u->reach * (1.0f + g->save.upgrade_level[2] * 0.20f);
    if (STAGES[g->save.stage].is_space) reach *= 1.45f;

    int hx = 0, hy = 0, hz = 0, hface = 0;
    float hdist = 0.0f;
    if (world_raycast(&g->world, g->save.px, g->save.py, g->save.pz,
                      dirx, diry, dirz, reach, &hx, &hy, &hz, &hdist, &hface)) {
        g->has_target = true;
        g->target_x = hx; g->target_y = hy; g->target_z = hz;
        g->target_dist = hdist;
        g->target_flavor = g->world.voxels[vox_idx(hx, hy, hz)];
    } else {
        g->has_target = false;
        g->target_flavor = 0;
    }

    /* Eating input (tap or hold A / R2 / E / Left Click) */
    if (g->eat_cooldown > 0.0f) g->eat_cooldown -= dt;
    if (g->swing_anim > 0.0f) {
        g->swing_anim -= dt * 5.0f;
        if (g->swing_anim < 0.0f) g->swing_anim = 0.0f;
    }
    if ((g->btn_eat || g->btn_eat_just) && g->eat_cooldown <= 0.0f && g->has_target) {
        perform_bite(g);
    }

    /* Update crumbs & popups */
    for (int i = 0; i < MAX_PARTICLES; i++) {
        CrumbParticle *p = &g->particles[i];
        if (p->life > 0.0f) {
            p->life -= dt;
            p->x += p->vx * dt;
            p->y += p->vy * dt;
            p->z += p->vz * dt;
            p->vy -= 14.0f * dt;
        }
    }
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (g->popups[i].timer > 0.0f) {
            g->popups[i].timer -= dt;
            g->popups[i].y -= 28.0f * dt;
        }
    }
    if (g->toast_timer > 0.0f) g->toast_timer -= dt;
    if (g->alien_timer > 0.0f) g->alien_timer -= dt;
}

void game_update(Game *g, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    g->state_timer += dt;

    switch (g->state) {
        case STATE_TITLE:
            if (g->btn_up_just)   { g->menu_cursor = (g->menu_cursor + 2) % 3; audio_play_ui(false); }
            if (g->btn_down_just) { g->menu_cursor = (g->menu_cursor + 1) % 3; audio_play_ui(false); }
            if (g->btn_confirm_just || g->btn_eat_just) {
                audio_play_ui(true);
                if (g->menu_cursor == 0) {
                    game_new_run(g);
                    g->state = STATE_INTRO;
                    g->intro_step = 0;
                    g->state_timer = 0.0f;
                    audio_play_alien();
                } else if (g->menu_cursor == 1) {
                    if (game_load(g, "save.dat")) {
                        g->state = STATE_PLAYING;
                        game_show_toast(g, "SAVE LOADED!", STAGES[g->save.stage].name, 0x66EE88);
                    } else {
                        game_new_run(g);
                        g->state = STATE_INTRO;
                        audio_play_alien();
                    }
                } else {
                    g->quit_requested = true;
                }
            }
            break;

        case STATE_INTRO:
            if (g->btn_confirm_just || g->btn_eat_just) {
                g->intro_step++;
                g->state_timer = 0.0f;
                if (g->intro_step >= 3) {
                    g->state = STATE_PLAYING;
                    game_show_toast(g, "SYCAMORE LANE", "AIM AT RED CAR & HOLD A!", 0xFF6666);
                } else {
                    audio_play_alien();
                }
            } else if (g->btn_cancel_just || g->btn_pause_just) {
                g->state = STATE_PLAYING;
            }
            break;

        case STATE_PLAYING:
            update_playing(g, dt);
            break;

        case STATE_UPGRADES:
            if (g->btn_up_just)   { g->menu_cursor = (g->menu_cursor + NUM_UPGRADES - 1) % NUM_UPGRADES; audio_play_ui(false); }
            if (g->btn_down_just) { g->menu_cursor = (g->menu_cursor + 1) % NUM_UPGRADES; audio_play_ui(false); }
            if (g->btn_confirm_just || g->btn_eat_just) {
                int idx = g->menu_cursor;
                if (g->save.upgrade_points > 0 && g->save.upgrade_level[idx] < 10) {
                    g->save.upgrade_points--;
                    g->save.upgrade_level[idx]++;
                    audio_play_unlock();
                } else {
                    audio_play_ui(false);
                }
            }
            if (g->btn_cancel_just || g->btn_upgrades_just || g->btn_pause_just) {
                g->state = STATE_PLAYING;
                audio_play_ui(false);
            }
            break;

        case STATE_UTENSILS:
            if (g->btn_up_just)   { g->menu_cursor = (g->menu_cursor + NUM_UTENSILS - 1) % NUM_UTENSILS; audio_play_ui(false); }
            if (g->btn_down_just) { g->menu_cursor = (g->menu_cursor + 1) % NUM_UTENSILS; audio_play_ui(false); }
            if (g->btn_confirm_just || g->btn_eat_just) {
                if (g->save.utensil_unlocked[g->menu_cursor]) {
                    g->save.equipped_utensil = g->menu_cursor;
                    g->state = STATE_PLAYING;
                    game_show_toast(g, "EQUIPPED!", UTENSILS[g->menu_cursor].name, 0xFFD94A);
                    audio_play_ui(true);
                } else {
                    audio_play_ui(false);
                }
            }
            if (g->btn_cancel_just || g->btn_utensils_just || g->btn_pause_just) {
                g->state = STATE_PLAYING;
                audio_play_ui(false);
            }
            break;

        case STATE_FLAVORS:
            if (g->btn_up_just)   { g->menu_cursor = (g->menu_cursor + NUM_FLAVORS - 1) % NUM_FLAVORS; audio_play_ui(false); }
            if (g->btn_down_just) { g->menu_cursor = (g->menu_cursor + 1) % NUM_FLAVORS; audio_play_ui(false); }
            if (g->btn_cancel_just || g->btn_flavors_just || g->btn_pause_just || g->btn_confirm_just) {
                g->state = STATE_PLAYING;
                audio_play_ui(false);
            }
            break;

        case STATE_STAGE_TRANSITION:
            if (g->state_timer > 0.6f && (g->btn_confirm_just || g->btn_eat_just)) {
                game_enter_stage(g, g->next_stage_target);
                g->state = STATE_PLAYING;
                game_save(g, "save.dat");
                audio_play_ui(true);
            } else if (g->btn_cancel_just) {
                g->state = STATE_PLAYING;
                game_show_toast(g, "STAGE UNLOCKED!", "SWITCH IN PAUSE MENU", 0xFFD94A);
            }
            break;

        case STATE_PAUSE: {
            const int items = 7;
            if (g->btn_up_just)   { g->menu_cursor = (g->menu_cursor + items - 1) % items; audio_play_ui(false); }
            if (g->btn_down_just) { g->menu_cursor = (g->menu_cursor + 1) % items; audio_play_ui(false); }
            if (g->btn_cancel_just || g->btn_pause_just) {
                g->state = STATE_PLAYING;
                audio_play_ui(false);
            } else if (g->btn_confirm_just || g->btn_eat_just) {
                audio_play_ui(true);
                if (g->menu_cursor == 0) {
                    g->state = STATE_PLAYING;
                } else if (g->menu_cursor == 1) {
                    /* Cycle unlocked stages! */
                    int next = (g->save.stage + 1) % (g->save.max_stage_unlocked + 1);
                    game_enter_stage(g, next);
                    g->state = STATE_PLAYING;
                } else if (g->menu_cursor == 2) {
                    /* Cycle Speed Multiplier: 1x -> 4x -> 10x */
                    if (g->save.speed_mult == 1) g->save.speed_mult = 4;
                    else if (g->save.speed_mult == 4) g->save.speed_mult = 10;
                    else g->save.speed_mult = 1;
                } else if (g->menu_cursor == 3) {
                    /* Calidad 3D: 180p FAST -> 240p HD -> 360p ULTRA */
                    g->gfx_quality = (g->gfx_quality + 1) % 3;
                } else if (g->menu_cursor == 4) {
                    /* Sombras del sol + AO en tiempo real */
                    g->gfx_shadows = !g->gfx_shadows;
                } else if (g->menu_cursor == 5) {
                    g->show_fps = !g->show_fps;
                } else if (g->menu_cursor == 6) {
                    game_save(g, "save.dat");
                    g->quit_requested = true;
                }
            }
            break;
        }

        case STATE_VICTORY:
            if (g->state_timer > 1.0f && (g->btn_confirm_just || g->btn_eat_just)) {
                /* Endless cake mode: regenerate Earth or start fresh */
                game_enter_stage(g, NUM_STAGES - 1);
                g->state = STATE_PLAYING;
                game_show_toast(g, "NEW CAKE EARTH!", "ENDLESS MODE", 0xFFD94A);
            } else if (g->btn_cancel_just || g->btn_pause_just) {
                g->state = STATE_TITLE;
                g->menu_cursor = 0;
            }
            break;
    }
}

bool game_save(const Game *g, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    uint32_t magic = 0x45415445u; /* 'EATE' */
    uint32_t ver = 1;
    fwrite(&magic, sizeof(magic), 1, f);
    fwrite(&ver, sizeof(ver), 1, f);
    fwrite(&g->save, sizeof(g->save), 1, f);
    fclose(f);
    return true;
}

bool game_load(Game *g, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint32_t magic = 0, ver = 0;
    if (fread(&magic, sizeof(magic), 1, f) != 1 || magic != 0x45415445u) { fclose(f); return false; }
    if (fread(&ver, sizeof(ver), 1, f) != 1 || ver != 1) { fclose(f); return false; }
    SaveData tmp;
    if (fread(&tmp, sizeof(tmp), 1, f) != 1) { fclose(f); return false; }
    fclose(f);
    g->save = tmp;
    if (g->save.speed_mult != 1 && g->save.speed_mult != 4 && g->save.speed_mult != 10)
        g->save.speed_mult = 1;
    game_enter_stage(g, g->save.stage);
    return true;
}
