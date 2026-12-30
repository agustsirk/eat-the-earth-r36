#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <stdbool.h>
#include <SDL2/SDL.h>

/* Internal UI / presentation canvas: 360x360 scales cleanly 2x to R36 Ultra 720x720 */
#define SCREEN_W 360
#define SCREEN_H 360

/* Maximum 3D software voxel render resolution (selectable: 180p, 240p, 360p) */
#define MAX_RENDER_W 360
#define MAX_RENDER_H 360

/* Voxel world dimensions (64x64x64 = 256 KB, L2 cache friendly on RK3326) */
#define WORLD_X 64
#define WORLD_Y 64
#define WORLD_Z 64
#define WORLD_SIZE (WORLD_X * WORLD_Y * WORLD_Z)

#define NUM_FLAVORS 20
#define NUM_UTENSILS 15
#define NUM_STAGES 5
#define NUM_UPGRADES 5
#define MAX_PARTICLES 96
#define MAX_POPUPS 16

typedef enum {
    STATE_TITLE = 0,
    STATE_INTRO,
    STATE_PLAYING,
    STATE_UTENSILS,
    STATE_UPGRADES,
    STATE_FLAVORS,
    STATE_PAUSE,
    STATE_STAGE_TRANSITION,
    STATE_VICTORY
} GameState;

typedef enum {
    SHAPE_SPHERE = 0,
    SHAPE_RIBBON,   /* Butter knife / spatula: wide horizontal skim */
    SHAPE_OVAL,     /* Tablespoon / ladle: oval scoop */
    SHAPE_WEDGE,    /* Cake server / pie cutter: deep triangular slice */
    SHAPE_DOUBLE,   /* Serving tongs: twin bite */
    SHAPE_COLOSSAL  /* Golden fork / orbital: giant scoop */
} BiteShape;

typedef struct {
    const char *name;
    const char *location_hint;
    uint32_t crust_rgb;    /* Outer surface color (looks like real object) */
    uint32_t sponge_rgb;   /* Inner cake sponge color */
    uint32_t cream_rgb;    /* Inner frosting layer color */
    double base_calories;  /* Base calories per voxel */
    int stage_hint;        /* 0..4 */
} FlavorDef;

typedef struct {
    const char *name;
    const char *desc;
    double unlock_calories;
    float radius;          /* Base bite radius in voxels */
    float reach;           /* Reach distance in voxels */
    float cooldown;        /* Seconds between bites */
    float cal_mult;        /* Calorie multiplier */
    BiteShape shape;
    uint32_t color_main;
    uint32_t color_accent;
} UtensilDef;

typedef struct {
    const char *name;
    const char *subtitle;
    const char *scale_label;
    double unlock_calories;   /* Calories needed to enter this stage */
    double stage_cal_mult;    /* Calorie scale factor for this stage */
    uint32_t sky_top;
    uint32_t sky_bot;
    bool is_space;            /* Full 3D flight mode + starfield */
    float spawn_x, spawn_y, spawn_z;
    float spawn_yaw, spawn_pitch;
} StageDef;

typedef struct {
    float x, y, z;
    float vx, vy, vz;
    uint32_t color;
    float life;
    float max_life;
    float size;
} CrumbParticle;

typedef struct {
    char text[48];
    uint32_t color;
    float x, y;
    float timer;
    float max_timer;
} FloatingPopup;

typedef struct {
    float px, py, pz;        /* Player position in current stage voxel space */
    float vx, vy, vz;        /* Velocity */
    float yaw, pitch;        /* Radians */
    bool on_ground;
    bool crouching;

    double calories;
    double total_voxels_eaten;
    int stage;               /* 0..4 */
    int max_stage_unlocked;  /* 0..4 */

    int equipped_utensil;    /* 0..14 */
    bool utensil_unlocked[NUM_UTENSILS];
    bool flavor_found[NUM_FLAVORS];
    int flavors_count;

    /* 5 Body upgrades: 0=Jaw, 1=Wrist, 2=Arms, 3=Palate, 4=Grip */
    int upgrade_level[NUM_UPGRADES];
    int upgrade_points;
    int total_points_earned;

    /* Speed multiplier: 1, 4, or 10 */
    int speed_mult;

    /* Playtime & stats */
    double play_time;
    uint32_t bites_taken;
} SaveData;

typedef struct {
    /* Voxel data: 0 = empty, 1..20 = flavor ID (index+1) */
    uint8_t voxels[WORLD_SIZE];
    /* Bit 0: was originally surface (shows crust color); cleared when neighbor eaten to reveal cake interior! */
    uint8_t flags[WORLD_SIZE];
    int initial_solid_voxels;
    int remaining_solid_voxels;
    /* Undo buffer for last bite (single-bite undo like original Z key) */
    int undo_count;
    int undo_indices[4096];
    uint8_t undo_voxels[4096];
    uint8_t undo_flags[4096];
} VoxelWorld;

typedef struct {
    GameState state;
    SaveData save;
    VoxelWorld world;

    /* Target raycast hit info */
    bool has_target;
    int target_x, target_y, target_z;
    float target_dist;
    uint8_t target_flavor; /* 1..20 */

    /* Action / animation timers */
    float eat_cooldown;
    float swing_anim;        /* 0..1 utensil bite animation */
    float bob_phase;
    float state_timer;
    int intro_step;
    int menu_cursor;
    int menu_scroll;
    int next_stage_target;

    /* Toast banner (new utensil / new flavor / stage ready!) */
    char toast_title[64];
    char toast_sub[80];
    uint32_t toast_color;
    float toast_timer;

    /* Alien taunt/commentary ticker */
    char alien_msg[96];
    float alien_timer;

    /* Particles & popups */
    CrumbParticle particles[MAX_PARTICLES];
    FloatingPopup popups[MAX_POPUPS];

    /* Input state (unified gamepad + keyboard) */
    float move_x, move_y;    /* -1..1 */
    float look_x, look_y;    /* -1..1 */
    bool btn_eat;
    bool btn_eat_just;
    bool btn_jump;
    bool btn_jump_just;
    bool btn_sprint;
    bool btn_crouch;
    bool btn_up_just, btn_down_just, btn_left_just, btn_right_just;
    bool btn_confirm_just, btn_cancel_just;
    bool btn_utensils_just, btn_upgrades_just, btn_flavors_just;
    bool btn_pause_just, btn_prev_tool_just, btn_next_tool_just;
    bool btn_undo_just, btn_stage_next_just;
    bool quit_requested;

    /* Performance / rendering */
    uint32_t render_buf[MAX_RENDER_W * MAX_RENDER_H];
    uint32_t ui_buf[SCREEN_W * SCREEN_H];
    int gfx_quality;         /* 0=180p FAST, 1=240p HD (default), 2=360p ULTRA */
    bool gfx_shadows;        /* Real sun shadows + bite depth AO */
    bool show_fps;
    float fps;
    int num_threads;
} Game;

/* Global definitions */
extern const FlavorDef FLAVORS[NUM_FLAVORS];
extern const UtensilDef UTENSILS[NUM_UTENSILS];
extern const StageDef STAGES[NUM_STAGES];
extern const char *UPGRADE_NAMES[NUM_UPGRADES];
extern const char *UPGRADE_DESCS[NUM_UPGRADES];

/* Inline voxel helper */
static inline int vox_idx(int x, int y, int z) {
    return (y << 12) | (z << 6) | x;
}

static inline bool vox_in_bounds(int x, int y, int z) {
    return (unsigned)x < WORLD_X && (unsigned)y < WORLD_Y && (unsigned)z < WORLD_Z;
}

/* Game logic API */
void game_init(Game *g);
void game_new_run(Game *g);
void game_update(Game *g, float dt);
void game_enter_stage(Game *g, int stage_idx);
void game_show_toast(Game *g, const char *title, const char *sub, uint32_t color);
void game_format_calories(double cal, char *out, int out_len);
bool game_save(const Game *g, const char *path);
bool game_load(Game *g, const char *path);

/* World generator & carving API */
void world_generate(VoxelWorld *w, int stage);
bool world_raycast(const VoxelWorld *w, float ox, float oy, float oz,
                   float dx, float dy, float dz, float max_dist,
                   int *hx, int *hy, int *hz, float *hdist, int *hface);
bool world_raycast_shadow(const VoxelWorld *w, float ox, float oy, float oz,
                          float dx, float dy, float dz, int max_steps);
int world_carve(Game *g, int cx, int cy, int cz, float radius, BiteShape shape,
                uint8_t *first_flavor, double *out_calories);
void world_undo(Game *g);

/* Renderer API */
void renderer_init(Game *g);
void renderer_shutdown(void);
void renderer_draw(Game *g);

/* Audio API */
void audio_init(void);
void audio_shutdown(void);
void audio_play_chomp(int flavor_idx);
void audio_play_unlock(void);
void audio_play_flavor(void);
void audio_play_ui(bool confirm);
void audio_play_alien(void);
void audio_play_victory(void);

#endif
