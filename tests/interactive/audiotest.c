/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/audio.h>
#include <agon/mos.h>
#include <agon/vdp.h>
#include <string.h>

enum { TONE, HOLD, NOISE, SWEEP, PULSE };
static av_audio_voice voices[] = {
    {.channel = 4, .wave = AV_AUDIO_SQUARE},
    {.channel = 5, .wave = AV_AUDIO_TRIANGLE},
    {.channel = 6, .wave = AV_AUDIO_NOISE},
    {.channel = 7, .wave = AV_AUDIO_SAW},
    {.channel = 8, .wave = AV_AUDIO_SQUARE}
};

static bool configure(av_audio *a)
{
    static const uint8_t adsr[] = {AV_AUDIO_ADSR(7, 10, 90, 60, 180)};
    static const uint8_t sweep[] = {
        AV_AUDIO_HEADER(7, 7), 1, 2, 0, AV_AUDIO_LE(8),
        AV_AUDIO_LE(12), AV_AUDIO_LE(30), AV_AUDIO_LE(-12), AV_AUDIO_LE(30)
    };
    static const uint8_t duty[] = {AV_AUDIO_HEADER(8, 14), 0, 48};
    static const uint8_t pulse[] = {
        AV_AUDIO_HEADER(8, 6), 2, 6,
        127,0,0, 127,100,0, 0,0,0, 0,100,0, 127,0,0, 127,100,0, 0,0
    };
    static const uint8_t rate[] = {AV_AUDIO_HEADER(8, 13), AV_AUDIO_LE(16311)};
    return av_audio_config(a, adsr, sizeof adsr) && av_audio_config(a, sweep, sizeof sweep) &&
           av_audio_config(a, rate, sizeof rate) && av_audio_config(a, duty, sizeof duty) &&
           av_audio_config(a, pulse, sizeof pulse);
}

static const char menu[] =
    "\014AGONVEC AUDIO  /  CHANNELS 4-8\r\n\r\n"
    "4    1 Square  2 Triangle 3 Saw 4 Sine\r\n"
    "5    C Continuous triangle on/off\r\n"
    "     F Frequency    V Volume\r\n"
    "6    5 Noise        6 VIC noise\r\n"
    "7    7 Sweep + ADSR\r\n"
    "8    8 Pulse + stepped volume\r\n"
    "4/7/8  9 Together\r\n\r\n"
    "S Stop all   M Mute/unmute   ESC Exit\r\n";

static void digits(char *p, unsigned value)
{
    p[0] = '0' + value / 100;
    p[1] = '0' + value / 10 % 10;
    p[2] = '0' + value % 10;
}

static bool show(av_audio *a, const char *action, unsigned hz, unsigned volume)
{
    char line[] = "\037\000\0145: OFF  000 Hz   Volume 000\r\n"
                  "Audio: ON   \r\nLast:                       \r\n";
    if (voices[HOLD].level) memcpy(line + 6, "ON ", 3);
    digits(line + 11, hz);
    digits(line + 27, volume);
    if (a->status == AV_AUDIO_MUTED) memcpy(line + 39, "MUTED", 5);
    memcpy(line + 52, action, strlen(action));
    return av_vdp_send(a->vdp, (const uint8_t *)line, sizeof line - 1);
}

static const char *run(av_audio *a)
{
    static const char *const names[] = {"Square", "Triangle", "Saw", "Sine"};
    unsigned hz = 220, volume = 24;
    if (!configure(a)) return "Envelope or generator setup failed";
    if (!av_vdp_send(a->vdp, (const uint8_t *)menu, sizeof menu - 1) ||
        !show(a, "Ready", hz, volume)) return "Display failed";
    uint8_t previous = 0;
    for (;;) {
        uint8_t key = vdp_getKeyCode();
        if (key == previous) continue;
        previous = key;
        if (key == 27) return NULL;
        if (key >= 'a' && key <= 'z') key -= 'a' - 'A';
        bool ok;
        const char *action;
        if (key == 'M') {
            ok = av_audio_mute(a, a->status != AV_AUDIO_MUTED);
            action = a->status == AV_AUDIO_MUTED ? "Muted" : "Ready";
        } else if (a->status == AV_AUDIO_MUTED) continue;
        else if (key >= '1' && key <= '4') {
            unsigned wave = key - '1';
            ok = av_audio_wave(a, TONE, wave) && av_audio_play(a, TONE, 32, 440, 300);
            action = names[wave];
        } else if (key == '5' || key == '6') {
            bool vic = key == '6';
            ok = av_audio_wave(a, NOISE, vic ? AV_AUDIO_VIC_NOISE : AV_AUDIO_NOISE) &&
                 av_audio_play(a, NOISE, 32, vic ? 76 : 0, 400);
            action = vic ? "VIC noise" : "Noise";
        } else if (key == '7') {
            ok = av_audio_play(a, SWEEP, 32, 220, 500);
            action = "Sweep + ADSR";
        } else if (key == '8') {
            ok = av_audio_play(a, PULSE, 24, 660, 300);
            action = "Double pulse";
        } else if (key == '9') {
            ok = av_audio_play(a, TONE, 18, 330, 700) &&
                 av_audio_play(a, SWEEP, 18, 220, 500) &&
                 av_audio_play(a, PULSE, 14, 660, 300);
            action = "Channels 4/7/8";
        } else if (key == 'C') {
            ok = voices[HOLD].level ? av_audio_stop(a, HOLD) :
                 av_audio_play(a, HOLD, volume, hz, AV_AUDIO_FOREVER);
            action = voices[HOLD].level ? "Continuous" : "Channel 5 off";
        } else if (key == 'F') {
            hz = hz == 880 ? 110 : hz * 2;
            ok = av_audio_frequency(a, HOLD, hz);
            action = "Frequency";
        } else if (key == 'V') {
            volume = volume == 48 ? 8 : volume + 8;
            ok = av_audio_volume(a, HOLD, volume);
            action = "Volume";
        } else if (key == 'S') {
            ok = av_audio_stop_all(a);
            action = "Stopped";
        } else continue;
        if (!ok || !av_audio_flush(a) || !show(a, action, hz, volume)) return "Output failed";
    }
}

int main(void)
{
    av_vdp v;
    av_audio a = {0};
    uint8_t wire[45];
    av_vdp_init(&v);
    const char *error = av_audio_init(&a, &v, voices, sizeof voices / sizeof *voices,
                                     wire, sizeof wire) ? run(&a) : "Channel setup failed";
    if (!av_audio_release(&a) && !error) error = "Audio release failed";
    mos_putstring(error ? error : "Audio stopped; channels released");
    mos_putstring("\r\n");
    return 0;
}
