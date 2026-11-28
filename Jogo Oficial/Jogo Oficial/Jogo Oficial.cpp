#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdbool.h>
#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_image.h>

#define SCREEN_W 800
#define SCREEN_H 600
#define FPS 60.0
#define SAVE_FILE "savegame.dat"

enum GameState {
    STATE_MENU,
    STATE_INTRO_1,
    STATE_PLAYING,
    STATE_QUESTION,
    STATE_GAMEOVER,
    STATE_NEXT_PHASE,
    STATE_INTRO_2,
    STATE_PHASE_2,
    STATE_QUESTION_2,
    STATE_INTRO_3,
    STATE_PHASE_3,
    STATE_QUESTION_3
};

enum { UP, DOWN, LEFT, RIGHT };

typedef struct {
    float x, y;
    float dx, dy;
    float width, height;
    bool is_jumping;
    float speed;
    float jump_power;
    int hp;
    int facing;
    int attack_cooldown;
    int invuln_timer;
} Player;

typedef struct {
    float x, y;
    float width, height;
    float speed;
    int dir;
    int shoot_cooldown;
    int shot_pattern_idx;
    int stun_timer;
} Villain;

typedef struct {
    float x, y;
    float dx;
    float width, height;
    bool active;
} Projectile;

typedef struct {
    float x, y;
    float width, height;
    bool active;
} Relic;

typedef struct {
    const char* text;
    const char* options[3];
    int correct_option;
} Question;

typedef struct {
    int state;
    int hp;
    int score;
    bool valid;
} SaveData;

bool check_collision(float x1, float y1, float w1, float h1,
    float x2, float y2, float w2, float h2) {
    return (x1 < x2 + w2 && x1 + w1 > x2 &&
        y1 < y2 + h2 && y1 + h1 > y2);
}

void save_progress(const char* filename, int state, int hp, int score) {
    FILE* f = fopen(filename, "wb");
    if (!f) return;

    SaveData data = {
        .state = state,
        .hp = hp,
        .score = score,
        .valid = true
    };
    fwrite(&data, sizeof(SaveData), 1, f);
    fclose(f);
}

bool load_progress(const char* filename, SaveData* out_data) {
    FILE* f = fopen(filename, "rb");
    if (!f) return false;

    SaveData data;
    size_t read = fread(&data, sizeof(SaveData), 1, f);
    fclose(f);

    if (read == 1 && data.valid) {
        *out_data = data;
        return true;
    }
    return false;
}

bool has_save_file(const char* filename) {
    SaveData dummy;
    return load_progress(filename, &dummy);
}

void reset_stage(Player* player, Villain* enemy, Projectile* enemy_proj, Projectile* player_proj, Relic* relic, float floor_y) {
    player->x = 20.0f;
    player->y = floor_y - player->height;
    player->dx = 0.0f;
    player->dy = 0.0f;
    player->is_jumping = false;
    player->facing = 1;
    player->attack_cooldown = 0;
    player->invuln_timer = 0;

    enemy->x = SCREEN_W * 0.65f;
    enemy->y = floor_y - enemy->height;
    enemy->dir = -1;
    enemy->shoot_cooldown = 90;
    enemy->shot_pattern_idx = 0;
    enemy->stun_timer = 0;

    enemy_proj->active = false;
    enemy_proj->x = 0.0f;
    enemy_proj->y = 0.0f;
    enemy_proj->dx = 0.0f;

    player_proj->active = false;
    player_proj->x = 0.0f;
    player_proj->y = 0.0f;
    player_proj->dx = 0.0f;

    relic->x = SCREEN_W * 0.45f;
    relic->y = floor_y - 165.0f;
    relic->width = 28.0f;
    relic->height = 28.0f;
    relic->active = true;
}

void draw_keycap(ALLEGRO_FONT* font, float x, float y, float w, float h, const char* label) {
    al_draw_filled_rounded_rectangle(
        x, y + 3.0f, x + w, y + h + 3.0f,
        5.0f, 5.0f, al_map_rgb(20, 24, 32)
    );
    al_draw_filled_rounded_rectangle(
        x, y, x + w, y + h,
        5.0f, 5.0f, al_map_rgb(238, 242, 246)
    );
    al_draw_rounded_rectangle(
        x, y, x + w, y + h,
        5.0f, 5.0f, al_map_rgb(35, 42, 54), 2.0f
    );
    al_draw_text(
        font, al_map_rgb(20, 25, 35),
        x + (w * 0.5f), y + (h * 0.5f) - 4.0f,
        ALLEGRO_ALIGN_CENTER, label
    );
}

void draw_menu_controls(ALLEGRO_FONT* font, float center_x, float top_y) {
    // Barra de espaço aproximada do centro
    float space_x = center_x - 165.0f;
    float space_y = top_y + 18.0f;
    float space_w = 132.0f;
    float space_h = 28.0f;

    draw_keycap(font, space_x, space_y, space_w, space_h, "SPACE");
    al_draw_text(
        font, al_map_rgb(255, 230, 100),
        space_x + (space_w * 0.5f), space_y + space_h + 12.0f,
        ALLEGRO_ALIGN_CENTER, "Atacar"
    );

    // Conjunto de setas (CIMA, ESQUERDA, DIREITA) mais próximo da barra SPACE
    float key_size = 26.0f;
    float gap = 5.0f;
    float cluster_center_x = center_x + 85.0f;

    float up_x = cluster_center_x - (key_size * 0.5f);
    float up_y = top_y;

    float row_y = up_y + key_size + gap;
    float left_x = cluster_center_x - key_size - (gap * 0.5f);
    float right_x = cluster_center_x + (gap * 0.5f);

    draw_keycap(font, up_x, up_y, key_size, key_size, "^");
    draw_keycap(font, left_x, row_y, key_size, key_size, "<");
    draw_keycap(font, right_x, row_y, key_size, key_size, ">");

    al_draw_text(
        font, al_map_rgb(255, 230, 100),
        cluster_center_x, row_y + key_size + 12.0f,
        ALLEGRO_ALIGN_CENTER, "Andar e pular"
    );
}

void draw_enemy_power(const Projectile* proj) {
    if (!proj->active) return;

    float cx = proj->x + proj->width * 0.5f;
    float cy = proj->y + proj->height * 0.5f;
    float r = proj->width * 0.55f;
    float tail_dir = (proj->dx >= 0.0f) ? -1.0f : 1.0f;

    al_draw_filled_triangle(
        cx + tail_dir * (r * 2.1f), cy,
        cx, cy - (r * 0.85f),
        cx, cy + (r * 0.85f),
        al_map_rgba(0, 140, 255, 165)
    );

    al_draw_filled_circle(cx, cy, r * 1.25f, al_map_rgba(20, 120, 255, 120));
    al_draw_filled_circle(cx, cy, r * 0.85f, al_map_rgb(0, 195, 255));
    al_draw_filled_circle(cx, cy, r * 0.42f, al_map_rgb(210, 250, 255));
}

void draw_player_attack(const Projectile* proj) {
    if (!proj->active) return;

    float x = proj->x;
    float y = proj->y;
    float w = proj->width;
    float h = proj->height;
    float dir = (proj->dx >= 0.0f) ? 1.0f : -1.0f;
    float front_x = (dir > 0.0f) ? (x + w + 4.0f) : (x - 4.0f);
    float back_x = front_x - (dir * (w + 6.0f));
    float cy = y + h * 0.5f;

    al_draw_filled_triangle(
        front_x, cy,
        back_x, cy - 9.0f,
        back_x, cy + 9.0f,
        al_map_rgba(0, 220, 255, 145)
    );

    al_draw_filled_rounded_rectangle(
        x, y - 2.0f, x + w, y + h + 2.0f,
        4.0f, 4.0f, al_map_rgb(130, 245, 255)
    );
    al_draw_line(back_x, cy, front_x, cy, al_map_rgb(255, 255, 255), 2.0f);
}

void draw_relic(const Relic* relic, int current_state) {
    if (!relic->active) return;

    float x = relic->x;
    float y = relic->y;
    float w = relic->width;
    float h = relic->height;
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;

    if (current_state == STATE_PHASE_2) {
        al_draw_filled_circle(cx, cy, w * 0.52f, al_map_rgba(255, 210, 50, 110));
        al_draw_filled_rectangle(x + 4.0f, y + 4.0f, x + w - 4.0f, y + h - 4.0f, al_map_rgb(245, 195, 35));
        al_draw_rectangle(x + 4.0f, y + 4.0f, x + w - 4.0f, y + h - 4.0f, al_map_rgb(150, 95, 10), 2.0f);
        al_draw_filled_circle(cx, cy, w * 0.22f, al_map_rgb(0, 180, 220));
        al_draw_filled_triangle(cx, y + 1.0f, cx - 5.0f, y + 6.0f, cx + 5.0f, y + 6.0f, al_map_rgb(255, 235, 100));
    }
    else if (current_state == STATE_PHASE_3) {
        al_draw_filled_circle(cx, cy, w * 0.52f, al_map_rgba(255, 200, 60, 110));
        al_draw_filled_triangle(
            x + 5.0f, y + h - 4.0f,
            x + w - 5.0f, y + h - 4.0f,
            cx, cy + 1.0f,
            al_map_rgb(235, 175, 30)
        );
        al_draw_filled_rectangle(x + 6.0f, y + 7.0f, x + w - 6.0f, cy + 2.0f, al_map_rgb(250, 205, 50));
        al_draw_filled_triangle(
            cx, y + 1.0f,
            cx - 4.0f, y + 8.0f,
            cx + 4.0f, y + 8.0f,
            al_map_rgb(80, 210, 255)
        );
    }
    else {
        al_draw_filled_circle(cx, cy, w * 0.52f, al_map_rgba(40, 230, 150, 115));
        al_draw_filled_rectangle(x + 3.0f, y + 3.0f, x + w - 3.0f, y + h - 3.0f, al_map_rgb(20, 175, 115));
        al_draw_rectangle(x + 3.0f, y + 3.0f, x + w - 3.0f, y + h - 3.0f, al_map_rgb(255, 215, 60), 2.0f);
        al_draw_filled_circle(cx, cy, w * 0.20f, al_map_rgb(255, 225, 90));
    }
}

int main(void) {
    if (!al_init() || !al_install_keyboard() || !al_init_font_addon() || !al_init_image_addon()) {
        fprintf(stderr, "Falha ao inicializar subsistemas do Allegro.\n");
        return -1;
    }

    al_init_primitives_addon();

    ALLEGRO_DISPLAY* display = al_create_display(SCREEN_W, SCREEN_H);
    ALLEGRO_TIMER* timer = al_create_timer(1.0 / FPS);
    ALLEGRO_EVENT_QUEUE* event_queue = al_create_event_queue();
    ALLEGRO_FONT* font = al_create_builtin_font();

    if (!display || !timer || !event_queue || !font) {
        fprintf(stderr, "Falha ao alocar recursos visuais/eventos.\n");
        return -1;
    }

    ALLEGRO_BITMAP* img_cenario1 = al_load_bitmap("cenario.png");
    ALLEGRO_BITMAP* img_cenario2 = al_load_bitmap("edito pixilart.png");
    ALLEGRO_BITMAP* img_cenario3 = al_load_bitmap("grecia_antiga.png");
    ALLEGRO_BITMAP* img_jogador = al_load_bitmap("jogador.png");
    ALLEGRO_BITMAP* img_vilao = al_load_bitmap("vilao.png");

    if (!img_cenario1 || !img_cenario2 || !img_cenario3 || !img_jogador || !img_vilao) {
        fprintf(stderr, "ATENCAO: Alguma imagem nao foi encontrada!\n");
    }

    const float floor_y = 460.0f;
    const float gravity = 0.8f;
    const float goal_x = SCREEN_W - 90.0f;

    Player player = {
        .x = 20.0f,
        .y = floor_y - 120.0f,
        .dx = 0, .dy = 0,
        .width = 80, .height = 120,
        .is_jumping = false,
        .speed = 5.0f, .jump_power = -22.0f,
        .hp = 3,
        .facing = 1,
        .attack_cooldown = 0,
        .invuln_timer = 0
    };

    Villain enemy = {
        .x = SCREEN_W * 0.65f,
        .y = floor_y - 95.0f,
        .width = 100, .height = 95,
        .speed = 4.0f, .dir = -1,
        .shoot_cooldown = 90,
        .shot_pattern_idx = 0,
        .stun_timer = 0
    };

    Projectile enemy_proj = {
        .x = 0.0f,
        .y = 0.0f,
        .dx = 0.0f,
        .width = 20.0f,
        .height = 20.0f,
        .active = false
    };

    Projectile player_proj = {
        .x = 0.0f,
        .y = 0.0f,
        .dx = 0.0f,
        .width = 24.0f,
        .height = 12.0f,
        .active = false
    };

    Relic relic = {
        .x = SCREEN_W * 0.45f,
        .y = floor_y - 165.0f,
        .width = 28.0f,
        .height = 28.0f,
        .active = true
    };

    Question trivia_phase1[2] = {
        { "Em qual região geográfica a civilização maia se desenvolveu?",{ "1. Península de Iucatã", "2. Norte da América do Norte", "3. Região Andina" }, 0 },
        { "Qual era o principal produto agrícola cultivado pelos maias, considerado sagrado?",{ "1. Batata", "2. Trigo", "3. Milho" }, 2 }
    };

    Question trivia_phase2[2] = {
        { "Qual rio permitiu o florescimento da civilização egípcia no deserto?",{ "1. Rio Amazonas", "2. Rio Nilo", "3. Rio Tigre" }, 1 },
        { "Qual era a principal finalidade das monumentais pirâmides no Egito Antigo?",{ "1. Torres de vigia", "2. Estoque para guardar grãos", "3. Tumbas para os faraós" }, 2 }
    };

    Question trivia_phase3[2] = {
        { "Qual cidade-estado grega é considerada o berço da democracia?",{ "1. Esparta", "2. Atenas", "3. Troia" }, 1 },
        { "Qual famosa competição esportiva teve origem na Grécia Antiga?",{ "1. Jogos Olímpicos", "2. Torneios de gladiadores", "3. Corridas de bigas romanas" }, 0 }
    };

    int current_state = STATE_MENU;
    int current_question = 0;
    int correct_answers = 0;
    int total_score = 0;
    bool save_exists = has_save_file(SAVE_FILE);

    bool keys[4] = { false };

    al_register_event_source(event_queue, al_get_display_event_source(display));
    al_register_event_source(event_queue, al_get_timer_event_source(timer));
    al_register_event_source(event_queue, al_get_keyboard_event_source());

    al_start_timer(timer);
    bool running = true;
    bool redraw = true;

    while (running) {
        ALLEGRO_EVENT ev;
        al_wait_for_event(event_queue, &ev);

        if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
            running = false;
        }
        else if (ev.type == ALLEGRO_EVENT_KEY_DOWN) {
            if (ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE) running = false;

            if (current_state == STATE_MENU) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER || ev.keyboard.keycode == ALLEGRO_KEY_1) {
                    player.hp = 3;
                    total_score = 0;
                    current_question = 0;
                    correct_answers = 0;
                    reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                    current_state = STATE_INTRO_1;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
                else if (ev.keyboard.keycode == ALLEGRO_KEY_C) {
                    SaveData loaded;
                    if (load_progress(SAVE_FILE, &loaded)) {
                        current_state = loaded.state;
                        player.hp = loaded.hp > 0 ? loaded.hp : 3;
                        total_score = loaded.score;
                        current_question = 0;
                        correct_answers = 0;
                        reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                        keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                    }
                }
            }
            else if (current_state == STATE_INTRO_1) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                    current_state = STATE_PLAYING;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
            }
            else if (current_state == STATE_INTRO_2) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                    current_state = STATE_PHASE_2;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
            }
            else if (current_state == STATE_INTRO_3) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                    current_state = STATE_PHASE_3;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
            }
            else if (current_state == STATE_GAMEOVER || current_state == STATE_NEXT_PHASE) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_R) {
                    player.hp = 3;
                    total_score = 0;
                    current_question = 0;
                    correct_answers = 0;
                    reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                    current_state = STATE_INTRO_1;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
                else if (ev.keyboard.keycode == ALLEGRO_KEY_M) {
                    save_exists = has_save_file(SAVE_FILE);
                    current_state = STATE_MENU;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
            }
            else if (current_state == STATE_PLAYING || current_state == STATE_PHASE_2 || current_state == STATE_PHASE_3) {
                switch (ev.keyboard.keycode) {
                case ALLEGRO_KEY_UP: keys[UP] = true; break;
                case ALLEGRO_KEY_DOWN: keys[DOWN] = true; break;
                case ALLEGRO_KEY_LEFT:
                    keys[LEFT] = true;
                    player.facing = -1;
                    break;
                case ALLEGRO_KEY_RIGHT:
                    keys[RIGHT] = true;
                    player.facing = 1;
                    break;
                case ALLEGRO_KEY_SPACE:
                    if (!player_proj.active && player.attack_cooldown <= 0) {
                        player_proj.active = true;
                        player_proj.y = player.y + (player.height * 0.45f);
                        if (player.facing >= 0) {
                            player_proj.x = player.x + player.width + 4.0f;
                            player_proj.dx = 11.0f;
                        }
                        else {
                            player_proj.x = player.x - player_proj.width - 4.0f;
                            player_proj.dx = -11.0f;
                        }
                        player.attack_cooldown = 20;
                    }
                    break;
                }
            }
            else if (current_state == STATE_QUESTION) {
                if (ev.keyboard.keycode >= ALLEGRO_KEY_1 && ev.keyboard.keycode <= ALLEGRO_KEY_3) {
                    int answer = ev.keyboard.keycode - ALLEGRO_KEY_1;
                    if (answer == trivia_phase1[current_question].correct_option) {
                        correct_answers++;
                        total_score += 100;
                        current_question++;
                        if (correct_answers == 2) {
                            current_state = STATE_INTRO_2;
                            correct_answers = 0;
                            current_question = 0;
                            keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                            reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                            save_progress(SAVE_FILE, STATE_PHASE_2, player.hp, total_score);
                            save_exists = true;
                        }
                    }
                    else {
                        player.hp--;
                        player.invuln_timer = 60;
                        player.x = 20.0f;
                        player.y = floor_y - player.height;
                        player.dy = 0.0f;
                        player.is_jumping = false;
                        correct_answers = 0;
                        current_question = 0;
                        keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                        current_state = player.hp > 0 ? STATE_PLAYING : STATE_GAMEOVER;
                    }
                }
            }
            else if (current_state == STATE_QUESTION_2) {
                if (ev.keyboard.keycode >= ALLEGRO_KEY_1 && ev.keyboard.keycode <= ALLEGRO_KEY_3) {
                    int answer = ev.keyboard.keycode - ALLEGRO_KEY_1;
                    if (answer == trivia_phase2[current_question].correct_option) {
                        correct_answers++;
                        total_score += 150;
                        current_question++;
                        if (correct_answers == 2) {
                            current_state = STATE_INTRO_3;
                            correct_answers = 0;
                            current_question = 0;
                            keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                            reset_stage(&player, &enemy, &enemy_proj, &player_proj, &relic, floor_y);
                            save_progress(SAVE_FILE, STATE_PHASE_3, player.hp, total_score);
                            save_exists = true;
                        }
                    }
                    else {
                        player.hp--;
                        player.invuln_timer = 60;
                        player.x = 20.0f;
                        player.y = floor_y - player.height;
                        player.dy = 0.0f;
                        player.is_jumping = false;
                        correct_answers = 0;
                        current_question = 0;
                        keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                        current_state = player.hp > 0 ? STATE_PHASE_2 : STATE_GAMEOVER;
                    }
                }
            }
            else if (current_state == STATE_QUESTION_3) {
                if (ev.keyboard.keycode >= ALLEGRO_KEY_1 && ev.keyboard.keycode <= ALLEGRO_KEY_3) {
                    int answer = ev.keyboard.keycode - ALLEGRO_KEY_1;
                    if (answer == trivia_phase3[current_question].correct_option) {
                        correct_answers++;
                        total_score += 200;
                        current_question++;
                        if (correct_answers == 2) {
                            current_state = STATE_NEXT_PHASE;
                            keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                            save_progress(SAVE_FILE, STATE_NEXT_PHASE, player.hp, total_score);
                            save_exists = true;
                        }
                    }
                    else {
                        player.hp--;
                        player.invuln_timer = 60;
                        player.x = 20.0f;
                        player.y = floor_y - player.height;
                        player.dy = 0.0f;
                        player.is_jumping = false;
                        correct_answers = 0;
                        current_question = 0;
                        keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                        current_state = player.hp > 0 ? STATE_PHASE_3 : STATE_GAMEOVER;
                    }
                }
            }
        }
        else if (ev.type == ALLEGRO_EVENT_KEY_UP) {
            if (current_state == STATE_PLAYING || current_state == STATE_PHASE_2 || current_state == STATE_PHASE_3) {
                switch (ev.keyboard.keycode) {
                case ALLEGRO_KEY_UP: keys[UP] = false; break;
                case ALLEGRO_KEY_DOWN: keys[DOWN] = false; break;
                case ALLEGRO_KEY_LEFT: keys[LEFT] = false; break;
                case ALLEGRO_KEY_RIGHT: keys[RIGHT] = false; break;
                }
            }
        }
        else if (ev.type == ALLEGRO_EVENT_TIMER) {
            if (current_state == STATE_PLAYING || current_state == STATE_PHASE_2 || current_state == STATE_PHASE_3) {
                float phase_speed_mult = 1.0f;
                int cooldown_start = 110;
                float proj_speed = 6.5f;

                if (current_state == STATE_PHASE_2) {
                    phase_speed_mult = 1.2f;
                    cooldown_start = 85;
                    proj_speed = 7.5f;
                }
                else if (current_state == STATE_PHASE_3) {
                    phase_speed_mult = 1.4f;
                    cooldown_start = 65;
                    proj_speed = 8.5f;
                }

                if (player.attack_cooldown > 0) {
                    player.attack_cooldown--;
                }
                if (player.invuln_timer > 0) {
                    player.invuln_timer--;
                }
                if (enemy.stun_timer > 0) {
                    enemy.stun_timer--;
                }

                // Movimento do Jogador
                if (keys[LEFT]) player.x -= player.speed;
                if (keys[RIGHT]) player.x += player.speed;

                if (keys[UP] && !player.is_jumping) {
                    player.dy = player.jump_power;
                    player.is_jumping = true;
                }

                player.dy += gravity;
                player.y += player.dy;

                if (player.y + player.height >= floor_y) {
                    player.y = floor_y - player.height;
                    player.dy = 0;
                    player.is_jumping = false;
                }
                if (player.x < 0) player.x = 0;
                if (player.x + player.width > SCREEN_W) player.x = SCREEN_W - player.width;

                // Coleta da Relíquia
                if (relic.active && check_collision(player.x, player.y, player.width, player.height,
                    relic.x, relic.y, relic.width, relic.height)) {
                    relic.active = false;
                    total_score += 150;
                    if (player.hp < 3) player.hp++;
                }

                // Patrulha do Inimigo
                if (enemy.stun_timer <= 0) {
                    enemy.x += enemy.speed * phase_speed_mult * enemy.dir;
                    if (enemy.x <= 100 || enemy.x + enemy.width >= goal_x - 20) {
                        enemy.dir *= -1;
                    }
                }

                // Disparo do Inimigo com variação por fase
                if (enemy.stun_timer <= 0) {
                    if (enemy.shoot_cooldown > 0) {
                        enemy.shoot_cooldown--;
                    }
                    else if (!enemy_proj.active) {
                        enemy_proj.active = true;

                        if (current_state == STATE_PHASE_2) {
                            enemy_proj.y = (enemy.shot_pattern_idx % 2 == 0)
                                ? enemy.y + enemy.height - 28.0f
                                : enemy.y + 18.0f;
                        }
                        else {
                            enemy_proj.y = enemy.y + (enemy.height * 0.45f);
                        }

                        if (enemy.dir >= 0) {
                            enemy_proj.x = enemy.x + enemy.width + 4.0f;
                            enemy_proj.dx = proj_speed;
                        }
                        else {
                            enemy_proj.x = enemy.x - enemy_proj.width - 4.0f;
                            enemy_proj.dx = -proj_speed;
                        }

                        enemy.shot_pattern_idx++;
                        enemy.shoot_cooldown = cooldown_start;
                    }
                }

                // Projétil do Jogador
                if (player_proj.active) {
                    player_proj.x += player_proj.dx;
                    if (player_proj.x + player_proj.width < 0 || player_proj.x > SCREEN_W) {
                        player_proj.active = false;
                    }
                    else if (enemy_proj.active && check_collision(
                        player_proj.x, player_proj.y, player_proj.width, player_proj.height,
                        enemy_proj.x, enemy_proj.y, enemy_proj.width, enemy_proj.height)) {
                        enemy_proj.active = false;
                        player_proj.active = false;
                        total_score += 25;
                    }
                    else if (check_collision(
                        player_proj.x, player_proj.y, player_proj.width, player_proj.height,
                        enemy.x, enemy.y, enemy.width, enemy.height)) {
                        player_proj.active = false;
                        total_score += 50;
                        enemy.stun_timer = 35;

                        float knockback = (player_proj.dx >= 0.0f) ? 35.0f : -35.0f;
                        enemy.x += knockback;
                        if (enemy.x < 100.0f) {
                            enemy.x = 100.0f;
                            enemy.dir = 1;
                        }
                        else if (enemy.x + enemy.width > goal_x - 20.0f) {
                            enemy.x = goal_x - 20.0f - enemy.width;
                            enemy.dir = -1;
                        }
                    }
                }

                // Projétil do Inimigo
                if (enemy_proj.active) {
                    enemy_proj.x += enemy_proj.dx;
                    if (enemy_proj.x + enemy_proj.width < 0 || enemy_proj.x > SCREEN_W) {
                        enemy_proj.active = false;
                    }
                    else if (check_collision(player.x, player.y, player.width, player.height,
                        enemy_proj.x, enemy_proj.y, enemy_proj.width, enemy_proj.height)) {
                        enemy_proj.active = false;
                        if (player.invuln_timer <= 0) {
                            player.hp--;
                            player.invuln_timer = 60;
                            player.x = 20.0f;
                            player.y = floor_y - player.height;
                            player.dy = 0.0f;
                            player.is_jumping = false;
                            if (player.hp <= 0) current_state = STATE_GAMEOVER;
                        }
                    }
                }

                // Colisão Jogador e Inimigo
                if (check_collision(player.x, player.y, player.width, player.height,
                    enemy.x, enemy.y, enemy.width, enemy.height)) {
                    if (player.invuln_timer <= 0) {
                        player.hp--;
                        player.invuln_timer = 60;
                        player.x = 20.0f;
                        player.y = floor_y - player.height;
                        player.dy = 0.0f;
                        player.is_jumping = false;
                        enemy_proj.active = false;
                        if (player.hp <= 0) current_state = STATE_GAMEOVER;
                    }
                }

                // Objetivo Invisível no fim da fase
                if (player.x >= goal_x) {
                    enemy_proj.active = false;
                    player_proj.active = false;
                    if (current_state == STATE_PLAYING) {
                        current_state = STATE_QUESTION;
                    }
                    else if (current_state == STATE_PHASE_2) {
                        current_state = STATE_QUESTION_2;
                    }
                    else if (current_state == STATE_PHASE_3) {
                        current_state = STATE_QUESTION_3;
                    }
                    keys[LEFT] = keys[RIGHT] = keys[UP] = false;
                }
            }
            redraw = true;
        }

        if (redraw && al_is_event_queue_empty(event_queue)) {
            redraw = false;

            if (current_state == STATE_INTRO_2 || current_state == STATE_PHASE_2 || current_state == STATE_QUESTION_2) {
                if (img_cenario2) {
                    al_draw_scaled_bitmap(img_cenario2,
                        0, 0, al_get_bitmap_width(img_cenario2), al_get_bitmap_height(img_cenario2),
                        0, 0, SCREEN_W, SCREEN_H, 0);
                }
                else {
                    al_clear_to_color(al_map_rgb(20, 40, 20));
                }
            }
            else if (current_state == STATE_INTRO_3 || current_state == STATE_PHASE_3 || current_state == STATE_QUESTION_3) {
                if (img_cenario3) {
                    al_draw_scaled_bitmap(img_cenario3,
                        0, 0, al_get_bitmap_width(img_cenario3), al_get_bitmap_height(img_cenario3),
                        0, 0, SCREEN_W, SCREEN_H, 0);
                }
                else {
                    al_clear_to_color(al_map_rgb(40, 20, 40));
                }
            }
            else {
                if (img_cenario1) {
                    al_draw_scaled_bitmap(img_cenario1,
                        0, 0, al_get_bitmap_width(img_cenario1), al_get_bitmap_height(img_cenario1),
                        0, 0, SCREEN_W, SCREEN_H, 0);
                }
                else {
                    al_clear_to_color(al_map_rgb(30, 30, 30));
                    al_draw_filled_rectangle(0, floor_y, SCREEN_W, SCREEN_H, al_map_rgb(120, 120, 120));
                }
            }

            if (current_state == STATE_MENU) {
                al_draw_filled_rectangle(0, 0, SCREEN_W, SCREEN_H, al_map_rgba(0, 0, 0, 145));

                al_draw_filled_rounded_rectangle(
                    155, 130, SCREEN_W - 155, 440,
                    10.0f, 10.0f, al_map_rgba(10, 14, 22, 220)
                );
                al_draw_rounded_rectangle(
                    155, 130, SCREEN_W - 155, 440,
                    10.0f, 10.0f, al_map_rgb(255, 215, 0), 2.0f
                );

                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 160, ALLEGRO_ALIGN_CENTER, "A GUERRA DA INFINITUDE");

                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 204, ALLEGRO_ALIGN_CENTER, "[ENTER] ou [1] Novo Jogo");
                if (save_exists) {
                    al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 232, ALLEGRO_ALIGN_CENTER, "[C] Continuar Jogo Salvo");
                }
                else {
                    al_draw_text(font, al_map_rgb(135, 140, 150), SCREEN_W / 2, 232, ALLEGRO_ALIGN_CENTER, "[C] Nenhum jogo salvo");
                }
                al_draw_text(font, al_map_rgb(220, 220, 220), SCREEN_W / 2, 260, ALLEGRO_ALIGN_CENTER, "[ESC] Sair");

                al_draw_line(205, 290, SCREEN_W - 205, 290, al_map_rgba(255, 255, 255, 70), 1.0f);

                draw_menu_controls(font, SCREEN_W * 0.5f, 308.0f);
            }
            else if (current_state == STATE_INTRO_1) {
                al_draw_filled_rectangle(40, 130, SCREEN_W - 40, 420, al_map_rgba(0, 0, 0, 210));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 165, ALLEGRO_ALIGN_CENTER, "FASE 1 - CIVILIZACAO MAIA");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "Nas matas da Mesoamerica, cidades e templos guardam");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 245, ALLEGRO_ALIGN_CENTER, "saberes antigos sobre o ceu e o cultivo sagrado do milho.");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 270, ALLEGRO_ALIGN_CENTER, "Use [SPACE] para atingir tiros e o inimigo; pegue a reliquia.");
                al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 355, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] para comecar a fase");
            }
            else if (current_state == STATE_INTRO_2) {
                al_draw_filled_rectangle(40, 130, SCREEN_W - 40, 420, al_map_rgba(0, 0, 0, 210));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 165, ALLEGRO_ALIGN_CENTER, "FASE 2 - EGITO ANTIGO");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "As margens do rio Nilo, monumentos colossais e");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 245, ALLEGRO_ALIGN_CENTER, "piramides preservam a memoria dos faraos no deserto.");
                al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 355, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] para comecar a fase");
            }
            else if (current_state == STATE_INTRO_3) {
                al_draw_filled_rectangle(40, 130, SCREEN_W - 40, 420, al_map_rgba(0, 0, 0, 210));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 165, ALLEGRO_ALIGN_CENTER, "FASE 3 - GRECIA ANTIGA");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "Entre cidades-estado, filosofia e competicoes");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 245, ALLEGRO_ALIGN_CENTER, "historicas, voce chega ao capitulo final da jornada.");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 270, ALLEGRO_ALIGN_CENTER, "Enfrente o ritmo mais rapido e conclua o quiz final.");
                al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 355, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] para comecar a fase");
            }
            else if (current_state == STATE_PLAYING || current_state == STATE_PHASE_2 || current_state == STATE_PHASE_3) {
                draw_relic(&relic, current_state);

                if (img_vilao) {
                    if (enemy.stun_timer <= 0 || (enemy.stun_timer / 3) % 2 == 0) {
                        al_draw_scaled_bitmap(img_vilao,
                            0, 0, al_get_bitmap_width(img_vilao), al_get_bitmap_height(img_vilao),
                            enemy.x, enemy.y, enemy.width, enemy.height, 0);
                    }
                }
                else {
                    al_draw_filled_rectangle(enemy.x, enemy.y, enemy.x + enemy.width, enemy.y + enemy.height, al_map_rgb(200, 0, 0));
                }

                draw_enemy_power(&enemy_proj);
                draw_player_attack(&player_proj);

                if (player.invuln_timer <= 0 || (player.invuln_timer / 4) % 2 == 0) {
                    if (img_jogador) {
                        al_draw_scaled_bitmap(img_jogador,
                            0, 0, al_get_bitmap_width(img_jogador), al_get_bitmap_height(img_jogador),
                            player.x, player.y, player.width, player.height, 0);
                    }
                    else {
                        al_draw_filled_rectangle(player.x, player.y, player.x + player.width, player.y + player.height, al_map_rgb(0, 200, 0));
                    }
                }

                char hud[80];
                snprintf(hud, sizeof(hud), "Vidas: %d  |  Pontos: %d", player.hp, total_score);
                al_draw_filled_rounded_rectangle(8, 6, 238, 26, 5.0f, 5.0f, al_map_rgba(0, 0, 0, 175));
                al_draw_text(font, al_map_rgb(255, 255, 255), 16, 12, 0, hud);
            }
            else if (current_state == STATE_QUESTION) {
                al_draw_filled_rectangle(0, 150, SCREEN_W, 350, al_map_rgba(0, 0, 0, 200));
                al_draw_text(font, al_map_rgb(255, 255, 0), SCREEN_W / 2, 200, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].text);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 250, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].options[0]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].options[1]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].options[2]);
            }
            else if (current_state == STATE_QUESTION_2) {
                al_draw_filled_rectangle(0, 150, SCREEN_W, 350, al_map_rgba(0, 0, 0, 200));
                al_draw_text(font, al_map_rgb(255, 255, 0), SCREEN_W / 2, 200, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].text);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 250, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].options[0]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].options[1]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].options[2]);
            }
            else if (current_state == STATE_QUESTION_3) {
                al_draw_filled_rectangle(0, 150, SCREEN_W, 350, al_map_rgba(0, 0, 0, 200));
                al_draw_text(font, al_map_rgb(255, 255, 0), SCREEN_W / 2, 200, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].text);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 250, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].options[0]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].options[1]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].options[2]);
            }
            else if (current_state == STATE_NEXT_PHASE) {
                char score_msg[64];
                snprintf(score_msg, sizeof(score_msg), "Pontuacao final: %d", total_score);

                al_draw_filled_rectangle(60, 180, SCREEN_W - 60, 390, al_map_rgba(0, 0, 0, 215));
                al_draw_rectangle(60, 180, SCREEN_W - 60, 390, al_map_rgb(255, 215, 0), 2.0f);

                al_draw_text(font, al_map_rgb(0, 255, 140), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "PARABENS! VOCE VENCEU A JORNADA!");
                al_draw_text(font, al_map_rgb(255, 230, 80), SCREEN_W / 2, 265, ALLEGRO_ALIGN_CENTER, score_msg);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 325, ALLEGRO_ALIGN_CENTER, "[R] Jogar de novo   |   [M] Menu   |   [ESC] Sair");
            }
            else if (current_state == STATE_GAMEOVER) {
                al_draw_filled_rectangle(60, 180, SCREEN_W - 60, 390, al_map_rgba(0, 0, 0, 215));
                al_draw_rectangle(60, 180, SCREEN_W - 60, 390, al_map_rgb(255, 70, 70), 2.0f);

                al_draw_text(font, al_map_rgb(255, 80, 80), SCREEN_W / 2, 225, ALLEGRO_ALIGN_CENTER, "GAME OVER!");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, "[R] Reiniciar   |   [M] Menu   |   [ESC] Sair");
            }

            al_flip_display();
        }
    }

    if (img_cenario1) al_destroy_bitmap(img_cenario1);
    if (img_cenario2) al_destroy_bitmap(img_cenario2);
    if (img_cenario3) al_destroy_bitmap(img_cenario3);
    if (img_jogador) al_destroy_bitmap(img_jogador);
    if (img_vilao) al_destroy_bitmap(img_vilao);

    al_destroy_font(font);
    al_destroy_event_queue(event_queue);
    al_destroy_timer(timer);
    al_destroy_display(display);

    return 0;
}