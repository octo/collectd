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
          .name = "factor equals one",
          .first_value = 100,
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = 100 + 13 * 42,
          .second_time = TIME_T_TO_CDTIME_T(30 + 13),
          .factor = 1.0,
          .want = 13 * 42,
      },
      {
          .name = "factor greater than one",
          .first_value = 100,
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = 100 + 13 * 42,
          .second_time = TIME_T_TO_CDTIME_T(30 + 13),
          .factor = 2.0,
          .want = 2 * 13 * 42,
      },
      {
          .name = "factor smaller than one",
          .first_value = 100,
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = 100 + 13 * 42,
          .second_time = TIME_T_TO_CDTIME_T(30 + 13),
          .factor = 1.0 / 8.0,
          .want = 13 * 42 / 8,
      },
      {
          .name = "fractional counter gets rounded down",
          .first_value = 100,
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = 100 + 17 * 23,
          .second_time = TIME_T_TO_CDTIME_T(30 + 17),
          .factor = 1.0 / 14.0,
          .want = 27, // 17 * 23 / 14 = 27.9...
      },
      {
          .name = "counter running backwards",
          .first_value = 1000,
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = 1000 - 7 * 18,
          .second_time = TIME_T_TO_CDTIME_T(30 + 7),
          .factor = 0.5,
          .want = -7 * 18 / 2,
      },
      {
          .name = "counter running backwards and negative factor",
          .first_value = 1000,
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = 1000 - 7 * 18,
          .second_time = TIME_T_TO_CDTIME_T(30 + 7),
          .factor = -1.0,
          .want = 7 * 18,
      },
      {
          .name = "time running backwards",
          .first_value = 1000,
          .first_time = TIME_T_TO_CDTIME_T(100),
          .second_value = 1000 + 1000,
          .second_time = TIME_T_TO_CDTIME_T(100 - 20),
          .factor = 1.0,
          .want_err = EINVAL,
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

    EXPECT_EQ_INT(cases[i].want, got);
  }

  return 0;
}

DEF_TEST(argument_validation) {
  struct {
    char *name;
    double factor;
    derive_t *out;
    scale_counter_state_t *state;
  } cases[] = {
      {
          .name = "factor is zero",
          .factor = 0,
          .out = &(derive_t){0},
          .state = &ZERO_SCALE_COUNTER_STATE,
      },
      {
          .name = "factor is NAN",
          .factor = NAN,
          .out = &(derive_t){0},
          .state = &ZERO_SCALE_COUNTER_STATE,
      },
      {
          .name = "out is NULL",
          .factor = 1.0,
          .out = NULL,
          .state = &ZERO_SCALE_COUNTER_STATE,
      },
      {
          .name = "out is NULL",
          .factor = 1.0,
          .out = &(derive_t){0},
          .state = NULL,
      },
  };

  for (size_t i = 0; i < STATIC_ARRAY_SIZE(cases); i++) {
    printf("## Case %zu: %s\n", i, cases[i].name);

    EXPECT_EQ_INT(EINVAL, scale_counter(42, cases[i].factor, cases[i].out,
                                        TIME_T_TO_CDTIME_T(1705597813),
                                        cases[i].state));
  }

  return 0;
}

DEF_TEST(residual) {
  cdtime_t const interval = TIME_T_TO_CDTIME_T(10);
  double const factor = 1.0 / 100.0;

  struct {
    derive_t inc;
    derive_t want;
  } steps[] = {
      {0, 0},   // init
      {100, 1}, // residual 0
      {99, 1},  // residual 0.99
      {99, 2},  // residual 0.98
      {5, 3},   // residual 0.03
      {-10, 2}, // residual 0.93
      {-90, 2}, // residual 0.03
      {-5, 1},  // residual 0.98
  };

  cdtime_t t = TIME_T_TO_CDTIME_T(100);
  derive_t counter = 0;
  scale_counter_state_t state = ZERO_SCALE_COUNTER_STATE;

  for (size_t i = 0; i < STATIC_ARRAY_SIZE(steps); i++) {
    t += interval;
    counter += steps[i].inc;

    int want_err = 0;
    if (i == 0) {
      want_err = EAGAIN;
    }
    derive_t got = 0;
    EXPECT_EQ_INT(want_err, scale_counter(counter, factor, &got, t, &state));
    EXPECT_EQ_INT(steps[i].want, got);
  }

  return 0;
}

int main(void) {
  RUN_TEST(scale_counter);
  RUN_TEST(argument_validation);
  RUN_TEST(residual);

  END_TEST;
}
