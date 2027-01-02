/* SPDX-License-Identifier: MIT
   Signed firmware layout and version order. Portable C, tested on the host.
   A signed file is the ordinary application image followed by this trailer,
   so esptool and older releases still understand the image part. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FW_TRAILER  80
#define FW_SIG_MAX  72          /* DER encoded ECDSA P-256 */

typedef struct { uint8_t sig[FW_SIG_MAX]; uint16_t sig_len; } fw_signature_t;

/* tail = last FW_TRAILER bytes of the file. False when the file is not signed. */
bool fw_trailer(const uint8_t tail[FW_TRAILER], fw_signature_t *out);
/* <0, 0, >0 for "major.minor.patch[-suffix]"; a suffix sorts before the release. */
int fw_version_cmp(const char *a, const char *b);
