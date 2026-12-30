#!/bin/bash
# Writes down what yap8c does now in our own carts (tests/scenes and tests/ref), for the test "prints", which runs everywhere.
# Do it after a change that is meant to change something, and once check.sh says that PICO-8 does the same.
cd "$(dirname "$0")/.." && cmake --build build -j6 --target yap8c_prints_test > /dev/null || exit 1
NEW=1 build/yap8c_prints_test tests/prints.txt tests/scenes/*.p8 tests/ref/*.p8 && git diff --stat -- tests/prints.txt
