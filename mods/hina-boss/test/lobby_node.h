/* One player's machine in lobby_test: the mod's real source with the game and the kit base stubbed. */
#pragma once
#include <stdint.h>
typedef struct { uint32_t entity, net; uint64_t res; float at[3], yaw; int alive, mine; uint64_t peer; } Thing;
typedef struct Sim
{
    int id;
    uint64_t peer;
    uint32_t role;          /* HF_SESSION_... */
    double now;
    int mission;
    Thing things[32];
    int nthings;
    void (*send)(int from, uint64_t to, const void* data, uint32_t bytes);
    int (*share)(int from, uint64_t key, const void* v, uint32_t bytes);
    uint32_t (*shared)(int id, uint64_t key, void* v, uint32_t cap);
    void (*round)(int id, const float at[3], const float dir[3], uint32_t entity);
    void (*spawned)(int id, uint64_t res, const float at[3], uint32_t* entity);
    void (*removed)(int id, uint32_t entity);
    int blasts, rewards, throws, quiet;
    float lastThrow;
} Sim;
typedef struct { uint32_t entity, fight; int phase, step, statePhase, won, flying, blink, lead, paid; float hp, shield, stateHp, stateShield, v[2], z, to[2]; uint32_t target, volleyLeft, volleyLost, rng, hits, dodges, broken; } Peek;
