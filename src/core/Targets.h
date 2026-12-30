#pragma once
// TODOS os alvos da mixagem ficam aqui. Para mudar o som de um estilo, mexa só neste arquivo.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
namespace xm {
enum Type { autoType, kick, bass, lead, synth, voice, snare, drums, hats, perc, pad, fx, off, numTypes };
enum Style { fullOn, progressive, dark, hitech }; // primeiros estilos; a lista completa está em styles. Estilo novo entra sempre no fim, para não trocar o dos projetos salvos
struct Profile {
    const char* name;
    float level;      // distância do kick, em LU
    float hpHz;       // corte de grave em Hz (0 = não corta)
    float width;      // largura com o controle Largura em 50%
    float monoHz;     // abaixo disso o canal fica em mono (0 = desligado)
    float duckDb;     // quanto abaixa na batida com o controle Pump em 50%
    float duckBeats;  // em quanto tempo volta, em batidas (.25 = uma semicolcheia)
    int priority;     // no conflito de frequência, o maior número fica com o espaço
};
// Origem: F = publicado, M = medido nas referências de psytrance do autor, E = estimativa.
// Kick em +1,5: E, para o kick aparecer mais; os outros continuam medidos pelo som de entrada dele.
// Volumes: F (duas mixagens de psytrance publicadas), menos FX e bateria (E). Largura: E.
// Corte de grave: lead, pad e FX são F; os outros, E. Mono em 300 Hz: F/M. Pump do baixo e do pad: F; os outros, E.
constexpr std::array<Profile, numTypes> baseTargets{{
    // nome              LU     corte  larg.  mono  pump  volta prior.
    {"Auto",             0,     0,     1,     0,    0,    .5f,  0},
    {"Kick",             1.5f,  25,    1,     150,  0,    .5f,  10},
    {"Baixo",            -3.5f, 28,    1,     300,  6,    .25f, 9},
    {"Lead",             -7.5f, 200,   1.1f,  300,  2,    .5f,  8},
    {"Synth / acid",     -10,   250,   1.15f, 300,  2.5f, .5f,  5},
    {"Voz",              -10,   150,   1,     300,  1.5f, .5f,  7},
    {"Snare / clap",     -10.5f, 150,  1.1f,  200,  0,    .5f,  6},
    {"Bateria (grupo)",  .8f,   0,     1,     150,  0,    .5f,  10},
    {"Hats",             -14.5f, 300,  1.2f,  300,  1,    .5f,  4},
    {"Percussão",        -19,   200,   1.2f,  200,  1,    .5f,  3},
    {"Pad / ambiência",  -13,   250,   1.3f,  300,  4,    .6f,  1},
    {"FX",               -14,   180,   1.25f, 300,  3,    .5f,  2},
    {"Só volume geral",  0,     0,     1,     0,    0,    .5f,  0}}};
// Som de cada tipo: quanto o MIXAR usa de cada etapa. Tudo E, menos o que está marcado.
struct ToneRule { int band; float refDb, maxCut, maxBoost; }; // compara a banda com o ponto mais forte do canal; acima da referência corta, abaixo reforça
struct Sound {
    float sat, comp, punch;       // 0 a 1
    float attackMs, releaseMs;    // da compressão
    std::array<ToneRule, 3> tone; // bandas: 0=50 1=110 2=230 3=500 4=1k2 5=3k 6=7k 7=12k Hz
};
constexpr std::array<Sound, numTypes> sounds{{
    /* Auto   */ {0,    0,    0,    10, 80,  {{{0, 0, 0, 0},     {0, 0, 0, 0},     {0, 0, 0, 0}}}},
    /* Kick   */ {.35f, 0,    .15f, 15, 60,  {{{2, -8, 2.5f, 0}, {3, -16, 1.5f, 0}, {5, -30, 0, 2}}}},     // F: só tirar 2-3 dB em 150-250 Hz se tiver caixa, realçar 1-2 dB em 3 kHz. Sem compressão: ela troca corpo por estalo
    /* Baixo  */ {.35f, .45f, 0,    8,  50,  {{{1, -6, 0, 2},    {2, -12, 4, 0},   {3, -18, 3, 0}}}},     // F: limpar 200-400 Hz, realçar 110-165 Hz
    /* Lead   */ {.2f,  .3f,  0,    10, 90,  {{{2, -8, 3, 0},    {5, -8, 0, 2.5f}, {6, -14, 3, 0}}}},     // F: realçar 1-5 kHz
    /* Synth  */ {.25f, .3f,  .1f,  10, 80,  {{{3, -4, 2.5f, 0}, {5, -6, 3, 0},    {7, -22, 0, 1.5f}}}},
    /* Voz    */ {.1f,  .45f, 0,    6,  90,  {{{2, -8, 3, 0},    {5, -10, 0, 3},   {6, -12, 2, 0}}}},
    /* Snare  */ {.25f, .2f,  .35f, 12, 70,  {{{3, -6, 3, 0},    {5, -8, 0, 2},    {7, -12, 0, 2}}}},
    /* Bateria*/ {.15f, .3f,  .2f,  20, 90,  {{{3, -16, 2.5f, 0}, {5, -22, 0, 1.5f}, {7, -22, 0, 2}}}},
    /* Hats   */ {.05f, .1f,  .15f, 8,  50,  {{{5, -8, 3, 0},    {6, -2, 2, 0},    {7, -4, 0, 2.5f}}}},
    /* Perc.  */ {.15f, .2f,  .3f,  12, 70,  {{{2, -8, 3, 0},    {3, -6, 3, 0},    {6, -14, 0, 2}}}},
    /* Pad    */ {0,    .15f, 0,    30, 200, {{{2, -6, 3, 0},    {4, -8, 3, 0},    {5, -14, 3, 0}}}},     // F: abrir 1-5 kHz
    /* FX     */ {0,    .15f, 0,    20, 150, {{{2, -8, 3, 0},    {3, -6, 2, 0},    {5, -8, 2, 0}}}},
    /* Geral  */ {0,    0,    0,    10, 80,  {{{0, 0, 0, 0},     {0, 0, 0, 0},     {0, 0, 0, 0}}}}}};
// Presets: diferenças em cima do automático do tipo, que continua corrigindo o canal pelo som dele. Tudo E, para ajustar de ouvido.
struct Preset {
    int type; const char* name; const char* about;
    float level, sat, comp, punch, hpHz, width, duckDb; // hpHz: 0 = o do tipo; o resto soma no automático
    std::array<float, 8> eqDb;                          // mesmas bandas de cima
};
constexpr std::array<Preset, 34> presets{{
    // tipo   nome                   para que serve                                          LU     sat    comp   punch  corte larg.  pump   50 110 230 500 1k2 3k 7k 12k
    {autoType, "Automático",         "",                                                     0,     0,     0,     0,     0,    0,     0,     {0, 0, 0, 0, 0, 0, 0, 0}},
    {kick,  "Mais peso",             "Mais grave e menos estalo.",                           .5f,   -.05f, 0,     -.1f,  0,    0,     0,     {2, .5f, 0, 0, 0, 0, 0, 0}},
    {kick,  "Mais ataque",           "O clique aparece mais no meio da mix.",                0,     0,     0,     .2f,   0,    0,     0,     {0, 0, 0, 0, 0, 2, 1.5f, 0}},
    {kick,  "Limpo e seco",          "Tira a sobra do médio-grave.",                         0,     -.2f,  0,     .1f,   0,    0,     0,     {0, 0, -1.5f, -1.5f, 0, 0, 0, 0}},
    {kick,  "Quente e sujo",         "Mais harmônicos e menos brilho, bom para dark.",       0,     .25f,  0,     0,     0,    0,     0,     {0, .5f, 0, 0, 0, 0, -1.5f, -1}},
    {bass,  "Sub redondo",           "Grave cheio e médio discreto.",                        0,     -.15f, .05f,  0,     0,    0,     0,     {1.5f, 1, 0, 0, -1.5f, -2, 0, 0}},
    {bass,  "Rolling definido",      "Cada nota aparece, sem embolar.",                      0,     .1f,   0,     .1f,   0,    0,     0,     {0, 0, -1, 0, 1.5f, 1.5f, 0, 0}},
    {bass,  "Agressivo",             "Mais distorção e médio na frente.",                    0,     .35f,  .1f,   0,     0,    0,     0,     {0, 0, 0, 0, 1.5f, 1, 0, 0}},
    {bass,  "Colado no kick",        "Abaixa mais na batida para o kick bater livre.",       0,     0,     0,     0,     0,    0,     3,     {0, 0, 0, 0, 0, 0, 0, 0}},
    {lead,  "Na frente",             "Mais alto e com mais presença.",                       1.5f,  0,     .1f,   0,     0,    0,     0,     {0, 0, 0, 0, 0, 1.5f, 0, 0}},
    {lead,  "Largo",                 "Abre nos lados e deixa o centro livre.",               0,     0,     0,     0,     0,    .25f,  0,     {0, 0, -1, 0, 0, 0, 0, 0}},
    {lead,  "Suave no fundo",        "Mais baixo e com menos brilho.",                       -2,    0,     0,     0,     0,    0,     1.5f,  {0, 0, 0, 0, 0, -2, -1, 0}},
    {synth, "Acid 303",              "Mais sujeira e ressonância, no centro.",               0,     .3f,   0,     0,     0,    -.15f, 0,     {0, 0, 0, 0, 1.5f, 1, 0, 0}},
    {synth, "Pluck / arpejo",        "Ataque solto e brilho.",                               0,     -.1f,  -.1f,  .25f,  0,    0,     0,     {0, 0, 0, 0, 0, 0, 1.5f, 0}},
    {synth, "Fundo largo",           "Fica atrás e aberto nos lados.",                       -2,    0,     0,     0,     0,    .3f,   0,     {0, 0, 0, 0, 0, -1.5f, 0, 0}},
    {voice, "Clara na frente",       "Mais presença e volume constante.",                    1,     0,     .15f,  0,     0,    0,     0,     {0, 0, -1.5f, 0, 0, 1.5f, 0, 0}},
    {voice, "Rádio",                 "Só o médio, com sujeira.",                             0,     .25f,  .1f,   0,     400,  0,     0,     {0, 0, 0, 0, 3, 0, -6, -8}},
    {voice, "Ambiente",              "Longe, larga e com pump.",                             -3,    0,     0,     0,     0,    .25f,  1.5f,  {0, 0, 0, 0, 0, -1, 0, 0}},
    {snare, "Estalada",              "Mais ataque e brilho.",                                0,     0,     0,     .2f,   0,    0,     0,     {0, 0, 0, 0, 0, 1.5f, 1.5f, 0}},
    {snare, "Encorpada",             "Mais corpo e mais densa.",                             0,     .15f,  0,     0,     0,    0,     0,     {0, 0, 2, 0, 0, 0, 0, 0}},
    {snare, "Clap largo",            "Abre nos lados.",                                      0,     0,     0,     0,     0,    .25f,  0,     {0, 0, 0, -1, 0, 0, 0, 1}},
    {drums, "Colada",                "Comprime mais, o grupo soa como um só.",               0,     .05f,  .2f,   0,     0,    0,     0,     {0, 0, 0, 0, 0, 0, 0, 0}},
    {drums, "Solta e com ataque",    "Menos compressão e mais punch.",                       0,     0,     -.15f, .2f,   0,    0,     0,     {0, 0, 0, 0, 0, 1, 0, 0}},
    {hats,  "Brilhantes",            "Mais ar no agudo.",                                    0,     0,     0,     0,     0,    0,     0,     {0, 0, 0, 0, 0, 0, 0, 2}},
    {hats,  "Macios",                "Menos aspereza.",                                      0,     -.05f, 0,     -.05f, 0,    0,     0,     {0, 0, 0, 0, 0, -1, -2.5f, 0}},
    {hats,  "Largos",                "Abre nos lados.",                                      -.5f,  0,     0,     0,     0,    .25f,  0,     {0, 0, 0, 0, 0, 0, 0, 0}},
    {perc,  "Tribal com corpo",      "Deixa passar mais grave.",                             0,     .1f,   0,     0,     120,  0,     0,     {0, 0, 1.5f, 1, 0, 0, 0, 0}},
    {perc,  "Fundo largo",           "Textura atrás da batida.",                             -2,    0,     0,     0,     0,    .25f,  0,     {0, 0, 0, 0, 0, 0, 0, 0}},
    {pad,   "Fundo largo",           "Mais atrás e bem aberto.",                             -2,    0,     0,     0,     0,    .3f,   1.5f,  {0, 0, 0, 0, 0, 0, 0, 0}},
    {pad,   "Quente",                "Mais corpo e menos brilho.",                           0,     .15f,  0,     0,     0,    0,     0,     {0, 0, 0, 1, 0, 0, -2, -1.5f}},
    {pad,   "Pulsando",              "Pump forte no ritmo do kick.",                         0,     0,     0,     0,     0,    0,     5,     {0, 0, 0, 0, 0, 0, 0, 0}},
    {fx,    "Riser / sweep",         "Aberto e sem grave.",                                  0,     0,     0,     0,     300,  .25f,  0,     {0, 0, 0, 0, 0, 0, 1, 0}},
    {fx,    "Impacto",               "Mantém o grave da batida, no centro.",                 0,     .15f,  0,     0,     35,   -.25f, 0,     {1.5f, 0, 0, 0, 0, 0, 0, 0}},
    {fx,    "Zap / glitch",          "Curto e com ataque.",                                  0,     0,     0,     .25f,  0,    0,     0,     {0, 0, 0, 0, 0, 1, 0, 0}}}};
constexpr int numPresets = (int) presets.size();
inline const Preset& presetFor(int index, int type) { return presets[(size_t) (index > 0 && index < numPresets && presets[(size_t) index].type == type ? index : 0)]; } // preset de outro tipo não vale
// O que cada estilo muda.
using ByType = std::array<float, 9>; // baixo, lead, synth, voz, snare, hats, percussão, pad, fx
struct Pump { float db = 0, beats = 0; }; // com o controle Pump em 50%; beats = 0: o do tipo
constexpr float inBeats(float ms, float bpm) { return ms * bpm / 60000; }
constexpr std::array<int, 9> styleTypes{bass, lead, synth, voice, snare, hats, perc, pad, fx};
struct StyleInfo {
    const char *name, *group; std::array<float, numTypes> levelOffset; // LU em cima dos alvos por tipo
    float kickLead = 3;                 // kick acima do baixo em dB RMS, medido onde cada um toca
    Pump bassPump{6, .25f}, padPump{}, leadPump{}; // leadPump vale para lead e synth
    float bassMonoHz = 300;
    ByType hpHz{};                      // corte de grave por tipo; 0 = o do tipo
    bool broken = false;                // o kick não cai em toda batida: o pump segue o padrão ouvido no MIXAR
    bool snareDuck = false;             // o baixo abaixa na caixa também
    std::array<float, 8> kickEq{}, bassEq{}, snareEq{}; float kickSat = 0, bassSat = 0, bassComp = 0; // somam no timbre do tipo
};
// Volumes absolutos em relação ao kick viram diferença para baseTargets.
constexpr std::array<float, numTypes> fromKick(ByType lu) { std::array<float, numTypes> o{}; for (size_t i = 0; i < lu.size(); ++i) o[(size_t) styleTypes[i]] = lu[i] - baseTargets[(size_t) styleTypes[i]].level; return o; }
// Psytrance: volumes E. Outros estilos: volumes E, porque ninguém publica LUFS por canal fora do psy (caixa e grave de drum and bass e dubstep têm apoio em medição);
// profundidade do pump do baixo, faixas de mono e várias limpezas são F; o tempo de volta vem em ms e vira batidas no andamento típico; timbre e saturação, E.
constexpr StyleInfo styles[]{
    //                                     auto kick baixo lead synth voz snare bat hats perc pad  fx  geral
    {"Psy full-on",       "Psytrance",    {0,   0,   0,    0,   0,    0,  0,    0,  0,   0,   0,   0,  0}},
    {"Psy progressive",   "Psytrance",    {0,   0,   .5f,  -1,  -1,   0,  -1,   0,  -1,  1,   1,   0,  0}},
    {"Dark / forest",     "Psytrance",    {0,   0,   1,    -2,  1,    0,  -1.5f, 0, -1,  1,   1.5f, 2, 0}},
    {"Hi-tech / psycore", "Psytrance",    {0,   0,   0,    0,   0,    0,  0,    0,  0,   1,   -2,  1,  0}},
    // nome, grupo, volumes na ordem de ByType, kick acima do baixo, pump do baixo, do pad e de lead/synth, mono do baixo, cortes de grave,
    // batida quebrada, abaixa na caixa, EQ de kick, baixo e caixa (50 110 230 500 1k2 3k 7k 12k), saturação do kick e do baixo, compressão do baixo
    {"Techno", "Techno e house", fromKick({-4, -9, -10, -11, -11, -12, -15, -15, -14}), 3,
     {5, inBeats(100, 133)}, {3, inBeats(200, 133)}, {1.5f, inBeats(150, 133)}, 150, {28, 200, 180, 150, 150, 400, 200, 200, 200}, false, false, {}, {0, 0, -1}, {}, .1f, .1f, 0},
    {"Melodic house / techno", "Techno e house", fromKick({-3, -6, -8.5f, -8, -12, -14, -17, -10.5f, -14}), 2.5f,
     {6, inBeats(250, 123)}, {2.5f, inBeats(200, 123)}, {4, inBeats(100, 123)}, 150, {28, 200, 250, 150, 150, 400, 200, 250, 180}, false, false, {}, {0, 0, -1}, {}, -.1f, -.1f, 0},
    {"House / tech house", "Techno e house", fromKick({-2.5f, -8, -8.5f, -5, -9, -12, -14, -12, -15}), 2.5f,
     {4, inBeats(100, 126)}, {3, inBeats(200, 126)}, {1.5f, inBeats(150, 126)}, 120, {30, 200, 250, 130, 150, 300, 200, 250, 180}, false, false, {}, {0, 0, -1}, {}, 0, -.2f, 0},
    {"EDM / big room", "EDM e bass", fromKick({-4, -3.5f, -6, -4, -8, -13, -17, -10, -12}), 2.5f,
     {8, inBeats(110, 128)}, {4, inBeats(180, 128)}, {4, inBeats(180, 128)}, 120, {30, 200, 250, 130, 130, 350, 200, 250, 180}, false, false, {0, 0, -1}, {}, {}, 0, .1f, 0},
    {"Trance", "EDM e bass", fromKick({-4, -4.5f, -8, -6, -10, -13, -17, -9, -13}), 3,
     {7, inBeats(140, 136)}, {4, inBeats(300, 136)}, {2, inBeats(200, 136)}, 120, {30, 200, 250, 150, 150, 300, 200, 250, 180}, false, false, {}, {0, 0, -1}, {}, 0, 0, 0},
    {"Drum and bass", "EDM e bass", fromKick({1, -4, -6, -5, -1, -9, -12, -10, -11}), 0,
     {3.5f, inBeats(80, 174)}, {2, inBeats(120, 174)}, {1.5f, inBeats(100, 174)}, 120, {28, 200, 200, 130, 110, 400, 200, 200, 180}, true, false, {}, {}, {0, 0, 1}, 0, -.15f, .1f},
    {"Dubstep / bass", "EDM e bass", fromKick({1.5f, -2.5f, -4, -5, -1, -11, -14, -12, -9}), 0,
     {3, inBeats(100, 145)}, {2, inBeats(150, 145)}, {3, inBeats(100, 145)}, 120, {25, 130, 130, 130, 110, 350, 200, 200, 150}, true, true, {}, {0, 0, 0, 0, 0, -1.5f}, {0, 0, 2}, 0, -.15f, -.15f},
};
constexpr int numStyles = (int) (sizeof(styles) / sizeof(styles[0]));
inline const StyleInfo& styleInfo(int style) { return styles[std::clamp(style, 0, numStyles - 1)]; }
inline const Profile& profile(int type) { return baseTargets[(size_t) std::clamp(type, 0, (int) numTypes - 1)]; }
inline float styleHp(int style, int type) { const auto& st = styleInfo(style); for (size_t i = 0; i < styleTypes.size(); ++i) if (styleTypes[i] == type && st.hpHz[i] > 0) return st.hpHz[i]; return profile(type).hpHz; }
inline float targetLevel(int style, int type) { return profile(type).level + styleInfo(style).levelOffset[(size_t) std::clamp(type, 0, (int) numTypes - 1)]; }
// Grupo de bateria sem o kick: soma de caixa, hats e percussão no volume deles. Psytrance fica em -8 (E), perto dessa soma.
inline float drumsBeside(int style) { if (style <= hitech) return -8; double e = 0; for (int t : {(int) snare, (int) hats, (int) perc}) e += std::pow(10.0, targetLevel(style, t) / 10); return (float) (10 * std::log10(e)); }
}
