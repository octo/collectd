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

#include "testing.h"
#include "utils/scale_counter/scale_counter.h"

DEF_TEST(scale_counter) {
  struct {
    char *name;
    derive_t first_value;
    cdtime_t first_time;
    derive_t second_value;
    cdtime_t second_time;
    double factor;

    derive_t want;
    int want_err;
  } cases[] = {
      {
          .name = "happy path",
          .first_value = 100,
          .first_time = TIME_T_TO_CDTIME_T(0),
          .second_value = 100 + 13 * 42,
          .second_time = TIME_T_TO_CDTIME_T(0 + 13),
          .factor = 1.0,
          .want = 13 * 42,
      },
  };

  for (size_t i = 0; i < STATIC_ARRAY_SIZE(cases); i++) {
    printf("## Case %zu: %s\n", i, cases[i].name);

    scale_counter_state_t state = {0};
    derive_t got = 0;
    EXPECT_EQ_INT(EAGAIN, scale_counter(cases[i].first_value, cases[i].factor,
                                        &got, cases[i].first_time, &state));
    EXPECT_EQ_INT(cases[i].want_err,
                  scale_counter(cases[i].second_value, cases[i].factor, &got,
                                cases[i].second_time, &state));
    if (cases[i].want_err != 0) {
      continue;
    }

    EXPECT_EQ_UINT64(cases[i].want, got);
  }

  return 0;
}

int main(void) {
  RUN_TEST(scale_counter);

  END_TEST;
}
