/**
 * Copyright 2026 Florian Forster
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Authors:
 *   Florian octo Forster <octo at collectd.org>
 **/

/* libFuzzer harness for the statsd plugin's statsd_parse_buffer().
 *
 * The input is handled like a received UDP packet: it is parsed line by line,
 * then the read callback dispatches the aggregated metrics. A second read
 * deletes all metrics again, so that every input starts with an empty tree.
 *
 * Build with (see configure.ac):
 *   ./configure CC=clang \
 *     CFLAGS="-g -O1 -fsanitize=fuzzer-no-link,address,undefined" \
 *     LIB_FUZZING_ENGINE="-fsanitize=fuzzer,address,undefined"
 *   make fuzz_plugin_statsd
 *
 * Run with:
 *   ./fuzz_plugin_statsd -close_fd_mask=1 corpus/
 *
 * -close_fd_mask=1 silences the log messages that the mocked plugin_log()
 * prints to stdout for every line that fails to parse. */

#include "statsd.c" /* sic */

#include "plugin_mock.h"

static double fuzz_percentiles[] = {50.0, 99.9};

/* fuzz_dispatch_values checks the invariants of the value lists that
 * statsd_read() dispatches, so that the fuzzer detects bad parses, not only
 * crashes. */
static int fuzz_dispatch_values(value_list_t const *vl) {
  if (strcmp(vl->plugin, "statsd") != 0)
    abort();
  if (strnlen(vl->type_instance, DATA_MAX_NAME_LEN) >= DATA_MAX_NAME_LEN)
    abort();
  if (vl->values_len != 1)
    abort();

  if (strcmp(vl->type, "derive") == 0) {
    volatile derive_t sink = vl->values[0].derive;
    (void)sink;
  } else if ((strcmp(vl->type, "gauge") == 0) ||
             (strcmp(vl->type, "latency") == 0) ||
             (strcmp(vl->type, "objects") == 0) ||
             (strcmp(vl->type, "count") == 0)) {
    volatile gauge_t sink = vl->values[0].gauge;
    (void)sink;
  } else {
    abort();
  }

  return 0;
}

/* LLVMFuzzerInitialize enables all optional metrics, so that every submit
 * path is reached, and all Delete* options, so that the second read in
 * LLVMFuzzerTestOneInput() frees all metrics. The network thread is not
 * started. */
int LLVMFuzzerInitialize(__attribute__((unused)) int *argc,
                         __attribute__((unused)) char ***argv) {
  conf_delete_counters = true;
  conf_delete_timers = true;
  conf_delete_gauges = true;
  conf_delete_sets = true;

  conf_counter_sum = true;
  conf_counter_gauge = true;
  conf_timer_lower = true;
  conf_timer_upper = true;
  conf_timer_sum = true;
  conf_timer_count = true;
  conf_timer_percentile = fuzz_percentiles;
  conf_timer_percentile_num = STATIC_ARRAY_SIZE(fuzz_percentiles);

  metrics_tree = c_avl_create((int (*)(const void *, const void *))strcmp);
  if (metrics_tree == NULL)
    abort();

  fake_plugin_dispatch_values(fuzz_dispatch_values);

  return 0;
}

int LLVMFuzzerTestOneInput(uint8_t const *data, size_t size) {
  /* statsd_network_read() null-terminates the received packet and
   * statsd_parse_buffer() modifies it in place. An exactly sized heap
   * allocation lets the address sanitizer catch reads past the end. */
  char *buffer = malloc(size + 1);
  if (buffer == NULL)
    return 0;
  memcpy(buffer, data, size);
  buffer[size] = 0;

  statsd_parse_buffer(buffer);
  free(buffer);

  /* The first read dispatches all metrics and resets their update counters,
   * the second read deletes them. */
  statsd_read();
  statsd_read();
  if (c_avl_size(metrics_tree) != 0)
    abort();

  return 0;
}
