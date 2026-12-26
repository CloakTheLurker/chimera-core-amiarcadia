/* platform.c - AmiArcadia: the Chimera platform layer for the
 * WinArcadia/DroidArcadia
 * console engine (extern/amiarcadia, pinned - see extern/UPSTREAM.md).
 *
 * This file takes the place of upstream's android.c: it defines the
 * globals and machine glue the engine files (2650.c, arcadia.c, pvi.c,
 * interton.c) import from it - the machine table, margins, reset,
 * ROM loading by memmap, the pixel sinks, and the sound latch - minus
 * everything this core does not ship: the Android/JNI front end, the
 * libretro glue, NES-style overlays and hi-scores, RetroAchievements,
 * trainers (patchrom is not called), demultiplexing/dejitter display
 * tricks (forced off at load), the Elektor machine and the Zaccaria /
 * Kitronix coin-ops (their files are not compiled; see patches/).
 *
 * Sound is integer here, unlike upstream's float generators: the tone
 * and noise dividers step by cycle time (pixels, 4 a CPU cycle) and
 * samples are emitted at 32,768 Hz with exact integer accumulators,
 * so the native and sandbox builds agree bit for bit.
 *
 * SPDX-License-Identifier: MIT (this file); engine files keep
 * upstream's terms (see licenses/). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <emulibc.h>

#include "da.h"
#include "engine.h"
#include "games.h"

/* ---- the picture sinks -------------------------------------------------
 * Upstream draws into screen[][] (colour indices) during the raster;
 * the BGRA conversion in cinterface.cpp reads it at the frame's end.
 * ECL_INVISIBLE: in no savestate, made afresh every frame. */
ECL_INVISIBLE ASCREEN screen[MAXBOXWIDTH][MAXBOXHEIGHT];
ECL_INVISIBLE UBYTE fgtable[BOXHEIGHT][BOXWIDTH];
ECL_INVISIBLE UWORD g_da_display[MAXBOXWIDTH * MAXBOXHEIGHT];
UWORD *display = g_da_display;

/* ---- upstream globals this file defines -------------------------------- */
/* globals defined by the engine files themselves */
IMPORT int frac[4];
IMPORT int table_size_2650[256];
IMPORT UWORD mirror_r[32768];
IMPORT ULONG cycles_2650;
IMPORT UBYTE memory[32768];
IMPORT UBYTE memflags[32768];
IMPORT int interrupt_2650;
IMPORT int slice_2650;
IMPORT UBYTE r[7];
IMPORT UWORD ras[8];
IMPORT UBYTE psu, psl;
IMPORT UWORD iar;
IMPORT int udgflip;
IMPORT ULONG fractionator;
IMPORT int flagline;
IMPORT int darkenbg;
EXPORT int absxmin, absxmax, absymin, absymax;
EXPORT int colourset;
EXPORT int console_start, console_a, console_b, console_reset;
EXPORT int cpl, cpux, cpuy;
EXPORT int dejitter;
EXPORT int demultiplex;
EXPORT int firstrow, lastrow;
EXPORT int game;
EXPORT int hidetop;
EXPORT int linebased;
EXPORT int machine = ARCADIA;
EXPORT int memmap = MEMMAP_ARCADIA;
EXPORT int n1, n2, n3, n4;
EXPORT int nextinst;
EXPORT int offset;
EXPORT int p1bgcol[4], p2bgcol[4];
EXPORT int p1sprcol[6], p2sprcol[6];
EXPORT int p1rumble, p2rumble;
EXPORT int ppc;
EXPORT int psgbase;
EXPORT int elektor_biosver = ELEKTOR_PHILIPS;
EXPORT UBYTE startaddr_h, startaddr_l;
EXPORT int pvibase;
EXPORT int romsize;
IMPORT int spriteflip;
IMPORT int spriteflips;
EXPORT int swapped;
EXPORT int udgflips;
EXPORT int undither;
EXPORT int useff = TRUE;
EXPORT int whichgame = -1;
EXPORT int filesize;
EXPORT ULONG collisions = TRUE;
EXPORT ULONG frames;
EXPORT ULONG hinput[2];
EXPORT ULONG oldcycles;
EXPORT ULONG region = REGION_NTSC;
EXPORT ULONG sound = TRUE;
EXPORT UBYTE hx[2], hy[2];
EXPORT UBYTE *IOBuffer;
EXPORT int serializemode;
EXPORT int bangercharging;
EXPORT ULONG bangfrom;
EXPORT float dividend;
EXPORT int drawcorners;
EXPORT UWORD guestpitch[GUESTCHANNELS];

/* asked-for report of input reads (lag), in guest memory like the rest;
 * the callback pointer is the exception: invisible, in no savestate. */
int g_da_input_read;
ECL_INVISIBLE static void (*g_da_input_poll_fn)(void);

void da_set_input_poll_callback(void (*fn)(void)) { g_da_input_poll_fn = fn; }
int da_input_was_read(void) { return g_da_input_read; }

void da_input_poll(int address)
{
	int hit = 0;
	if (machine == ARCADIA)
	{
		if ((address >= 0x1900 && address <= 0x1908) || address == 0x19FE || address == 0x19FF)
			hit = 1;
	}
	else
	{
		if ((address >= 0x1E88 && address <= 0x1E8E) || address == 0x1FCC || address == 0x1FCD)
			hit = 1;
	}
	if (hit)
	{
		g_da_input_read = 1;
		if (g_da_input_poll_fn) g_da_input_poll_fn();
	}
}

void da_input_poll_sense(void)
{
	g_da_input_read = 1;
	if (g_da_input_poll_fn) g_da_input_poll_fn();
}

/* ---- deterministic randomiser ($1FFF on the VC 4000) ------------------- */
static unsigned long g_da_rand_state = 0x12345678UL;
UBYTE da_random_byte(void)
{
	g_da_rand_state = g_da_rand_state * 1103515245UL + 12345UL;
	return (UBYTE)((g_da_rand_state >> 16) & 0xFF);
}

/* ---- machines table (da.h MACHINES is 3; the Elektor row is upstream's
 * own, MEMMAP_F expanded default) ----------------------------------------- */
EXPORT struct MachineStruct machines[MACHINES] =
{
	{ 0, 0, MEMMAP_ARCADIA, REGION_NTSC, 48, 0xFF, 5, 0.0, 0, 0, { 1, 112, 254 }, 0, FALSE, { "START", "A", "B", "RESET" }, 51 },
	{ 0, 0, MEMMAP_D, REGION_PAL, 40, 0, 5, 0.0, 1, 0, { 1, 112, 225 }, 0x1F00, FALSE, { "START", "SELECT", "-", "RESET" }, 0 },
	{ 0, 0, MEMMAP_F, REGION_PAL, 36, 0, 5, 0.0, 1, 0, { 1, 111, 225 }, 0x1F00, FALSE, { "START", "UC", "LC", "RESET" }, 0 },
};

/* ---- pixel sinks (upstream's, minus its GUI display[] painters) ------- */
EXPORT void changepixel(int x, int y, int colour)
{
	if (x >= 0 && x < MAXBOXWIDTH && y >= 0 && y < MAXBOXHEIGHT)
	{
		screen[x][y] = (UBYTE)colour;
		if (x < BOXWIDTH && y < BOXHEIGHT) fgtable[y][x] = 1;
	}
}

EXPORT void changebgpixel(int x, int y, int colour)
{
	if (x >= 0 && x < MAXBOXWIDTH && y >= 0 && y < MAXBOXHEIGHT)
	{
		screen[x][y] = (UBYTE)colour;
		if (x < BOXWIDTH && y < BOXHEIGHT) fgtable[y][x] = 0;
	}
}

/* ---- serialise byte (ROM load path only, read mode) -------------------- */
EXPORT void serialize_byte(UBYTE *ptr)
{
	if (serializemode == SERIALIZE_READ)
		*ptr = IOBuffer[offset++];
	else
		IOBuffer[offset++] = *ptr;
}

/* ---- ports: no console wires the 2650's I/O ports ---------------------- */
UBYTE readport(int port) { (void)port; return 0xFF; }
void writeport(int port, UBYTE data) { (void)port; (void)data; }

void set_cpl(int newcpl)
{
	cpl = newcpl;
	switch (cpl % 4)
	{
	case 0: frac[0] = frac[1] = frac[2] = frac[3] = cpl / 4; break;
	case 1: frac[0] = frac[1] = frac[3] = cpl / 4; frac[2] = (cpl / 4) + 1; break;
	case 2: frac[0] = frac[2] = cpl / 4; frac[1] = frac[3] = (cpl / 4) + 1; break;
	default: frac[0] = cpl / 4; frac[1] = frac[2] = frac[3] = (cpl / 4) + 1; break;
	}
}

/* ---- margins (upstream update_margins, console machines only) ---------- */
static void da_update_margins(void)
{
	if (region == REGION_PAL)
	{
		n1 = 43; n2 = 177; n3 = 312; n4 = 6;
		machines[machine].cpf = 17706.0;
		dividend = 7812.5f;
		hidetop = 0;
		machines[ARCADIA].height = machines[INTERTON].height = machines[ELEKTOR].height = 269;
	}
	else
	{
		n1 = 20; n2 = 141; n3 = 262; n4 = 10;
		machines[machine].cpf = 14868.5;
		dividend = 7884.5f;
		hidetop = 8;
		machines[ARCADIA].height = machines[INTERTON].height = machines[ELEKTOR].height = 226;
	}
	machines[ARCADIA].width = machines[INTERTON].width = machines[ELEKTOR].width = 164;
	if (machine == ARCADIA)
	{
		absxmin = UVI_HIDELEFT + USG_XMARGIN;
		absymin = hidetop + USG_YMARGIN;
	}
	else
	{
		absxmin = PVI_HIDELEFT + USG_XMARGIN;
		absymin = hidetop + USG_YMARGIN;
	}
	absxmax = absxmin + machines[machine].width - 1;
	absymax = absymin + machines[machine].height - 1;
}

/* ---- the CRC32 upstream's autosense uses ------------------------------- */
static ULONG da_crc_table[256];
static int da_crc_ready;
static ULONG da_crc32_of(const unsigned char *data, int size)
{
	int i, j;
	ULONG crc;
	if (!da_crc_ready)
	{
		for (i = 0; i < 256; i++)
		{
			crc = (ULONG)i;
			for (j = 8; j > 0; j--)
				crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320UL : crc >> 1;
			da_crc_table[i] = crc;
		}
		da_crc_ready = 1;
	}
	crc = 0xFFFFFFFFUL;
	for (i = 0; i < size; i++)
		crc = ((crc >> 8) & 0x00FFFFFFUL) ^ da_crc_table[(crc ^ data[i]) & 0xFF];
	return crc ^ 0xFFFFFFFFUL;
}

/* ---- sound --------------------------------------------------------------
 * Integer tone+noise at 32,768 Hz. The dividers count pixels (4 a CPU
 * cycle): tone flips and the noise LFSR steps every (pitch+1) lines of
 * 227 pixels, giving upstream's dividend/(pitch+1) Hz with
 * dividend = pixelclock/454 per region (7884.5 NTSC, 7812.5 PAL, the
 * exact halves of the line rates). Samples are emitted by an exact
 * accumulator against the pixel clock. */
#define DA_SND_MAX 4096
int16_t g_da_audio[DA_SND_MAX * 2];
int g_da_audio_samples;

static unsigned long g_snd_last_cycle;
static int g_snd_pitch;
static int g_snd_tone_vol, g_snd_noise_vol; /* 0..7 Arcadia, 0..15 VC4000 */
static int g_snd_tone_on, g_snd_noise_on;
static int g_snd_tone_level = 1;
static unsigned g_snd_lfsr = 0xF0;
static unsigned long g_snd_tone_remain_pix; /* pixels to next flip/step */
static unsigned long long g_snd_sample_acc; /* pixels * 32768 accumulated */
static int g_snd_lowpass_on = 1;
static int g_snd_lp_state;
static int g_snd_banger; /* VC4000 explosion bit held */
static unsigned long g_snd_bang_from;

/* Elektor expanded (MEMMAP_F) AY-3-8910 pair, as integer square waves.
 * Upstream voices each of the 6 tone and 6 noise channels at
 * 110837/pitch Hz with 4-bit volumes (envelope bit reads as full,
 * exactly upstream's approximation); the noise voices share the one
 * LFSR, stepped at each voice's own rate. Silent when the machine is
 * not Elektor-expanded. */
#define DA_PSG_CHANS 6
static int g_psg_tone_pitch[DA_PSG_CHANS];
static int g_psg_tone_vol[DA_PSG_CHANS];
static int g_psg_tone_on[DA_PSG_CHANS];
static int g_psg_tone_level[DA_PSG_CHANS];
static unsigned long g_psg_tone_remain[DA_PSG_CHANS];
static int g_psg_noise_pitch[DA_PSG_CHANS];
static int g_psg_noise_vol[DA_PSG_CHANS];
static int g_psg_noise_on[DA_PSG_CHANS];
static unsigned long g_psg_noise_remain[DA_PSG_CHANS];

void da_sound_set_lowpass(int on) { g_snd_lowpass_on = on; g_snd_lp_state = 0; }

static signed long g_snd_pixclock; /* 3579545 NTSC, 3546895 PAL */

static void da_snd_emit(void)
{
	long tone = 0, noise = 0, v;
	if (g_snd_tone_on && g_snd_tone_vol)
	{
		long amp = (machine == ARCADIA) ? (long)(g_snd_tone_vol * 4681 / 2)
			: (long)(g_snd_tone_vol * 2184 / 2);
		tone = g_snd_tone_level * amp;
	}
	if (g_snd_noise_on && g_snd_noise_vol)
	{
		long amp = (machine == ARCADIA) ? (long)(g_snd_noise_vol * 4681 / 2)
			: (long)(g_snd_noise_vol * 2184 / 2);
		noise = ((g_snd_lfsr & 1) ? amp : -amp);
	}
	if (machine != ARCADIA && g_snd_banger && (cycles_2650 - g_snd_bang_from) >= 7500 && g_snd_tone_vol)
	{
		/* explosion approximation: shaped noise while the effects
		 * bit has been held (upstream plays a sampled burst on the
		 * falling edge instead; see docs/SCOPE.md) */
		noise += (g_snd_lfsr & 1) ? g_snd_tone_vol * 1092 : -(g_snd_tone_vol * 1092);
	}
	if (machine == ELEKTOR && memmap == MEMMAP_F)
	{
		int c;
		for (c = 0; c < DA_PSG_CHANS; c++)
		{
			if (g_psg_tone_on[c] && g_psg_tone_vol[c])
				tone += g_psg_tone_level[c] * (long)(g_psg_tone_vol[c] * 1092);
			if (g_psg_noise_on[c] && g_psg_noise_vol[c])
			{
				long amp = (long)(g_psg_noise_vol[c] * 1092);
				noise += (g_snd_lfsr & 1) ? amp : -amp;
			}
		}
	}
	v = tone + noise;
	if (v > 32767) v = 32767;
	if (v < -32767) v = -32767;
	if (g_snd_lowpass_on)
	{
		/* one-pole integer low-pass, about 1.5 kHz at 32,768 Hz */
		g_snd_lp_state += (int)((v - g_snd_lp_state) / 8);
		v = g_snd_lp_state;
	}
	if (g_da_audio_samples < DA_SND_MAX)
	{
		g_da_audio[g_da_audio_samples * 2] = (int16_t)v;
		g_da_audio[g_da_audio_samples * 2 + 1] = (int16_t)v;
		g_da_audio_samples++;
	}
}

static void da_snd_step_lfsr(void)
{
	unsigned newbit = ((g_snd_lfsr & 1) ^ ((g_snd_lfsr & 0x10) ? 1 : 0));
	g_snd_lfsr >>= 1;
	if (newbit) g_snd_lfsr |= 0x100;
}

static void da_snd_advance_cycles(unsigned long cycles)
{
	unsigned long long pix = (unsigned long long)cycles * 4ULL;
	unsigned long half = (unsigned long)(g_snd_pitch + 1) * 227UL;
	if (!g_snd_pixclock)
		g_snd_pixclock = (region == REGION_PAL) ? 3546895L : 3579545L;
	if (g_snd_tone_remain_pix == 0)
		g_snd_tone_remain_pix = half;
	while (pix)
	{
		unsigned long long chunk = pix;
		int c;
		if (chunk > g_snd_tone_remain_pix) chunk = g_snd_tone_remain_pix;
		if (machine == ELEKTOR && memmap == MEMMAP_F)
		{
			for (c = 0; c < DA_PSG_CHANS; c++)
			{
				if ((g_psg_tone_on[c] || g_psg_noise_on[c]) && g_psg_tone_remain[c] && chunk > g_psg_tone_remain[c])
					chunk = g_psg_tone_remain[c];
				if (g_psg_noise_on[c] && g_psg_noise_remain[c] && chunk > g_psg_noise_remain[c])
					chunk = g_psg_noise_remain[c];
			}
		}
		/* pixels to the next sample boundary (ceil) */
		{
			unsigned long long need = (unsigned long long)g_snd_pixclock - g_snd_sample_acc;
			unsigned long long tosample = (need + 32767ULL) / 32768ULL;
			if (chunk > tosample) chunk = tosample;
		}
		if (chunk == 0) chunk = 1;
		pix -= chunk;
		g_snd_tone_remain_pix -= (unsigned long)chunk;
		if (machine == ELEKTOR && memmap == MEMMAP_F)
		{
			for (c = 0; c < DA_PSG_CHANS; c++)
			{
				if (g_psg_tone_on[c] && g_psg_tone_remain[c])
					g_psg_tone_remain[c] -= (unsigned long)chunk;
				if (g_psg_noise_on[c] && g_psg_noise_remain[c])
					g_psg_noise_remain[c] -= (unsigned long)chunk;
			}
		}
		g_snd_sample_acc += chunk * 32768ULL;
		while (g_snd_sample_acc >= (unsigned long long)g_snd_pixclock)
		{
			g_snd_sample_acc -= (unsigned long long)g_snd_pixclock;
			da_snd_emit();
		}
		if (g_snd_tone_remain_pix == 0)
		{
			g_snd_tone_level = -g_snd_tone_level;
			da_snd_step_lfsr();
			g_snd_tone_remain_pix = half;
		}
		if (machine == ELEKTOR && memmap == MEMMAP_F)
		{
			for (c = 0; c < DA_PSG_CHANS; c++)
			{
				if (g_psg_tone_on[c] && g_psg_tone_remain[c] == 0)
				{
					g_psg_tone_level[c] = -g_psg_tone_level[c];
					g_psg_tone_remain[c] = (unsigned long)((unsigned long long)g_snd_pixclock * (unsigned long long)g_psg_tone_pitch[c] / 110837ULL);
					if (g_psg_tone_remain[c] == 0) g_psg_tone_remain[c] = 1;
				}
				if (g_psg_noise_on[c] && g_psg_noise_remain[c] == 0)
				{
					da_snd_step_lfsr();
					g_psg_noise_remain[c] = (unsigned long)((unsigned long long)g_snd_pixclock * (unsigned long long)g_psg_noise_pitch[c] / 110837ULL);
					if (g_psg_noise_remain[c] == 0) g_psg_noise_remain[c] = 1;
				}
			}
		}
	}
}

void da_sound_advance(unsigned long cycles)
{
	da_snd_advance_cycles(cycles);
}

void da_sound_flush(void)
{
	unsigned long now = cycles_2650;
	unsigned long delta = (now >= g_snd_last_cycle) ? (now - g_snd_last_cycle) : 0;
	if (delta) da_snd_advance_cycles(delta);
	g_snd_last_cycle = now;
}

EXPORT void playsound(FLAG force)
{
	unsigned long now = cycles_2650;
	unsigned long delta = (now >= g_snd_last_cycle) ? (now - g_snd_last_cycle) : 0;
	int pitch, tonevol = 0, noisevol = 0, toneon = 0, noiseon = 0;
	(void)force;
	if (delta) da_snd_advance_cycles(delta);
	g_snd_last_cycle = now;
	if (machine == ARCADIA)
	{
		pitch = memory[A_PITCH] & 0x7F;
		if (memory[A_VOLUME] & 0x08) { toneon = 1; tonevol = memory[A_VOLUME] & 0x07; }
		if (memory[A_VOLUME] & 0x10) { noiseon = 1; noisevol = memory[A_VOLUME] & 0x07; }
	}
	else
	{
		pitch = memory[0x1F00 + PVI_PITCH];
		if (memory[IE_NOISE] & 0x04)
		{
			toneon = 1;
			switch (memory[IE_NOISE] & 0xC0)
			{
			case 0xC0: tonevol = 4; break;
			case 0x80: tonevol = 6; break;
			case 0x40: tonevol = 12; break;
			default: tonevol = 15; break;
			}
		}
		if ((memory[IE_NOISE] & 0x08) && pitch)
		{
			noiseon = 1;
			switch (memory[IE_NOISE] & 0xC0)
			{
			case 0xC0: noisevol = 4; break;
			case 0x80: noisevol = 8; break;
			case 0x40: noisevol = 12; break;
			default: noisevol = 15; break;
			}
		}
		if (memory[IE_NOISE] & 0x10)
		{
			if (!g_snd_banger) { g_snd_banger = 1; g_snd_bang_from = now; }
		}
		else
			g_snd_banger = 0;
		if (machine == ELEKTOR && memmap == MEMMAP_F)
		{
			/* AY-3-8910 pair: 3 tone + 3 noise voices each, 110837/pitch Hz,
			 * 4-bit volumes (envelope bit reads as full, as upstream does) */
			static const int tone_lo[6] = { PSG_PITCHA1_L, PSG_PITCHB1_L, PSG_PITCHC1_L, PSG_PITCHA2_L, PSG_PITCHB2_L, PSG_PITCHC2_L };
			static const int tone_hi[6] = { PSG_PITCHA1_H, PSG_PITCHB1_H, PSG_PITCHC1_H, PSG_PITCHA2_H, PSG_PITCHB2_H, PSG_PITCHC2_H };
			static const int tone_mix[6] = { 1, 2, 4, 1, 2, 4 };
			static const int amp_reg[6] = { PSG_AMPLITUDEA1, PSG_AMPLITUDEB1, PSG_AMPLITUDEC1, PSG_AMPLITUDEA2, PSG_AMPLITUDEB2, PSG_AMPLITUDEC2 };
			static const int noise_mix[6] = { 8, 0x10, 0x20, 8, 0x10, 0x20 };
			static const int mixer_reg[6] = { PSG_MIXER1, PSG_MIXER1, PSG_MIXER1, PSG_MIXER2, PSG_MIXER2, PSG_MIXER2 };
			static const int pitchd_reg[6] = { PSG_PITCHD1, PSG_PITCHD1, PSG_PITCHD1, PSG_PITCHD2, PSG_PITCHD2, PSG_PITCHD2 };
			int c;
			for (c = 0; c < DA_PSG_CHANS; c++)
			{
				g_psg_tone_vol[c] = (memory[psgbase + amp_reg[c]] & 0x10) ? 15 : (memory[psgbase + amp_reg[c]] & 0x0F);
				if (!(memory[psgbase + mixer_reg[c]] & tone_mix[c]))
				{
					g_psg_tone_pitch[c] = ((memory[psgbase + tone_hi[c]] & 0x0F) * 256) + memory[psgbase + tone_lo[c]];
					/* upstream voices pitch 0 as 1 rather than dividing by zero */
					if (g_psg_tone_pitch[c] == 0) g_psg_tone_pitch[c] = 1;
					g_psg_tone_on[c] = 1;
				}
				else { g_psg_tone_on[c] = 0; }
				g_psg_noise_vol[c] = g_psg_tone_vol[c];
				if (!(memory[psgbase + mixer_reg[c]] & noise_mix[c]))
				{
					g_psg_noise_pitch[c] = memory[psgbase + pitchd_reg[c]] & 0x1F;
					/* upstream only voices a nonzero noise pitch */
					g_psg_noise_on[c] = g_psg_noise_pitch[c] ? 1 : 0;
				}
				else { g_psg_noise_on[c] = 0; }
			}
		}
		else
		{
			int c;
			for (c = 0; c < DA_PSG_CHANS; c++) g_psg_tone_on[c] = g_psg_noise_on[c] = 0;
		}
	}
	if (pitch != g_snd_pitch)
	{
		/* a pitch change re-arms the divider at the next flip */
		g_snd_tone_remain_pix = 0;
	}
	g_snd_pitch = pitch;
	g_snd_tone_vol = tonevol;
	g_snd_noise_vol = noisevol;
	g_snd_tone_on = toneon;
	g_snd_noise_on = noiseon;
}

static void da_sound_reset(void)
{
	g_snd_last_cycle = 0;
	g_snd_pitch = 0;
	g_snd_tone_vol = g_snd_noise_vol = 0;
	g_snd_tone_on = g_snd_noise_on = 0;
	g_snd_tone_level = 1;
	g_snd_lfsr = 0xF0;
	g_snd_tone_remain_pix = 0;
	g_snd_sample_acc = 0;
	g_snd_lp_state = 0;
	g_snd_banger = 0;
	g_snd_bang_from = 0;
	{
		int c;
		for (c = 0; c < DA_PSG_CHANS; c++)
		{
			g_psg_tone_pitch[c] = g_psg_noise_pitch[c] = 1;
			g_psg_tone_vol[c] = g_psg_noise_vol[c] = 0;
			g_psg_tone_on[c] = g_psg_noise_on[c] = 0;
			g_psg_tone_level[c] = 1;
			g_psg_tone_remain[c] = g_psg_noise_remain[c] = 0;
		}
	}
	g_da_audio_samples = 0;
	g_snd_pixclock = 0;
}

/* ---- reset (upstream engine_reset, console machines only) -------------- */
static void da_engine_reset(void)
{
	int i;
	bangercharging = FALSE;
	interrupt_2650 = FALSE;
	slice_2650 = 0;
	frames = cycles_2650 = oldcycles = nextinst = 0;
	for (i = 0; i <= 6; i++) r[i] = 0;
	for (i = 0; i <= 7; i++) ras[i] = 0;
	psu = psl = 0;
	iar = 0;
	if (machine == ELEKTOR)
	{
		/* upstream monitor entry: a BCTA trampoline at $8BD jumps to the
		 * TVC start address; with no game the monitor idles at $23 */
		if (game)
		{
			memory[0x8B9] = 0x09;
			memory[0x8BA] = 0x03;
			memory[0x8BD] = 0x1F;
			memory[0x8BE] = startaddr_h;
			memory[0x8BF] = startaddr_l;
			iar = 0x8BD;
		}
		else
		{
			iar = 0x23;
		}
		for (i = 0x1D00; i <= 0x1D1F; i++)
			memory[i] = 0;
		if (whichgame != -1 && known[whichgame].hiscore)
			psu |= PSU_II;
		if (whichgame == OMEGALANDINGPOS)
			psl |= PSL_COM;
		playsound(FALSE);
	}
	else if (machine == ARCADIA)
	{
		spriteflip = udgflip = 0;
		fractionator = 0;
		for (i = 0x1800; i <= 0x1FFF; i++) memory[i] = 0;
		for (i = 0x1909; i <= 0x190F; i++) memory[i] = 0xC0;
		for (i = 0x19C0; i <= 0x19F7; i++) memory[i] = 0xFF;
	}
	else
	{
		for (i = 0x1800; i <= 0x1FFF; i++) memory[i] = 0;
		memory[IE_NOISE] = 0x04;
	}
	da_sound_reset();
}

/* ---- load --------------------------------------------------------------- */
EXPORT void arcadia_serializerom(void);
EXPORT void interton_serializerom(void);
EXPORT void arcadia_setmemmap(void);
EXPORT void interton_setmemmap(void);
EXPORT void elektor_setmemmap(void);
EXPORT void uvi(void);
EXPORT void newpvi(void);

int da_load_machine(int whichmachine, int whichmemmap, int whichregion, const unsigned char *rom, int romsize_)
{
	int i, x, y;
	ULONG crc;
	machine = whichmachine;
	region = (ULONG)whichregion;
	memmap = whichmemmap;
	romsize = romsize_;
	filesize = romsize_;
	sound = TRUE;

	/* identify a known cartridge of this machine (memmap only) */
	whichgame = -1;
	crc = da_crc32_of(rom, romsize_);
	for (i = 0; i < KNOWNGAMES; i++)
	{
		if (known[i].size == romsize_ && known[i].crc32 == crc && known[i].machine == machine)
		{
			whichgame = i;
			break;
		}
	}
	if (whichgame >= 0)
		memmap = known[whichgame].memmap;
	else if (whichmemmap >= 0)
		memmap = whichmemmap;
	else if (machine == ARCADIA)
		memmap = MEMMAP_ARCADIA;
	else if (machine == ELEKTOR)
		memmap = MEMMAP_F;
	else if (romsize_ <= 2048)
		memmap = MEMMAP_A;
	else if (romsize_ > 4096)
		memmap = MEMMAP_D;
	else
		memmap = MEMMAP_C;

	/* per-title hardware-visible configure subset (upstream configure):
	 * FLAG-line colour handling, Tetris paddle scale. Display tricks
	 * (demultiplex, dejitter, undither) stay off. */
	flagline = TRUE;
	darkenbg = TRUE;
	ppc = 4;
	set_cpl(227);
	demultiplex = 0;
	spriteflips = 0;
	udgflips = 0;
	undither = FALSE;
	dejitter = FALSE;
	linebased = FALSE;
	drawcorners = FALSE;
	machines[INTERTON].digipos[0] = 1;
	machines[INTERTON].digipos[1] = 112;
	machines[INTERTON].digipos[2] = 225;
	machines[ELEKTOR].digipos[0] = 1;
	machines[ELEKTOR].digipos[1] = 111;
	machines[ELEKTOR].digipos[2] = 225;
	elektor_biosver = ELEKTOR_PHILIPS;
	if (whichgame >= 0)
	{
		if (machine == ARCADIA)
			flagline = known[whichgame].flagline;
		else
			darkenbg = known[whichgame].flagline;
		if (machine == ELEKTOR)
			elektor_biosver = known[whichgame].bios;
		if (whichgame == I_TETRISPOS1 || whichgame == I_TETRISPOS2 || whichgame == I_TETRISPOS3)
		{
			machines[INTERTON].digipos[0] = 0x0C;
			machines[INTERTON].digipos[1] = 0x34;
			machines[INTERTON].digipos[2] = 0x58;
		}
		if (whichgame == ENTERPRISE1POS1 || whichgame == ENTERPRISE1POS2 ||
		    whichgame == HAMISH1POS1 || whichgame == HAMISH1POS2 || whichgame == HAMISH1POS3 ||
		    whichgame == LAUNCHINGPOS1 || whichgame == LAUNCHINGPOS2)
		{
			machines[ELEKTOR].digipos[0] = 0;
			machines[ELEKTOR].digipos[1] = 1;
		}
	}
	colourset = (machine == ARCADIA) ? 0 : 1;

	da_update_margins();

	if (machine == ARCADIA)
		arcadia_setmemmap();
	else if (machine == ELEKTOR)
		elektor_setmemmap();
	else
		interton_setmemmap();

	/* per-title cpl (upstream configure): a known game's own cpl, else
	 * Elektor's 227 over the 226 elektor_setmemmap just set; an unknown
	 * Elektor cassette keeps 226. */
	if (whichgame >= 0)
	{
		if (known[whichgame].cpl)
			set_cpl((int)known[whichgame].cpl);
		else if (machine == ELEKTOR)
			set_cpl(227);
	}

	if (machine == ELEKTOR)
	{
		/* TVC cassette image through upstream's own placement: header
		 * bytes are load address then start address, then the program */
		int loadaddress, i;
		game = TRUE;
		startaddr_h = rom[3];
		startaddr_l = rom[4];
		loadaddress = rom[1] * 256 + rom[2];
		IOBuffer = (UBYTE *)rom;
		offset = 5;
		serializemode = SERIALIZE_READ;
		for (i = 0; i < romsize_ - 5; i++)
		{
			UBYTE b = IOBuffer[offset++];
			if (!(memflags[loadaddress + i] & NOWRITE))
				memory[loadaddress + i] = b;
		}
		IOBuffer = NULL;
	}
	else
	{
		/* load the cartridge through upstream's own placement code */
		IOBuffer = (UBYTE *)rom;
		offset = 0;
		serializemode = SERIALIZE_READ;
		if (machine == ARCADIA)
			arcadia_serializerom();
		else
			interton_serializerom();
		IOBuffer = NULL;
	}

	for (y = 0; y < MAXBOXHEIGHT; y++)
		for (x = 0; x < MAXBOXWIDTH; x++)
			screen[x][y] = GUESTCOLOURS;
	for (y = 0; y < BOXHEIGHT; y++)
		for (x = 0; x < BOXWIDTH; x++)
			fgtable[y][x] = 0;

	da_engine_reset();

	if (machine == ELEKTOR)
	{
		int i;
		/* TVC post-load: the PVI picture registers take their picture
		 * from the program's screen image, and parked sprites keep
		 * Figure27-style pictures quiet (upstream parse_bytes) */
		if (elektor_biosver == ELEKTOR_HOBBYMODULE)
		{
			for (i = 0; i < 10; i++)
				memory[0x1FC0 + i] = memory[0x57E + i];
		}
		else
		{
			for (i = 0; i < 10; i++)
				memory[0x1FC0 + i] = memory[0x177 + i];
		}
		memory[0x1F00 + PVI_SPRITE0BX] =
		memory[0x1F00 + PVI_SPRITE0BY] =
		memory[0x1F00 + PVI_SPRITE1BX] =
		memory[0x1F00 + PVI_SPRITE1BY] =
		memory[0x1F00 + PVI_SPRITE2BX] =
		memory[0x1F00 + PVI_SPRITE2BY] =
		memory[0x1F00 + PVI_SPRITE3BX] =
		memory[0x1F00 + PVI_SPRITE3BY] = 0xFE;
	}
	playsound(FALSE);
	g_da_input_read = 0;
	return whichgame;
}

void da_frame_begin(void)
{
	g_da_input_read = 0;
	g_da_audio_samples = 0;
	/* g_snd_sample_acc is deliberately not reset: it carries the
	 * fractional sample across frames, so the long-term rate is exact */
}

/* pencolours: upstream's palette tables (android.c), RGB555 per set. */
EXPORT const UWORD pencolours[4][GUESTCOLOURS] = {
//                                     RRRR,R GGG,GGG B,BBBB
{   0xFFFF, // white  (UVI #0, PVI #0) 1111,1 111,111 1,1111
    0xFFE0, // yellow (UVI #1, PVI #1) 1111,1 111,111 0,0000
    0xF81F, // purple (UVI #4, PVI #2) 1111,1 000,000 1,1111
    0xF800, // red    (UVI #5, PVI #3) 1111,1 000,000 0,0000
    0x07FF, // cyan   (UVI #2, PVI #4) 0000,0 111,111 1,1111
    0x06E0, // green  (UVI #3, PVI #5) 0000,0 110,111 0,0000
    0x423F, // blue   (UVI #6, PVI #6) 0100,0 010,001 1,1111
    0x0000, // black  (UVI #7, PVI #7) 0000,0 000,000 0,0000
    0xCE18, // grey #1                 1100,1 110,000 1,1000
    0xBDC0, // dark yellow             1011,1 101,110 0,0000
    0xB817, // dark purple             1011,1 000,000 1,0111
    0x9800, // dark red                1001,1 000,000 0,0000
    0x0555, // dark cyan               0000,0 101,010 1,0101
    0x0540, // dark green              0000,0 101,010 0,0000
    0x0015, // dark blue               0000,0 000,000 1,0101
    0x0000, // dark black              0000,0 000,000 0,0000
    0x2124, // grey #2                 0010,0 001,001 0,0100
    0x3186, // grey #3                 0011,0 001,100 0,0110
    0x6B6D, // grey #4                 0110,1 011,011 0,1101
    0x9494, // grey #5                 1001,0 100,100 1,0010
    0xB5B6, // grey #6                 1011,0 101,101 1,0110
    0xDEDB, // grey #7                 1101,1 110,110 1,1011
    0xFC00, // orange                  1111,1 100,000 0,0000
    0xFC10, // pink                    1111,1 100,000 1,0000
}, { // PVI colours                    RRRR,R    GGG,GGG   B,BBBB
    0xD75D, // white          (PVI #0) 1101,0010 1110,1001 1110,1100
            //                         1101,0    1110,10   1110,1    = 1101,0111 0101,1101
    0xDF20, // yellow         (PVI #1) 1101,0111 1110,0011 0000,0000
            //                         1101,1    1110,01   0000,0    = 1101,1111 0010,0000
    0xF91F, // purple         (PVI #2) 1111,1111 0010,0010 1111,1110
            //                         1111,1    0010,00   1111,1    = 1111,1001 0001,1111
    0xF8A0, // red            (PVI #3) 1111,1000 0001,0101 0000,0000
            //                         1111,1    0001,01   0000,0    = 1111,1000 1010,0000
    0x06FF, // cyan           (PVI #4) 0000,0100 1101,1011 1111,1111
            //                         0000,0    1101,11   1111,1    = 0000,0110 1111,1111
    0x0620, // green          (PVI #5) 0000,0000 1100,0110 0000,0000
            //                         0000,0    1100,01   0000,0    = 0000,0110 0010,0000
    0x007F, // blue           (PVI #6) 0000,0000 0000,1101 1111,1111
            //                         0000,0    0000,11   1111,1    = 0000,0000 0111,1111
    0x1083, // black          (PVI #7) 0001,0000 0001,0010 0001,1010
            //                         0001,0    0001,00   0001,1    = 0001,0000 1000,0011
    0x9F7D, // grey #1                 1101,0111 1110,1110 1110,1111
            //                         1101,1    1110,11   1110,1    = 1101,1111 0111,1101
    0xC527, // dark yellow             1010,0100 1010,0111 0011,1101
            //                         1010,0    1010,01   0011,1    = 1010,0101 0010,0111
    0xD0FA, // dark purple             1101,0110 0001,1111 1101,0100
            //                         1101,0    0001,11   1101,0    = 1101,0000 1111,1010
    0x8112, // dark red                1000,0101 0010,0001 0001,0001
            //                         1000,0    0010,00   1001,0    = 1000,0001 0001,0010
    0x2CF3, // dark cyan               0010,1100 1001,1011 1001,1111
            //                         0010,1    1001,11   1001,1    = 0010,1100 1111,0011
    0x2465, // dark green              0010,0100 1000,1101 0010,0111
            //                         0010,0    1000,11   0010,1    = 0010,0100 0110,0101
    0x008F, // dark blue               0000,0110 0001,0000 0111,1011
            //                         0000,0    0001,00   0111,1    = 0000,0000 1000,1111
    0x1083, // dark black              0001,0000 0001,0010 0001,1010
            //                         0001,0    0001,00   0001,1    = 0001,0000 1000,0011
    0x2925, // grey #2                 0010,1    001,001   0,0101
    0x4A49, // grey #3                 0100,1    010,010   0,1001         
    0x766E, // grey #4                 0111,0    011,011   0,1110
    0x9491, // grey #5                 1001,0    100,100   1,0001
    0xBD77, // grey #6                 1011,1    101,011   1,0111
    0xDEFB, // grey #7                 1101,1    110,111   1,1011
    0xFC00, // orange                  1111,1    100,000   0,0000
    0xFC10, // pink                    1111,1    100,000   1,0000
}, { // UVI colours                    RRRR,R GGG,GGG B,BBBB
    0xFFFF, // white  (UVI #0, PVI #0) 1111,1 111,111 1,1111
    0xFFED, // yellow (UVI #1, PVI #1) 1111,1 111,111 0,1101
    0xD97B, // purple (UVI #4, PVI #2) 1101,1 001,011 1,1011
    0xF800, // red    (UVI #5, PVI #3) 1111,1 000,000 0,0000
    0x67FF, // cyan   (UVI #2, PVI #4) 0110,0 111,111 1,1111
    0x4FA8, // green  (UVI #3, PVI #5) 0100,1 111,101 0,1000
    0x0035, // blue   (UVI #6, PVI #6) 0000,0 000,001 1,0101
    0x0000, // black  (UVI #7, PVI #7) 0000,0 000,000 0,0000
    0xBDF7, // grey #1                 1011,1 101,111 1,0111
    0xBDE0, // dark yellow             1011,1 101,111 0,0000
    0xB817, // dark purple             1011,1 000,000 1,0111
    0x9800, // dark red                1001,1 000,000 0,0000
    0x0555, // dark cyan               0000,0 101,010 1,0101
    0x0540, // dark green              0000,0 101,010 0,0000
    0x000F, // dark blue               0000,0 000,000 0,1111
    0x0000, // dark black              0000,0 000,000 0,0000
    0x2925, // grey #2                 0010,1 001,001 0,0101
    0x4A49, // grey #3                 0100,1 010,010 0,1001         
    0x766E, // grey #4                 0111,0 011,011 0,1110
    0x9491, // grey #5                 1001,0 100,100 1,0001
    0xBD77, // grey #6                 1011,1 101,011 1,0111
    0xDEFB, // grey #7                 1101,1 110,111 1,1011
    0xFC00, // orange                  1111,1 100,000 0,0000
    0xFC10, // pink                    1111,1 100,000 1,0000
}, { // greyscale                      RRRR,R GGG,GGG B,BBBB
    0xFFFF, // white             32    1111,1 111,111 1,1111
    0xE71C, // yellow            28    1110,0 111,000 1,1100
    0x6B4D, // purple            13    0110,1 011,010 0,1101
    0x4A69, // red               9.5   0100,1 010,011 0,1001
    0xB596, // cyan              22    1011,0 101,100 1,0110
    0x8430, // green             16.5  1000,0 100,001 1,0000
    0x4A49, // blue              9     0100,1 010,010 0,1001
    0x0000, // black             0     0000,0 000,000 0,0000
    0xBDD7, // dark white        23    1011,1 101,110 1,0111
    0xAD55, // dark yellow       21    1010,1 101,010 1,0101
    0x4A69, // dark purple       9.5   0100,1 010,011 0,1001
    0x3186, // dark red          6     0011,0 001,100 0,0110
    0x7BCF, // dark cyan         15    0111,1 011,110 0,1111
    0x738E, // dark green        14    0111,0 011,100 0,1110
    0x2104, // dark blue         4     0010,0 001,000 0,0100
    0x0000, // dark black        0     0000,0 000,000 0,0000
    0x2945, // grey #2           5     0010,1 001,010 0,0101
    0x4A49, // grey #3           9     0100,1 010,010 0,1001
    0x738E, // grey #4           14    0111,0 011,100 0,1110
    0x9492, // grey #5           18    1001,0 100,100 1,0010
    0xBDD7, // grey #6           23    1011,1 101,110 1,0111
    0xDEDB, // grey #7           27    1101,1 110,110 1,1011
    0xA514, // orange            20    1010,0 101,000 1,0100
    0xA514, // pink              20    1010,0 101,000 1,0100
} };

EXPORT const SWORD volume_3to16[8] =
{      0,
     585, // 4095/7*1
    1170,
    1755,
    2340,
    2925,
    3510,
    4095
}, volume_4to16[16] =
{      0,
     273, // 4095/15*1
     546,
     819,
    1092,
    1365,
    1638,
    1911,
    2184,
    2457,
    2730,
    3003,
    3276,
    3549,
    3822,
    4095
};

/* ---- identification for SuggestSettings -------------------------------- */
ULONG da_crc32_pub(const unsigned char *rom, int size) { return da_crc32_of(rom, size); }

int da_identify(const unsigned char *rom, int size, int *region_out)
{
	int i;
	ULONG crc = da_crc32_of(rom, size);
	*region_out = -1;
	for (i = 0; i < KNOWNGAMES; i++)
	{
		if (known[i].size == size && known[i].crc32 == crc)
		{
			if (known[i].machine == ARCADIA && known[i].bios != REGION_ANY)
				*region_out = (int)known[i].bios;
			return known[i].machine;
		}
	}
	return -1;
}

/* ---- trace and memory watches -------------------------------------------
 * One trace line per instruction fetch (taken in one_instruction before
 * the opcode is read): PC, the instruction bytes, and the registers as
 * they stand. No disassembly in v1: 2650.c carries no disassembler, and
 * the bytes are what a movie-era debugger needs to re-derive it.
 * Watches follow the minima68 protocol: kinds 0 exec / 1 read / 2 write
 * on the one system bus, hits carry the access byte, reads and writes
 * may be answered with a replacement. Tables are invisible (in no
 * savestate), like the other cores'. */
#define DA_TRACE_BYTES (8 << 20)
/* The trace buffer lives in the invisible heap, allocated when tracing is
 * first enabled: the same 8 MiB capacity and lifetime as before, but not
 * stored as zero bytes in core.wbx's .invis section. */
ECL_INVISIBLE static char *g_da_trace;
ECL_INVISIBLE static int g_da_trace_used, g_da_trace_lines, g_da_trace_enabled, g_da_trace_overflow;
ECL_INVISIBLE static uint64_t g_da_memcb;
ECL_INVISIBLE static uint64_t g_da_memcb_pc;
#define DA_WATCH_KINDS 3
#define DA_WATCH_MAX 64
ECL_INVISIBLE static unsigned short g_da_watch_addr[DA_WATCH_KINDS][DA_WATCH_MAX];
ECL_INVISIBLE static unsigned char g_da_watch_count[DA_WATCH_KINDS];
ECL_INVISIBLE static int g_da_watch_any[DA_WATCH_KINDS];

typedef uintptr_t (*DaMemCall)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);

static int da_watch_fire(int kind, int address, unsigned value, unsigned *replacement)
{
	int i, found;
	uint64_t rv;
	uintptr_t ret;
	if (!g_da_memcb)
		return 0;
	found = g_da_watch_any[kind];
	for (i = 0; i < g_da_watch_count[kind] && !found; i++)
		if (g_da_watch_addr[kind][i] == (unsigned short)address)
			found = 1;
	if (!found)
		return 0;
	rv = value;
	ret = ((DaMemCall)g_da_memcb)(kind, 0, (uintptr_t)address, value, 1, replacement ? (uintptr_t)&rv : 0);
	if (replacement && ret)
	{
		*replacement = (unsigned)rv;
		return 1;
	}
	return 0;
}

static int da_trace_ensure(void)
{
	if (!g_da_trace)
		g_da_trace = (char *)alloc_invisible(DA_TRACE_BYTES);
	return g_da_trace != NULL;
}

static void da_trace_clear(void)
{
	g_da_trace_used = g_da_trace_lines = g_da_trace_overflow = 0;
	if (g_da_trace)
		g_da_trace[0] = '\0';
}

EXPORT void da_trace_fetch(unsigned int pc)
{
	g_da_memcb_pc = pc;
	if (g_da_trace_enabled && g_da_trace)
	{
		char line[128];
		int len, i, n;
		unsigned char op = memory[mirror_r[pc & 0x7FFF]];
		len = table_size_2650[op & 0xFF];
		if (len < 1) len = 1;
		if (len > 3) len = 3;
		{
			char bytes[16] = "";
			int pos = 0;
			for (i = 0; i < len; i++)
			{
				unsigned char b = memory[mirror_r[(pc + i) & 0x7FFF]];
				pos += sprintf(bytes + pos, "%02X ", b);
			}
			n = sprintf(line, "%04X %s| R0:%02X R1:%02X R2:%02X R3:%02X PSU:%02X PSL:%02X",
				pc & 0x7FFF, bytes, r[0], r[1], r[2], r[3], psu, psl);
		}
		if (g_da_trace_used + n + 1 > (int)DA_TRACE_BYTES)
			g_da_trace_overflow = 1;
		else
		{
			memcpy(g_da_trace + g_da_trace_used, line, n);
			g_da_trace_used += n;
			g_da_trace[g_da_trace_used++] = '\0';
			g_da_trace_lines++;
		}
	}
	if (g_da_watch_any[0] || g_da_watch_count[0])
		da_watch_fire(0, pc & 0x7FFF, 0, NULL);
}

EXPORT unsigned char da_watch_read(int address, unsigned char value)
{
	unsigned repl = value;
	if ((g_da_watch_any[1] || g_da_watch_count[1]) && da_watch_fire(1, address, value, &repl))
		return (unsigned char)repl;
	return value;
}

EXPORT unsigned char da_watch_write(int address, unsigned char value)
{
	unsigned repl = value;
	if ((g_da_watch_any[2] || g_da_watch_count[2]) && da_watch_fire(2, address, value, &repl))
		return (unsigned char)repl;
	return value;
}

ECL_EXPORT void TraceSetEnabled(int on)
{
	if (on)
		g_da_trace_enabled = da_trace_ensure() ? 1 : 0;
	else
	{
		g_da_trace_enabled = 0;
		da_trace_clear();
	}
}
ECL_EXPORT int TraceGetLineCount(void) { return g_da_trace_lines; }
ECL_EXPORT int TraceGetUsedBytes(void) { return g_da_trace_used; }
ECL_EXPORT const char *TraceGetBuffer(void) { return g_da_trace ? g_da_trace : ""; }
ECL_EXPORT void TraceClear(void) { da_trace_clear(); }
ECL_EXPORT int TraceGetOverflow(void) { return g_da_trace_overflow; }
ECL_EXPORT const char *TraceGetHeader(void) { return "2650: PC, bytes | R0 R1 R2 R3 PSU PSL"; }

ECL_EXPORT const char *GetMemoryCallbackScopes(void) { return "System Bus"; }
ECL_EXPORT void SetMemoryCallback(uint64_t fn) { g_da_memcb = fn; }
ECL_EXPORT int AddMemoryWatch(int kind, int scope, uint64_t address)
{
	int i;
	if (kind < 0 || kind >= DA_WATCH_KINDS || scope != 0)
		return 0;
	if (address == UINT64_MAX)
	{
		g_da_watch_any[kind] = 1;
		return 1;
	}
	if (address > 0x7FFF)
		return 0;
	for (i = 0; i < g_da_watch_count[kind]; i++)
		if (g_da_watch_addr[kind][i] == (unsigned short)address)
			return 1;
	if (g_da_watch_count[kind] >= DA_WATCH_MAX)
		return 0;
	g_da_watch_addr[kind][g_da_watch_count[kind]++] = (unsigned short)address;
	return 1;
}
ECL_EXPORT void RemoveMemoryWatch(int kind, int scope, uint64_t address)
{
	int i;
	if (kind < 0 || kind >= DA_WATCH_KINDS || scope != 0)
		return;
	if (address == UINT64_MAX)
	{
		g_da_watch_any[kind] = 0;
		return;
	}
	for (i = 0; i < g_da_watch_count[kind]; i++)
	{
		if (g_da_watch_addr[kind][i] == (unsigned short)address)
		{
			g_da_watch_addr[kind][i] = g_da_watch_addr[kind][--g_da_watch_count[kind]];
			break;
		}
	}
}
ECL_EXPORT int GetMemoryCallbackReplaceable(void) { return (1 << 1) | (1 << 2); }
ECL_EXPORT const uint64_t *GetMemoryCallbackPc(void) { return &g_da_memcb_pc; }
