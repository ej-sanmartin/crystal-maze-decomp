// Fixture group "acm": converting IMA and Microsoft ADPCM to PCM with the
// Audio Compression Manager. The compressed blocks are generated here (not
// from any recording); sizes, byte counts and a checksum of the decoded
// samples are diffed against Wine's. Also DirectSoundEnumerateA. Original
// code.
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>
#include <dsound.h>

#include "../recomp_synth/emit.h"

#define BLOCK 256
#define BLOCKS 3

static uint32_t g_seed = 1;
static uint8_t Random(void) {
  g_seed = g_seed * 1103515245u + 12345u;
  return (uint8_t)(g_seed >> 16);
}

// Fills valid blocks for `tag` with `ch` channels.
static void MakeBlocks(uint8_t* data, uint16_t tag, int ch) {
  for (int b = 0; b < BLOCKS; b++) {
    uint8_t* p = data + b * BLOCK;
    for (int i = 0; i < BLOCK; i++) p[i] = Random();
    for (int c = 0; c < ch; c++) {
      if (tag == WAVE_FORMAT_IMA_ADPCM) {
        p[4 * c + 2] %= 89;  // step index
        p[4 * c + 3] = 0;
      } else {
        p[c] %= 7;            // predictor index
        p[ch + 2 * c] |= 16;  // initial step, 16..1023 as encoders write
        p[ch + 2 * c + 1] &= 3;
      }
    }
    if (tag == WAVE_FORMAT_IMA_ADPCM) continue;
    // Nibbles of -4..3 keep the step bounded, as in encoded sound; Wine and
    // the published algorithm part ways once it grows without limit.
    for (int i = 7 * ch; i < BLOCK; i++)
      p[i] = (uint8_t)((p[i] & 0x33) ^ ((p[i] & 0x40) ? 0xcc : 0));
  }
}

// The WAVEFORMATEX of the compressed data; MS ADPCM carries its standard
// coefficient table.
static void SourceFormat(uint8_t* buf, uint16_t tag, int ch) {
  static const int16_t coefs[14] = {256, 0, 512,  -256, 0,   0,   192,
                                    64,  0, 240, 0,    460, -208, 392};
  WAVEFORMATEX* f = (WAVEFORMATEX*)buf;
  const int ms = tag != WAVE_FORMAT_IMA_ADPCM;
  const int frames = (BLOCK - (ms ? 7 : 4) * ch) * 2 / ch + (ms ? 2 : 1);
  f->wFormatTag = tag;
  f->nChannels = (WORD)ch;
  f->nSamplesPerSec = 22050;
  f->nBlockAlign = BLOCK;
  f->nAvgBytesPerSec = 22050 * BLOCK / frames;
  f->wBitsPerSample = 4;
  f->cbSize = ms ? 32 : 2;
  uint16_t* extra = (uint16_t*)(buf + 18);
  extra[0] = (uint16_t)frames;
  if (ms) {
    extra[1] = 7;
    for (int i = 0; i < 14; i++) extra[2 + i] = (uint16_t)coefs[i];
  }
}

static void Convert(uint16_t tag, int ch) {
  static uint8_t src[BLOCK * BLOCKS], dst[BLOCK * BLOCKS * 8], wfx[64];
  const uint32_t in = tag << 8 | (uint32_t)ch;
  MakeBlocks(src, tag, ch);
  SourceFormat(wfx, tag, ch);
  WAVEFORMATEX pcm = {0};
  pcm.wFormatTag = WAVE_FORMAT_PCM;
  emit("acm_suggest", in,
       acmFormatSuggest(0, (WAVEFORMATEX*)wfx, &pcm, sizeof pcm,
                        ACM_FORMATSUGGESTF_WFORMATTAG), 4);
  emit("acm_format", in,
       (uint64_t)pcm.nSamplesPerSec << 32 | (uint32_t)pcm.nChannels << 16 |
           pcm.wBitsPerSample, 16);
  HACMSTREAM stream = 0;
  emit("acm_open", in,
       acmStreamOpen(&stream, 0, (WAVEFORMATEX*)wfx, &pcm, 0, 0, 0, 0), 4);
  if (!stream) return;
  DWORD size = 0;
  acmStreamSize(stream, sizeof src, &size, ACM_STREAMSIZEF_SOURCE);
  emit("acm_size_source", in, size, 8);
  ACMSTREAMHEADER h = {0};
  h.cbStruct = sizeof h;
  h.pbSrc = src;
  h.cbSrcLength = sizeof src;
  h.pbDst = dst;
  h.cbDstLength = sizeof dst;
  emit("acm_prepare", in, acmStreamPrepareHeader(stream, &h, 0), 4);
  emit("acm_convert", in,
       acmStreamConvert(stream, &h, ACM_STREAMCONVERTF_BLOCKALIGN), 4);
  emit("acm_used", in, h.cbSrcLengthUsed, 8);
  emit("acm_made", in, h.cbDstLengthUsed, 8);
  uint32_t sum = 2166136261u;
  for (DWORD i = 0; i < h.cbDstLengthUsed; i++)
    sum = (sum ^ dst[i]) * 16777619u;
  emit("acm_samples", in, sum, 8);
  emit("acm_unprepare", in, acmStreamUnprepareHeader(stream, &h, 0), 4);
  emit("acm_close", in, acmStreamClose(stream, 0), 4);
}

static BOOL CALLBACK CountDevices(GUID* guid, const char* description,
                                  const char* module, void* context) {
  (void)module;
  int* n = (int*)context;
  if (!*n) emit("acm_ds_first_is_primary", 0, guid == 0 && description, 1);
  ++*n;
  return TRUE;
}

void run_acm(void) {
  Convert(WAVE_FORMAT_IMA_ADPCM, 1);
  Convert(WAVE_FORMAT_IMA_ADPCM, 2);
  Convert(WAVE_FORMAT_ADPCM, 1);
  Convert(WAVE_FORMAT_ADPCM, 2);
  int devices = 0;
  emit("acm_ds_enumerate", 0,
       (uint32_t)DirectSoundEnumerateA(CountDevices, &devices), 8);
  emit("acm_ds_has_devices", 0, devices >= 2, 1);
}
