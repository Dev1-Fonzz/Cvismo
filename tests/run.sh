#!/bin/sh
set -e
cd "$(dirname "$0")/.."
gcc -std=gnu11 -Wall -Wextra -Werror -Icomponents/dsp/include -Icomponents/radio/include \
  tests/test_core.c components/dsp/dsp.c components/radio/packet.c -lm -o /tmp/cvismo_test
/tmp/cvismo_test
