#!/bin/sh
# Compiles the geometry core against a tiny CoreMinimal shim and runs the test. No Unreal install needed.
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O1 -Wall -Wextra -IShim -I../Source/SimpleCollisionForge/Private/Core \
  CoreTest.cpp ../Source/SimpleCollisionForge/Private/Core/SCFCore.cpp -o /tmp/scf_core_test
/tmp/scf_core_test
