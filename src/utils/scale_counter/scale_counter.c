/**
 * collectd - src/utils/scale_counter/scale_counter.c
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

#include "utils/scale_counter/scale_counter.h"

int scale_counter(derive_t in, double factor, derive_t *out, cdtime_t time,
                  scale_counter_state_t *state) {
  if (isnan(factor) || factor == 0 || out == NULL || state == NULL) {
    return EINVAL;
  }

  gauge_t rate = NAN;
  int err = value_to_rate(&rate, (value_t){.derive = in}, DS_TYPE_DERIVE, time,
                          &state->to_rate);
  if (err == EAGAIN) {
    memset(&state->to_counter, 0, sizeof(state->to_counter));
    /* Call with a dummy rate=0 to initialize the last_time field. */
    rate_to_value(&(value_t){0}, 0, &state->to_counter, DS_TYPE_DERIVE, time);
    return EAGAIN;
  }
  if (err != 0) {
    return err;
  }

  return rate_to_value((value_t *)out, rate * factor, &state->to_counter,
                       DS_TYPE_DERIVE, time);
}
