#!/bin/bash
set -eu
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
g++ -std=c++17 -Wall -Wextra -pthread -Iinclude tests/check_worker.cpp \
    src/{senderworker,sender,client,protocol,event,document,jsonparser,array}.cpp -o "$binary"
timeout 12 "$binary"
