#!/bin/sh
set -e
cd "$(dirname "$0")/.."
gcc -std=gnu11 -Wall -Wextra -Werror -Icomponents/dsp/include -Icomponents/radio/include -Icomponents/net/include -fsanitize=address,undefined \
  tests/test_core.c components/dsp/dsp.c components/radio/packet.c components/net/dns.c -lm -o /tmp/cvismo_test
/tmp/cvismo_test
gcc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Icomponents/dsp/include \
  tests/test_real.c components/dsp/dsp.c -lm -o /tmp/cvismo_real
/tmp/cvismo_real
if command -v node >/dev/null; then node tests/test_web.js; node tests/test_i18n.js; else echo "node not found: dashboard maths not tested"; fi
# API and authorisation tests need cJSON: from ESP-IDF, or the system package.
CJSON=${CJSON_DIR:-${IDF_PATH:+$IDF_PATH/components/json/cJSON}}
if [ -n "$CJSON" ] && [ -f "$CJSON/cJSON.c" ]; then
  CJ="$CJSON/cJSON.c -I$CJSON"
elif [ -f /usr/include/cjson/cJSON.h ]; then
  CJ="-I/usr/include/cjson -lcjson"
else
  echo "cJSON not found: API tests skipped (install libcjson-dev or set CJSON_DIR)"; exit 0
fi
gcc -std=gnu11 -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined \
  -Itests/stubs -Icomponents/web -Icomponents/web/include -Icomponents/config/include \
  -Icomponents/net/include -Icomponents/hub/include -Icomponents/radio/include -Icomponents/dsp/include \
  tests/test_api.c components/web/api.c components/web/auth.c components/web/env.c $CJ -lm -o /tmp/cvismo_api
/tmp/cvismo_api
