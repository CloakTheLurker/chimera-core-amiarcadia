/* da_shim.h - declarations for waterbox/platform.c, shared with
 * cinterface.cpp. The engine's own headers (da.h) declare the rest. */
#ifndef DA_SHIM_H
#define DA_SHIM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void da_set_input_poll_callback(void (*fn)(void));
int da_input_was_read(void);
void da_sound_set_lowpass(int on);
unsigned long da_crc32_pub(const unsigned char *rom, int size);
int da_identify(const unsigned char *rom, int size, int *region_out);

extern int16_t g_da_audio[];
extern int g_da_audio_samples;

#ifdef __cplusplus
}
#endif

#endif
