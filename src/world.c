#include "game.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

/* Flavor IDs (1-indexed in voxel grid; 0 = air) */
enum {
    FLV_RED_VELVET     = 1,  /* Neighbor's Red Hatchback Car */
    FLV_CHOCO_ROLL     = 2,  /* Car Tires / Dark Asphalt Trim */
    FLV_DARK_FUDGE     = 3,  /* Sycamore Lane Asphalt Road */
    FLV_COOKIES_CREAM  = 4,  /* Sidewalk / Curbs */
    FLV_PISTACHIO      = 5,  /* Grass Lawns / Continents */
    FLV_MATCHA         = 6,  /* Trees & Bushes */
    FLV_VANILLA_BEAN   = 7,  /* House Walls */
    FLV_STRAWBERRY     = 8,  /* House Roofs */
    FLV_FUNFETTI       = 9,  /* Birthday Cake & Party Table */
    FLV_LEMON_CURD     = 10, /* Headlights / School Bus / Taxis */
    FLV_BLUE_SUGAR     = 11, /* Car Windows / Glass Towers */
    FLV_TIRAMISU       = 12, /* Downtown Skyscrapers */
    FLV_CARAMEL_CRUNCH = 13, /* Suspension Bridge & Crust */
    FLV_BLUEBERRY_JELLY= 14, /* Pacific Ocean & Rivers */
    FLV_MANGO_SORBET   = 15, /* Golden Beaches */
    FLV_PRETZEL_CHOCO  = 16, /* Mountain Ranges */
    FLV_CHURRO_CINN    = 17, /* Deserts */
    FLV_MINT_CHIP      = 18, /* Glaciers & Polar Ice Caps */
    FLV_COTTON_CANDY   = 19, /* Fluffy Clouds */
    FLV_MOLTEN_LAVA    = 20  /* Volcano Magma & Earth's Core */
};

static inline void set_vox(VoxelWorld *w, int x, int y, int z, uint8_t flv) {
    if (!vox_in_bounds(x, y, z)) return;
    w->voxels[vox_idx(x, y, z)] = flv;
}

static void fill_box(VoxelWorld *w, int x0, int y0, int z0, int x1, int y1, int z1, uint8_t flv) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (z0 > z1) { int t = z0; z0 = z1; z1 = t; }
    for (int y = y0; y <= y1; y++)
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++)
                set_vox(w, x, y, z, flv);
}

static void fill_sphere(VoxelWorld *w, float cx, float cy, float cz, float r, uint8_t flv) {
    int x0 = (int)floorf(cx - r), x1 = (int)ceilf(cx + r);
    int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    int z0 = (int)floorf(cz - r), z1 = (int)ceilf(cz + r);
    float r2 = r * r;
    for (int y = y0; y <= y1; y++)
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++) {
                float dx = x - cx, dy = y - cy, dz = z - cz;
                if (dx*dx + dy*dy + dz*dz <= r2) set_vox(w, x, y, z, flv);
            }
}

static void build_tree(VoxelWorld *w, int bx, int by, int bz, int trunk_h, int crown_r) {
    fill_box(w, bx, by, bz, bx + 1, by + trunk_h, bz + 1, FLV_CARAMEL_CRUNCH);
    fill_sphere(w, bx + 0.5f, (float)(by + trunk_h + crown_r - 1), bz + 0.5f, (float)crown_r, FLV_MATCHA);
    fill_sphere(w, bx - 0.8f, (float)(by + trunk_h + crown_r - 2), bz + 1.2f, (float)(crown_r - 1), FLV_MATCHA);
    fill_sphere(w, bx + 1.8f, (float)(by + trunk_h + crown_r - 2), bz - 0.4f, (float)(crown_r - 1), FLV_MATCHA);
}

static void build_house(VoxelWorld *w, int x0, int y0, int z0, int sx, int sy, int sz, bool face_south) {
    /* 1. Exterior solido de vainilla */
    fill_box(w, x0, y0, z0, x0 + sx - 1, y0 + sy - 1, z0 + sz - 1, FLV_VANILLA_BEAN);

    /* 2. Hueco interior (paredes de 1 voxel de grosor) */
    fill_box(w, x0 + 1, y0, z0 + 1, x0 + sx - 2, y0 + sy - 2, z0 + sz - 2, 0);

    int front_z = face_south ? (z0 + sz - 1) : z0;
    int back_z  = face_south ? (z0 + 1) : (z0 + sz - 2);
    int dir_z   = face_south ? 1 : -1;
    int mid_x   = x0 + sx / 2;
    int mid_z   = z0 + sz / 2;

    /* === INTERIOR DEL DIBUJO === */

    /* A. Ventana de 4 paneles con luna (pared izquierda) */
    int win_x = x0;
    fill_box(w, win_x, y0 + 4, mid_z - 2, win_x, y0 + 7, mid_z + 2, FLV_BLUE_SUGAR);
    /* Cruz del marco de la ventana */
    fill_box(w, win_x, y0 + 5, mid_z - 2, win_x, y0 + 5, mid_z + 2, FLV_VANILLA_BEAN);
    fill_box(w, win_x, y0 + 4, mid_z,     win_x, y0 + 7, mid_z,     FLV_VANILLA_BEAN);
    /* Lunita de Lemon Curd */
    set_vox(w, win_x, y0 + 6, mid_z - 1, FLV_LEMON_CURD);
    set_vox(w, win_x, y0 + 7, mid_z - 1, FLV_LEMON_CURD);

    /* B. Planta en maceta (esquina izquierda cerca de la ventana) */
    int px = x0 + 2;
    int pz = back_z + dir_z;
    fill_box(w, px, y0, pz, px + 1, y0 + 1, pz + dir_z, FLV_CARAMEL_CRUNCH); /* Maceta */
    fill_box(w, px, y0 + 2, pz, px, y0 + 4, pz, FLV_MATCHA);                 /* Tallo */
    set_vox(w, px + 1, y0 + 3, pz, FLV_MATCHA);                              /* Hojas */
    set_vox(w, px - 1, y0 + 4, pz, FLV_MATCHA);
    set_vox(w, px, y0 + 5, pz, FLV_MATCHA);

    /* C. Tapete redondo/ovalado en el centro */
    for (int z = mid_z - 2; z <= mid_z + 2; z++) {
        for (int x = mid_x - 3; x <= mid_x + 2; x++) {
            int dx = x - mid_x, dz = z - mid_z;
            if (dx * dx + dz * dz <= 7) {
                set_vox(w, x, y0, z, FLV_STRAWBERRY);
            }
        }
    }

    /* D. Perrito / conejito de pastel sentado en el centro sobre el tapete */
    int cx = mid_x - 1;
    int cz = mid_z;
    /* Cuerpo de vainilla */
    fill_box(w, cx, y0 + 1, cz, cx + 1, y0 + 2, cz + 1, FLV_VANILLA_BEAN);
    /* Cabeza de vainilla */
    fill_box(w, cx, y0 + 3, cz, cx + 1, y0 + 4, cz + 1, FLV_VANILLA_BEAN);
    /* Orejas largas de chocolate oscuro */
    set_vox(w, cx - 1, y0 + 4, cz, FLV_CHOCO_ROLL);
    set_vox(w, cx - 1, y0 + 3, cz, FLV_CHOCO_ROLL);
    set_vox(w, cx + 2, y0 + 5, cz, FLV_CHOCO_ROLL);
    set_vox(w, cx + 2, y0 + 4, cz, FLV_CHOCO_ROLL);
    /* Ojitos y nariz */
    set_vox(w, cx, y0 + 3, cz + (face_south ? 1 : 0), FLV_CHOCO_ROLL);
    /* Cojin al lado del perrito */
    set_vox(w, cx + 2, y0 + 1, cz, FLV_FUNFETTI);

    /* E. Cuadro colgado en la pared del fondo */
    fill_box(w, mid_x + 1, y0 + 5, back_z - dir_z, mid_x + 3, y0 + 7, back_z - dir_z, FLV_CARAMEL_CRUNCH);
    set_vox(w, mid_x + 2, y0 + 6, back_z - dir_z, FLV_FUNFETTI);

    /* F. Cama con cabecera (pared derecha) */
    int bx = x0 + sx - 4;
    fill_box(w, bx, y0, back_z, bx + 2, y0 + 1, back_z + dir_z * 3, FLV_STRAWBERRY);       /* Colchon y cobija */
    fill_box(w, bx, y0 + 2, back_z, bx + 2, y0 + 2, back_z + dir_z, FLV_VANILLA_BEAN);     /* Almohada */
    fill_box(w, bx, y0, back_z, bx + 2, y0 + 3, back_z, FLV_CARAMEL_CRUNCH);               /* Cabecera */

    /* === FACHADA Y TECHO === */
    /* Puerta ABIERTA (0 = aire) + marco superior + escalon */
    fill_box(w, x0 + sx/2 - 1, y0, front_z, x0 + sx/2 + 1, y0 + 4, front_z, 0);
    fill_box(w, x0 + sx/2 - 1, y0 + 5, front_z, x0 + sx/2 + 1, y0 + 5, front_z, FLV_CHOCO_ROLL);
    int step_z = face_south ? (front_z + 1) : (front_z - 1);
    fill_box(w, x0 + sx/2 - 2, y0, step_z, x0 + sx/2 + 2, y0, step_z, FLV_COOKIES_CREAM);

    /* Techo inclinado de pastel de fresa */
    int roof_h = (sz + 1) / 2;
    if (roof_h > 6) roof_h = 6;
    for (int ry = 0; ry < roof_h; ry++) {
        fill_box(w, x0 - 1, y0 + sy + ry, z0 + ry - 1,
                 x0 + sx, y0 + sy + ry, z0 + sz - ry, FLV_STRAWBERRY);
    }
    /* Chimenea de caramelo */
    fill_box(w, x0 + sx - 4, y0 + sy + 1, z0 + sz/2 - 1,
             x0 + sx - 3, y0 + sy + roof_h + 2, z0 + sz/2, FLV_CARAMEL_CRUNCH);
}

/* Auto Hatchback RED VELVET del vecino en Sycamore Lane (Stage 0 mejorado!) */
static void build_red_car(VoxelWorld *w, int cx, int cy, int cz) {
    /* Carroceria principal: 15 largo (X) x 4 alto (Y) x 8 ancho (Z) */
    fill_box(w, cx, cy + 1, cz, cx + 14, cy + 4, cz + 7, FLV_RED_VELVET);
    /* Parachoques delantero y trasero (cookies & cream cromado) */
    fill_box(w, cx - 1, cy + 1, cz + 1, cx - 1, cy + 1, cz + 6, FLV_COOKIES_CREAM);
    fill_box(w, cx + 15, cy + 1, cz + 1, cx + 15, cy + 1, cz + 6, FLV_COOKIES_CREAM);
    /* Parrilla delantera oscura entre los faros */
    fill_box(w, cx, cy + 2, cz + 3, cx, cy + 2, cz + 4, FLV_CHOCO_ROLL);
    /* Cabina superior + techo */
    fill_box(w, cx + 4, cy + 5, cz + 1, cx + 11, cy + 7, cz + 6, FLV_RED_VELVET);
    /* Parabrisas y ventanas de azucar azul */
    fill_box(w, cx + 4, cy + 5, cz + 2, cx + 4, cy + 6, cz + 5, FLV_BLUE_SUGAR);
    fill_box(w, cx + 11, cy + 5, cz + 2, cx + 11, cy + 6, cz + 5, FLV_BLUE_SUGAR);
    fill_box(w, cx + 5, cy + 5, cz + 1, cx + 10, cy + 6, cz + 1, FLV_BLUE_SUGAR);
    fill_box(w, cx + 5, cy + 5, cz + 6, cx + 10, cy + 6, cz + 6, FLV_BLUE_SUGAR);
    /* Espejos laterales */
    set_vox(w, cx + 4, cy + 4, cz - 1, FLV_RED_VELVET);
    set_vox(w, cx + 4, cy + 4, cz + 8, FLV_RED_VELVET);
    /* Faros delanteros (Lemon Curd brillante) y calaveras traseras (Strawberry) */
    fill_box(w, cx, cy + 2, cz + 1, cx, cy + 3, cz + 2, FLV_LEMON_CURD);
    fill_box(w, cx, cy + 2, cz + 5, cx, cy + 3, cz + 6, FLV_LEMON_CURD);
    fill_box(w, cx + 14, cy + 2, cz + 1, cx + 14, cy + 3, cz + 2, FLV_STRAWBERRY);
    fill_box(w, cx + 14, cy + 2, cz + 5, cx + 14, cy + 3, cz + 6, FLV_STRAWBERRY);
    /* 4 Llantas de Chocolate Roll + 1 rin central cromado por rueda */
    fill_box(w, cx + 2,  cy, cz,     cx + 4,  cy + 2, cz + 1, FLV_CHOCO_ROLL);
    fill_box(w, cx + 2,  cy, cz + 6, cx + 4,  cy + 2, cz + 7, FLV_CHOCO_ROLL);
    fill_box(w, cx + 10, cy, cz,     cx + 12, cy + 2, cz + 1, FLV_CHOCO_ROLL);
    fill_box(w, cx + 10, cy, cz + 6, cx + 12, cy + 2, cz + 7, FLV_CHOCO_ROLL);
    set_vox(w, cx + 3,  cy + 1, cz,     FLV_COOKIES_CREAM);
    set_vox(w, cx + 3,  cy + 1, cz + 7, FLV_COOKIES_CREAM);
    set_vox(w, cx + 11, cy + 1, cz,     FLV_COOKIES_CREAM);
    set_vox(w, cx + 11, cy + 1, cz + 7, FLV_COOKIES_CREAM);
}

/* Mark initial surface voxels (bit 0 of flags) so outside looks like real world,
   and when carved open the interior automatically shows delicious layered cake! */
static void compute_surface_flags(VoxelWorld *w) {
    memset(w->flags, 0, sizeof(w->flags));
    int solid = 0;
    for (int y = 0; y < WORLD_Y; y++) {
        for (int z = 0; z < WORLD_Z; z++) {
            for (int x = 0; x < WORLD_X; x++) {
                int idx = vox_idx(x, y, z);
                if (w->voxels[idx] == 0) continue;
                solid++;
                bool exposed = false;
                if (x == 0 || x == WORLD_X - 1 || y == 0 || y == WORLD_Y - 1 || z == 0 || z == WORLD_Z - 1) {
                    exposed = true;
                } else if (w->voxels[vox_idx(x+1,y,z)] == 0 || w->voxels[vox_idx(x-1,y,z)] == 0 ||
                           w->voxels[vox_idx(x,y+1,z)] == 0 || w->voxels[vox_idx(x,y-1,z)] == 0 ||
                           w->voxels[vox_idx(x,y,z+1)] == 0 || w->voxels[vox_idx(x,y,z-1)] == 0) {
                    exposed = true;
                }
                if (exposed) w->flags[idx] = 1;
            }
        }
    }
    w->initial_solid_voxels = solid;
    w->remaining_solid_voxels = solid;
    w->undo_count = 0;
}

/* Simple deterministic value noise for organic terrain & continents */
static float hash3(int x, int y, int z) {
    int n = x * 374761393 + y * 668265263 + z * 1274126177;
    n = (n ^ (n >> 13)) * 1274126177;
    return ((n ^ (n >> 16)) & 0x7FFF) / 32767.0f;
}

static float smooth_noise2(float x, float z) {
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - ix, fz = z - iz;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fz = fz * fz * (3.0f - 2.0f * fz);
    float a = hash3(ix, 0, iz), b = hash3(ix + 1, 0, iz);
    float c = hash3(ix, 0, iz + 1), d = hash3(ix + 1, 0, iz + 1);
    return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}

static void generate_stage_sycamore(VoxelWorld *w) {
    /* Suelo en capas: fudge oscuro debajo + pasto de pistache arriba */
    fill_box(w, 0, 0, 0, 63, 4, 63, FLV_DARK_FUDGE);
    fill_box(w, 0, 5, 0, 63, 7, 63, FLV_PISTACHIO);

    /* Calle Sycamore Lane (asfalto de chocolate oscuro) en Z=22..38 */
    fill_box(w, 0, 5, 22, 63, 7, 38, FLV_DARK_FUDGE);
    /* Lineas amarillas centrales (Lemon Curd) */
    for (int x = 2; x < 62; x += 8) {
        fill_box(w, x, 7, 30, x + 3, 7, 30, FLV_LEMON_CURD);
    }
    /* Paso peatonal (cebra de vainilla) cerca del inicio */
    for (int z = 23; z <= 37; z += 3) {
        fill_box(w, 12, 7, z, 15, 7, z + 1, FLV_VANILLA_BEAN);
    }
    /* Banquetas de Cookies & Cream con bordes */
    fill_box(w, 0, 7, 18, 63, 8, 21, FLV_COOKIES_CREAM);
    fill_box(w, 0, 7, 39, 63, 8, 42, FLV_COOKIES_CREAM);

    /* Auto RED VELVET del vecino estacionado justo frente al jugador */
    build_red_car(w, 25, 8, 24);

    /* Mesa de Fiesta de Cumpleanos + Pastel Funfetti de 2 pisos + 3 velas! */
    fill_box(w, 10, 8, 9,  10, 9, 9,  FLV_CARAMEL_CRUNCH);
    fill_box(w, 18, 8, 9,  18, 9, 9,  FLV_CARAMEL_CRUNCH);
    fill_box(w, 10, 8, 15, 10, 9, 15, FLV_CARAMEL_CRUNCH);
    fill_box(w, 18, 8, 15, 18, 9, 15, FLV_CARAMEL_CRUNCH);
    fill_box(w, 10, 10, 9, 18, 10, 15, FLV_VANILLA_BEAN); /* Mantel */
    fill_box(w, 12, 11, 10, 16, 13, 14, FLV_FUNFETTI);    /* Piso 1 pastel */
    fill_box(w, 13, 14, 11, 15, 15, 13, FLV_STRAWBERRY);  /* Piso 2 pastel */
    set_vox(w, 13, 16, 12, FLV_LEMON_CURD);               /* Velas */
    set_vox(w, 14, 16, 12, FLV_LEMON_CURD);
    set_vox(w, 15, 16, 12, FLV_LEMON_CURD);

    /* Cerca blanca de vainilla + flores en los jardines */
    for (int x = 2; x <= 60; x += 2) {
        if (x < 22 || x > 32) {
            fill_box(w, x, 8, 17, x, 9, 17, FLV_VANILLA_BEAN);
        }
        if (x < 14 || (x > 20 && x < 40) || x > 46) {
            fill_box(w, x, 8, 43, x, 9, 43, FLV_VANILLA_BEAN);
        }
    }
    /* Flores de fresa y limon en el cesped */
    set_vox(w, 21, 8, 13, FLV_STRAWBERRY);
    set_vox(w, 23, 8, 15, FLV_LEMON_CURD);
    set_vox(w, 30, 8, 14, FLV_STRAWBERRY);
    set_vox(w, 28, 8, 46, FLV_LEMON_CURD);

    /* Faroles de calle de caramelo con lampara de limon */
    int lamps[3][2] = {{20, 39}, {44, 20}, {46, 39}};
    for (int i = 0; i < 3; i++) {
        int lx = lamps[i][0], lz = lamps[i][1];
        fill_box(w, lx, 9, lz, lx, 16, lz, FLV_CHOCO_ROLL);
        fill_box(w, lx, 17, lz, lx, 18, lz, FLV_LEMON_CURD);
    }

    /* Casas del vecindario a ambos lados de Sycamore Lane */
    build_house(w, 8,  8, 45, 16, 10, 13, false);
    build_house(w, 34, 8, 45, 18, 11, 14, false);
    build_house(w, 36, 8, 3,  16, 10, 12, true);

    /* Arboles esponjosos de Matcha */
    build_tree(w, 4,  8, 7,  5, 4);
    build_tree(w, 26, 8, 6,  6, 4);
    build_tree(w, 56, 8, 10, 5, 4);
    build_tree(w, 56, 8, 48, 6, 4);

    /* Nubes de algodon de azucar en el cielo */
    fill_sphere(w, 16, 36, 20, 4.5f, FLV_COTTON_CANDY);
    fill_sphere(w, 21, 37, 21, 3.8f, FLV_COTTON_CANDY);
    fill_sphere(w, 48, 40, 42, 5.0f, FLV_COTTON_CANDY);
    fill_sphere(w, 53, 41, 40, 3.8f, FLV_COTTON_CANDY);
}

static void generate_stage_sweetville(VoxelWorld *w) {
    /* City foundation */
    fill_box(w, 0, 0, 0, 63, 4, 63, FLV_DARK_FUDGE);
    fill_box(w, 0, 5, 0, 63, 6, 63, FLV_COOKIES_CREAM);

    /* Blueberry Jelly River cutting through X=26..36 */
    fill_box(w, 26, 3, 0, 36, 6, 63, FLV_BLUEBERRY_JELLY);
    /* Caramel Crunch Bridge over the river */
    fill_box(w, 24, 8, 26, 38, 9, 36, FLV_CARAMEL_CRUNCH);
    fill_box(w, 25, 10, 26, 37, 11, 26, FLV_CARAMEL_CRUNCH);
    fill_box(w, 25, 10, 36, 37, 11, 36, FLV_CARAMEL_CRUNCH);
    /* Bridge towers */
    fill_box(w, 26, 8, 26, 27, 20, 27, FLV_RED_VELVET);
    fill_box(w, 26, 8, 35, 27, 20, 36, FLV_RED_VELVET);
    fill_box(w, 35, 8, 26, 36, 20, 27, FLV_RED_VELVET);
    fill_box(w, 35, 8, 35, 36, 20, 36, FLV_RED_VELVET);

    /* Tiramisu Skyscrapers with Sugar-Glass Windows */
    int towers[6][4] = {
        {4,  4,  10, 28},
        {4,  44, 12, 34},
        {42, 6,  14, 38},
        {44, 42, 12, 30},
        {16, 46, 8,  22},
        {48, 24, 10, 26}
    };
    for (int i = 0; i < 6; i++) {
        int tx = towers[i][0], tz = towers[i][1], ts = towers[i][2], th = towers[i][3];
        fill_box(w, tx, 7, tz, tx + ts - 1, 7 + th, tz + ts - 1, FLV_TIRAMISU);
        for (int y = 9; y < 7 + th - 1; y += 3) {
            fill_box(w, tx, y, tz + 1, tx + ts - 1, y + 1, tz + ts - 2, FLV_BLUE_SUGAR);
            fill_box(w, tx + 1, y, tz, tx + ts - 2, y + 1, tz + ts - 1, FLV_BLUE_SUGAR);
        }
        /* Funfetti rooftop sign */
        fill_box(w, tx + 2, 7 + th + 1, tz + 2, tx + ts - 3, 7 + th + 2, tz + ts - 3, FLV_FUNFETTI);
    }

    /* Lemon Curd School Bus on the avenue */
    fill_box(w, 12, 8, 28, 22, 12, 33, FLV_LEMON_CURD);
    fill_box(w, 13, 10, 28, 21, 11, 33, FLV_BLUE_SUGAR);
    fill_box(w, 14, 7, 28, 15, 8, 28, FLV_CHOCO_ROLL);
    fill_box(w, 19, 7, 28, 20, 8, 28, FLV_CHOCO_ROLL);

    /* Matcha Central Park */
    fill_box(w, 16, 6, 8, 24, 7, 22, FLV_PISTACHIO);
    build_tree(w, 18, 8, 11, 4, 3);
    build_tree(w, 20, 8, 18, 4, 3);

    /* Clouds */
    fill_sphere(w, 20, 46, 32, 6.0f, FLV_COTTON_CANDY);
    fill_sphere(w, 46, 48, 22, 5.5f, FLV_COTTON_CANDY);
}

static void generate_stage_pacific(VoxelWorld *w) {
    for (int z = 0; z < WORLD_Z; z++) {
        for (int x = 0; x < WORLD_X; x++) {
            float n = smooth_noise2(x * 0.11f, z * 0.11f);
            float n2 = smooth_noise2(x * 0.23f + 17.0f, z * 0.23f + 9.0f);

            /* Pacific Ocean on the west (x < 26) */
            float coast = 24.0f + sinf(z * 0.12f) * 5.0f + n * 4.0f;
            if (x < coast - 3.0f) {
                /* Deep Blueberry Jelly Ocean over dark chocolate seabed */
                fill_box(w, x, 0, z, x, 3, z, FLV_DARK_FUDGE);
                fill_box(w, x, 4, z, x, 10, z, FLV_BLUEBERRY_JELLY);
                if (z < 12 && n > 0.45f) {
                    /* Mint Chip Polar Glacier floating in north Pacific */
                    int gh = 11 + (int)((12 - z) * 0.6f + n2 * 4.0f);
                    fill_box(w, x, 11, z, x, gh, z, FLV_MINT_CHIP);
                }
            } else if (x < coast + 4.0f) {
                /* Mango Sorbet Golden Beach */
                fill_box(w, x, 0, z, x, 5, z, FLV_CARAMEL_CRUNCH);
                fill_box(w, x, 6, z, x, 11, z, FLV_MANGO_SORBET);
            } else {
                /* Inland terrain: Churro desert (south), Mountains (center), Mint Glacier (north) */
                int h = 11 + (int)(n * 10.0f + n2 * 6.0f);
                if (x > 42 && z > 18 && z < 46) {
                    h += (int)((x - 42) * 0.55f);
                }
                if (h > 36) h = 36;
                fill_box(w, x, 0, z, x, 6, z, FLV_DARK_FUDGE);
                uint8_t top = FLV_PISTACHIO;
                if (z < 14) top = FLV_MINT_CHIP;
                else if (z > 46) top = FLV_CHURRO_CINN;
                else if (h > 20) top = FLV_PRETZEL_CHOCO;
                fill_box(w, x, 7, z, x, h, z, top);
                if (h > 27) set_vox(w, x, h, z, FLV_VANILLA_BEAN); /* Snow frosting peak */
            }
        }
    }

    /* Iconic Peanut Butter / Pretzel Volcano with Molten Lava Ganache core at (48, *, 32) */
    for (int y = 10; y < 34; y++) {
        float rad = 12.0f - (y - 10) * 0.35f;
        for (int z = 20; z <= 44; z++) {
            for (int x = 36; x <= 60; x++) {
                float dx = x - 48.0f, dz = z - 32.0f;
                float d = sqrtf(dx*dx + dz*dz);
                if (d <= rad) {
                    if (y > 26 && d < 3.2f) set_vox(w, x, y, z, FLV_MOLTEN_LAVA);
                    else if (y <= 26 && d < 2.2f) set_vox(w, x, y, z, FLV_MOLTEN_LAVA);
                    else set_vox(w, x, y, z, FLV_PRETZEL_CHOCO);
                }
            }
        }
    }
    fill_sphere(w, 18, 40, 25, 6.0f, FLV_COTTON_CANDY);
    fill_sphere(w, 42, 44, 16, 5.5f, FLV_COTTON_CANDY);
}

static void generate_stage_continents(VoxelWorld *w) {
    /* Hemisphere cake slab: multi-layered crust + Neapolitan continents + deep Pacific */
    for (int z = 0; z < WORLD_Z; z++) {
        for (int x = 0; x < WORLD_X; x++) {
            /* Mantle & core beneath */
            fill_box(w, x, 0, z, x, 4, z, FLV_MOLTEN_LAVA);
            fill_box(w, x, 5, z, x, 10, z, FLV_DARK_FUDGE);

            float c1 = smooth_noise2(x * 0.08f + 3.1f, z * 0.08f + 1.7f);
            float c2 = smooth_noise2(x * 0.16f + 9.2f, z * 0.16f + 4.4f);
            float land = c1 * 0.7f + c2 * 0.3f;

            if (z < 9 || z > 55) {
                /* Polar Mint Chip Caps */
                int h = 15 + (int)(c2 * 5.0f);
                fill_box(w, x, 11, z, x, h, z, FLV_MINT_CHIP);
            } else if (land > 0.46f) {
                /* Neapolitan Continent (layered chocolate/vanilla/strawberry + pistachio crust) */
                int h = 14 + (int)((land - 0.46f) * 32.0f);
                if (h > 30) h = 30;
                for (int y = 11; y <= h; y++) {
                    uint8_t flv = (y < 14) ? FLV_CHOCO_ROLL :
                                  (y < 17) ? FLV_VANILLA_BEAN :
                                  (y < 20) ? FLV_STRAWBERRY : FLV_PRETZEL_CHOCO;
                    if (y == h && h < 21) flv = (z > 36 && x > 32) ? FLV_CHURRO_CINN : FLV_PISTACHIO;
                    set_vox(w, x, y, z, flv);
                }
            } else {
                /* Deep Blueberry Jelly Ocean */
                fill_box(w, x, 11, z, x, 14, z, FLV_BLUEBERRY_JELLY);
            }
        }
    }
    /* Cloud bands */
    for (int i = 0; i < 6; i++) {
        fill_sphere(w, 10.0f + i * 9.0f, 36.0f + (i % 2) * 3.0f, 18.0f + (i % 3) * 14.0f, 5.0f, FLV_COTTON_CANDY);
    }
}

static void generate_stage_earth_space(VoxelWorld *w) {
    /* THE ENTIRE SPHERICAL CAKE PLANET EARTH FLOATING IN SPACE! */
    const float cx = 32.0f, cy = 32.0f, cz = 32.0f;
    const float R = 23.0f;

    for (int y = 0; y < WORLD_Y; y++) {
        for (int z = 0; z < WORLD_Z; z++) {
            for (int x = 0; x < WORLD_X; x++) {
                float dx = x - cx, dy = y - cy, dz = z - cz;
                float d = sqrtf(dx*dx + dy*dy + dz*dz);
                if (d > R + 2.5f) continue;

                /* Spherical coordinates for continents & clouds */
                float lat = dy / (d > 0.001f ? d : 1.0f); /* -1..1 */
                float lon = atan2f(dz, dx);               /* -pi..pi */

                /* Swirling Cotton Candy cloud layer just outside atmosphere */
                if (d > R + 0.5f && d <= R + 2.2f) {
                    float cn = smooth_noise2(lon * 2.2f + lat * 2.5f, lat * 4.5f + 7.0f);
                    if (cn > 0.68f) set_vox(w, x, y, z, FLV_COTTON_CANDY);
                    continue;
                }
                if (d > R) continue;

                /* Concentric delicious cake layers inside Planet Earth! */
                if (d < 7.0f) {
                    /* Inner Core: Glowing Molten Lava Ganache */
                    set_vox(w, x, y, z, FLV_MOLTEN_LAVA);
                } else if (d < 12.5f) {
                    /* Outer Core: Caramel Crunch + Funfetti Swirl */
                    set_vox(w, x, y, z, (((int)d) & 1) ? FLV_CARAMEL_CRUNCH : FLV_FUNFETTI);
                } else if (d < 18.0f) {
                    /* Mantle: Rich Red Velvet & Strawberry Cake Layers */
                    int layer = ((int)(d * 1.2f)) % 3;
                    uint8_t flv = (layer == 0) ? FLV_RED_VELVET :
                                  (layer == 1) ? FLV_VANILLA_BEAN : FLV_STRAWBERRY;
                    set_vox(w, x, y, z, flv);
                } else {
                    /* Crust: Polar Mint Chip Caps, Continents, Blueberry Oceans! */
                    if (fabsf(lat) > 0.78f) {
                        set_vox(w, x, y, z, FLV_MINT_CHIP);
                    } else {
                        float cont = smooth_noise2(lon * 1.6f + 4.0f, lat * 2.4f + 4.0f);
                        float detail = smooth_noise2(lon * 3.5f + 11.0f, lat * 4.0f + 2.0f);
                        float val = cont * 0.7f + detail * 0.3f;
                        if (val > 0.50f) {
                            if (val > 0.68f) set_vox(w, x, y, z, FLV_PRETZEL_CHOCO);
                            else if (fabsf(lat) < 0.25f && lon > 0.0f) set_vox(w, x, y, z, FLV_CHURRO_CINN);
                            else set_vox(w, x, y, z, FLV_PISTACHIO);
                        } else {
                            set_vox(w, x, y, z, FLV_BLUEBERRY_JELLY);
                        }
                    }
                }
            }
        }
    }
}

void world_generate(VoxelWorld *w, int stage) {
    memset(w->voxels, 0, sizeof(w->voxels));
    switch (stage) {
        case 0: generate_stage_sycamore(w); break;
        case 1: generate_stage_sweetville(w); break;
        case 2: generate_stage_pacific(w); break;
        case 3: generate_stage_continents(w); break;
        default: generate_stage_earth_space(w); break;
    }
    compute_surface_flags(w);
}

/* Fast 3D Amanatides & Woo DDA raycast through 64x64x64 voxel grid */
bool world_raycast(const VoxelWorld *w, float ox, float oy, float oz,
                   float dx, float dy, float dz, float max_dist,
                   int *hx, int *hy, int *hz, float *hdist, int *hface) {
    float t = 0.0f;
    /* If ray starts outside [0,64]^3, intersect bounding box first */
    float tmin = 0.0f, tmax = max_dist;
    const float eps = 1e-6f;
    float o[3] = {ox, oy, oz};
    float d[3] = {dx, dy, dz};
    float bmax[3] = {(float)WORLD_X - 0.001f, (float)WORLD_Y - 0.001f, (float)WORLD_Z - 0.001f};
    int enter_face = 0;

    for (int i = 0; i < 3; i++) {
        if (fabsf(d[i]) < eps) {
            if (o[i] < 0.0f || o[i] > bmax[i]) return false;
        } else {
            float inv = 1.0f / d[i];
            float t1 = (0.0f - o[i]) * inv;
            float t2 = (bmax[i] - o[i]) * inv;
            int f = (t1 < t2) ? (i * 2) : (i * 2 + 1);
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
            if (t1 > tmin) { tmin = t1; enter_face = f; }
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return false;
        }
    }

    t = tmin;
    float sx = ox + dx * t;
    float sy = oy + dy * t;
    float sz = oz + dz * t;

    int ix = (int)floorf(sx);
    int iy = (int)floorf(sy);
    int iz = (int)floorf(sz);
    if (ix < 0) ix = 0; else if (ix >= WORLD_X) ix = WORLD_X - 1;
    if (iy < 0) iy = 0; else if (iy >= WORLD_Y) iy = WORLD_Y - 1;
    if (iz < 0) iz = 0; else if (iz >= WORLD_Z) iz = WORLD_Z - 1;

    int stepX = dx >= 0 ? 1 : -1;
    int stepY = dy >= 0 ? 1 : -1;
    int stepZ = dz >= 0 ? 1 : -1;

    float tDeltaX = fabsf(dx) > eps ? fabsf(1.0f / dx) : 1e30f;
    float tDeltaY = fabsf(dy) > eps ? fabsf(1.0f / dy) : 1e30f;
    float tDeltaZ = fabsf(dz) > eps ? fabsf(1.0f / dz) : 1e30f;

    float tMaxX = t + ((stepX > 0 ? (ix + 1 - sx) : (sx - ix)) * tDeltaX);
    float tMaxY = t + ((stepY > 0 ? (iy + 1 - sy) : (sy - iy)) * tDeltaY);
    float tMaxZ = t + ((stepZ > 0 ? (iz + 1 - sz) : (sz - iz)) * tDeltaZ);

    int face = enter_face;
    for (int step = 0; step < 140; step++) {
        if ((unsigned)ix >= WORLD_X || (unsigned)iy >= WORLD_Y || (unsigned)iz >= WORLD_Z) return false;
        if (w->voxels[vox_idx(ix, iy, iz)] != 0) {
            if (hx) *hx = ix;
            if (hy) *hy = iy;
            if (hz) *hz = iz;
            if (hdist) *hdist = t;
            if (hface) *hface = face;
            return true;
        }
        if (tMaxX < tMaxY) {
            if (tMaxX < tMaxZ) {
                t = tMaxX; tMaxX += tDeltaX; ix += stepX; face = (stepX > 0) ? 0 : 1;
            } else {
                t = tMaxZ; tMaxZ += tDeltaZ; iz += stepZ; face = (stepZ > 0) ? 4 : 5;
            }
        } else {
            if (tMaxY < tMaxZ) {
                t = tMaxY; tMaxY += tDeltaY; iy += stepY; face = (stepY > 0) ? 2 : 3;
            } else {
                t = tMaxZ; tMaxZ += tDeltaZ; iz += stepZ; face = (stepZ > 0) ? 4 : 5;
            }
        }
        if (t > tmax) return false;
    }
    return false;
}

/* Rayo corto ultrarrapido hacia el sol para calcular sombras reales en CPU (solo max_steps pasos) */
bool world_raycast_shadow(const VoxelWorld *w, float ox, float oy, float oz,
                          float dx, float dy, float dz, int max_steps) {
    int ix = (int)floorf(ox);
    int iy = (int)floorf(oy);
    int iz = (int)floorf(oz);
    if ((unsigned)ix >= WORLD_X || (unsigned)iy >= WORLD_Y || (unsigned)iz >= WORLD_Z) return false;

    int stepX = dx >= 0.0f ? 1 : -1;
    int stepY = dy >= 0.0f ? 1 : -1;
    int stepZ = dz >= 0.0f ? 1 : -1;

    float tDeltaX = fabsf(dx) > 1e-5f ? fabsf(1.0f / dx) : 1e30f;
    float tDeltaY = fabsf(dy) > 1e-5f ? fabsf(1.0f / dy) : 1e30f;
    float tDeltaZ = fabsf(dz) > 1e-5f ? fabsf(1.0f / dz) : 1e30f;

    float tMaxX = (stepX > 0 ? (ix + 1.0f - ox) : (ox - ix)) * tDeltaX;
    float tMaxY = (stepY > 0 ? (iy + 1.0f - oy) : (oy - iy)) * tDeltaY;
    float tMaxZ = (stepZ > 0 ? (iz + 1.0f - oz) : (oz - iz)) * tDeltaZ;

    for (int step = 0; step < max_steps; step++) {
        if (tMaxX < tMaxY) {
            if (tMaxX < tMaxZ) { tMaxX += tDeltaX; ix += stepX; }
            else               { tMaxZ += tDeltaZ; iz += stepZ; }
        } else {
            if (tMaxY < tMaxZ) { tMaxY += tDeltaY; iy += stepY; }
            else               { tMaxZ += tDeltaZ; iz += stepZ; }
        }
        if ((unsigned)ix >= WORLD_X || (unsigned)iy >= WORLD_Y || (unsigned)iz >= WORLD_Z) return false;
        if (w->voxels[vox_idx(ix, iy, iz)] != 0) return true;
    }
    return false;
}

/* Carve a bite out of the 3D cake world! Reveals interior cake sponge + frosting layers! */
int world_carve(Game *g, int cx, int cy, int cz, float radius, BiteShape shape,
                uint8_t *first_flavor, double *out_calories) {
    VoxelWorld *w = &g->world;
    if (!vox_in_bounds(cx, cy, cz)) return 0;

    uint8_t center_flv = w->voxels[vox_idx(cx, cy, cz)];
    if (center_flv == 0) return 0;
    if (first_flavor) *first_flavor = center_flv;

    float rx = radius, ry = radius, rz = radius;
    switch (shape) {
        case SHAPE_RIBBON:   rx = radius * 1.45f; ry = radius * 0.65f; rz = radius * 1.45f; break;
        case SHAPE_OVAL:     rx = radius * 1.25f; ry = radius * 0.85f; rz = radius * 1.25f; break;
        case SHAPE_WEDGE:    rx = radius * 1.15f; ry = radius * 1.35f; rz = radius * 1.15f; break;
        case SHAPE_DOUBLE:   rx = radius * 1.35f; ry = radius * 1.05f; rz = radius * 1.35f; break;
        case SHAPE_COLOSSAL: rx = radius * 1.45f; ry = radius * 1.45f; rz = radius * 1.45f; break;
        default: break;
    }

    int ix0 = (int)floorf(cx - rx), ix1 = (int)ceilf(cx + rx);
    int iy0 = (int)floorf(cy - ry), iy1 = (int)ceilf(cy + ry);
    int iz0 = (int)floorf(cz - rz), iz1 = (int)ceilf(cz + rz);

    if (ix0 < 0) ix0 = 0;
    if (ix1 >= WORLD_X) ix1 = WORLD_X - 1;
    if (iy0 < 0) iy0 = 0;
    if (iy1 >= WORLD_Y) iy1 = WORLD_Y - 1;
    if (iz0 < 0) iz0 = 0;
    if (iz1 >= WORLD_Z) iz1 = WORLD_Z - 1;

    w->undo_count = 0;
    int eaten = 0;
    double cal = 0.0;

    for (int y = iy0; y <= iy1; y++) {
        for (int z = iz0; z <= iz1; z++) {
            for (int x = ix0; x <= ix1; x++) {
                float nx = (x - cx) / (rx > 0.1f ? rx : 0.1f);
                float ny = (y - cy) / (ry > 0.1f ? ry : 0.1f);
                float nz = (z - cz) / (rz > 0.1f ? rz : 0.1f);
                float dist2 = nx*nx + ny*ny + nz*nz;
                if (dist2 > 1.0f) continue;

                int idx = vox_idx(x, y, z);
                uint8_t flv = w->voxels[idx];
                if (flv == 0) continue;

                if (w->undo_count < 4096) {
                    w->undo_indices[w->undo_count] = idx;
                    w->undo_voxels[w->undo_count] = flv;
                    w->undo_flags[w->undo_count] = w->flags[idx];
                    w->undo_count++;
                }

                w->voxels[idx] = 0;
                w->flags[idx] = 0;
                w->remaining_solid_voxels--;
                eaten++;

                int fi = flv - 1;
                if (fi >= 0 && fi < NUM_FLAVORS) {
                    cal += FLAVORS[fi].base_calories;
                }

                /* Expose neighbors as interior cake (clear bit 0 crust flag if they weren't exterior) */
                /* Note: flags[n]==0 already means interior layered cake! Only already-surface voxels had flags==1.
                   We leave exterior skin on untouched surfaces and let newly revealed inner voxels render as cake sponge + cream! */
            }
        }
    }

    if (out_calories) *out_calories = cal;
    return eaten;
}

void world_undo(Game *g) {
    VoxelWorld *w = &g->world;
    if (w->undo_count <= 0) return;
    for (int i = 0; i < w->undo_count; i++) {
        int idx = w->undo_indices[i];
        if (w->voxels[idx] == 0) {
            w->voxels[idx] = w->undo_voxels[i];
            w->flags[idx] = w->undo_flags[i];
            w->remaining_solid_voxels++;
        }
    }
    w->undo_count = 0;
    game_show_toast(g, "SCOOP UNDONE!", "CAKE RESTORED", 0xFFD966);
}
