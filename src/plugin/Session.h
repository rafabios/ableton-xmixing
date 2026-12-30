#pragma once
// Conversa entre os XMixing abertos no mesmo projeto. Funciona porque o host carrega todos no mesmo processo.
#include "Explain.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <memory>
#define T8(x) juce::String::fromUTF8(x)

struct Node { // uma instância do plugin
    std::atomic<bool> hub{false}, typeDirty{false}, toneDirty{false};
    std::atomic<int> typeParam{xm::autoType}, nameType{xm::autoType}, guess{xm::autoType}, preset{0};
    std::atomic<float> offsetDb{0}, level{-100}; std::atomic<juce::uint32> changedAt{0};

    mutable juce::SpinLock planLock; xm::Plan plan; xm::Stats stats; xm::Trims trims;
    xm::Plan getPlan() const { const juce::SpinLock::ScopedLockType g(planLock); return plan; }
    xm::Trims getTrims() const { const juce::SpinLock::ScopedLockType g(planLock); return trims; }
    xm::Stats getStats() const { const juce::SpinLock::ScopedLockType g(planLock); return stats; }

    // Escuta: a Central prepara os buffers e liga "armed"; só o áudio do canal escreve enquanto estiver ligado.
    std::vector<float> capL, capR; std::vector<xm::Mark> marks; std::atomic<int> capPos{0}; std::atomic<bool> armed{false}, writing{false};
    std::shared_ptr<xm::Audio> heard; xm::Plan measured; bool hasMeasured = false; // só a thread da Central usa

    // Chamadas só na thread da interface, com Session::lock, para a Central editar o canal.
    std::function<void(int)> setType, setPreset; std::function<void(float)> setOffset; std::function<void()> toggleMix; // toggleMix: só a Central

    juce::String name() const { const juce::ScopedLock g(textLock); return custom.isNotEmpty() ? custom : host; }
    juce::String customName() const { const juce::ScopedLock g(textLock); return custom; }
    void setHostName(const juce::String& s) { { const juce::ScopedLock g(textLock); host = s; } renamed(); }
    void setCustomName(const juce::String& s) { { const juce::ScopedLock g(textLock); custom = s.trim(); } renamed(); }
    int type() const { const int t = typeParam; if (t != xm::autoType) return t; const int n = nameType; return n != xm::autoType ? n : guess.load(); }
private:
    void renamed() {
        // Tira os acentos mais comuns antes de comparar.
        const auto s = name().toLowerCase().replaceCharacters(T8("áàâãéêíóôõúç"), "aaaaeeiooouc"); const int before = type(); nameType = xm::typeFromName(s.toStdString()); if (type() != before) typeDirty = true;
    }
    mutable juce::CriticalSection textLock; juce::String host, custom;
};
struct Session {
    static Session& get() { static Session s; return s; }
    juce::CriticalSection lock; std::vector<std::shared_ptr<Node>> nodes; const Node* hub = nullptr; // protegidos por lock
    std::atomic<bool> sound{false}, original{false}, match{false}; // audição: não entram no projeto nem no export
    std::atomic<double> kickBeat{-1.0e9};                        // última batida em que o kick soou

    std::vector<std::shared_ptr<Node>> channels() { const juce::ScopedLock g(lock); std::vector<std::shared_ptr<Node>> v; for (auto& n : nodes) if (!n->hub) v.push_back(n); return v; }
    void add(std::shared_ptr<Node> n) { const juce::ScopedLock g(lock); nodes.push_back(std::move(n)); }
    void remove(const std::shared_ptr<Node>& n) { const juce::ScopedLock g(lock); if (hub == n.get()) { hub = nullptr; original = false; match = false; sound = false; stage = 0; } n->setType = nullptr; n->setPreset = nullptr; n->setOffset = nullptr; n->toggleMix = nullptr; nodes.erase(std::remove(nodes.begin(), nodes.end(), n), nodes.end()); }
    // Um canal pede o mix para a Central. Retorna falso se não houver Central.
    bool toggleMix() { const juce::ScopedLock g(lock); for (auto& n : nodes) if (n.get() == hub && n->toggleMix) { n->toggleMix(); return true; } return false; }
    bool hasHub() const { const juce::ScopedLock g(lock); return hub != nullptr; }
    std::atomic<int> stage{0}; std::atomic<float> progress{0}; // da Central, para a janela do canal: 0 parado, 1 ouvindo, 2 calculando
    // Só uma Central manda por vez.
    bool claim(const Node* n) { const juce::ScopedLock g(lock); if (!hub) hub = n; return hub == n; }
    void release(const Node* n) { const juce::ScopedLock g(lock); if (hub == n) { hub = nullptr; original = false; match = false; sound = false; stage = 0; } }
};
