#pragma once
#include <vector>
#include <algorithm>
#include <random>
enum Inst { Bombo, Caja, Shaker, Conga, Bajo, Guitarra, Respuesta };
struct Ev { double beat; int inst, note; float vel; double len; };

inline std::vector<Ev> componer(unsigned seed)
{
    std::mt19937 rng(seed);
    auto rnd = [&](int n) { return (int) (rng() % (unsigned) n); };
    const int keys[] = { 0, 2, 4, 6, 7 }, key = keys[rnd(5)];
    const int progs[3][4] = { {0,5,7,5}, {0,7,5,7}, {0,5,0,7} };
    const int* prog = progs[rnd(3)];
    const int penta[] = { 0,2,4,7,9, 12,14,16,19,21 };
    // Una frase: nota (indice pentatonico) por semicorchea, -1 = silencio
    auto frase = [&](int density) {
        std::vector<int> f(16, -1); int p = 3 + rnd(4);
        for (int s = 0; s < 16; ++s)
            if (s == 0 || s == 3 || s == 6 || rnd(100) < density) { p = std::min(9, std::max(0, p + rnd(5) - 2)); f[(size_t) s] = p; }
        return f;
    };
    const auto verso = frase(30), coro = frase(50), espeluque = frase(85);
    struct Sec { int bars, kind; }; // 0 intro, 1 verso, 2 coro, 3 espeluque, 4 cierre
    const Sec secs[] = { {8,0},{16,1},{8,2},{16,1},{8,2},{16,3},{8,2},{4,4} };
    std::vector<Ev> out; int bar = 0;
    for (auto sec : secs)
        for (int b = 0; b < sec.bars; ++b, ++bar)
        {
            const int k = sec.kind, chord = prog[b % 4];
            const bool fill = b == sec.bars - 1;
            const auto& f = k == 2 ? coro : k == 3 ? espeluque : verso;
            for (int s = 0; s < 16; ++s)
            {
                const double t = bar * 4 + s * 0.25;
                auto add = [&](int i, int n, float v, double len) { out.push_back({ t, i, n, v, len }); };
                if (k != 0 || b >= 4)
                {
                    if (s % 4 == 0) add(Bombo, 36, 0.95f, 0.3);
                    if (s == 3 || s == 6 || s == 11 || s == 14) add(Caja, 37, 0.55f, 0.15);
                    if (s == 0 || s == 3 || s == 6 || s == 8 || s == 11 || s == 14)
                        add(Bajo, 36 + key + chord + (s == 6 || s == 14 ? 7 : 0), 0.8f, 0.6);
                }
                if (s % 2 == 0 || k >= 2) add(Shaker, 70, s % 4 == 2 ? 0.5f : 0.25f, 0.1);
                if (s == 7 || s == 10 || s == 15 || (fill && s >= 12)) add(Conga, s == 10 ? 62 : 64, 0.6f, 0.2);
                // Principal pregunta (primera mitad), la otra responde (segunda mitad)
                const bool lead = k == 3 || s < 8 || k == 2;
                if (lead && f[(size_t) s] >= 0)
                {
                    int n = penta[f[(size_t) s]];
                    if (b % 4 == 3 && s >= 12) n = penta[(f[(size_t) s] + 2) % 10]; // variacion
                    add(Guitarra, 60 + key + n, s % 4 == 0 ? 0.9f : 0.65f, 0.5);
                }
                if (k == 4) continue;
                if (k != 2 && s >= 8 && (s % 3 != 0) && f[(size_t) (s - 8)] >= 0)
                    add(Respuesta, 60 + key + penta[(f[(size_t) (s - 8)] + 7) % 10], 0.55f, 0.4);
                if (k == 2 && s % 4 == 2) // acompañamiento en coro
                    for (int iv : { 0, 4, 7 }) add(Respuesta, 48 + key + chord + iv, 0.35f, 0.2);
            }
        }
    return out;
}
