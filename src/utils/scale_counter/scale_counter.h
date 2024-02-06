/**
 * collectd - src/utils/scale_counter/scale_counter.h
 * ISC license
 *
 * Copyright (C) 2024  Florian Forster
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * Authors:
 *   Florian Forster <octo at collectd.org>
 **/

#ifndef UTILS_SCALE_COUNTER_H
#define UTILS_SCALE_COUNTER_H 1

#include "utils/common/common.h"

typedef struct {
  value_to_rate_state_t to_rate;
  rate_to_value_state_t to_counter;
} scale_counter_state_t;

#define ZERO_SCALE_COUNTER_STATE                                               \
  (scale_counter_state_t) {                                                    \
    .to_counter = {.last_time = 0 }                                            \
  }

int scale_counter(value_t in, double factor, value_t *out, metric_type_t type,
                  cdtime_t time, scale_counter_state_t *state);

#endif
