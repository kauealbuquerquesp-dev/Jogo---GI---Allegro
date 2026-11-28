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
} Player;

typedef struct {
    float x, y;
    float width, height;
    float speed;
    int dir;
    int shoot_cooldown;
} Villain;

typedef struct {
    float x, y;
    float dx;
    float width, height;
    bool active;
} Projectile;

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

void reset_stage(Player* player, Villain* enemy, Projectile* proj, float floor_y) {
    player->x = 20.0f;
    player->y = floor_y - player->height;
    player->dx = 0.0f;
    player->dy = 0.0f;
    player->is_jumping = false;

    enemy->x = SCREEN_W / 2.0f;
    enemy->y = floor_y - enemy->height;
    enemy->dir = -1;
    enemy->shoot_cooldown = 90;

    proj->active = false;
    proj->x = 0.0f;
    proj->y = 0.0f;
    proj->dx = 0.0f;
}

int main(void) {
    // Inicialização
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

    // Imagens
    ALLEGRO_BITMAP* img_cenario1 = al_load_bitmap("cenario.png");
    ALLEGRO_BITMAP* img_cenario2 = al_load_bitmap("edito pixilart.png");
    ALLEGRO_BITMAP* img_cenario3 = al_load_bitmap("grecia_antiga.png");
    ALLEGRO_BITMAP* img_jogador = al_load_bitmap("jogador.png");
    ALLEGRO_BITMAP* img_vilao = al_load_bitmap("vilao.png");

    if (!img_cenario1 || !img_cenario2 || !img_cenario3 || !img_jogador || !img_vilao) {
        fprintf(stderr, "ATENCAO: Alguma imagem nao foi encontrada!\n");
    }

    // Variáveis de ambiente
    const float floor_y = 460.0f; // altura do chão
    const float gravity = 0.8f;
    const float goal_x = SCREEN_W - 90.0f;

    // Inicialização do Jogador
    Player player = {
        .x = 20.0f,
        .y = floor_y - 120.0f,
        .dx = 0, .dy = 0,
        .width = 80, .height = 120,
        .is_jumping = false,
        .speed = 5.0f, .jump_power = -22.0f,
        .hp = 3
    };

    // Inicialização do Inimigo
    Villain enemy = {
        .x = SCREEN_W / 2.0f,
        .y = floor_y - 95.0f,
        .width = 100, .height = 95,
        .speed = 4.0f, .dir = -1,
        .shoot_cooldown = 90
    };

    // Inicialização do Projétil do Inimigo
    Projectile enemy_proj = {
        .x = 0.0f,
        .y = 0.0f,
        .dx = 0.0f,
        .width = 18.0f,
        .height = 18.0f,
        .active = false
    };

    // Perguntas da Civilização Maia
    Question trivia_phase1[2] = {
        { "Em qual região geográfica a civilização maia se desenvolveu?",{ "1. Península de Iucatã", "2. Norte da América do Norte", "3. Região Andina" }, 0 },
        { "Qual era o principal produto agrícola cultivado pelos maias, considerado sagrado?",{ "1. Batata", "2. Trigo", "3. Milho" }, 2 }
    };

    // Perguntas da Egito Antigo
    Question trivia_phase2[2] = {
        { "Qual rio permitiu o florescimento da civilização egípcia no deserto?",{ "1. Rio Amazonas", "2. Rio Nilo", "3. Rio Tigre" }, 1 },
        { "Qual era a principal finalidade das monumentais pirâmides no Egito Antigo?",{ "1. Torres de vigia", "2. Estoque para guardar grãos", "3. Tumbas para os faraós" }, 2 }
    };

    // Perguntas da Grécia Antiga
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

    // Loop Principal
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
                    reset_stage(&player, &enemy, &enemy_proj, floor_y);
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
                        reset_stage(&player, &enemy, &enemy_proj, floor_y);
                        keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                    }
                }
            }
            else if (current_state == STATE_INTRO_1) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    reset_stage(&player, &enemy, &enemy_proj, floor_y);
                    current_state = STATE_PLAYING;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
            }
            else if (current_state == STATE_INTRO_2) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    reset_stage(&player, &enemy, &enemy_proj, floor_y);
                    current_state = STATE_PHASE_2;
                    keys[UP] = keys[DOWN] = keys[LEFT] = keys[RIGHT] = false;
                }
            }
            else if (current_state == STATE_INTRO_3) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    reset_stage(&player, &enemy, &enemy_proj, floor_y);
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
                    reset_stage(&player, &enemy, &enemy_proj, floor_y);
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
                case ALLEGRO_KEY_LEFT: keys[LEFT] = true; break;
                case ALLEGRO_KEY_RIGHT: keys[RIGHT] = true; break;
                }
            }
            // Resposta 1 Fase 1
            else if (current_state == STATE_QUESTION) {
                if (ev.keyboard.keycode >= ALLEGRO_KEY_1 && ev.keyboard.keycode <= ALLEGRO_KEY_3) {
                    int answer = ev.keyboard.keycode - ALLEGRO_KEY_1;
                    if (answer == trivia_phase1[current_question].correct_option) {
                        correct_answers++;
                        total_score += 100;
                        current_question++;
                        if (correct_answers == 2) {
                            current_state = STATE_INTRO_2;
                            player.x = 20.0f;
                            correct_answers = 0;
                            current_question = 0;
                            save_progress(SAVE_FILE, STATE_PHASE_2, player.hp, total_score);
                            save_exists = true;
                        }
                    }
                    else {
                        player.hp--;
                        player.x = 50.0f;
                        correct_answers = 0;
                        current_question = 0;
                        current_state = player.hp > 0 ? STATE_PLAYING : STATE_GAMEOVER;
                    }
                }
            }
            // Resposta 2 Fase 2
            else if (current_state == STATE_QUESTION_2) {
                if (ev.keyboard.keycode >= ALLEGRO_KEY_1 && ev.keyboard.keycode <= ALLEGRO_KEY_3) {
                    int answer = ev.keyboard.keycode - ALLEGRO_KEY_1;
                    if (answer == trivia_phase2[current_question].correct_option) {
                        correct_answers++;
                        total_score += 150;
                        current_question++;
                        if (correct_answers == 2) {
                            current_state = STATE_INTRO_3;
                            player.x = 20.0f;
                            correct_answers = 0;
                            current_question = 0;
                            save_progress(SAVE_FILE, STATE_PHASE_3, player.hp, total_score);
                            save_exists = true;
                        }
                    }
                    else {
                        player.hp--;
                        player.x = 20.0f;
                        correct_answers = 0;
                        current_question = 0;
                        current_state = player.hp > 0 ? STATE_PHASE_2 : STATE_GAMEOVER;
                    }
                }
            }
            // Resposta 3 Fase 3
            else if (current_state == STATE_QUESTION_3) {
                if (ev.keyboard.keycode >= ALLEGRO_KEY_1 && ev.keyboard.keycode <= ALLEGRO_KEY_3) {
                    int answer = ev.keyboard.keycode - ALLEGRO_KEY_1;
                    if (answer == trivia_phase3[current_question].correct_option) {
                        correct_answers++;
                        total_score += 200;
                        current_question++;
                        if (correct_answers == 2) {
                            current_state = STATE_NEXT_PHASE;
                            save_progress(SAVE_FILE, STATE_NEXT_PHASE, player.hp, total_score);
                            save_exists = true;
                        }
                    }
                    else {
                        player.hp--;
                        player.x = 20.0f;
                        correct_answers = 0;
                        current_question = 0;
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

                // Movimento do Jogador
                if (keys[LEFT]) player.x -= player.speed;
                if (keys[RIGHT]) player.x += player.speed;

                if (keys[UP] && !player.is_jumping) {
                    player.dy = player.jump_power;
                    player.is_jumping = true;
                }

                player.dy += gravity;
                player.y += player.dy;

                // Chão Limite
                if (player.y + player.height >= floor_y) {
                    player.y = floor_y - player.height;
                    player.dy = 0;
                    player.is_jumping = false;
                }
                if (player.x < 0) player.x = 0;
                if (player.x + player.width > SCREEN_W) player.x = SCREEN_W - player.width;

                // Inimigo
                enemy.x += enemy.speed * phase_speed_mult * enemy.dir;
                if (enemy.x <= 100 || enemy.x + enemy.width >= goal_x - 20) {
                    enemy.dir *= -1;
                }

                // Disparo do Inimigo
                if (enemy.shoot_cooldown > 0) {
                    enemy.shoot_cooldown--;
                }
                else if (!enemy_proj.active) {
                    enemy_proj.active = true;
                    enemy_proj.y = enemy.y + (enemy.height * 0.45f);
                    if (enemy.dir >= 0) {
                        enemy_proj.x = enemy.x + enemy.width + 4.0f;
                        enemy_proj.dx = proj_speed;
                    }
                    else {
                        enemy_proj.x = enemy.x - enemy_proj.width - 4.0f;
                        enemy_proj.dx = -proj_speed;
                    }
                    enemy.shoot_cooldown = cooldown_start;
                }

                // Atualização e Colisão do Projétil
                if (enemy_proj.active) {
                    enemy_proj.x += enemy_proj.dx;
                    if (enemy_proj.x + enemy_proj.width < 0 || enemy_proj.x > SCREEN_W) {
                        enemy_proj.active = false;
                    }
                    else if (check_collision(player.x, player.y, player.width, player.height,
                        enemy_proj.x, enemy_proj.y, enemy_proj.width, enemy_proj.height)) {
                        enemy_proj.active = false;
                        player.hp--;
                        player.x = 50.0f;
                        if (player.hp <= 0) current_state = STATE_GAMEOVER;
                    }
                }

                // Colisão Jogador e Inimigo
                if (check_collision(player.x, player.y, player.width, player.height,
                    enemy.x, enemy.y, enemy.width, enemy.height)) {
                    player.hp--;
                    player.x = 50.0f;
                    enemy_proj.active = false;
                    if (player.hp <= 0) current_state = STATE_GAMEOVER;
                }

                // Objetivo Invisível no fim da fase
                if (player.x >= goal_x) {
                    enemy_proj.active = false;
                    if (current_state == STATE_PLAYING) {
                        current_state = STATE_QUESTION;     // Abre perguntas da Fase 1
                    }
                    else if (current_state == STATE_PHASE_2) {
                        current_state = STATE_QUESTION_2;   // Abre perguntas da Fase 2
                    }
                    else if (current_state == STATE_PHASE_3) {
                        current_state = STATE_QUESTION_3;   // Abre perguntas da Fase 3
                    }
                    keys[LEFT] = keys[RIGHT] = keys[UP] = false;
                }
            }
            redraw = true;
        }

        if (redraw && al_is_event_queue_empty(event_queue)) {
            redraw = false;

            // Fundo
            if (current_state == STATE_INTRO_2 || current_state == STATE_PHASE_2 || current_state == STATE_QUESTION_2) {
                if (img_cenario2) {
                    al_draw_scaled_bitmap(img_cenario2,
                        0, 0, al_get_bitmap_width(img_cenario2), al_get_bitmap_height(img_cenario2),
                        0, 0, SCREEN_W, SCREEN_H,
                        0);
                }
                else {
                    al_clear_to_color(al_map_rgb(20, 40, 20));
                }
            }
            else if (current_state == STATE_INTRO_3 || current_state == STATE_PHASE_3 || current_state == STATE_QUESTION_3) {
                if (img_cenario3) {
                    al_draw_scaled_bitmap(img_cenario3,
                        0, 0, al_get_bitmap_width(img_cenario3), al_get_bitmap_height(img_cenario3),
                        0, 0, SCREEN_W, SCREEN_H,
                        0);
                }
                else {
                    al_clear_to_color(al_map_rgb(40, 20, 40));
                }
            }
            else {
                if (img_cenario1) {
                    al_draw_scaled_bitmap(img_cenario1,
                        0, 0, al_get_bitmap_width(img_cenario1), al_get_bitmap_height(img_cenario1),
                        0, 0, SCREEN_W, SCREEN_H,
                        0);
                }
                else {
                    al_clear_to_color(al_map_rgb(30, 30, 30));
                    al_draw_filled_rectangle(0, floor_y, SCREEN_W, SCREEN_H, al_map_rgb(120, 120, 120));
                }
            }

            if (current_state == STATE_MENU) {
                al_draw_filled_rectangle(0, 0, SCREEN_W, SCREEN_H, al_map_rgba(0, 0, 0, 175));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 160, ALLEGRO_ALIGN_CENTER, "A GUERRA DA INFINITUDE");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 240, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] ou [1] para Novo Jogo");
                if (save_exists) {
                    al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, "Pressione [C] para Continuar Jogo Salvo");
                }
                else {
                    al_draw_text(font, al_map_rgb(140, 140, 140), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, "[C] Nenhum jogo salvo encontrado");
                }
                al_draw_text(font, al_map_rgb(220, 220, 220), SCREEN_W / 2, 330, ALLEGRO_ALIGN_CENTER, "Pressione [ESC] para Sair");
            }
            else if (current_state == STATE_INTRO_1) {
                al_draw_filled_rectangle(40, 130, SCREEN_W - 40, 420, al_map_rgba(0, 0, 0, 210));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 165, ALLEGRO_ALIGN_CENTER, "FASE 1 - CIVILIZACAO MAIA");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "Nas matas da Mesoamerica, cidades e templos guardam");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 245, ALLEGRO_ALIGN_CENTER, "saberes antigos sobre o ceu e o cultivo sagrado do milho.");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 270, ALLEGRO_ALIGN_CENTER, "Atravesse a ponte e prove seu conhecimento no desafio.");
                al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 355, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] para comecar a fase");
            }
            else if (current_state == STATE_INTRO_2) {
                al_draw_filled_rectangle(40, 130, SCREEN_W - 40, 420, al_map_rgba(0, 0, 0, 210));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 165, ALLEGRO_ALIGN_CENTER, "FASE 2 - EGITO ANTIGO");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "As margens do rio Nilo, monumentos colossais e");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 245, ALLEGRO_ALIGN_CENTER, "piramides preservam a memoria dos faraos no deserto.");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 270, ALLEGRO_ALIGN_CENTER, "Desvie dos ataques no caminho e responda ao quiz.");
                al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 355, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] para comecar a fase");
            }
            else if (current_state == STATE_INTRO_3) {
                al_draw_filled_rectangle(40, 130, SCREEN_W - 40, 420, al_map_rgba(0, 0, 0, 210));
                al_draw_text(font, al_map_rgb(255, 215, 0), SCREEN_W / 2, 165, ALLEGRO_ALIGN_CENTER, "FASE 3 - GRECIA ANTIGA");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 220, ALLEGRO_ALIGN_CENTER, "Entre cidades-estado, filosofia e competicoes");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 245, ALLEGRO_ALIGN_CENTER, "historicas, voce chega ao capitulo final da jornada.");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 270, ALLEGRO_ALIGN_CENTER, "Supere a ultima travessia para concluir a aventura.");
                al_draw_text(font, al_map_rgb(0, 255, 180), SCREEN_W / 2, 355, ALLEGRO_ALIGN_CENTER, "Pressione [ENTER] para comecar a fase");
            }
            else if (current_state == STATE_PLAYING || current_state == STATE_PHASE_2 || current_state == STATE_PHASE_3) {
                // Inimigo 
                if (img_vilao) {
                    al_draw_scaled_bitmap(img_vilao,
                        0, 0, al_get_bitmap_width(img_vilao), al_get_bitmap_height(img_vilao),
                        enemy.x, enemy.y, enemy.width, enemy.height,
                        0);
                }
                else {
                    al_draw_filled_rectangle(enemy.x, enemy.y, enemy.x + enemy.width, enemy.y + enemy.height, al_map_rgb(200, 0, 0));
                }

                // Projétil do Inimigo
                if (enemy_proj.active) {
                    al_draw_filled_circle(
                        enemy_proj.x + enemy_proj.width / 2.0f,
                        enemy_proj.y + enemy_proj.height / 2.0f,
                        enemy_proj.width / 2.0f,
                        al_map_rgb(255, 80, 0)
                    );
                }

                // Jogador 
                if (img_jogador) {
                    al_draw_scaled_bitmap(img_jogador,
                        0, 0, al_get_bitmap_width(img_jogador), al_get_bitmap_height(img_jogador),
                        player.x, player.y, player.width, player.height,
                        0);
                }
                else {
                    al_draw_filled_rectangle(player.x, player.y, player.x + player.width, player.y + player.height, al_map_rgb(0, 200, 0));
                }

                // Vidas e Pontuação
                char hud[64];
                snprintf(hud, sizeof(hud), "Vidas: %d  |  Pontos: %d", player.hp, total_score);
                al_draw_text(font, al_map_rgb(255, 255, 255), 10, 10, 0, hud);
            }
            // Perguntas da Fase 1
            else if (current_state == STATE_QUESTION) {
                al_draw_filled_rectangle(0, 150, SCREEN_W, 350, al_map_rgba(0, 0, 0, 200));
                al_draw_text(font, al_map_rgb(255, 255, 0), SCREEN_W / 2, 200, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].text);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 250, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].options[0]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].options[1]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, trivia_phase1[current_question].options[2]);
            }
            // Perguntas da Fase 2
            else if (current_state == STATE_QUESTION_2) {
                al_draw_filled_rectangle(0, 150, SCREEN_W, 350, al_map_rgba(0, 0, 0, 200));
                al_draw_text(font, al_map_rgb(255, 255, 0), SCREEN_W / 2, 200, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].text);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 250, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].options[0]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].options[1]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, trivia_phase2[current_question].options[2]);
            }
            // Perguntas da Fase 3
            else if (current_state == STATE_QUESTION_3) {
                al_draw_filled_rectangle(0, 150, SCREEN_W, 350, al_map_rgba(0, 0, 0, 200));
                al_draw_text(font, al_map_rgb(255, 255, 0), SCREEN_W / 2, 200, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].text);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 250, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].options[0]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 280, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].options[1]);
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, 310, ALLEGRO_ALIGN_CENTER, trivia_phase3[current_question].options[2]);
            }
            else if (current_state == STATE_NEXT_PHASE) {
                char end_msg[96];
                snprintf(end_msg, sizeof(end_msg), "Parabens! Voce venceu! Pontos: %d | [R] Jogar de novo | [M] Menu", total_score);
                al_draw_text(font, al_map_rgb(0, 255, 0), SCREEN_W / 2, SCREEN_H / 2, ALLEGRO_ALIGN_CENTER, end_msg);
            }
            else if (current_state == STATE_GAMEOVER) {
                al_draw_text(font, al_map_rgb(255, 0, 0), SCREEN_W / 2, SCREEN_H / 2 - 15, ALLEGRO_ALIGN_CENTER, "GAME OVER!");
                al_draw_text(font, al_map_rgb(255, 255, 255), SCREEN_W / 2, SCREEN_H / 2 + 15, ALLEGRO_ALIGN_CENTER, "[R] Reiniciar | [M] Menu | [ESC] Sair");
            }

            al_flip_display();
        }
    }

    // Limpeza de memória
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