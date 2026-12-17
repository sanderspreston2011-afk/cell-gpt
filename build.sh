#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O2 main.cpp -o cell-tour $(pkg-config --cflags --libs raylib 2>/dev/null || echo -lraylib) -lcurl -pthread
echo "Built $(pwd)/cell-tour"
