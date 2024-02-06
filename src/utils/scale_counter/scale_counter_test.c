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
    metric_type_t type;
    value_t first_value;
    cdtime_t first_time;
    value_t second_value;
    cdtime_t second_time;
    double factor;

    value_t want;
    int want_err;
  } cases[] = {
      {
          .name = "factor equals one",
          .type = METRIC_TYPE_COUNTER,
          .first_value = {.counter = 100},
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = {.counter = 100 + 13 * 42},
          .second_time = TIME_T_TO_CDTIME_T(30 + 13),
          .factor = 1.0,
          .want = {.counter = 13 * 42},
      },
      {
          .name = "factor greater than one",
          .type = METRIC_TYPE_COUNTER,
          .first_value = {.counter = 100},
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = {.counter = 100 + 13 * 42},
          .second_time = TIME_T_TO_CDTIME_T(30 + 13),
          .factor = 2.0,
          .want = {.counter = 2 * 13 * 42},
      },
      {
          .name = "factor smaller than one",
          .type = METRIC_TYPE_COUNTER,
          .first_value = {.counter = 100},
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = {.counter = 100 + 13 * 42},
          .second_time = TIME_T_TO_CDTIME_T(30 + 13),
          .factor = 1.0 / 8.0,
          .want = {.counter = 13 * 42 / 8},
      },
      {
          .name = "fractional counter gets rounded down",
          .type = METRIC_TYPE_COUNTER,
          .first_value = {.counter = 100},
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = {.counter = 100 + 17 * 23},
          .second_time = TIME_T_TO_CDTIME_T(30 + 17),
          .factor = 1.0 / 14.0,
          .want = {.counter = 27}, // 17 * 23 / 14 = 27.9...
      },
      {
          .name = "counter overflow",
          .type = METRIC_TYPE_COUNTER,
          .first_value = {.counter = UINT64_MAX - 20},
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = {.counter = 21},
          .second_time = TIME_T_TO_CDTIME_T(30 + 7),
          .factor = 0.5,
          .want = {.counter = 42 / 2},
      },
      {
          .name = "floating point counter reset",
          .type = METRIC_TYPE_FPCOUNTER,
          .first_value = {.fpcounter = 1000.0},
          .first_time = TIME_T_TO_CDTIME_T(30),
          .second_value = {.fpcounter = 20.0},
          .second_time = TIME_T_TO_CDTIME_T(40),
          .factor = 1.0,
          .want_err = EAGAIN,
      },
      {
          .name = "time running backwards",
          .type = METRIC_TYPE_COUNTER,
          .first_value = {.counter = 1000},
          .first_time = TIME_T_TO_CDTIME_T(100),
          .second_value = {.counter = 1000 + 1000},
          .second_time = TIME_T_TO_CDTIME_T(100 - 20),
          .factor = 1.0,
          .want_err = EINVAL,
      },
  };

  for (size_t i = 0; i < STATIC_ARRAY_SIZE(cases); i++) {
    printf("## Case %zu: %s\n", i, cases[i].name);

    scale_counter_state_t state = {0};
    value_t got = {0};
    EXPECT_EQ_INT(EAGAIN,
                  scale_counter(cases[i].first_value, cases[i].factor, &got,
                                cases[i].type, cases[i].first_time, &state));
    EXPECT_EQ_INT(cases[i].want_err,
                  scale_counter(cases[i].second_value, cases[i].factor, &got,
                                cases[i].type, cases[i].second_time, &state));
    if (cases[i].want_err != 0) {
      continue;
    }

    switch (cases[i].type) {
    case METRIC_TYPE_COUNTER:
      EXPECT_EQ_UINT64(cases[i].want.counter, got.counter);
      break;
    case METRIC_TYPE_FPCOUNTER:
      EXPECT_EQ_DOUBLE(cases[i].want.fpcounter, got.fpcounter);
      break;
    case METRIC_TYPE_GAUGE:
      EXPECT_EQ_DOUBLE(cases[i].want.gauge, got.gauge);
      break;
    case METRIC_TYPE_UNTYPED:
      assert(0);
      break;
    }
  }

  return 0;
}

DEF_TEST(argument_validation) {
  struct {
    char *name;
    double factor;
    value_t *out;
    metric_type_t type;
    scale_counter_state_t *state;
  } cases[] = {
      {
          .name = "factor is zero",
          .factor = 0,
          .out = &(value_t){0},
          .type = METRIC_TYPE_COUNTER,
          .state = &ZERO_SCALE_COUNTER_STATE,
      },
      {
          .name = "factor is NAN",
          .factor = NAN,
          .out = &(value_t){0},
          .type = METRIC_TYPE_COUNTER,
          .state = &ZERO_SCALE_COUNTER_STATE,
      },
      {
          .name = "out is NULL",
          .factor = 1.0,
          .out = NULL,
          .type = METRIC_TYPE_COUNTER,
          .state = &ZERO_SCALE_COUNTER_STATE,
      },
      {
          .name = "out is NULL",
          .factor = 1.0,
          .out = &(value_t){0},
          .type = METRIC_TYPE_COUNTER,
          .state = NULL,
      },
  };

  for (size_t i = 0; i < STATIC_ARRAY_SIZE(cases); i++) {
    printf("## Case %zu: %s\n", i, cases[i].name);

    EXPECT_EQ_INT(
        EINVAL, scale_counter((value_t){.counter = 42}, cases[i].factor,
                              cases[i].out, METRIC_TYPE_COUNTER,
                              TIME_T_TO_CDTIME_T(1705597813), cases[i].state));
  }

  return 0;
}

DEF_TEST(residual) {
  cdtime_t const interval = TIME_T_TO_CDTIME_T(10);
  double const factor = 1.0 / 100.0;

  struct {
    counter_t inc;
    counter_t want;
  } steps[] = {
      {0, 0},   // init
      {100, 1}, // residual 0
      {99, 1},  // residual 0.99
      {99, 2},  // residual 0.98
      {5, 3},   // residual 0.03
  };

  cdtime_t t = TIME_T_TO_CDTIME_T(100);
  counter_t counter = 0;
  scale_counter_state_t state = ZERO_SCALE_COUNTER_STATE;

  for (size_t i = 0; i < STATIC_ARRAY_SIZE(steps); i++) {
    t += interval;
    counter += steps[i].inc;

    int want_err = 0;
    if (i == 0) {
      want_err = EAGAIN;
    }
    value_t got = {0};
    EXPECT_EQ_INT(want_err,
                  scale_counter((value_t){.counter = counter}, factor, &got,
                                METRIC_TYPE_COUNTER, t, &state));
    EXPECT_EQ_UINT64(steps[i].want, got.counter);
  }

  return 0;
}

int main(void) {
  RUN_TEST(scale_counter);
  RUN_TEST(argument_validation);
  RUN_TEST(residual);

  END_TEST;
}
