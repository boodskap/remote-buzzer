#!/bin/sh
# Checks that need no hardware. Needs g++.
# The radio messages and the payload formatter are tested in the receiver's repository.
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# The sketch itself, with stand-ins for the board, the radio and sensor_node.h
cp firmware/remote_buzzer/*.ino firmware/remote_buzzer/*.h "$out"
cp tests/fake_node/*.h tests/*.h tests/*.cpp "$out"
for test in test_logic test_sketch; do
  g++ -std=c++11 -Wall -Wextra -I"$out" "$out/$test.cpp" -o "$out/$test"
  "$out/$test"
done
