/* Original project: pogo.gba GBAmp3; license: GPL-2.0-or-later (Helix: GPL-3.0-or-later; see LICENSES/). DSSMM modification: upstream v1.0.8 source refresh. Date: 2026-12-17. */
/* Original project: Helix MP3 Decoder (libhelix, RealNetworks), via the
 * Lefucjusz fixed-point wrapper. License: GPL-3.0 (see LICENSE in this
 * directory). DSSMM modification: GBA/PogoShell port glue in this
 * repository (see Git history). Date: 2026-12-11. */
#include "helix_mp3.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define HELIX_MP3_MIN(x, y) (((x) < (y)) ? (x) : (y))
#define HELIX_MP3_SAMPLES_PER_FRAME 2

static int helix_mp3_skip_id3v2_tag(helix_mp3_t *mp3)
{
    const size_t id3v2_frame_header_size = 10;
    const size_t id3v2_frame_offset = 0;
    const size_t id3v2_frame_magic_string_length = 3;
    const char *id3v2_frame_magic_string = "ID3";

    uint8_t frame_buffer[id3v2_frame_header_size];

    /* Seek to the beginning of the frame and read frame's header */
    if (mp3->io->seek(mp3->io->user_data, id3v2_frame_offset) != 0) {
        return -EIO;
    }
    if (mp3->io->read(mp3->io->user_data, frame_buffer, id3v2_frame_header_size) != id3v2_frame_header_size) {
        return -EIO;
    }

    /* Check magic */
    if (strncmp((const char *)frame_buffer, id3v2_frame_magic_string, id3v2_frame_magic_string_length) != 0) {
        mp3->io->seek(mp3->io->user_data, id3v2_frame_offset);
        return 0;
    }

    /* The tag size (minus the 10-byte header) is encoded into four bytes,
     * but the most significant bit needs to be masked in each byte.
     * Those frame indices are just copied from the ID3V2 docs. */
    size_t id3v2_tag_total_size = (((frame_buffer[6] & 0x7F) << 21) | ((frame_buffer[7] & 0x7F) << 14) |
                                  ((frame_buffer[8] & 0x7F) << 7) | ((frame_buffer[9] & 0x7F) << 0)) +
                                  id3v2_frame_header_size;

    /* ID3v2 footer flag (byte 5 bit 4): if set, a 10-byte footer follows
     * the tag frames and must be included in the skip, else the decoder
     * lands 10 bytes into the footer and sync-searches from garbage. */
    if (frame_buffer[5] & 0x10) id3v2_tag_total_size += 10;

    /* Skip the tag */
    if (mp3->io->seek(mp3->io->user_data, id3v2_frame_offset + id3v2_tag_total_size) != 0) {
        return -EIO;
    }
    return id3v2_tag_total_size;
}

static size_t helix_mp3_fill_mp3_buffer(helix_mp3_t *mp3)
{
    /* Move remaining data to the beginning of the buffer */
    memmove(&mp3->mp3_buffer[0], mp3->mp3_read_ptr, mp3->mp3_buffer_bytes_left);

    /* Read new data */
    const size_t bytes_to_read = HELIX_MP3_DATA_CHUNK_SIZE - mp3->mp3_buffer_bytes_left;
    const size_t bytes_read = mp3->io->read(mp3->io->user_data, &mp3->mp3_buffer[mp3->mp3_buffer_bytes_left], sizeof(*mp3->mp3_buffer) * bytes_to_read);

    /* Zero-pad to avoid finding false sync word from old data */
    if (bytes_read < bytes_to_read) {
        memset(&mp3->mp3_buffer[mp3->mp3_buffer_bytes_left + bytes_read], 0, bytes_to_read - bytes_read);
    }

    return bytes_read;
}

static void helix_mp3_convert_pcm_mono_to_stereo(helix_mp3_t *mp3)
{
    for (int32_t i = mp3->pcm_samples_left - 1; i >= 0; --i) {
        mp3->pcm_buffer[2 * i] = mp3->pcm_buffer[i];
        mp3->pcm_buffer[2 * i + 1] = mp3->pcm_buffer[i];
    }
    mp3->pcm_samples_left *= 2;
}

static size_t helix_mp3_decode_next_frame(helix_mp3_t *mp3)
{
    size_t pcm_samples_read;

    while (1) {
        if (mp3->mp3_buffer_bytes_left < HELIX_MP3_MIN_DATA_CHUNK_SIZE) {
            const size_t bytes_read = helix_mp3_fill_mp3_buffer(mp3);
            mp3->mp3_buffer_bytes_left += bytes_read;
            mp3->mp3_read_ptr = &mp3->mp3_buffer[0];
        }

        const int offset = MP3FindSyncWord(mp3->mp3_read_ptr, mp3->mp3_buffer_bytes_left);
        if (offset < 0) {
            pcm_samples_read = 0;
            break; // Out of data
        }
        mp3->mp3_read_ptr += offset;
        mp3->mp3_buffer_bytes_left -= offset;

        const int err = MP3Decode(mp3->dec, &mp3->mp3_read_ptr, &mp3->mp3_buffer_bytes_left, mp3->pcm_buffer, 0);
        if (err == ERR_MP3_NONE) {
            MP3FrameInfo frame_info;
            MP3GetLastFrameInfo(mp3->dec, &frame_info);

            mp3->current_sample_rate = frame_info.samprate;
            mp3->current_bitrate = frame_info.bitrate;
            mp3->pcm_samples_left = frame_info.outputSamps;
            if (frame_info.nChans == 1) {
                helix_mp3_convert_pcm_mono_to_stereo(mp3); // Output data always in 2-channel format
            }
            mp3->pcm_frame_total = mp3->pcm_samples_left;

            pcm_samples_read = mp3->pcm_samples_left;
            break;
        }
        else if (err == ERR_MP3_MAINDATA_UNDERFLOW) {
            continue; // Get more data from file
        }
        else {
            pcm_samples_read = 0;
            break; // Out of data
        }
    }

    return pcm_samples_read;
}

/* Modified in this repository: stdio default-IO callbacks removed
 * (GBAmp3 always supplies FatFs callbacks; removes fread/fseek refs). */

int helix_mp3_init(helix_mp3_t *mp3, const helix_mp3_io_t *io)
{
    /* Sanity check */
    if ((mp3 == NULL) || (io == NULL)) {
        return -EINVAL;
    }

    /* Initialize decoder context */
    memset(mp3, 0, sizeof(*mp3));
    mp3->io = io;

    int err = 0;
    do {
        /* Initialize decoder */
        mp3->dec = MP3InitDecoder();
        /* Modified in this repository: MP3SetForceMono is NOT used.
         * It made MPEG2 mono files decode to silence (owner-confirmed
         * on hardware + ring dumps: counters advance, output PCM is
         * all zero), while stereo files downmix correctly in
         * write_ring's L/R average. Mono files need no forcing. */
        if (mp3->dec == NULL) {
            err = -ENOMEM;
            break;
        }
        
        /* Initialize buffers */
        mp3->mp3_buffer = malloc(HELIX_MP3_DATA_CHUNK_SIZE);
        if (mp3->mp3_buffer == NULL) {
            err = -ENOMEM;
            break;
        }
        mp3->pcm_buffer = malloc(HELIX_MP3_MAX_SAMPLES_PER_FRAME * sizeof(*mp3->pcm_buffer));
        if (mp3->pcm_buffer == NULL) {
            err = -ENOMEM;
            break;
        }

        /* Skip ID3V2 tag */
        if (helix_mp3_skip_id3v2_tag(mp3) < 0) {
            err = -EIO;
            break;
        }

        /* Decode first frame */
        if (helix_mp3_decode_next_frame(mp3) == 0) {
            err = -ENOTSUP;
            break;
        }
    } while (0);

    if (err) {
        free(mp3->pcm_buffer);
        free(mp3->mp3_buffer);
        MP3FreeDecoder(mp3->dec);
    }
    return err;  
}


/* Modified in this repository: GBAmp3 always uses the custom-I/O
 * init path (FatFs). The stdio file backend is stubbed out so no
 * fread/fopen references (and no stdio handle table) are linked. */
int helix_mp3_init_file(helix_mp3_t *mp3, const char *path)
{
    (void)mp3;
    (void)path;
    return -ENOTSUP; /* stdio file backend intentionally not linked */
}


int helix_mp3_deinit(helix_mp3_t *mp3)
{
    if (mp3 == NULL) {
        return -EINVAL;
    }

    /* Modified in this repository: no stdio file to close. */
    free(mp3->pcm_buffer);
    free(mp3->mp3_buffer);
    MP3FreeDecoder(mp3->dec);

    return 0;
}

uint32_t helix_mp3_get_sample_rate(helix_mp3_t *mp3)
{
    if (mp3 == NULL) {
        return 0;
    }
    return mp3->current_sample_rate;
}

uint32_t helix_mp3_get_bitrate(helix_mp3_t *mp3)
{
    if (mp3 == NULL) {
        return 0;
    }
    return mp3->current_bitrate;
}

size_t helix_mp3_get_pcm_frames_decoded(helix_mp3_t *mp3)
{
    if (mp3 == NULL) {
        return 0;
    }
	return mp3->current_pcm_frame;
}

size_t helix_mp3_read_pcm_frames_s16(helix_mp3_t *mp3, int16_t *buffer, size_t frames_to_read)
{
    if ((mp3 == NULL) || (buffer == NULL) || (frames_to_read == 0)) {
        return 0;
    }

    size_t samples_to_read = frames_to_read * HELIX_MP3_SAMPLES_PER_FRAME;
    size_t samples_read = 0;

    while (1) {
        const size_t samples_to_consume = HELIX_MP3_MIN(mp3->pcm_samples_left, samples_to_read);
        
        /* Get samples from in-memory PCM buffer. libhelix writes the
         * frame PCM at the START of pcm_buffer (outputSamps samples:
         * 2304 for MPEG1, 1152 for MPEG2), so the consumed offset is
         * frame_total - left, NOT MAX - left. The old MAX-based
         * offset read the zero tail for every MPEG2 frame (silent
         * output at 22050/24000/16000 Hz, any channel layout). */
        memcpy(&buffer[samples_read], &mp3->pcm_buffer[mp3->pcm_frame_total - mp3->pcm_samples_left], samples_to_consume * sizeof(*mp3->pcm_buffer));

        mp3->current_pcm_frame += (samples_to_consume / HELIX_MP3_SAMPLES_PER_FRAME);
        mp3->pcm_samples_left -= samples_to_consume;
        samples_read += samples_to_consume;
        samples_to_read -= samples_to_consume;

        /* In-memory PCM buffer is fully used up, decode next frame */
        if (mp3->pcm_samples_left == 0) {
            if (helix_mp3_decode_next_frame(mp3) == 0) {
                break;
            }
        }

        /* Job done */
        if (samples_to_read == 0) {
            break;
        } 
    }

    return (samples_read / HELIX_MP3_SAMPLES_PER_FRAME);
}
