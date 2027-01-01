/* Her gun's own sounds, in the game's sound engine: the WAVs of the mod's `sounds` folder (16 bit, mono) go into a bank built
 * here in memory, and play on a sound object of the mod's own that stays at her gun. Each machine plays them for the rounds
 * it shows. Three guns, each a long burst (`gun1_long.wav`: 16 s, its middle extended) and an ending (`gun1_end.wav`): the burst
 * runs from a volley's first round to its last, a round of it left out or not, then its ending. Gun 1, the heavy one, is
 * Ishbosheth's, 2 the long spray's, 3 all the rest's.
 * A file missing: the MG-43's sound, as before. The bank's layout is Ascalon's (as_sound.h there); its bus is one the
 * game's effects run through, so the game's volume settings act on it. */
#include <malloc.h>
#define SND_BUS 0x19AA6C51u
#define SND_OBJECT 0x48494E4147554Eull
#define SND_GUNS 3
#define SND_N (2 * SND_GUNS)   /* gun k: 2k the long burst, 2k + 1 its ending */
#define SND_LEVEL 0.4f         /* recorded in the Great Hall: as they are they were 13 dB over the MG-43 */
#define SND_FADE 45            /* ms: the burst's end under its ending */
typedef struct { float front[3], top[3]; double pos[3]; } SndPlace;
static uint32_t (*s_sndPost)(uint32_t, uint64_t, uint32_t, void*, void*, uint32_t, void*, uint32_t);
static int (*s_sndAt)(uint64_t, const SndPlace*, int);
static int (*s_sndLevel)(uint64_t, uint64_t, float);
static void (*s_sndStop)(uint32_t, int, int);
static struct { int state, gun; uint32_t playing; double began, round, until; float long_[SND_GUNS]; } g_snd;   /* state: 0 not tried, 1 ready, -1 the MG-43's */
typedef struct { uint8_t* p; size_t n, cap; int bad; } SndBuf;
typedef struct { uint8_t* file; const uint8_t* pcm; uint32_t bytes, rate; } SndWav;
static void SndPut(SndBuf* b, const void* x, size_t n)
{
    if (b->n + n > b->cap) { b->bad = 1; return; }
    if (x) memcpy(b->p + b->n, x, n); else memset(b->p + b->n, 0, n);
    b->n += n;
}
static void Snd32(SndBuf* b, uint32_t v) { SndPut(b, &v, 4); }
static void Snd16(SndBuf* b, uint32_t v) { uint16_t s = (uint16_t)v; SndPut(b, &s, 2); }
static void SndF(SndBuf* b, float v) { SndPut(b, &v, 4); }
static void SndHex(SndBuf* b, const char* h) { for (; h[0] && h[1]; h += 2) { char t[3] = {h[0], h[1], 0}; uint8_t v = (uint8_t)strtoul(t, NULL, 16); SndPut(b, &v, 1); } }
static uint32_t SndId(const char* what, int k)
{
    char s[64];
    uint32_t h = 2166136261u;
    snprintf(s, sizeof s, "yui_hina_boss_gun_%s_%d", what, k);
    for (const char* c = s; *c; c++) { h *= 16777619u; h ^= (uint8_t)*c; }
    return h;
}
static size_t SndOpen(SndBuf* b, const char* tag) { SndPut(b, tag, 4); Snd32(b, 0); return b->n; }
static void SndClose(SndBuf* b, size_t at) { uint32_t n = (uint32_t)(b->n - at); if (!b->bad) memcpy(b->p + at - 4, &n, 4); }
static size_t SndObj(SndBuf* b, int type, uint32_t id) { uint8_t t = (uint8_t)type; SndPut(b, &t, 1); Snd32(b, 0); size_t at = b->n; Snd32(b, id); return at; }
static void SndOrder(const uint32_t* id, int* order)
{
    for (int i = 0; i < SND_N; i++) order[i] = i;
    for (int i = 1; i < SND_N; i++) for (int j = i; j > 0 && id[order[j]] < id[order[j - 1]]; j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
}
static int SndRead(const char* path, SndWav* w)
{
    FILE* f = fopen(path, "rb");
    long size = 0;
    if (!f) return 0;
    if (!fseek(f, 0, SEEK_END)) size = ftell(f);
    rewind(f);
    w->file = size > 44 && size < 8 << 20 ? malloc((size_t)size) : NULL;
    int ok = w->file && fread(w->file, 1, (size_t)size, f) == (size_t)size && !memcmp(w->file, "RIFF", 4) && !memcmp(w->file + 8, "WAVE", 4), plain = 0;
    fclose(f);
    for (uint32_t at = 12; ok && at + 8 <= (uint32_t)size;)
    {
        uint32_t n = Word(w->file + at + 4);
        if (n > (uint32_t)size - at - 8) n = (uint32_t)size - at - 8;
        if (!memcmp(w->file + at, "fmt ", 4) && n >= 16) { plain = Word(w->file + at + 8) == 0x10001 && w->file[at + 22] == 16; w->rate = Word(w->file + at + 12); }   /* PCM, one channel; 16 bit */
        if (!memcmp(w->file + at, "data", 4)) { w->pcm = w->file + at + 8; w->bytes = n & ~1u; }
        at += 8 + n + (n & 1);
    }
    return ok && plain && w->rate >= 8000 && w->bytes > 1000;
}
static uint8_t* SndBank(const SndWav* w, uint32_t* size)
{
    int om[SND_N], os[SND_N];
    uint32_t media[SND_N], sound[SND_N], at[SND_N], len[SND_N], att = SndId("attenuation", 0), mix = SndId("mixer", 0), off = 0;
    size_t cap = 8192, c, o;
    for (int k = 0; k < SND_N; k++) { media[k] = SndId("media", k) & 0x3FFFFFFFu; sound[k] = SndId("sound", k); cap += w[k].bytes + 256; }
    SndOrder(media, om);
    SndOrder(sound, os);
    SndBuf b = {_aligned_malloc(cap, 16), 0, cap, 0};
    if (!b.p) return NULL;
    c = SndOpen(&b, "BKHD"); SndHex(&b, "36bc1192"); Snd32(&b, SndId("bank", 0));
    SndHex(&b, "a63fbfde8947e009160d000000000000d471fff9dbc2fb731367c4b541e1014900000000"); SndClose(&b, c);
    for (int i = 0; i < SND_N; i++) { int k = om[i]; off = (off + 15) & ~15u; at[k] = off; len[k] = 52 + w[k].bytes; off += len[k]; }
    c = SndOpen(&b, "DIDX");
    for (int i = 0; i < SND_N; i++) { int k = om[i]; Snd32(&b, media[k]); Snd32(&b, at[k]); Snd32(&b, len[k]); }
    SndClose(&b, c);
    c = SndOpen(&b, "DATA");
    for (int i = 0; i < SND_N; i++)
    {
        int k = om[i];
        SndPut(&b, NULL, c + at[k] - b.n);
        SndPut(&b, "RIFF", 4); Snd32(&b, len[k] - 8); SndPut(&b, "WAVEfmt ", 8); Snd32(&b, 24);
        Snd16(&b, 0xFFFE); Snd16(&b, 1); Snd32(&b, w[k].rate); Snd32(&b, w[k].rate * 2); Snd16(&b, 2); Snd16(&b, 16);
        Snd16(&b, 6); Snd16(&b, 16); Snd32(&b, 0x4101);
        SndPut(&b, "data", 4); Snd32(&b, w[k].bytes); SndPut(&b, w[k].pcm, w[k].bytes);
    }
    SndClose(&b, c);
    c = SndOpen(&b, "HIRC"); Snd32(&b, 2 + 3 * SND_N);
    const float r = c_gunHeard / 4;   /* the curves end at 4 m in the game's own: full to 5% of the reach, half at 20% */
    o = SndObj(&b, 14, att); SndHex(&b, "0100000100fffffffffefefefefefefefefefefefe0202"); Snd16(&b, 4);
    SndF(&b, 0); SndF(&b, 0); Snd32(&b, 9); SndF(&b, .2f * r); SndF(&b, 0); Snd32(&b, 2);
    SndF(&b, .8f * r); SndF(&b, -.499f); Snd32(&b, 1); SndF(&b, 4 * r); SndF(&b, -1); Snd32(&b, 4);
    SndHex(&b, "02"); Snd16(&b, 3); SndF(&b, 0); SndF(&b, -.29205f); Snd32(&b, 5); SndF(&b, .4f * r); SndF(&b, 0); Snd32(&b, 5);
    SndF(&b, 4 * r); SndF(&b, -1); Snd32(&b, 4); Snd16(&b, 0); SndClose(&b, o);
    for (int i = 0; i < SND_N; i++)
    {
        int k = os[i];
        o = SndObj(&b, 2, sound[k]); SndHex(&b, "0100010000"); Snd32(&b, media[k]); Snd32(&b, SndId("cache", k)); Snd32(&b, len[k]);
        SndHex(&b, "0000000000"); Snd32(&b, SND_BUS); Snd32(&b, mix); SndHex(&b, "00000000000000000000010000030000000000"); SndClose(&b, o);
    }
    o = SndObj(&b, 7, mix); Snd32(&b, 0); Snd32(&b, SND_BUS); Snd32(&b, 0); SndHex(&b, "0003061e4b0000000000000000"); Snd32(&b, att);
    SndHex(&b, "0003090000000000000100000008000001000a4595460002064624750b0002000000000000000000040000000000c8420000c84204000000");
    Snd32(&b, SND_N);
    for (int i = 0; i < SND_N; i++) Snd32(&b, sound[os[i]]);
    SndClose(&b, o);
    for (int k = 0; k < SND_N; k++) { o = SndObj(&b, 3, SndId("action", k)); SndHex(&b, "0304"); Snd32(&b, sound[k]); SndHex(&b, "000000042a3264c100000000"); SndClose(&b, o); }
    for (int k = 0; k < SND_N; k++) { o = SndObj(&b, 4, SndId("event", k)); SndHex(&b, "01"); Snd32(&b, SndId("action", k)); SndClose(&b, o); }
    SndClose(&b, c);
    if (b.bad) { _aligned_free(b.p); return NULL; }
    *size = (uint32_t)b.n;
    return b.p;
}
/* once, with her there: 1 her gun has sounds of its own */
static int SndReady(void)
{
    if (g_snd.state || c_gunVolume <= 0) return g_snd.state > 0;
    HMODULE m = GetModuleHandleA("wwise_pluginw64_release.dll");
    int (*load)(const void*, uint32_t, uint32_t*, uint32_t*), (*reg)(uint64_t);
    uint8_t (*up)(void);
    SndWav w[SND_N] = {{0}};
    int got = m != NULL;
    g_snd.state = -1;
#define SND_GET(to, name) do { void* p = m ? (void*)GetProcAddress(m, name) : NULL; memcpy(&to, &p, sizeof p); got &= p != NULL; } while (0)
    SND_GET(load, "?LoadBankMemoryCopy@SoundEngine@AK@@YA?AW4AKRESULT@@PEBXIAEAI1@Z");
    SND_GET(reg, "?RegisterGameObj@SoundEngine@AK@@YA?AW4AKRESULT@@_K@Z");
    SND_GET(up, "?IsInitialized@SoundEngine@AK@@YA_NXZ");
    SND_GET(s_sndAt, "?SetPosition@SoundEngine@AK@@YA?AW4AKRESULT@@_KAEBVAkWorldTransform@@W4AkSetPositionFlags@@@Z");
    SND_GET(s_sndLevel, "?SetGameObjectOutputBusVolume@SoundEngine@AK@@YA?AW4AKRESULT@@_K0M@Z");
    SND_GET(s_sndStop, "?StopPlayingID@SoundEngine@AK@@YAXIHW4AkCurveInterpolation@@@Z");
    SND_GET(s_sndPost, "?PostEvent@SoundEngine@AK@@YAII_KIP6AXW4AkCallbackType@@PEAUAkCallbackInfo@@@ZPEAXIPEAUAkExternalSourceInfo@@I@Z");
#undef SND_GET
    if (!got || !up()) { Log("her gun's sounds: the game's sound engine was not found; the MG-43's play"); return 0; }
    for (int k = 0; k < SND_N && got; k++)
    {
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s\\sounds\\gun%d_%s.wav", hf->mod_folder(self), k / 2 + 1, k & 1 ? "end" : "long");
        got = SndRead(path, &w[k]);
        if (!got) Log("her gun's sounds: no 16 bit, one-channel WAV at %s; the MG-43's play", path);
        else if (!(k & 1)) g_snd.long_[k / 2] = (float)w[k].bytes / 2 / (float)w[k].rate;
    }
    uint32_t size = 0, id = 0, type = 0;
    uint8_t* bank = got ? SndBank(w, &size) : NULL;
    int res = bank ? load(bank, size, &id, &type) : 0;   /* the engine keeps a copy of its own */
    if (bank) _aligned_free(bank);
    for (int k = 0; k < SND_N; k++) free(w[k].file);
    if (got) Log("her gun's sounds: a bank of %u bytes, %s (result %d)", size, res == 1 || res == 0x45 ? "loaded" : "refused: the MG-43's play", res);
    if (res != 1 && res != 0x45) return 0;   /* 0x45: there already, from before a reload */
    reg(SND_OBJECT);
    s_sndLevel(SND_OBJECT, ~0ull, SND_LEVEL * c_gunVolume);
    g_snd.state = 1;
    return 1;
}
static void SndMove(const float p[3])
{
    SndPlace t = {{0, 0, 1}, {0, 1, 0}, {p[0], p[2], p[1]}};   /* the engine's axes: x, height, y */
    s_sndAt(SND_OBJECT, &t, 3);
}
static void SndBurst(void)
{
    uint32_t was = g_snd.playing;
    g_snd.playing = s_sndPost(SndId("event", 2 * g_snd.gun), SND_OBJECT, 0, NULL, NULL, 0, NULL, 0);
    g_snd.began = g_now;
    if (was) s_sndStop(was, 150, 4);
}
/* a round of hers left at `p`; gun: the one of its volley */
static void SndRound(const float p[3], int gun)
{
    g_snd.round = g_now;
    SndMove(p);
    if (g_snd.playing && gun == g_snd.gun) return;
    g_snd.gun = gun;
    SndBurst();
}
/* each frame: the sound stays at her gun (NULL: unknown now), and ends once the volley has (firing: it goes on) */
static void SndFrame(const float* p, int firing)
{
    if (g_snd.state <= 0) return;
    if (p && (g_snd.playing || g_now < g_snd.until)) SndMove(p);
    if (!g_snd.playing) return;
    if (!firing && g_now - g_snd.round > 0.06)
    {
        s_sndStop(g_snd.playing, SND_FADE, 4);
        g_snd.playing = 0;
        g_snd.until = g_now + 2;
        s_sndPost(SndId("event", 2 * g_snd.gun + 1), SND_OBJECT, 0, NULL, NULL, 0, NULL, 0);
    }
    else if (g_now - g_snd.began > g_snd.long_[g_snd.gun] - 0.3) SndBurst();   /* a burst longer than the recording */
}
static void SndQuiet(void) { if (g_snd.playing && s_sndStop) s_sndStop(g_snd.playing, 200, 4); g_snd.playing = 0; }
