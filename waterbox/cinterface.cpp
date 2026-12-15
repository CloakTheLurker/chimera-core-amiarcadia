// cinterface.cpp - AmiArcadia, the WinArcadia/DroidArcadia console
// engine as a Chimera core: the
// functions Chimera calls.
//
// The machine is upstream's shared Signetics 2650 engine (the
// DroidArcadia files in extern/amiarcadia: 2650.c, arcadia.c, pvi.c,
// interton.c), patched as patches/ describes - the Zaccaria and
// Kitronix coin-ops and the Elektor machine are cut out, and the
// platform layer is waterbox/platform.c instead of upstream's
// android.c. This file is the Chimera side of that layer: settings,
// the ROM file, buttons and axes, one frame of the raster
// (upstream's uvi()/newpvi() run the CPU against the beam exactly as
// the chip does, so SENSE, collisions and the VC 4000's vblank
// interrupt land where the hardware puts them), the picture crop,
// and the integer sound platform.c makes.
//
// SPDX-License-Identifier: MIT (this file); engine files keep
// upstream's terms (see licenses/).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>

#include <emulibc.h>
#include <waterbox_settings.h>
#include <waterbox_slots.h>

#define WBX_WINDOWS_IMPLEMENTATION
#include <waterbox_windows.h>

extern "C" {
#include "da.h"
}
#include "da_shim.h"

#define TEXT_ARG "\x1f"

extern "C" time_t time(time_t *t)
{
	if (t)
		*t = 0;
	return 0;
}

// ---- engine globals this file drives -------------------------------------
extern "C" {
extern ULONG hinput[2];
extern ULONG frames;
extern UBYTE hx[2], hy[2];
extern int console_start, console_a, console_b, console_reset;
extern int machine, memmap, whichgame;
extern UWORD pencolours[4][GUESTCOLOURS];
extern ASCREEN screen[MAXBOXWIDTH][MAXBOXHEIGHT];
extern UBYTE memory[32768];
extern UWORD mirror_r[32768], mirror_w[32768];
extern UBYTE memflags[32768];
extern ULONG cycles_2650;
extern UWORD iar, ras[8];
extern UBYTE psu, psl, r[7];
extern int interrupt_2650;
extern struct MachineStruct machines[MACHINES];
extern void uvi(void);
extern void newpvi(void);
}

// ---- the picture ----------------------------------------------------------
// ECL_INVISIBLE: in no savestate. Each drawn frame converts upstream's
// screen[] crop afresh; an undrawn frame (Turbo seek) leaves this as it
// was, so a state stored undrawn is the state stored drawn.
ECL_INVISIBLE static uint32_t g_picture[128 * 208];
static bool g_rendering = true;

// ---- buttons and axes ------------------------------------------------------
// Per player: Up, Down, Left, Right, Fire, Key0-Key9, KeyClear, KeyEnter.
// Fire is the side button wired to keypad 2. Then the console's Start,
// Option and Select. Axes: P1/P2 stick X and Y.
enum { kButtonsPerPlayer = 17, kButtons = 2 * kButtonsPerPlayer + 3 };
static const char *const kPlayerButtonNames[kButtonsPerPlayer] = {
	"Up", "Down", "Left", "Right", "Fire",
	"Key0", "Key1", "Key2", "Key3", "Key4", "Key5", "Key6", "Key7", "Key8", "Key9",
	"KeyClear", "KeyEnter",
};
static char g_buttonNames[kButtons][32];
static bool g_held[kButtons];
static const char *const kAxisNames[4] = { "P1 Stick X", "P1 Stick Y", "P2 Stick X", "P2 Stick Y" };
static int32_t g_axis[4];
static char g_loadError[256];
static int g_machineId = ARCADIA;
static int g_region = REGION_NTSC;

// hinput bit for a keypad key digit (upstream's a_emuinput/ie_emuinput):
// "1" bit0 ... "9" bit8, Clear bit9, "0" bit10, Enter bit11.
static int keyBit(int digit)
{
	if (digit == 0) return 10;
	return digit - 1;
}

ECL_INVISIBLE static uintptr_t (*g_inputPoll)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
extern "C" ECL_EXPORT void SetInputPollCallback(uint64_t fn)
{
	g_inputPoll = reinterpret_cast<typeof(g_inputPoll)>(fn);
	da_set_input_poll_callback(fn ? +[]() {
		if (g_inputPoll) g_inputPoll(0, 0, 0, 0, 0, 0);
	} : nullptr);
}

static int axis_to_paddle(int32_t axis, int player)
{
	const int lo = machines[g_machineId].digipos[0];
	const int hi = machines[g_machineId].digipos[2];
	const int mid = machines[g_machineId].digipos[1];
	(void)player;
	if (axis < 0)
		return lo + (mid - lo) * (axis + 128) / 128;
	if (axis > 0)
		return mid + (hi - mid) * axis / 127;
	return mid;
}

static void apply_inputs()
{
	int player;
	for (player = 0; player < 2; player++)
	{
		const bool *b = &g_held[player * kButtonsPerPlayer];
		ULONG keys = 0;
		int d;
		for (d = 0; d <= 9; d++)
			if (b[5 + d]) keys |= 1UL << keyBit(d);
		if (b[4]) keys |= 1UL << keyBit(2);           // Fire = keypad 2
		if (b[15]) keys |= 1UL << 9;                  // KeyClear
		if (b[16]) keys |= 1UL << 11;                 // KeyEnter
		hinput[player] = keys;
		const UBYTE *digipos = machines[g_machineId].digipos;
		int x = axis_to_paddle(g_axis[player * 2], player);
		int y = axis_to_paddle(g_axis[player * 2 + 1], player);
		if (b[0] && !b[1]) y = digipos[0];
		if (b[1]) y = digipos[2];
		if (b[2] && !b[3]) x = digipos[0];
		if (b[3]) x = digipos[2];
		hx[player] = (UBYTE)x;
		hy[player] = (UBYTE)y;
	}
	console_start = g_held[34] ? 1 : 0;
	console_a = g_held[35] ? 1 : 0;
	console_b = g_held[36] ? 1 : 0;
}

static uint8_t *read_file(const char *name, long *size)
{
	FILE *f = fopen(name, "rb");
	uint8_t *buf;
	long n;
	if (!f) return nullptr;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n <= 0)
	{
		fclose(f);
		return nullptr;
	}
	buf = (uint8_t *)malloc((size_t)n);
	if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n)
	{
		free(buf);
		fclose(f);
		return nullptr;
	}
	fclose(f);
	*size = n;
	return buf;
}

static int video_height()
{
	return g_machineId == ARCADIA ? 208 : 200;
}

// upstream's screen[] crop -> the canonical picture (see docs/SCOPE.md):
// Arcadia: screen x 17..144 (128 wide at scroll 0), y 0..207.
// VC 4000 and Elektor: screen x 21..148, y (20 - hidetop)..(+199).
static void convert_picture()
{
	const int x0 = (g_machineId == ARCADIA) ? 17 : 21;
	const int y0 = (g_machineId == ARCADIA) ? 0 : (g_region == REGION_PAL ? 20 : 12);
	const int h = video_height();
	const int set = (g_machineId == ARCADIA) ? 0 : 1;
	int x, y;
	for (y = 0; y < h; y++)
		for (x = 0; x < 128; x++)
	{
		UBYTE idx = screen[x0 + x][y0 + y];
		UWORD c = (idx < GUESTCOLOURS) ? pencolours[set][idx] : 0;
		uint32_t r5 = (c >> 11) & 31, g5 = (c >> 5) & 31, b5 = c & 31;
		g_picture[y * 128 + x] = 0xFF000000u
			| ((r5 << 3) | (r5 >> 2)) << 16
			| ((g5 << 3) | (g5 >> 2)) << 8
			| ((b5 << 3) | (b5 >> 2));
	}
}

// ---- Chimera's calls -------------------------------------------------------
extern "C" {

ECL_EXPORT const char *GetLoadError(void) { return g_loadError; }
ECL_EXPORT const char *DescribeDips(void) { return ""; }

static char g_suggestion[256];
ECL_EXPORT const char *SuggestSettings(void)
{
	char gameName[256] = "";
	const char *machineValue = nullptr;
	int region = -1;
	uint8_t *bin;
	long size = 0;
	if (wbx_slot_count("game") > 0)
		wbx_slot_name("game", 0, gameName, sizeof gameName);
	bin = gameName[0] ? read_file(gameName, &size) : nullptr;
	if (bin)
	{
		int id = da_identify(bin, size, &region);
		if (id == ARCADIA) machineValue = "ARC2001";
		else if (id == INTERTON) machineValue = "VC4000";
		else if (id == ELEKTOR) machineValue = "ELEKTOR";
		free(bin);
	}
	if (machineValue && region >= 0)
		snprintf(g_suggestion, sizeof g_suggestion,
			"{\"values\":{\"machine\":\"%s\",\"region\":\"%s\"},\"note\":\"suggest.machine\\u001f%s\"}",
			machineValue, region == REGION_PAL ? "PAL" : "NTSC", machineValue);
	else if (machineValue)
		snprintf(g_suggestion, sizeof g_suggestion,
			"{\"values\":{\"machine\":\"%s\"},\"note\":\"suggest.machine\\u001f%s\"}",
			machineValue, machineValue);
	else
		snprintf(g_suggestion, sizeof g_suggestion, "{\"values\":{},\"note\":\"\"}");
	return g_suggestion;
}

ECL_EXPORT int Init(void)
{
	char setting[32] = "";
	const char *coinopTitles[6] = { "Astro Wars", "Galaxia", "Laser Battle", "Lazarian", "Malzak 1", "Malzak 2" };
	char gameName[256] = "";
	long size = 0, room;
	uint8_t *bin;
	g_loadError[0] = '\0';
	g_machineId = ARCADIA;
	if (wbx_setting_str("machine", setting, sizeof setting) && strcmp(setting, "VC4000") == 0)
		g_machineId = INTERTON;
	else if (strcmp(setting, "ELEKTOR") == 0)
		g_machineId = ELEKTOR;
	g_region = (g_machineId == ARCADIA) ? REGION_NTSC : REGION_PAL;
	setting[0] = '\0';
	if (wbx_setting_str("region", setting, sizeof setting) && strcmp(setting, "PAL") == 0)
		g_region = REGION_PAL;
	else if (setting[0])
		g_region = REGION_NTSC;

	if (wbx_slot_count("game") > 0)
		wbx_slot_name("game", 0, gameName, sizeof gameName);
	else
	{
		FILE *f = fopen("rom.name", "rb");
		if (f)
		{
			size_t got = fread(gameName, 1, sizeof gameName - 1, f);
			gameName[got] = '\0';
			fclose(f);
		}
	}
	if (!gameName[0])
	{
		snprintf(g_loadError, sizeof g_loadError, "error.no_file");
		return 0;
	}
	bin = read_file(gameName, &size);
	if (!bin)
	{
		FILE *f = fopen(gameName, "rb");
		if (f)
		{
			fclose(f);
			snprintf(g_loadError, sizeof g_loadError, "error.too_short" TEXT_ARG "%s" TEXT_ARG "0", gameName);
		}
		else
			snprintf(g_loadError, sizeof g_loadError, "error.not_read" TEXT_ARG "%s", gameName);
		return 0;
	}
	// a COS snapshot naming a coin-op memmap (9..14) is refused by name:
	// this core has no coin-ops (see docs/SCOPE.md)
	if (size >= 4 && bin[0] == 0xBF && bin[2] == 2 && bin[3] >= 9 && bin[3] <= 14)
	{
		snprintf(g_loadError, sizeof g_loadError, "error.coinop" TEXT_ARG "%s" TEXT_ARG "%s",
			gameName, coinopTitles[bin[3] - 9]);
		free(bin);
		return 0;
	}
	if (size >= 1 && bin[0] == 0xBF)
	{
		snprintf(g_loadError, sizeof g_loadError, "error.bad_format" TEXT_ARG "%s", gameName);
		free(bin);
		return 0;
	}
	if (g_machineId == ELEKTOR)
	{
		/* the Elektor loads TVC cassettes, not raw cartridges: magic
		 * $02, load address, start address, then the program */
		int loadaddress;
		if (size < 6 || bin[0] != 0x02)
		{
			snprintf(g_loadError, sizeof g_loadError, "error.bad_format" TEXT_ARG "%s", gameName);
			free(bin);
			return 0;
		}
		loadaddress = bin[1] * 256 + bin[2];
		if (loadaddress + size - 5 > 32768)
		{
			snprintf(g_loadError, sizeof g_loadError, "error.too_long" TEXT_ARG "%s" TEXT_ARG "%ld" TEXT_ARG "%d",
				gameName, size, 32768 - loadaddress + 5);
			free(bin);
			return 0;
		}
	}
	room = (g_machineId == ARCADIA) ? 32768 : (g_machineId == ELEKTOR ? 12288 : 6144);
	if (size > room)
	{
		snprintf(g_loadError, sizeof g_loadError, "error.too_long" TEXT_ARG "%s" TEXT_ARG "%ld" TEXT_ARG "%ld",
			gameName, size, room);
		free(bin);
		return 0;
	}
	da_sound_set_lowpass(wbx_setting_bool("lowPass", 1) != 0);
	da_load_machine(g_machineId, -1, g_region, bin, (int)size);
	free(bin);
	memset(g_picture, 0, sizeof g_picture);
	memset(g_held, 0, sizeof g_held);
	memset(g_axis, 0, sizeof g_axis);
	g_rendering = true;
	return 1;
}

ECL_EXPORT int GetButtonCount(void) { return kButtons; }
ECL_EXPORT const char *GetButtonName(int32_t i)
{
	if (i < 0 || i >= kButtons) return "";
	if (i >= 34) return i == 34 ? "Start" : (i == 35 ? "Option" : "Select");
	snprintf(g_buttonNames[i], sizeof g_buttonNames[i], "%s %s",
		i < kButtonsPerPlayer ? "P1" : "P2", kPlayerButtonNames[i % kButtonsPerPlayer]);
	return g_buttonNames[i];
}
ECL_EXPORT int IsButtonActive(int32_t i) { return i >= 0 && i < kButtons; }
ECL_EXPORT void SetButton(int32_t i, int32_t state)
{
	if (i >= 0 && i < kButtons)
		g_held[i] = state != 0;
}

ECL_EXPORT int GetAxisCount(void) { return 4; }
ECL_EXPORT const char *GetAxisName(int32_t i) { return i >= 0 && i < 4 ? kAxisNames[i] : ""; }
ECL_EXPORT int IsAxisActive(int32_t i) { return i >= 0 && i < 4; }
ECL_EXPORT void SetAxis(int32_t i, int32_t value)
{
	if (i >= 0 && i < 4)
		g_axis[i] = value;
}

ECL_EXPORT void FrameAdvance(uint64_t packed)
{
	(void)packed;
	da_frame_begin();
	apply_inputs();
	if (g_machineId == ARCADIA)
		uvi();
	else
		newpvi();
	da_sound_flush();
	if (g_rendering)
		convert_picture();
}

ECL_EXPORT int InputWasRead(void) { return da_input_was_read(); }
ECL_EXPORT void SetRenderingEnabled(int on) { g_rendering = on != 0; }

ECL_EXPORT uint32_t *GetVideoBgra(void) { return g_picture; }
ECL_EXPORT int GetVideoWidth(void) { return 128; }
ECL_EXPORT int GetVideoHeight(void) { return video_height(); }
ECL_EXPORT int GetDisplayAspectX(void) { return 4; }
ECL_EXPORT int GetDisplayAspectY(void) { return 3; }
ECL_EXPORT int GetVsyncNumerator(void) { return g_region == REGION_PAL ? 3546895 : 3579545; }
ECL_EXPORT int GetVsyncDenominator(void) { return g_region == REGION_PAL ? 70824 : 59474; }

ECL_EXPORT int16_t *GetAudio(void) { return g_da_audio; }
ECL_EXPORT int GetAudioSampleCount(void) { return g_da_audio_samples; }

// the one domain: the 32 KB the processor sees, registers included,
// read and written as bytes with no side effects
ECL_EXPORT int GetMemoryDomainCount(void) { return 1; }
ECL_EXPORT const char *GetMemoryDomainName(int i) { return i == 0 ? "RAM" : ""; }
ECL_EXPORT uint8_t *GetMemoryDomainPtr(int i) { return i == 0 ? memory : nullptr; }
ECL_EXPORT int64_t GetMemoryDomainSize(int i) { return i == 0 ? 32768 : 0; }
ECL_EXPORT int GetMemoryDomainWritable(int i) { return i == 0; }

static const int64_t kBusRanges[] = { 0, 32768, 0, 0 };
ECL_INVISIBLE static uint8_t g_busBuf[32768];
ECL_EXPORT int32_t GetBusCount(void) { return 1; }
ECL_EXPORT const char *GetBusName(int32_t bus) { return bus == 0 ? "System Bus" : ""; }
ECL_EXPORT int64_t GetBusSize(int32_t bus) { return bus == 0 ? 32768 : 0; }
ECL_EXPORT int32_t GetBusWritable(int32_t bus) { return bus == 0; }
ECL_EXPORT int32_t PeekBus(int32_t bus, int32_t addr)
{
	if (bus != 0 || addr < 0 || addr >= 32768)
		return 0;
	return memory[mirror_r[addr]];
}
ECL_EXPORT const int64_t *GetBusRanges(int32_t bus) { return bus == 0 ? kBusRanges : nullptr; }
ECL_EXPORT const uint8_t *ReadBus(int32_t bus, int64_t addr, int32_t len)
{
	int32_t i;
	if (bus != 0 || addr < 0 || len < 0 || addr + len > 32768)
		return nullptr;
	for (i = 0; i < len; i++)
		g_busBuf[i] = memory[mirror_r[addr + i]];
	return g_busBuf;
}
ECL_EXPORT void PokeBus(int32_t bus, int32_t addr, int32_t value)
{
	int32_t resolved;
	if (bus != 0 || addr < 0 || addr >= 32768)
		return;
	resolved = mirror_w[addr];
	if (memflags[resolved] & NOWRITE)
		return;
	memory[resolved] = (UBYTE)value;
	if (memflags[resolved] & AUDIBLE)
		playsound(FALSE);
}

ECL_EXPORT int32_t GetSaveDataFileCount(void) { return 0; }
ECL_EXPORT const char *GetSaveDataFileName(int32_t) { return ""; }
ECL_EXPORT int64_t GetSaveDataFileSize(int32_t) { return 0; }
ECL_EXPORT const uint8_t *GetSaveDataFileBuffer(int32_t) { return nullptr; }

enum { kRegisters = 10 };
static const char *const kRegisterNames[kRegisters] = {
	"PC", "PSU", "PSL", "R0", "R1", "R2", "R3", "R4", "R5", "R6",
};
ECL_EXPORT int32_t GetRegisterCount(void) { return kRegisters; }
ECL_EXPORT const char *GetRegisterName(int32_t i) { return i >= 0 && i < kRegisters ? kRegisterNames[i] : ""; }
ECL_EXPORT int32_t GetRegisterBits(int32_t i) { return (i >= 0 && i < kRegisters) ? (i == 0 ? 16 : 8) : 0; }
ECL_EXPORT int64_t GetRegisterValue(int32_t i)
{
	switch (i)
	{
	case 0: return iar;
	case 1: return psu;
	case 2: return psl;
	default:
		return (i >= 3 && i < kRegisters) ? r[i - 3] : 0;
	}
}
ECL_EXPORT void SetRegisterValue(int32_t i, int64_t value)
{
	switch (i)
	{
	case 0: iar = (UWORD)value; break;
	case 1: psu = (UBYTE)((value & ~PSU_S) | (psu & PSU_S)); break;
	case 2: psl = (UBYTE)value; break;
	default:
		if (i >= 3 && i < kRegisters) r[i - 3] = (UBYTE)value;
		break;
	}
}
ECL_EXPORT int64_t GetExecutedCycles(void) { return (int64_t)cycles_2650; }

} // extern "C"
