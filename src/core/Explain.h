#pragma once
// Conta em português o que foi feito em um canal e por quê. Usa só o plano que está valendo, então o texto nunca diz algo que o áudio não faz.
#include "Mixer.h"
#include <cstdio>
namespace xm {
struct Step { std::string name, value, why; bool byHand = false; }; // byHand: o usuário mexeu nesta etapa
// Números como se escreve em português: vírgula e sinal de menos de verdade.
inline std::string localized(const char* t) { std::string o; for (; *t; ++t) { if (*t == '.') o += ','; else if (*t == '-') o += "\xe2\x88\x92"; else o += *t; } return o; }
inline std::string oneDec(float v, bool sign = false) { if (std::abs(v) < .05f) v = 0; char b[32]; std::snprintf(b, sizeof b, sign && v > 0 ? "+%.1f" : "%.1f", (double) v); return localized(b); }
inline std::string hzText(double hz) { char b[32]; if (hz >= 1000) std::snprintf(b, sizeof b, hz == 1200 ? "%.1f kHz" : "%.0f kHz", hz / 1000); else std::snprintf(b, sizeof b, "%.0f Hz", hz); return localized(b); }
inline const char* cutReason(int band) { return band <= 1 ? "Tira o excesso de grave." : band <= 3 ? "Limpa o som de caixa, que embola a mix." : band <= 5 ? "Tira a dureza do médio." : "Tira a aspereza do agudo."; }
inline const char* boostReason(int band) { return band <= 1 ? "Dá mais peso." : band <= 3 ? "Dá mais corpo." : band <= 5 ? "Traz presença e ataque." : "Abre o brilho."; }
inline std::vector<Step> explain(int type, const Plan& automatic, const Trims& trims, const Stats& stats, float offsetDb, int preset = 0) {
    std::vector<Step> out; const Plan p = trims.apply(automatic); const auto percent = [](float v) { return std::to_string((int) std::lround(v * 100)) + "%"; };
    if (const auto& own = presetFor(preset, type); own.type != autoType) out.push_back({"Preset", own.name, own.about});
    if (automatic.valid) {
        std::string why = !stats.valid ? "Não tocou no trecho ouvido: recebeu só o ajuste geral." : type == off ? "Só o ajuste geral da mix." : type == kick ? "O kick é a referência e fica um pouco à frente." : "Para ficar " + oneDec(std::abs(automatic.targetLu - profile(kick).level)) + (automatic.targetLu > profile(kick).level ? " LU acima" : " LU abaixo") + " do kick.";
        out.push_back({"Volume", oneDec(p.gainDb + offsetDb, true) + " dB", why, offsetDb != 0});
    }
    if (p.hpHz > 0) out.push_back({"Corte de grave", hzText(std::round(p.hpHz)), stats.lowBody && trims.hpHz == 0 ? "Este canal é quase só grave: cortar mais apagaria o som." : p.hpHz < 40 ? "Tira o subsônico, que só gasta volume." : "Deixa o grave só para o kick e o baixo.", trims.hpHz != 0});
    for (int b = 0; b < numBands; ++b) {
        const float db = p.eqDb[(size_t) b], space = automatic.spaceDb[(size_t) b], hand = trims.eqDb[(size_t) b]; if (std::abs(db) < .2f) continue;
        const int who = automatic.spaceFor[(size_t) b]; std::string why = db < 0 ? cutReason(b) : boostReason(b);
        if (db < 0 && hand == 0 && space < -.15f && space < db * .5f && who > autoType && who < numTypes) why = std::string("Abre espaço para: ") + profile(who).name + ".";
        out.push_back({"EQ em " + hzText(bandHz[(size_t) b]), oneDec(db, true) + " dB", why, hand != 0});
    }
    if (p.sat > .005f) out.push_back({"Saturação", percent(p.sat), type == kick || type == bass ? "Harmônicos: o grave aparece até em caixa pequena." : "Dá corpo e densidade.", trims.sat != 0});
    if (p.comp > .005f) out.push_back({"Compressão", percent(p.comp), stats.compMax > .05f ? "Segura até " + oneDec(stats.compMax) + " dB nos trechos fortes." : "Quase não atua neste som.", trims.comp != 0});
    if (p.punch > .005f) out.push_back({"Punch", percent(p.punch), "Realça o ataque de cada nota.", trims.punch != 0});
    if (p.duckDb > .05f) out.push_back({"Pump", oneDec(-p.duckDb) + " dB", "Abaixa na batida para o kick passar.", trims.duckDb != 0});
    if (p.monoHz > 0) out.push_back({"Grave em mono", hzText(p.monoHz), "Abaixo disso, tudo firme no centro."});
    if (std::abs(p.width - 1) > .005f) out.push_back({"Largura", percent(p.width), p.width > 1 ? "Abre nos lados, longe do kick e do baixo." : "Fecha o canal no centro.", trims.width != 0});
    return out;
}
}
