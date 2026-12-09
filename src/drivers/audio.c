#include "io.h"
#include "time.h"
#include "lib/stdint.h"

#define PIT_FREQ    1193182
#define NOTE_GAP_MS 20
#define E8 300

static const uint32_t base_centihz[12] = {
    26163,  /* C  */
    27718,  /* C# */
    29366,  /* D  */
    31113,  /* D# */
    32963,  /* E  */
    34923,  /* F  */
    36999,  /* F# */
    39200,  /* G  */
    41530,  /* G# */
    44000,  /* A  */
    46616,  /* A# */
    49388   /* B  */
};

typedef struct {
    const char *note;
    uint32_t duration;
} music_note_t;

static const music_note_t melody[] = {
    {"B4",  E8}, {"G#4", E8}, {"F#4", E8}, {"E4",  E8}, {"F#4", E8}, {"G#4", E8},
    {"B4",  E8}, {"G#4", E8}, {"F#4", E8}, {"E4",  E8}, {"F#4", E8}, {"G#4", E8},
    {"F#4", E8 * 3},
    {"R",   E8},

    {"G#4", E8}, {"B4",  E8}, {"G#4", E8}, {"B4",  E8}, {"C#5", E8}, {"G#4", E8},
    {"C#5", E8}, {"D#5", E8}, {"B4",  E8}, {"G#4", E8},
    {"F#4", E8 * 3},
    {"R",   E8},

    {"B4",  E8}, {"G#4", E8}, {"F#4", E8}, {"E4",  E8}, {"F#4", E8}, {"G#4", E8},
    {"B4",  E8}, {"G#4", E8}, {"F#4", E8}, {"E4",  E8}, {"F#4", E8}, {"G#4", E8},
    {"F#4", E8 * 3},
    {"R",   E8},

    {"G#4", E8}, {"B4",  E8}, {"G#4", E8}, {"B4",  E8}, {"C#5", E8}, {"G#4", E8},
    {"C#5", E8}, {"B4",  E8}, {"G#4", E8}, {"F#4", E8},
    {"E4",  E8 * 4},
};

static int note_is_rest(const char *s) {
    if (!s || !s[0]) return 0;
    char c = s[0];
    return c == 'R' || c == 'r' || c == 'P' || c == 'p' || c == '-';
}

uint32_t note_frequency(const char *s) {
    if (!s || !s[0]) return 0;

    char c = s[0];
    if (c >= 'a' && c <= 'g') c -= 'a' - 'A';

    int semitone;
    switch (c) {
        case 'C': semitone = 0;  break;
        case 'D': semitone = 2;  break;
        case 'E': semitone = 4;  break;
        case 'F': semitone = 5;  break;
        case 'G': semitone = 7;  break;
        case 'A': semitone = 9;  break;
        case 'B': semitone = 11; break;
        default:  return 0;
    }
    s++;

    while (*s == '#' || *s == 'b') {
        semitone += (*s == '#') ? 1 : -1;
        s++;
    }

    int octave = 4;
    if (*s) {
        if (*s < '0' || *s > '8') return 0;
        octave = *s - '0';
        s++;
    }
    if (*s) return 0;

    int n = octave * 12 + semitone;
    if (n < 0 || n > 8 * 12 + 11) return 0;

    int oct = n / 12;
    int idx = n % 12;
    int shift = oct - 4;

    uint32_t hz;
    if (shift >= 0) {
        hz = ((base_centihz[idx] << shift) + 50) / 100;
    } else {
        uint32_t den = 100u << (-shift);
        hz = (base_centihz[idx] + den / 2) / den;
    }
    return hz;
}

static void speaker_off(void) {
    outb(0x61, inb(0x61) & 0xFC);
}

void beep(uint32_t frequency, uint32_t ms) {
    uint32_t div = 0;
    if (frequency != 0 && frequency <= PIT_FREQ)
        div = PIT_FREQ / frequency;

    if (div == 0 || div > 0xFFFF) {
        speaker_off();
        sleep(ms);
        return;
    }

    uint32_t gap = (ms > NOTE_GAP_MS * 2) ? NOTE_GAP_MS : 0;

    outb(0x43, 0xB6);
    outb(0x42, (uint8_t)div);
    outb(0x42, (uint8_t)(div >> 8));
    outb(0x61, inb(0x61) | 3);

    sleep(ms - gap);
    speaker_off();
    if (gap) sleep(gap);
}

void play_melody(void) {
    for (uint32_t i = 0; i < sizeof(melody) / sizeof(melody[0]); i++) {
        if (note_is_rest(melody[i].note))
            beep(0, melody[i].duration);
        else
            beep(note_frequency(melody[i].note), melody[i].duration);
    }
}
