/* SPDX-License-Identifier: MIT */
#pragma once
void csi_start(void);
/* Frames waiting, the most ever waiting, and the queue length. */
void csi_queue_stats(int *waiting, int *peak, int *size);
