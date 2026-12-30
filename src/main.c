#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Save a 360x360 ARGB8888 buffer to BMP for automated visual verification */
static void save_screenshot_bmp(const uint32_t *buf, const char *filename) {
    SDL_Surface *surf = SDL_CreateRGBSurfaceFrom(
        (void *)buf, SCREEN_W, SCREEN_H, 32, SCREEN_W * 4,
        0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0xFF000000u
    );
    if (surf) {
        SDL_SaveBMP(surf, filename);
        SDL_FreeSurface(surf);
    }
}

/* Headless verification mode (--verify-shots <dir>) to render key scenes and benchmark FPS */
static int run_verify_shots(const char *out_dir) {
    static Game g;
    game_init(&g);
    renderer_init(&g);

    char path[256];

    /* 1. Title Screen (3D Spinning Earth Cake) */
    g.state = STATE_TITLE;
    g.state_timer = 1.2f;
    renderer_draw(&g);
    snprintf(path, sizeof(path), "%s/01_title.bmp", out_dir);
    save_screenshot_bmp(g.ui_buf, path);

    /* 2. Sycamore Lane facing neighbor's Red Velvet Car + take bites to show cake layers! */
    game_new_run(&g);
    g.state = STATE_PLAYING;
    g.save.px = 21.0f; g.save.py = 11.2f; g.save.pz = 21.5f;
    g.save.yaw = 0.62f; g.save.pitch = -0.14f;
    game_update(&g, 0.016f);
    renderer_draw(&g);
    snprintf(path, sizeof(path), "%s/02_sycamore_car.bmp", out_dir);
    save_screenshot_bmp(g.ui_buf, path);

    /* Carve several bites straight into the Red Velvet Car! */
    for (int i = 0; i < 6; i++) {
        g.btn_eat = true;
        g.btn_eat_just = true;
        g.eat_cooldown = 0.0f;
        game_update(&g, 0.016f);
    }
    g.swing_anim = 0.65f;
    renderer_draw(&g);
    snprintf(path, sizeof(path), "%s/03_red_velvet_bite.bmp", out_dir);
    save_screenshot_bmp(g.ui_buf, path);

    /* 3. Flavor Book */
    g.state = STATE_FLAVORS;
    g.menu_cursor = 0;
    renderer_draw(&g);
    snprintf(path, sizeof(path), "%s/04_flavor_book.bmp", out_dir);
    save_screenshot_bmp(g.ui_buf, path);

    /* 3b. Cozy Bedroom Interior Shot (House 3: x0=36..51, z0=3..14, door at z=14 looking -Z!) */
    g.state = STATE_PLAYING;
    g.toast_timer = 0.0f;
    g.alien_timer = 0.0f;
    g.save.px = 44.0f; g.save.py = 11.4f; g.save.pz = 13.8f;
    g.save.yaw = -1.57f; g.save.pitch = -0.10f;
    g.btn_eat = false; g.btn_eat_just = false;
    game_update(&g, 0.016f);
    renderer_draw(&g);
    snprintf(path, sizeof(path), "%s/06_bedroom_interior.bmp", out_dir);
    save_screenshot_bmp(g.ui_buf, path);

    /* 4. Stage 4: Outer Space eating the Spherical Cake Planet Earth! */
    g.save.calories = 1.8e14;
    for (int i = 0; i < NUM_UTENSILS; i++) g.save.utensil_unlocked[i] = true;
    g.save.equipped_utensil = NUM_UTENSILS - 1; /* Golden Fork! */
    game_enter_stage(&g, 4);
    g.state = STATE_PLAYING;
    g.save.px = 32.0f; g.save.py = 36.0f; g.save.pz = -4.0f;
    g.save.yaw = 1.57f; g.save.pitch = -0.12f;
    /* Carve a giant bite out of Planet Earth to show concentric cake layers + lava core */
    uint8_t dummy_f; double dummy_c;
    world_carve(&g, 35, 34, 14, 9.5f, SHAPE_COLOSSAL, &dummy_f, &dummy_c);
    g.btn_eat = false; g.btn_eat_just = false;
    game_update(&g, 0.016f);

    /* Benchmark 30 frames of 3D rendering */
    uint32_t t0 = SDL_GetTicks();
    for (int f = 0; f < 30; f++) {
        renderer_draw(&g);
    }
    uint32_t elapsed = SDL_GetTicks() - t0;
    float fps = elapsed > 0 ? (30000.0f / (float)elapsed) : 999.0f;
    printf("BENCHMARK_30_FRAMES: %u ms (%.1f FPS)\n", elapsed, fps);

    snprintf(path, sizeof(path), "%s/05_space_earth_cake.bmp", out_dir);
    save_screenshot_bmp(g.ui_buf, path);

    renderer_shutdown();
    return 0;
}

static float apply_deadzone(int16_t raw, float dz) {
    float v = raw / 32767.0f;
    if (fabsf(v) < dz) return 0.0f;
    float sign = v > 0 ? 1.0f : -1.0f;
    return sign * (fabsf(v) - dz) / (1.0f - dz);
}

int main(int argc, char **argv) {
    if (argc >= 3 && strcmp(argv[1], "--verify-shots") == 0) {
        SDL_Init(SDL_INIT_TIMER);
        int rc = run_verify_shots(argv[2]);
        SDL_Quit();
        return rc;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    /* Check if running on embedded/handheld fullscreen or desktop */
    bool want_fullscreen = (getenv("PORTMASTER") != NULL || getenv("SDL_GAMECONTROLLERCONFIG") != NULL);
    int win_w = 720, win_h = 720;
    Uint32 win_flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    if (want_fullscreen) {
        win_flags = SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    SDL_Window *window = SDL_CreateWindow(
        "Eat the Earth - Cake Planet (R36 Ultra)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        win_w, win_h, win_flags
    );
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *sdl_ren = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!sdl_ren) {
        sdl_ren = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!sdl_ren) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* Keep crisp 1:1 square scaling (720x720 on R36 Ultra, centered with black pillars on 4:3/16:9) */
    SDL_RenderSetLogicalSize(sdl_ren, SCREEN_W, SCREEN_H);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    SDL_Texture *tex = SDL_CreateTexture(sdl_ren, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);

    /* Open first available GameController (R36 Ultra / PortMaster SDL_GAMECONTROLLERCONFIG) */
    SDL_GameController *pad = NULL;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) break;
        }
    }

    audio_init();

    static Game g;
    game_init(&g);
    renderer_init(&g);

    /* Previous button states for edge detection */
    bool prev_a = false, prev_b = false, prev_x = false, prev_y = false;
    bool prev_l1 = false, prev_r1 = false, prev_start = false, prev_select = false;
    bool prev_up = false, prev_down = false, prev_left = false, prev_right = false;

    Uint64 perf_freq = SDL_GetPerformanceFrequency();
    Uint64 last_ticks = SDL_GetPerformanceCounter();
    float fps_acc = 0.0f;
    int fps_frames = 0;

    while (!g.quit_requested) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last_ticks) / (float)perf_freq;
        last_ticks = now;
        if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;

        fps_acc += dt;
        fps_frames++;
        if (fps_acc >= 0.5f) {
            g.fps = (float)fps_frames / fps_acc;
            fps_acc = 0.0f;
            fps_frames = 0;
        }

        /* Reset per-frame edge inputs */
        g.btn_eat_just = g.btn_jump_just = false;
        g.btn_up_just = g.btn_down_just = g.btn_left_just = g.btn_right_just = false;
        g.btn_confirm_just = g.btn_cancel_just = false;
        g.btn_utensils_just = g.btn_upgrades_just = g.btn_flavors_just = false;
        g.btn_pause_just = g.btn_prev_tool_just = g.btn_next_tool_just = false;
        g.btn_undo_just = g.btn_stage_next_just = false;

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                g.quit_requested = true;
            } else if (ev.type == SDL_CONTROLLERDEVICEADDED && !pad) {
                if (SDL_IsGameController(ev.cdevice.which)) {
                    pad = SDL_GameControllerOpen(ev.cdevice.which);
                }
            } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && pad) {
                if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) == ev.cdevice.which) {
                    SDL_GameControllerClose(pad);
                    pad = NULL;
                }
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                switch (ev.key.keysym.sym) {
                    case SDLK_RETURN: case SDLK_e: g.btn_confirm_just = true; g.btn_eat_just = true; break;
                    case SDLK_SPACE:  g.btn_jump_just = true; break;
                    case SDLK_ESCAPE: g.btn_pause_just = true; break;
                    case SDLK_BACKSPACE: g.btn_cancel_just = true; break;
                    case SDLK_u:      g.btn_upgrades_just = true; break;
                    case SDLK_f:      g.btn_utensils_just = true; break;
                    case SDLK_b:      g.btn_flavors_just = true; break;
                    case SDLK_q:      g.btn_prev_tool_just = true; break;
                    case SDLK_TAB:    g.btn_next_tool_just = true; break;
                    case SDLK_z:      g.btn_undo_just = true; break;
                    case SDLK_UP:   case SDLK_w: g.btn_up_just = true; break;
                    case SDLK_DOWN: case SDLK_s: g.btn_down_just = true; break;
                    case SDLK_LEFT: case SDLK_a: g.btn_left_just = true; break;
                    case SDLK_RIGHT:case SDLK_d: g.btn_right_just = true; break;
                    default: break;
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                g.btn_eat_just = true;
                g.btn_confirm_just = true;
            }
        }

        /* Continuous keyboard state */
        const Uint8 *keys = SDL_GetKeyboardState(NULL);
        float kx = 0.0f, ky = 0.0f, lx = 0.0f, ly = 0.0f;
        if (keys[SDL_SCANCODE_W]) ky += 1.0f;
        if (keys[SDL_SCANCODE_S]) ky -= 1.0f;
        if (keys[SDL_SCANCODE_D]) kx += 1.0f;
        if (keys[SDL_SCANCODE_A]) kx -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT]) lx += 1.0f;
        if (keys[SDL_SCANCODE_LEFT])  lx -= 1.0f;
        if (keys[SDL_SCANCODE_DOWN])  ly += 1.0f;
        if (keys[SDL_SCANCODE_UP])    ly -= 1.0f;

        bool k_eat    = keys[SDL_SCANCODE_E] || (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON(SDL_BUTTON_LEFT));
        bool k_jump   = keys[SDL_SCANCODE_SPACE];
        bool k_sprint = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
        bool k_crouch = keys[SDL_SCANCODE_C] || keys[SDL_SCANCODE_LCTRL];

        /* GameController (R36 Ultra RK3326 Dual-Stick Layout) */
        bool p_a = false, p_b = false, p_x = false, p_y = false;
        bool p_l1 = false, p_r1 = false, p_l2 = false, p_r2 = false;
        bool p_start = false, p_select = false;
        bool p_up = false, p_down = false, p_left = false, p_right = false;

        if (pad) {
            float ax_lx = apply_deadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX), 0.18f);
            float ax_ly = apply_deadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY), 0.18f);
            float ax_rx = apply_deadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX), 0.18f);
            float ax_ry = apply_deadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY), 0.18f);

            p_up    = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP);
            p_down  = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
            p_left  = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
            p_right = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);

            kx += ax_lx + (p_right ? 1.0f : 0.0f) - (p_left ? 1.0f : 0.0f);
            ky += -ax_ly + (p_up ? 1.0f : 0.0f) - (p_down ? 1.0f : 0.0f);
            lx += ax_rx;
            ly += ax_ry;

            p_a      = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A);
            p_b      = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B);
            p_x      = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X);
            p_y      = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y);
            p_l1     = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
            p_r1     = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
            p_start  = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START);
            p_select = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK);
            p_l2     = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8000;
            p_r2     = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000;

            /* PortMaster standard hotkey: SELECT + START = instant safe save & exit */
            if (p_select && p_start) {
                game_save(&g, "save.dat");
                g.quit_requested = true;
            }

            /* Edge triggers */
            if (p_a && !prev_a)           { g.btn_confirm_just = true; g.btn_eat_just = true; }
            if (p_b && !prev_b)           { g.btn_cancel_just = true; g.btn_jump_just = true; }
            if (p_x && !prev_x)           g.btn_upgrades_just = true;
            if (p_y && !prev_y)           g.btn_flavors_just = true;
            if (p_l1 && !prev_l1)         g.btn_prev_tool_just = true;
            if (p_r1 && !prev_r1)         g.btn_next_tool_just = true;
            if (p_start && !prev_start)   g.btn_pause_just = true;
            if (p_select && !prev_select) g.btn_utensils_just = true;

            bool stick_up = (ax_ly < -0.6f) || p_up;
            bool stick_dn = (ax_ly >  0.6f) || p_down;
            if (stick_up && !prev_up)     g.btn_up_just = true;
            if (stick_dn && !prev_down)   g.btn_down_just = true;
            if (p_left && !prev_left)     g.btn_left_just = true;
            if (p_right && !prev_right)   g.btn_right_just = true;

            prev_up = stick_up; prev_down = stick_dn;
            prev_left = p_left; prev_right = p_right;
            prev_a = p_a; prev_b = p_b; prev_x = p_x; prev_y = p_y;
            prev_l1 = p_l1; prev_r1 = p_r1; prev_start = p_start; prev_select = p_select;
        }

        if (kx > 1.0f) kx = 1.0f; else if (kx < -1.0f) kx = -1.0f;
        if (ky > 1.0f) ky = 1.0f; else if (ky < -1.0f) ky = -1.0f;
        if (lx > 1.0f) lx = 1.0f; else if (lx < -1.0f) lx = -1.0f;
        if (ly > 1.0f) ly = 1.0f; else if (ly < -1.0f) ly = -1.0f;

        g.move_x = kx;
        g.move_y = ky;
        g.look_x = lx;
        g.look_y = ly;
        g.btn_eat    = k_eat || p_a || p_r2;
        g.btn_jump   = k_jump || p_b;
        g.btn_sprint = k_sprint || p_l2;
        g.btn_crouch = k_crouch;

        game_update(&g, dt);
        renderer_draw(&g);

        SDL_UpdateTexture(tex, NULL, g.ui_buf, SCREEN_W * (int)sizeof(uint32_t));
        SDL_SetRenderDrawColor(sdl_ren, 0, 0, 0, 255);
        SDL_RenderClear(sdl_ren);
        SDL_RenderCopy(sdl_ren, tex, NULL, NULL);
        SDL_RenderPresent(sdl_ren);
    }

    renderer_shutdown();
    audio_shutdown();
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(sdl_ren);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
