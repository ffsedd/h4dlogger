#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r arduino-tools indooraq KarmaPT "$tmp/"
cd "$tmp/indooraq"
export HOME=$tmp ARDUINO=$tmp/cli
mkdir tools
cat > "$ARDUINO" <<'MOCK'
#!/bin/bash
set -eu
echo "$*" >> log
if [[ $* == *--show-properties* ]]; then
    echo "runtime.platform.path=$PWD"
elif [[ $1 == compile ]]; then
    sleep .05
    grep -Fxq "#define DEVICE_ID \"$ID\"" build_config.h
    touch "build/$ID/$(basename "${!#}").bin"
fi
MOCK
chmod +x "$ARDUINO"
echo 'import sys, pathlib
assert sys.argv[1:4] == ["-r","-i","192.0.2.10"]
assert pathlib.Path(sys.argv[-1]).is_file()' > tools/espota.py
make help >/dev/null
make setup
if make compile ID=kitchen; then exit 1; fi
cp devices.conf.example devices.conf
if make compile ID=unknown; then exit 1; fi
printf '1\n1\nn\n' | make
test ! -e build_config.h
printf '2\n4\ny\n' | make
test -f build/kitchen/indooraq.ino.bin
make compile ID=kitchen & pid=$!
make compile ID=bedroom
wait "$pid"
make flash ID=kitchen PORT=/dev/mock
grep '^upload .*--port /dev/mock' log
grep '^monitor --port /dev/mock' log
make ota ID=bedroom
make clean
test ! -e build
cd ../KarmaPT
cp Makefile.example Makefile
cp ../indooraq/devices.conf .
make compile ID=kitchen
test -f build/kitchen/KarmaPT.ino.bin
echo PASS
