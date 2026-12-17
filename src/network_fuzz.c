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

/* libFuzzer harness for the network plugin's parse_packet().
 *
 * The first input byte selects the receiving socket's configuration, the
 * remaining bytes are passed to parse_packet() as a received packet.
 *
 * Build with (see configure.ac):
 *   ./configure CC=clang \
 *     CFLAGS="-g -O1 -fsanitize=fuzzer-no-link,address,undefined" \
 *     LIB_FUZZING_ENGINE="-fsanitize=fuzzer,address,undefined"
 *   make fuzz_plugin_network
 *
 * Run with:
 *   ./fuzz_plugin_network -close_fd_mask=1 corpus/
 *
 * -close_fd_mask=1 silences the log messages that the mocked plugin_log()
 * prints to stdout for every rejected packet. */

#include "network.c" /* sic */

#include "plugin_mock.h"

#define FUZZ_USERNAME "fuzz"
#define FUZZ_PASSWORD "fuzz"

static fbhash_t *fuzz_userdb;

static void check_name(char const *name, bool may_be_empty) {
  size_t len = strnlen(name, DATA_MAX_NAME_LEN);
  if (len >= DATA_MAX_NAME_LEN)
    abort();
  if (!may_be_empty && len == 0)
    abort();
}

/* fuzz_dispatch_values checks the invariants of the value lists that
 * parse_packet() dispatches, so that the fuzzer detects bad parses, not only
 * crashes. */
static int fuzz_dispatch_values(value_list_t const *vl) {
  check_name(vl->host, /* may_be_empty = */ false);
  check_name(vl->plugin, /* may_be_empty = */ false);
  check_name(vl->plugin_instance, /* may_be_empty = */ true);
  check_name(vl->type, /* may_be_empty = */ false);
  check_name(vl->type_instance, /* may_be_empty = */ true);

  if (vl->time == 0)
    abort();

  bool received = false;
  if ((meta_data_get_boolean(vl->meta, "network:received", &received) != 0) ||
      !received)
    abort();

  /* Read every value so that the address sanitizer can check the array. */
  uint64_t sum = 0;
  for (size_t i = 0; i < vl->values_len; i++)
    sum += (uint64_t)vl->values[i].derive;

  /* Don't let the compiler optimize the reads away. */
  volatile uint64_t sink = sum;
  (void)sink;
  return 0;
}

/* LLVMFuzzerInitialize writes a user database with a single user, so that
 * signed and encrypted parts are verified and decrypted. */
int LLVMFuzzerInitialize(__attribute__((unused)) int *argc,
                         __attribute__((unused)) char ***argv) {
#if HAVE_GCRYPT_H
  if (network_init_gcrypt() != 0)
    abort();
#endif

  char file[] = "/tmp/fuzz_plugin_network.XXXXXX";
  int fd = mkstemp(file);
  if (fd < 0)
    abort();

  char const line[] = FUZZ_USERNAME ": " FUZZ_PASSWORD "\n";
  if (write(fd, line, strlen(line)) != (ssize_t)strlen(line))
    abort();
  close(fd);

  fuzz_userdb = fbh_create(file);
  unlink(file);
  if (fuzz_userdb == NULL)
    abort();

  fake_plugin_dispatch_values(fuzz_dispatch_values);

  return 0;
}

int LLVMFuzzerTestOneInput(uint8_t const *data, size_t size) {
  if (size < 1)
    return 0;

  uint8_t flags = data[0];
  sockent_t se = {.type = SOCKENT_TYPE_SERVER};
#if HAVE_GCRYPT_H
  /* Bit 0: provide a user database, so signed and encrypted parts are
   * verified and decrypted instead of being accepted or discarded
   * unchecked. */
  se.data.server.userdb = (flags & 0x01) ? fuzz_userdb : NULL;
  /* Bits 1-2: minimum security level of accepted parts. */
  se.data.server.security_level = (flags >> 1) % 3;
#else
  (void)flags;
#endif

  /* parse_packet() decrypts in place, so pass it a copy. An exactly sized
   * heap allocation lets the address sanitizer catch reads past the end of
   * the packet. */
  size_t buffer_size = size - 1;
  void *buffer = malloc(buffer_size);
  if (buffer == NULL)
    return 0;
  memcpy(buffer, data + 1, buffer_size);

  parse_packet(&se, buffer, buffer_size, /* flags = */ 0,
               /* username = */ NULL, /* sender = */ NULL);

#if HAVE_GCRYPT_H
  /* Decrypting caches a cipher handle in the socket. */
  if (se.data.server.cypher != NULL)
    gcry_cipher_close(se.data.server.cypher);
#endif
  free(buffer);
  return 0;
}
